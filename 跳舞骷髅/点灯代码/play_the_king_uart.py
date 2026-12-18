#!/usr/bin/env python3
"""通过USART2可靠地向STM32F103发送完整The King电机音频。"""

import argparse
import binascii
import struct
import sys
import time
from pathlib import Path

try:
    import serial
    from serial.tools import list_ports
except ImportError:
    print("缺少pyserial，请先执行：python -m pip install pyserial")
    raise SystemExit(1)


BAUD_RATE = 230400                 # 必须与STM32 USART2配置保持一致
PACKET_PAYLOAD = 256               # 每个DATA包携带32ms的8kHz PCM
AUDIO_FILE_PATH = r"C:\Users\yj\Desktop\TheKing_full_8k_mono.mta"  # 在这里配置默认读取的完整音乐传输文件位置
COMMAND_START = 0x01               # 创建新的完整音乐会话
COMMAND_DATA = 0x02                # 发送一包8位有符号PCM
COMMAND_END = 0x03                 # 通知STM32全部PCM已经发送
COMMAND_STOP = 0x04                # 用户中断时清空STM32播放缓冲
STATUS_OK = 0                      # STM32已经可靠接收当前数据包
STATUS_BUSY = 1                    # STM32 PCM缓冲已满，需要稍后重发
STATUS_CRC = 2                     # STM32检测到当前数据包CRC错误


def crc16_ccitt(data: bytes) -> int:
    """计算与STM32完全一致的CRC16-CCITT。"""
    crc = 0xFFFF                    # CRC16-CCITT标准初始值
    for value in data:              # 依次将协议头和载荷的每个字节加入CRC
        crc ^= value << 8
        for _ in range(8):          # 每个输入字节逐位处理8次
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def load_transfer_file(path: Path):
    """读取并验证桌面MTA1完整音乐传输文件。"""
    raw = path.read_bytes()         # 一次读取文件，便于发送前完成整体CRC32检查
    if len(raw) < 16:
        raise ValueError("传输文件小于16字节，MTA1头不完整")
    magic, sample_rate, sample_format, channels, sample_count, expected_crc = struct.unpack(
        "<4sHBBII", raw[:16]
    )
    pcm = raw[16:]                  # MTA1头之后全部为8位有符号PCM原始采样
    if magic != b"MTA1":
        raise ValueError("传输文件标识不是MTA1")
    if (sample_rate, sample_format, channels) != (8000, 1, 1):
        raise ValueError("固件只接受8kHz、单声道、8位有符号PCM")
    if sample_count != len(pcm):
        raise ValueError(f"采样数不一致：文件头={sample_count}，实际={len(pcm)}")
    actual_crc = binascii.crc32(pcm) & 0xFFFFFFFF
    if actual_crc != expected_crc:
        raise ValueError(f"整曲CRC32错误：期望{expected_crc:08X}，实际{actual_crc:08X}")
    return pcm, sample_rate, sample_format, channels


def make_frame(command: int, sequence: int, payload: bytes) -> bytes:
    """生成电脑发往STM32的带序号和CRC16的数据帧。"""
    body = struct.pack("<BHH", command, sequence & 0xFFFF, len(payload)) + payload
    checksum = crc16_ccitt(body)     # CRC覆盖命令、序号、长度和全部载荷
    return b"\xA5\x5A" + body + struct.pack("<H", checksum)


def read_exact(port, count: int, deadline: float) -> bytes:
    """在统一截止时间之前读取固定字节数。"""
    result = bytearray()             # 保存可能被USB串口拆分返回的应答字节
    while len(result) < count:       # 循环直到收齐固定长度或发生超时
        if time.monotonic() >= deadline:
            raise TimeoutError("等待STM32应答超时")
        block = port.read(count - len(result))
        if block:
            result.extend(block)
    return bytes(result)


def wait_ack(port, command: int, sequence: int, timeout: float = 1.0):
    """扫描固定8字节ACK并返回状态和STM32缓冲量。"""
    deadline = time.monotonic() + timeout
    sync_state = 0                   # 0等待5A，1等待A5
    while time.monotonic() < deadline:
        value = port.read(1)
        if not value:
            continue
        byte = value[0]
        if sync_state == 0:
            if byte == 0x5A:
                sync_state = 1
            continue
        if byte != 0xA5:
            sync_state = 1 if byte == 0x5A else 0
            continue
        tail = read_exact(port, 6, deadline)
        ack_command, ack_sequence, status, buffered = struct.unpack("<BHBH", tail)
        if ack_command == command and ack_sequence == (sequence & 0xFFFF):
            return status, buffered   # 只接受与当前等待包完全匹配的应答
        sync_state = 0               # 忽略过期ACK并继续扫描当前包应答
    raise TimeoutError("未收到匹配当前序号的STM32应答")


def send_reliably(port, command: int, sequence: int, payload: bytes) -> int:
    """遇到缓冲忙、CRC错误或ACK丢失时重发同一序号数据包。"""
    frame = make_frame(command, sequence, payload)
    for attempt in range(1000):      # 每包允许充分等待，防止电脑调度抖动导致整曲中断
        port.write(frame)
        port.flush()                 # 确保当前完整帧已经交给USB串口驱动
        try:
            status, buffered = wait_ack(port, command, sequence)
        except TimeoutError:
            time.sleep(0.02)         # ACK丢失时用同一序号重发，STM32不会重复入队
            continue
        if status == STATUS_OK:
            return buffered
        if status in (STATUS_BUSY, STATUS_CRC):
            time.sleep(0.01)         # 缓冲满或CRC错误时稍候并原包重发
            continue
        raise RuntimeError(f"STM32拒绝数据包：命令={command} 序号={sequence} 状态={status}")
    raise TimeoutError(f"数据包重试次数过多：命令={command} 序号={sequence}")


def choose_port(requested: str | None) -> str:
    """使用命令行端口，或在只有一个串口时自动选择。"""
    if requested:
        return requested
    devices = [item.device for item in list_ports.comports()]  # 枚举当前Windows可用串口
    if len(devices) == 1:
        print(f"自动选择唯一串口：{devices[0]}")
        return devices[0]
    if not devices:
        raise RuntimeError("没有检测到串口，请连接USB转串口并使用 --port COMx")
    raise RuntimeError("检测到多个串口，请使用 --port 指定：" + ", ".join(devices))


def main() -> int:
    """校验整首音乐文件并持续发送到STM32。"""
    default_file = Path(AUDIO_FILE_PATH)  # 使用脚本顶部配置的默认音频文件绝对路径
    parser = argparse.ArgumentParser(description="向STM32F103 USART2发送完整The King电机音频")
    parser.add_argument("--port", help="串口号，例如COM5；只有一个串口时可省略")
    parser.add_argument("--file", type=Path, default=default_file, help="MTA1传输文件路径")
    args = parser.parse_args()

    pcm, sample_rate, sample_format, channels = load_transfer_file(args.file)
    port_name = choose_port(args.port)
    duration = len(pcm) / sample_rate
    print(f"文件：{args.file}")
    print(f"音频：{duration:.3f}秒，{sample_rate}Hz，单声道S8，{len(pcm)}字节")
    print(f"串口：{port_name} @ {BAUD_RATE}")

    sequence = 0                    # START从序号0开始，后续每个可靠帧连续递增
    with serial.Serial(port_name, BAUD_RATE, timeout=0.05, write_timeout=1.0) as port:
        time.sleep(0.6)             # 打开串口后等待可能由DTR触发的单片机复位完成
        port.reset_input_buffer()   # 丢弃复位期间可能产生的旧应答
        port.reset_output_buffer()  # 确保发送从完整START帧开始
        try:
            start_payload = struct.pack("<IHBB", len(pcm), sample_rate, sample_format, channels)
            send_reliably(port, COMMAND_START, sequence, start_payload)
            sequence = (sequence + 1) & 0xFFFF

            sent = 0               # 已被STM32可靠ACK的PCM总字节数
            last_report = time.monotonic()
            while sent < len(pcm): # 按256字节分包发送整首音乐
                chunk = pcm[sent : sent + PACKET_PAYLOAD]
                buffered = send_reliably(port, COMMAND_DATA, sequence, chunk)
                sent += len(chunk)
                sequence = (sequence + 1) & 0xFFFF
                now = time.monotonic()
                if now - last_report >= 1.0 or sent == len(pcm):
                    percent = sent * 100.0 / len(pcm)
                    print(f"\r传输 {percent:6.2f}%  STM32缓冲 {buffered:4d}/4095字节", end="", flush=True)
                    last_report = now

            end_payload = struct.pack("<I", len(pcm))
            buffered = send_reliably(port, COMMAND_END, sequence, end_payload)
            print("\n全部PCM已可靠发送，等待STM32播完尾部缓冲后自动进入SimpleFOC。")
            time.sleep(buffered / sample_rate + 0.2)  # 等待最后一段PCM从电机输出
            print("播放流程完成。")
        except KeyboardInterrupt:
            print("\n用户中止，正在通知STM32清空音频缓冲……")
            try:
                sequence = (sequence + 1) & 0xFFFF
                send_reliably(port, COMMAND_STOP, sequence, b"")
            except Exception:
                pass               # 中止路径即使串口已断开也直接退出
            return 130
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as error:
        print(f"\n错误：{error}", file=sys.stderr)
        raise SystemExit(1)

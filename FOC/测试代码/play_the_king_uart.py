#!/usr/bin/env python3
"""通过USART2将多个MTA1文件按给定顺序连续发送给STM32F103。"""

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
SERIAL_PORT = "COM6"               # 默认使用参考代码中的COM6，IDE直接运行时无需命令行参数
SERIAL_BYTESIZE = serial.EIGHTBITS  # 串口数据位固定为8位，与STM32 USART2配置保持一致
SERIAL_PARITY = serial.PARITY_NONE  # 串口关闭奇偶校验，与STM32 USART2配置保持一致
SERIAL_STOPBITS = serial.STOPBITS_ONE  # 串口使用1个停止位，与STM32 USART2配置保持一致
AUDIO_FILE_PATHS = (               # 默认播放列表按照元组中的先后顺序连续播放
    r"D:\file\My\project\FOC\测试代码\motor_lost_step_10s.mta",  # 第一段：10秒无感FOC丢步抖动效果
    r"D:\file\My\project\FOC\测试代码\two_tigers_piano_5s.mta",  # 第二段：5秒《两只老虎》钢琴效果
    r"C:\Users\yj\Desktop\TheKing_full_8k_mono.mta",             # 第三段：桌面的完整The King
)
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
        crc ^= value << 8           # 将当前输入字节合并到CRC高八位
        for _ in range(8):          # 每个输入字节逐位处理8次
            if crc & 0x8000:        # CRC最高位为1时需要异或生成多项式
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:                   # CRC最高位为0时只执行左移
                crc = (crc << 1) & 0xFFFF
    return crc                      # 返回当前数据帧的16位校验值


def load_transfer_file(path: Path):
    """读取并验证一个MTA1音乐传输文件。"""
    raw = path.read_bytes()         # 一次读取文件，便于发送前完成整体CRC32检查
    if len(raw) < 16:               # MTA1固定头部必须至少占用16字节
        raise ValueError(f"{path}：传输文件小于16字节，MTA1头不完整")
    magic, sample_rate, sample_format, channels, sample_count, expected_crc = struct.unpack(
        "<4sHBBII", raw[:16]
    )                               # 按小端格式解析标识、采样参数、长度和CRC32
    pcm = raw[16:]                  # MTA1头之后全部为8位有符号PCM原始采样
    if magic != b"MTA1":           # 文件标识必须与播放器约定一致
        raise ValueError(f"{path}：传输文件标识不是MTA1")
    if (sample_rate, sample_format, channels) != (8000, 1, 1):
        raise ValueError(f"{path}：固件只接受8kHz、单声道、8位有符号PCM")
    if sample_count != len(pcm):    # 头部采样数必须与实际载荷长度完全一致
        raise ValueError(f"{path}：采样数不一致，文件头={sample_count}，实际={len(pcm)}")
    actual_crc = binascii.crc32(pcm) & 0xFFFFFFFF  # 计算当前PCM载荷的实际CRC32
    if actual_crc != expected_crc:  # 整体校验失败时禁止向电机发送损坏波形
        raise ValueError(f"{path}：整曲CRC32错误，期望{expected_crc:08X}，实际{actual_crc:08X}")
    return pcm, sample_rate, sample_format, channels


def load_playlist(paths: list[Path]):
    """按命令行顺序读取并验证播放列表中的全部MTA1文件。"""
    tracks = []                     # 保存文件路径及其已校验的PCM和格式信息
    for path in paths:              # 逐个加载，确保打开串口前就能发现任意坏文件
        pcm, sample_rate, sample_format, channels = load_transfer_file(path)
        tracks.append((path, pcm, sample_rate, sample_format, channels))
    if not tracks:                  # 防止构造采样数为零的非法START会话
        raise ValueError("播放列表不能为空")
    return tracks                   # 返回顺序与用户传入路径完全一致的曲目列表


def make_frame(command: int, sequence: int, payload: bytes) -> bytes:
    """生成电脑发往STM32的带序号和CRC16的数据帧。"""
    body = struct.pack("<BHH", command, sequence & 0xFFFF, len(payload)) + payload
    checksum = crc16_ccitt(body)     # CRC覆盖命令、序号、长度和全部载荷
    return b"\xA5\x5A" + body + struct.pack("<H", checksum)


def read_exact(port, count: int, deadline: float) -> bytes:
    """在统一截止时间之前读取固定字节数。"""
    result = bytearray()             # 保存可能被USB串口拆分返回的应答字节
    while len(result) < count:       # 循环直到收齐固定长度或发生超时
        if time.monotonic() >= deadline:  # 超过统一截止时间后立即报告失败
            raise TimeoutError("等待STM32应答超时")
        block = port.read(count - len(result))  # 只读取当前仍缺少的应答字节
        if block:                    # 串口本轮确实返回数据时才追加结果
            result.extend(block)
    return bytes(result)             # 返回长度严格等于请求值的不可变字节串


def wait_ack(port, command: int, sequence: int, timeout: float = 1.0):
    """扫描固定8字节ACK并返回状态和STM32缓冲量。"""
    deadline = time.monotonic() + timeout  # 保存当前数据包应答的统一截止时刻
    sync_state = 0                   # 0等待5A，1等待A5
    while time.monotonic() < deadline:  # 在截止时间前持续扫描应答同步头
        value = port.read(1)         # 每次读取一个字节以便从杂散数据重新同步
        if not value:                # 暂时没有数据时继续等待
            continue
        byte = value[0]              # 提取当前单字节整数值
        if sync_state == 0:          # 当前正在寻找第一个同步字节5A
            if byte == 0x5A:
                sync_state = 1       # 找到5A后开始等待第二个同步字节A5
            continue
        if byte != 0xA5:             # 第二个同步字节不匹配时重新同步
            sync_state = 1 if byte == 0x5A else 0
            continue
        tail = read_exact(port, 6, deadline)  # 收取命令、序号、状态和缓冲量
        ack_command, ack_sequence, status, buffered = struct.unpack("<BHBH", tail)
        if ack_command == command and ack_sequence == (sequence & 0xFFFF):
            return status, buffered   # 只接受与当前等待包完全匹配的应答
        sync_state = 0               # 忽略过期ACK并继续扫描当前包应答
    raise TimeoutError("未收到匹配当前序号的STM32应答")


def send_reliably(port, command: int, sequence: int, payload: bytes) -> int:
    """遇到缓冲忙、CRC错误或ACK丢失时重发同一序号数据包。"""
    frame = make_frame(command, sequence, payload)  # 同一序号的重试始终复用完全相同的数据帧
    for _ in range(1000):           # 每包允许充分等待，防止电脑调度抖动导致整曲中断
        port.write(frame)           # 将当前完整协议帧写入串口发送缓冲
        port.flush()                # 确保当前完整帧已经交给USB串口驱动
        try:
            status, buffered = wait_ack(port, command, sequence)
        except TimeoutError:
            time.sleep(0.02)         # ACK丢失时用同一序号重发，STM32不会重复入队
            continue
        if status == STATUS_OK:      # 数据包已被固件可靠接收
            return buffered
        if status in (STATUS_BUSY, STATUS_CRC):
            time.sleep(0.01)         # 缓冲满或CRC错误时稍候并原包重发
            continue
        raise RuntimeError(f"STM32拒绝数据包：命令={command} 序号={sequence} 状态={status}")
    raise TimeoutError(f"数据包重试次数过多：命令={command} 序号={sequence}")


def choose_port(requested: str | None) -> str:
    """使用命令行端口，或在只有一个串口时自动选择。"""
    if requested:                   # 用户显式指定端口时直接使用该值
        return requested
    devices = [item.device for item in list_ports.comports()]  # 枚举当前Windows可用串口
    if len(devices) == 1:           # 只有一个串口时可安全自动选择
        print(f"自动选择唯一串口：{devices[0]}")
        return devices[0]
    if not devices:                 # 未检测到串口时给出明确接线提示
        raise RuntimeError("没有检测到串口，请连接USB转串口并使用 --port COMx")
    raise RuntimeError("检测到多个串口，请使用 --port 指定：" + ", ".join(devices))


def send_playlist(port, tracks) -> None:
    """把多份MTA的PCM按顺序放入同一个固件音乐会话中。"""
    total_samples = sum(len(track[1]) for track in tracks)  # 合计全部曲目的PCM采样数量
    sample_rate = tracks[0][2]     # 全部文件均已验证为固定8kHz采样率
    sample_format = tracks[0][3]   # 全部文件均已验证为S8采样格式
    channels = tracks[0][4]        # 全部文件均已验证为单声道
    sequence = 0                   # 整个播放列表只创建一次START会话并连续使用序号
    start_payload = struct.pack("<IHBB", total_samples, sample_rate, sample_format, channels)
    send_reliably(port, COMMAND_START, sequence, start_payload)
    sequence = (sequence + 1) & 0xFFFF  # START成功后推进到第一包DATA序号

    playlist_sent = 0              # 记录整个播放列表已经可靠发送的PCM字节数
    for track_index, (path, pcm, _, _, _) in enumerate(tracks, start=1):
        track_sent = 0              # 记录当前曲目已经可靠发送的PCM字节数
        last_report = time.monotonic()  # 限制当前曲目的进度刷新频率
        print(f"\n[{track_index}/{len(tracks)}] 开始发送：{path.name}")
        while track_sent < len(pcm):  # 当前文件发完后自然衔接到下一个文件
            chunk = pcm[track_sent : track_sent + PACKET_PAYLOAD]  # 截取下一包PCM数据
            buffered = send_reliably(port, COMMAND_DATA, sequence, chunk)
            track_sent += len(chunk)  # 累加当前曲目已确认的采样数量
            playlist_sent += len(chunk)  # 累加整个播放列表已确认的采样数量
            sequence = (sequence + 1) & 0xFFFF  # 每个可靠DATA包使用连续序号
            now = time.monotonic()   # 获取本轮进度显示时刻
            if now - last_report >= 1.0 or track_sent == len(pcm):
                track_percent = track_sent * 100.0 / len(pcm)  # 当前曲目的发送百分比
                playlist_percent = playlist_sent * 100.0 / total_samples  # 整体发送百分比
                print(
                    f"\r曲目 {track_percent:6.2f}%  总体 {playlist_percent:6.2f}%  "
                    f"STM32缓冲 {buffered:4d}/4095字节",
                    end="",
                    flush=True,
                )                   # 在同一行刷新曲目、总体与固件缓冲进度
                last_report = now   # 从本次显示时刻重新开始统计刷新间隔
        print()                     # 当前曲目发送完成后换行显示下一首信息

    end_payload = struct.pack("<I", total_samples)  # END声明整个拼接会话的实际采样数
    buffered = send_reliably(port, COMMAND_END, sequence, end_payload)
    print("全部PCM已可靠发送，等待STM32播完尾部缓冲后自动进入SimpleFOC。")
    time.sleep(buffered / sample_rate + 0.2)  # 等待最后一段PCM从电机输出
    print("播放列表已全部播放完成。")


def main() -> int:
    """校验默认或命令行播放列表，并通过一个连续会话顺序发送。"""
    default_files = [Path(path) for path in AUDIO_FILE_PATHS]  # 将默认字符串路径统一转换为Path
    parser = argparse.ArgumentParser(description="向STM32F103 USART2顺序发送多个MTA1电机音频")
    parser.add_argument(
        "--port",
        default=SERIAL_PORT,
        help="串口号，默认COM6；命令行参数可覆盖代码中的默认端口",
    )                               # IDE直接运行时使用COM6，命令行运行时仍允许临时改端口
    parser.add_argument(
        "--files",
        "--file",
        dest="files",
        type=Path,
        nargs="+",
        default=default_files,
        help="按播放顺序填写一个或多个MTA1文件路径",
    )                               # 同时兼容旧版--file参数名称并允许传入多个文件
    args = parser.parse_args()      # 解析串口号和用户自定义播放列表

    tracks = load_playlist(args.files)  # 打开串口前完成全部文件的格式与CRC校验
    total_samples = sum(len(track[1]) for track in tracks)  # 统计拼接后的总采样数
    sample_rate = tracks[0][2]      # MTA1固定采样率用于计算各段时长
    port_name = choose_port(args.port)  # 根据命令行或当前设备选择实际串口

    print("播放顺序：")
    for index, (path, pcm, _, _, _) in enumerate(tracks, start=1):
        duration = len(pcm) / sample_rate  # 由当前曲目的采样数计算持续时间
        print(f"  {index}. {path}  ({duration:.3f}秒，{len(pcm)}字节)")
    print(f"总时长：{total_samples / sample_rate:.3f}秒")
    print(f"串口：{port_name} @ {BAUD_RATE}")

    with serial.Serial(
        port=port_name,
        baudrate=BAUD_RATE,
        bytesize=SERIAL_BYTESIZE,
        parity=SERIAL_PARITY,
        stopbits=SERIAL_STOPBITS,
        timeout=0.05,
        write_timeout=1.0,
    ) as port:                      # 显式按照230400、8N1配置并打开STM32 USART2对应串口
        time.sleep(0.6)             # 打开串口后等待可能由DTR触发的单片机复位完成
        port.reset_input_buffer()   # 丢弃复位期间可能产生的旧应答
        port.reset_output_buffer()  # 确保发送从完整START帧开始
        try:
            send_playlist(port, tracks)  # 将多曲目作为一个会话无缝顺序发送
        except KeyboardInterrupt:
            print("\n用户中止，正在通知STM32清空音频缓冲……")
            try:
                send_reliably(port, COMMAND_STOP, 0, b"")  # STOP不依赖当前会话序号并立即清空缓冲
            except Exception:
                pass               # 中止路径即使串口已断开也直接退出
            return 130
    return 0                        # 串口会话与三段播放均正常完成


if __name__ == "__main__":
    try:
        raise SystemExit(main())    # 将主流程返回值作为进程退出码
    except Exception as error:
        print(f"\n错误：{error}", file=sys.stderr)  # 在标准错误输出中显示可操作的失败原因
        raise SystemExit(1)

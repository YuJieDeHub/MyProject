/* USART2完整音乐流协议：230400波特率、8kHz单声道8位有符号PCM、DMA循环接收。 */
#define SERIAL_AUDIO_DMA_BUFFER_SIZE 512U       // DMA原始接收缓冲区容量，约可承受22ms主循环延迟
#define SERIAL_AUDIO_DMA_BUFFER_MASK 511U       // DMA缓冲区为2次幂，使用掩码快速环绕
#define SERIAL_AUDIO_FIFO_SIZE 4096U            // PCM播放环形缓冲区容量约为512ms音频
#define SERIAL_AUDIO_FIFO_MASK 4095U            // PCM缓冲区为2次幂，使用掩码快速环绕
#define SERIAL_AUDIO_PRELOAD_BYTES 2048U        // 首次及欠载后至少预缓冲256ms再恢复播放
#define SERIAL_AUDIO_MAX_PAYLOAD 256U           // 每个协议数据包最多携带256个PCM采样
#define SERIAL_AUDIO_SAMPLE_RATE 8000U          // 固件只接受8kHz传输文件
#define SERIAL_AUDIO_FORMAT_S8 1U               // 传输格式1表示8位有符号PCM

#define SERIAL_AUDIO_SYNC_PC_0 0xA5U            // 电脑发送帧的第一个同步字节
#define SERIAL_AUDIO_SYNC_PC_1 0x5AU            // 电脑发送帧的第二个同步字节
#define SERIAL_AUDIO_SYNC_MCU_0 0x5AU           // STM32应答帧的第一个同步字节
#define SERIAL_AUDIO_SYNC_MCU_1 0xA5U           // STM32应答帧的第二个同步字节

#define SERIAL_AUDIO_COMMAND_START 0x01U        // 开始一首新的流式音乐
#define SERIAL_AUDIO_COMMAND_DATA 0x02U         // 传送一包PCM音频数据
#define SERIAL_AUDIO_COMMAND_END 0x03U          // 通知整首音乐数据发送完成
#define SERIAL_AUDIO_COMMAND_STOP 0x04U         // 用户主动停止并清空当前音乐

#define SERIAL_AUDIO_STATUS_OK 0U               // 数据包校验并接收成功
#define SERIAL_AUDIO_STATUS_BUSY 1U             // PCM缓冲区空间不足，电脑稍后重发
#define SERIAL_AUDIO_STATUS_CRC 2U              // 数据包CRC16错误，电脑需要原包重发
#define SERIAL_AUDIO_STATUS_FORMAT 3U           // 数据长度、格式或歌曲计数不符合协议
#define SERIAL_AUDIO_STATUS_SEQUENCE 4U         // 数据包序号不是当前期望值

static uint8_t SerialAudio_DmaBuffer[SERIAL_AUDIO_DMA_BUFFER_SIZE]; // DMA1通道6直接写入的USART2原始字节缓冲
static uint16_t SerialAudio_DmaReadIndex = 0U;                      // 主循环下一次解析的DMA缓冲位置
static uint8_t SerialAudio_Fifo[SERIAL_AUDIO_FIFO_SIZE];            // TIM1中断消费的完整音乐PCM环形缓冲
static volatile uint16_t SerialAudio_FifoReadIndex = 0U;            // 控制中断独占更新的PCM读取位置
static volatile uint16_t SerialAudio_FifoWriteIndex = 0U;           // 主循环独占更新的PCM写入位置

static uint8_t SerialAudio_ParserState = 0U;                         // 当前协议解析状态机阶段
static uint8_t SerialAudio_Command = 0U;                             // 当前接收帧中的命令编号
static uint16_t SerialAudio_Sequence = 0U;                           // 当前接收帧中的包序号
static uint16_t SerialAudio_PayloadLength = 0U;                      // 当前接收帧的有效载荷长度
static uint16_t SerialAudio_PayloadIndex = 0U;                       // 当前已接收的有效载荷字节数
static uint8_t SerialAudio_Payload[SERIAL_AUDIO_MAX_PAYLOAD];        // 保存一包待校验的PCM或控制参数
static uint16_t SerialAudio_CalculatedCrc = 0xFFFFU;                 // 当前帧实时计算的CRC16-CCITT
static uint16_t SerialAudio_ReceivedCrc = 0U;                        // 当前帧末尾由电脑发送的CRC16

static volatile uint8_t SerialAudio_SessionActive = 0U;             // 已接收到合法START命令时置位
static volatile uint8_t SerialAudio_PlaybackStarted = 0U;           // PCM预缓冲达到阈值后置位
static volatile uint8_t SerialAudio_EndReceived = 0U;               // 已收到并验证END命令时置位
static volatile uint32_t SerialAudio_TotalSamples = 0U;             // START命令声明的整首音乐采样数
static volatile uint32_t SerialAudio_ReceivedSamples = 0U;          // 已成功写入PCM缓冲的采样总数
static volatile uint32_t SerialAudio_PlayedSamples = 0U;            // 已由TIM1中断读取并播放的采样总数
static uint16_t SerialAudio_ExpectedSequence = 0U;                   // 下一包应当使用的连续序号
static uint16_t SerialAudio_LastAcceptedSequence = 0U;               // 用于识别ACK丢失后的重复数据包

static uint16_t SerialAudio_UpdateCrc(uint16_t Crc, uint8_t Data)
{
	uint8_t BitIndex;                                               // CRC16逐位计算使用的循环变量

	Crc ^= (uint16_t)Data << 8;                                     // 将新字节并入CRC高八位
	for (BitIndex = 0U; BitIndex < 8U; BitIndex++)                  // 按CRC16-CCITT多项式处理每一位
	{
		if ((Crc & 0x8000U) != 0U) { Crc = (uint16_t)((Crc << 1) ^ 0x1021U); } // 最高位为1时异或多项式
		else { Crc = (uint16_t)(Crc << 1); }                         // 最高位为0时仅左移一位
	}
	return Crc;                                                     // 返回加入当前字节后的CRC结果
}

static uint16_t SerialAudio_GetLevelInternal(void)
{
	uint16_t ReadIndex;                                             // 锁存中断侧PCM读取位置
	uint16_t WriteIndex;                                            // 锁存主循环侧PCM写入位置

	ReadIndex = SerialAudio_FifoReadIndex;                          // 原子读取16位消费者索引
	WriteIndex = SerialAudio_FifoWriteIndex;                        // 原子读取16位生产者索引
	return (uint16_t)((WriteIndex - ReadIndex) & SERIAL_AUDIO_FIFO_MASK); // 使用2次幂掩码计算缓冲数据量
}

static uint16_t SerialAudio_GetFreeInternal(void)
{
	return (uint16_t)((SERIAL_AUDIO_FIFO_SIZE - 1U) - SerialAudio_GetLevelInternal()); // 永久保留一格区分空和满
}

static void SerialAudio_ResetSession(void)
{
	SerialAudio_FifoReadIndex = 0U;                                // 清空控制中断侧PCM读取位置
	SerialAudio_FifoWriteIndex = 0U;                               // 清空主循环侧PCM写入位置
	SerialAudio_SessionActive = 0U;                                // 清除当前音乐会话有效标志
	SerialAudio_PlaybackStarted = 0U;                              // 停止三相真实波形输出
	SerialAudio_EndReceived = 0U;                                  // 清除整首音乐结束标志
	SerialAudio_TotalSamples = 0U;                                 // 清除START声明的歌曲长度
	SerialAudio_ReceivedSamples = 0U;                              // 清除累计接收采样数量
	SerialAudio_PlayedSamples = 0U;                                // 清除累计播放采样数量
	SerialAudio_ExpectedSequence = 0U;                             // 清除下一包期望序号
	SerialAudio_LastAcceptedSequence = 0U;                         // 清除重复包识别基准
}

static void SerialAudio_SendAck(uint8_t Command, uint16_t Sequence, uint8_t Status)
{
	uint16_t BufferedBytes;                                        // 应答中携带的当前PCM缓冲数据量

	BufferedBytes = SerialAudio_GetLevelInternal();                // 锁存当前缓冲量供电脑执行流量控制
	Serial_SendByte(SERIAL_AUDIO_SYNC_MCU_0);                      // 发送STM32应答同步字节0
	Serial_SendByte(SERIAL_AUDIO_SYNC_MCU_1);                      // 发送STM32应答同步字节1
	Serial_SendByte(Command);                                      // 回显本次应答对应的命令
	Serial_SendByte((uint8_t)(Sequence & 0xFFU));                  // 发送包序号低字节
	Serial_SendByte((uint8_t)(Sequence >> 8));                     // 发送包序号高字节
	Serial_SendByte(Status);                                       // 发送成功、忙、CRC或序号状态
	Serial_SendByte((uint8_t)(BufferedBytes & 0xFFU));             // 发送PCM缓冲量低字节
	Serial_SendByte((uint8_t)(BufferedBytes >> 8));                // 发送PCM缓冲量高字节
}

static uint32_t SerialAudio_ReadUint32(const uint8_t *Data)
{
	return (uint32_t)Data[0] |
		((uint32_t)Data[1] << 8) |
		((uint32_t)Data[2] << 16) |
		((uint32_t)Data[3] << 24);                                // 从协议载荷读取小端32位整数
}

static void SerialAudio_HandleFrame(void)
{
	uint8_t Status;                                                // 当前数据帧准备返回给电脑的状态
	uint16_t SampleRate;                                           // START命令声明的PCM采样率
	uint32_t DeclaredSamples;                                      // START或END命令声明的整首采样数
	uint16_t CopyIndex;                                            // 将一包PCM复制到环形缓冲的循环变量
	uint16_t NextWriteIndex;                                       // PCM环形缓冲的下一写入位置

	Status = SERIAL_AUDIO_STATUS_OK;                               // 默认应答为接收成功
	if (SerialAudio_Command == SERIAL_AUDIO_COMMAND_START)         // START创建新的完整音乐会话
	{
		if (SerialAudio_PayloadLength != 8U) { Status = SERIAL_AUDIO_STATUS_FORMAT; } // START参数长度必须为8字节
		else
		{
			DeclaredSamples = SerialAudio_ReadUint32(&SerialAudio_Payload[0]); // 读取完整歌曲PCM采样数量
			SampleRate = (uint16_t)SerialAudio_Payload[4] | ((uint16_t)SerialAudio_Payload[5] << 8); // 读取小端采样率
			if ((DeclaredSamples == 0U) || (SampleRate != SERIAL_AUDIO_SAMPLE_RATE) ||
				(SerialAudio_Payload[6] != SERIAL_AUDIO_FORMAT_S8) || (SerialAudio_Payload[7] != 1U)) // 只接受8kHz单声道S8
			{
				Status = SERIAL_AUDIO_STATUS_FORMAT;                // 拒绝与TIM1播放器不匹配的传输文件
			}
			else
			{
				SerialAudio_ResetSession();                         // 新歌曲开始前丢弃上一次残留数据
				SerialAudio_TotalSamples = DeclaredSamples;         // 保存整首歌曲的预期采样数
				SerialAudio_SessionActive = 1U;                     // 允许后续DATA数据包进入PCM缓冲
				SerialAudio_LastAcceptedSequence = SerialAudio_Sequence; // 保存START序号用于重复包识别
				SerialAudio_ExpectedSequence = (uint16_t)(SerialAudio_Sequence + 1U); // 下一包必须连续递增
			}
		}
	}
	else if (SerialAudio_Command == SERIAL_AUDIO_COMMAND_DATA)    // DATA向播放缓冲写入一包PCM
	{
		if (SerialAudio_SessionActive == 0U) { Status = SERIAL_AUDIO_STATUS_FORMAT; } // 尚未START时拒绝PCM
		else if (SerialAudio_Sequence == SerialAudio_LastAcceptedSequence) { Status = SERIAL_AUDIO_STATUS_OK; } // 重复包只补发ACK
		else if (SerialAudio_Sequence != SerialAudio_ExpectedSequence) { Status = SERIAL_AUDIO_STATUS_SEQUENCE; } // 拒绝乱序包
		else if ((SerialAudio_PayloadLength == 0U) ||
			((SerialAudio_ReceivedSamples + SerialAudio_PayloadLength) > SerialAudio_TotalSamples)) // 数据不得超过歌曲总长
		{
			Status = SERIAL_AUDIO_STATUS_FORMAT;                     // 拒绝空包或越界歌曲数据
		}
		else if (SerialAudio_GetFreeInternal() < SerialAudio_PayloadLength)
		{
			Status = SERIAL_AUDIO_STATUS_BUSY;                       // 缓冲区暂时不足时要求电脑稍后原包重发
		}
		else
		{
			for (CopyIndex = 0U; CopyIndex < SerialAudio_PayloadLength; CopyIndex++) // 顺序写入一包PCM采样
			{
				SerialAudio_Fifo[SerialAudio_FifoWriteIndex] = SerialAudio_Payload[CopyIndex]; // 写入当前有符号PCM原始字节
				NextWriteIndex = (uint16_t)((SerialAudio_FifoWriteIndex + 1U) & SERIAL_AUDIO_FIFO_MASK); // 计算环绕后的新位置
				SerialAudio_FifoWriteIndex = NextWriteIndex;        // 最后发布新的生产者位置供中断读取
			}
			SerialAudio_ReceivedSamples += SerialAudio_PayloadLength; // 累加已可靠接收的整首采样数
			SerialAudio_LastAcceptedSequence = SerialAudio_Sequence; // 保存成功包序号防止重发重复入队
			SerialAudio_ExpectedSequence = (uint16_t)(SerialAudio_Sequence + 1U); // 推进下一包期望序号
			if (SerialAudio_GetLevelInternal() >= SERIAL_AUDIO_PRELOAD_BYTES) // 达到256ms预缓冲后开始或恢复播放
			{
				SerialAudio_PlaybackStarted = 1U;                    // 允许TIM1中断按8kHz读取PCM
			}
		}
	}
	else if (SerialAudio_Command == SERIAL_AUDIO_COMMAND_END)     // END确认电脑已经发送整首歌曲
	{
		if (SerialAudio_Sequence == SerialAudio_LastAcceptedSequence) { Status = SERIAL_AUDIO_STATUS_OK; } // END应答丢失时允许重试
		else if ((SerialAudio_SessionActive == 0U) || (SerialAudio_Sequence != SerialAudio_ExpectedSequence) ||
			(SerialAudio_PayloadLength != 4U))                       // 检查会话、序号与END载荷长度
		{
			Status = SERIAL_AUDIO_STATUS_SEQUENCE;                   // END不连续时不允许提前结束歌曲
		}
		else
		{
			DeclaredSamples = SerialAudio_ReadUint32(&SerialAudio_Payload[0]); // 读取电脑实际发送的总采样数
			if ((DeclaredSamples != SerialAudio_TotalSamples) ||
				(DeclaredSamples != SerialAudio_ReceivedSamples))   // 必须完整接收START声明的全部PCM
			{
				Status = SERIAL_AUDIO_STATUS_FORMAT;                 // 数量不一致说明传输文件不完整
			}
			else
			{
				SerialAudio_EndReceived = 1U;                        // 标记最后一包已经可靠到达
				SerialAudio_LastAcceptedSequence = SerialAudio_Sequence; // 保存END序号用于重复应答
				SerialAudio_ExpectedSequence = (uint16_t)(SerialAudio_Sequence + 1U); // 保持协议序号连续
				if (SerialAudio_GetLevelInternal() != 0U) { SerialAudio_PlaybackStarted = 1U; } // 尾部不足预缓冲时也继续播完
			}
		}
	}
	else if (SerialAudio_Command == SERIAL_AUDIO_COMMAND_STOP)    // STOP立即取消当前歌曲
	{
		SerialAudio_ResetSession();                                // 清空全部PCM和会话状态
	}
	else
	{
		Status = SERIAL_AUDIO_STATUS_FORMAT;                       // 未定义命令返回格式错误
	}
	SerialAudio_SendAck(SerialAudio_Command, SerialAudio_Sequence, Status); // 每个完整帧均返回固定8字节应答
}

static void SerialAudio_ResetParser(void)
{
	SerialAudio_ParserState = 0U;                                 // 回到等待第一个同步字节状态
	SerialAudio_PayloadIndex = 0U;                                // 清零下一帧有效载荷写入位置
	SerialAudio_PayloadLength = 0U;                               // 清零下一帧有效载荷长度
	SerialAudio_CalculatedCrc = 0xFFFFU;                          // CRC16下一帧从标准初值开始
	SerialAudio_ReceivedCrc = 0U;                                 // 清除上一帧接收到的CRC
}

static void SerialAudio_ParseByte(uint8_t Data)
{
	if (SerialAudio_ParserState == 0U)                            // 等待电脑帧同步字节A5
	{
		if (Data == SERIAL_AUDIO_SYNC_PC_0) { SerialAudio_ParserState = 1U; } // 找到A5后等待5A
	}
	else if (SerialAudio_ParserState == 1U)                       // 验证电脑帧第二个同步字节
	{
		if (Data == SERIAL_AUDIO_SYNC_PC_1) { SerialAudio_ParserState = 2U; } // 同步完成后开始读取命令
		else if (Data != SERIAL_AUDIO_SYNC_PC_0) { SerialAudio_ParserState = 0U; } // 非连续A5时重新同步
	}
	else if (SerialAudio_ParserState == 2U)                       // 读取并校验命令字节
	{
		SerialAudio_Command = Data;                               // 保存当前帧命令
		SerialAudio_CalculatedCrc = SerialAudio_UpdateCrc(0xFFFFU, Data); // CRC从命令开始计算
		SerialAudio_ParserState = 3U;                             // 下一字节为序号低位
	}
	else if (SerialAudio_ParserState == 3U)                       // 读取包序号低字节
	{
		SerialAudio_Sequence = Data;                              // 保存小端序号低八位
		SerialAudio_CalculatedCrc = SerialAudio_UpdateCrc(SerialAudio_CalculatedCrc, Data); // 更新序号CRC
		SerialAudio_ParserState = 4U;                             // 下一字节为序号高位
	}
	else if (SerialAudio_ParserState == 4U)                       // 读取包序号高字节
	{
		SerialAudio_Sequence |= (uint16_t)Data << 8;              // 合成完整16位包序号
		SerialAudio_CalculatedCrc = SerialAudio_UpdateCrc(SerialAudio_CalculatedCrc, Data); // 更新序号CRC
		SerialAudio_ParserState = 5U;                             // 下一字节为载荷长度低位
	}
	else if (SerialAudio_ParserState == 5U)                       // 读取载荷长度低字节
	{
		SerialAudio_PayloadLength = Data;                         // 保存小端长度低八位
		SerialAudio_CalculatedCrc = SerialAudio_UpdateCrc(SerialAudio_CalculatedCrc, Data); // 更新长度CRC
		SerialAudio_ParserState = 6U;                             // 下一字节为载荷长度高位
	}
	else if (SerialAudio_ParserState == 6U)                       // 读取载荷长度高字节
	{
		SerialAudio_PayloadLength |= (uint16_t)Data << 8;        // 合成完整16位载荷长度
		SerialAudio_CalculatedCrc = SerialAudio_UpdateCrc(SerialAudio_CalculatedCrc, Data); // 更新长度CRC
		SerialAudio_PayloadIndex = 0U;                            // 从载荷缓冲第一个位置开始
		if (SerialAudio_PayloadLength > SERIAL_AUDIO_MAX_PAYLOAD) // 防止异常长度越界写入静态缓冲
		{
			SerialAudio_SendAck(SerialAudio_Command, SerialAudio_Sequence, SERIAL_AUDIO_STATUS_FORMAT); // 立即报告格式错误
			SerialAudio_ResetParser();                            // 放弃异常帧并重新寻找同步字节
		}
		else if (SerialAudio_PayloadLength == 0U) { SerialAudio_ParserState = 8U; } // 空载荷直接读取CRC
		else { SerialAudio_ParserState = 7U; }                    // 普通帧继续读取有效载荷
	}
	else if (SerialAudio_ParserState == 7U)                       // 按声明长度读取有效载荷
	{
		SerialAudio_Payload[SerialAudio_PayloadIndex] = Data;     // 保存当前PCM或控制参数字节
		SerialAudio_PayloadIndex++;                               // 推进下一载荷写入位置
		SerialAudio_CalculatedCrc = SerialAudio_UpdateCrc(SerialAudio_CalculatedCrc, Data); // 将载荷加入CRC
		if (SerialAudio_PayloadIndex >= SerialAudio_PayloadLength) { SerialAudio_ParserState = 8U; } // 载荷收齐后读取CRC
	}
	else if (SerialAudio_ParserState == 8U)                       // 读取电脑CRC16低字节
	{
		SerialAudio_ReceivedCrc = Data;                           // 保存小端CRC低八位
		SerialAudio_ParserState = 9U;                             // 下一字节为CRC高位
	}
	else                                                         // 状态9读取CRC高位并提交完整帧
	{
		SerialAudio_ReceivedCrc |= (uint16_t)Data << 8;          // 合成电脑发送的完整CRC16
		if (SerialAudio_ReceivedCrc == SerialAudio_CalculatedCrc) { SerialAudio_HandleFrame(); } // CRC正确才处理命令
		else { SerialAudio_SendAck(SerialAudio_Command, SerialAudio_Sequence, SERIAL_AUDIO_STATUS_CRC); } // CRC错误要求重发
		SerialAudio_ResetParser();                                // 无论成功与否都开始寻找下一帧
	}
}

static void Serial_AudioDmaInit(void)
{
	DMA_InitTypeDef DmaInitStructure;                             // USART2_RX使用的DMA1通道6配置结构体

	RCC_AHBPeriphClockCmd(RCC_AHBPeriph_DMA1, ENABLE);            // 开启DMA1外设时钟
	DMA_DeInit(DMA1_Channel6);                                    // 清除通道6可能残留的旧配置
	DmaInitStructure.DMA_PeripheralBaseAddr = (uint32_t)&USART2->DR; // 外设源地址固定为USART2数据寄存器
	DmaInitStructure.DMA_MemoryBaseAddr = (uint32_t)SerialAudio_DmaBuffer; // 内存目标为512字节循环缓冲
	DmaInitStructure.DMA_DIR = DMA_DIR_PeripheralSRC;             // 数据传输方向为串口到内存
	DmaInitStructure.DMA_BufferSize = SERIAL_AUDIO_DMA_BUFFER_SIZE; // DMA循环区总长度为512字节
	DmaInitStructure.DMA_PeripheralInc = DMA_PeripheralInc_Disable; // USART数据寄存器地址保持不变
	DmaInitStructure.DMA_MemoryInc = DMA_MemoryInc_Enable;        // 每收到一字节自动推进内存地址
	DmaInitStructure.DMA_PeripheralDataSize = DMA_PeripheralDataSize_Byte; // 串口外设宽度为8位
	DmaInitStructure.DMA_MemoryDataSize = DMA_MemoryDataSize_Byte; // 内存存储宽度为8位
	DmaInitStructure.DMA_Mode = DMA_Mode_Circular;                // DMA到达末尾后自动从头继续接收
	DmaInitStructure.DMA_Priority = DMA_Priority_High;            // 音频接收使用高优先级防止串口溢出
	DmaInitStructure.DMA_M2M = DMA_M2M_Disable;                   // 禁止无关的内存到内存模式
	DMA_Init(DMA1_Channel6, &DmaInitStructure);                   // 应用USART2_RX DMA通道配置
	SerialAudio_DmaReadIndex = 0U;                                // 主循环从DMA缓冲起始位置解析
	SerialAudio_ResetParser();                                    // 初始化协议解析状态机
	SerialAudio_ResetSession();                                   // 初始化PCM播放会话和环形缓冲
	DMA_Cmd(DMA1_Channel6, ENABLE);                               // 启动DMA循环接收
	USART_DMACmd(USART2, USART_DMAReq_Rx, ENABLE);                // 允许USART2接收事件触发DMA1通道6
}

void Serial_AudioProcess(void)
{
	uint16_t DmaWriteIndex;                                      // DMA硬件当前已经写到的位置

	DmaWriteIndex = (uint16_t)(SERIAL_AUDIO_DMA_BUFFER_SIZE - DMA_GetCurrDataCounter(DMA1_Channel6)); // 由剩余计数换算生产者位置
	if (DmaWriteIndex >= SERIAL_AUDIO_DMA_BUFFER_SIZE) { DmaWriteIndex = 0U; } // DMA刚好重装时位置回到0
	while (SerialAudio_DmaReadIndex != DmaWriteIndex)             // 主循环依次解析DMA已经完成的所有新字节
	{
		SerialAudio_ParseByte(SerialAudio_DmaBuffer[SerialAudio_DmaReadIndex]); // 将一个原始字节送入协议状态机
		SerialAudio_DmaReadIndex = (uint16_t)((SerialAudio_DmaReadIndex + 1U) & SERIAL_AUDIO_DMA_BUFFER_MASK); // 环绕推进消费者位置
	}
}

uint8_t Serial_AudioReadSample(int8_t *Sample)
{
	uint16_t ReadIndex;                                          // 当前PCM消费者读取位置

	if ((Sample == 0) || (SerialAudio_PlaybackStarted == 0U)) { return 0U; } // 未预缓冲完成时不输出不连续波形
	ReadIndex = SerialAudio_FifoReadIndex;                        // 锁存中断独占的消费者位置
	if (ReadIndex == SerialAudio_FifoWriteIndex)                  // 发送抖动导致PCM缓冲暂时见底
	{
		SerialAudio_PlaybackStarted = 0U;                         // 暂停输出并等待重新达到预缓冲阈值
		return 0U;                                                // 本采样周期由FOC输出零幅值
	}
	*Sample = (int8_t)SerialAudio_Fifo[ReadIndex];                // 将原始字节解释为8位有符号PCM
	SerialAudio_FifoReadIndex = (uint16_t)((ReadIndex + 1U) & SERIAL_AUDIO_FIFO_MASK); // 发布环绕后的新读取位置
	SerialAudio_PlayedSamples++;                                  // 累计实际已经播放的采样数
	if ((SerialAudio_EndReceived != 0U) && (SerialAudio_PlayedSamples >= SerialAudio_TotalSamples)) // 最后一个采样已经消费
	{
		SerialAudio_PlaybackStarted = 0U;                         // 停止继续从空缓冲读取
	}
	return 1U;                                                    // 返回本周期成功取得一个PCM采样
}

uint8_t Serial_AudioIsPlaying(void)
{
	return SerialAudio_PlaybackStarted;                           // 返回预缓冲完成且允许TIM1消费PCM的状态
}

uint8_t Serial_AudioIsFinished(void)
{
	if ((SerialAudio_SessionActive != 0U) && (SerialAudio_EndReceived != 0U) &&
		(SerialAudio_PlayedSamples >= SerialAudio_TotalSamples))  // 必须同时满足会话、END和播放计数
	{
		return 1U;                                                // 整首音乐已经可靠播放完成
	}
	return 0U;                                                    // 尚未开始、仍在传输或仍有尾部PCM待播放
}

uint16_t Serial_AudioGetBufferedBytes(void)
{
	return SerialAudio_GetLevelInternal();                        // 返回当前可连续播放的PCM采样字节数
}

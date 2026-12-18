#include "stm32f10x.h"                  // STM32F10x设备头文件
#include "Encoder.h"                    // MT6701绝对角度编码器接口声明

#define ENCODER_FRAME_BYTES 3U           // MT6701每帧固定输出3字节共24位数据
#define ENCODER_ANGLE_MASK 0x3FFFU       // MT6701的14位绝对角度数据掩码
#define ENCODER_CRC_MASK 0x3FU           // MT6701的6位CRC数据掩码

static volatile uint8_t Encoder_DmaBuffer[ENCODER_FRAME_BYTES] = {0U, 0U, 0U}; // DMA发送占位数据并接收MT6701帧的共用缓冲区
static volatile uint16_t Encoder_AngleRaw = 0U;       // 最近一次CRC正确的14位绝对机械角度
static volatile uint8_t Encoder_MagneticStatus = 0U;  // 最近一次MT6701返回的4位磁场状态
static volatile uint8_t Encoder_ValidFlag = 0U;       // 至少收到一帧有效编码器数据的标志
static volatile uint32_t Encoder_FrameCounter = 0U;   // CRC正确帧累计计数，用于监测编码器是否持续更新

static uint8_t Encoder_CalculateCrc6(uint32_t Data18); // 计算角度和磁场状态共18位数据的6位CRC
static void Encoder_StartDmaTransfer(void);            // 拉低CSN并启动下一帧3字节DMA收发

/**
  * 函    数：计算MT6701使用的6位CRC
  * 多 项 式：X^6 + X + 1，按最高位优先输入18位有效数据
  */
static uint8_t Encoder_CalculateCrc6(uint32_t Data18)
{
	uint8_t Crc = 0U;                    // CRC初始值设为0
	int8_t BitIndex;                     // 从D13到Mg0逐位处理的位序号

	for (BitIndex = 17; BitIndex >= 0; BitIndex--) // 按最高位优先遍历18位CRC输入数据
	{
		uint8_t InputBit = (uint8_t)((Data18 >> BitIndex) & 0x01U); // 提取当前输入数据位
		uint8_t FeedbackBit = (uint8_t)(((Crc >> 5U) & 0x01U) ^ InputBit); // 计算最高位与输入位的反馈
		Crc = (uint8_t)((Crc << 1U) & ENCODER_CRC_MASK); // CRC寄存器左移并保留低6位
		if (FeedbackBit != 0U)             // 反馈为1时异或去掉最高项后的多项式
		{
			Crc ^= 0x03U;                    // X^6+X+1去掉X^6后对应低位0b000011
		}
	}
	return Crc;                           // 返回最终6位CRC校验值
}

/**
  * 函    数：拉低片选并启动一帧SPI1双向DMA传输
  */
static void Encoder_StartDmaTransfer(void)
{
	uint8_t BufferIndex;                  // 清空三字节DMA缓冲区时使用的循环索引

	DMA_Cmd(DMA1_Channel2, DISABLE);      // 配置计数器前先关闭SPI1_RX DMA通道
	DMA_Cmd(DMA1_Channel3, DISABLE);      // 配置计数器前先关闭SPI1_TX DMA通道
	DMA_ClearFlag(DMA1_FLAG_GL2 | DMA1_FLAG_GL3); // 清除两条DMA通道的全部历史标志
	for (BufferIndex = 0U; BufferIndex < ENCODER_FRAME_BYTES; BufferIndex++) // 清空共用缓冲区并准备发送占位字节
	{
		Encoder_DmaBuffer[BufferIndex] = 0U; // 发送0仅用于产生SPI时钟，随后同一位置接收编码器数据
	}
	DMA_SetCurrDataCounter(DMA1_Channel2, ENCODER_FRAME_BYTES); // 设置SPI1_RX接收3字节
	DMA_SetCurrDataCounter(DMA1_Channel3, ENCODER_FRAME_BYTES); // 设置SPI1_TX发送3字节占位数据
	GPIO_ResetBits(GPIOA, GPIO_Pin_4);    // CSN拉低，选择MT6701并开始新的一帧
	DMA_Cmd(DMA1_Channel2, ENABLE);       // 先开启接收DMA，防止遗漏第一个返回字节
	DMA_Cmd(DMA1_Channel3, ENABLE);       // 再开启发送DMA以产生24个SPI时钟
}

/**
  * 函    数：初始化MT6701的SPI1、GPIO、DMA和接收中断
  * 引    脚：PA4=CSN，PA5=SCK，PA6=MISO，PA7=MOSI
  */
void Encoder_Init(void)
{
	GPIO_InitTypeDef GPIO_InitStructure;  // 定义编码器SPI引脚初始化结构体
	SPI_InitTypeDef SPI_InitStructure;    // 定义SPI1主机配置结构体
	DMA_InitTypeDef DMA_InitStructure;    // 定义SPI1收发DMA配置结构体
	NVIC_InitTypeDef NVIC_InitStructure;  // 定义DMA接收完成中断配置结构体

	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_SPI1, ENABLE); // 开启GPIOA和SPI1时钟
	RCC_AHBPeriphClockCmd(RCC_AHBPeriph_DMA1, ENABLE); // 开启DMA1控制器时钟

	/* 配置PA4为软件控制的MT6701片选输出并按要求初始化为低电平 */
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_4;       // 选择MT6701片选CSN引脚
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP; // 使用普通推挽输出软件控制片选
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_2MHz; // 片选信号使用2MHz GPIO速度已经足够
	GPIO_Init(GPIOA, &GPIO_InitStructure);           // 应用PA4片选配置
	GPIO_ResetBits(GPIOA, GPIO_Pin_4);               // 初始化CSN为低电平准备第一帧通信

	/* 配置PA5和PA7为SPI1时钟及占位数据的复用推挽输出 */
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_5 | GPIO_Pin_7; // 同时选择SPI1_SCK和SPI1_MOSI
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;        // 使用SPI1复用推挽输出模式
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;      // 设置SPI输出速度为50MHz
	GPIO_Init(GPIOA, &GPIO_InitStructure);                 // 应用PA5和PA7配置

	/* 配置PA6为SPI1_MISO浮空数字输入 */
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_6;              // 选择MT6701数据输出连接的MISO引脚
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;  // 使用浮空输入接收编码器推挽数据
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;      // 保持结构体字段完整，输入模式不使用输出速度
	GPIO_Init(GPIOA, &GPIO_InitStructure);                 // 应用PA6输入配置

	/* 配置SPI1为模式1、MSB优先、约562.5kbit/s的全双工主机 */
	SPI_InitStructure.SPI_Direction = SPI_Direction_2Lines_FullDuplex; // DMA同时发送占位数据并接收编码器数据
	SPI_InitStructure.SPI_Mode = SPI_Mode_Master;                    // STM32作为SPI时钟主机
	SPI_InitStructure.SPI_DataSize = SPI_DataSize_8b;                // 每次DMA搬运一个字节
	SPI_InitStructure.SPI_CPOL = SPI_CPOL_Low;                       // 空闲时钟保持低电平
	SPI_InitStructure.SPI_CPHA = SPI_CPHA_2Edge;                     // 在第二个边沿采样MT6701输出数据
	SPI_InitStructure.SPI_NSS = SPI_NSS_Soft;                        // PA4由软件独立控制片选
	SPI_InitStructure.SPI_BaudRatePrescaler = SPI_BaudRatePrescaler_128; // 72MHz/128约为562.5kbit/s
	SPI_InitStructure.SPI_FirstBit = SPI_FirstBit_MSB;               // MT6701按照最高位优先输出
	SPI_InitStructure.SPI_CRCPolynomial = 7U;                        // 硬件SPI CRC未启用，字段保持合法默认值
	SPI_Init(SPI1, &SPI_InitStructure);                              // 应用SPI1配置
	SPI_NSSInternalSoftwareConfig(SPI1, SPI_NSSInternalSoft_Set);    // 软件NSS保持主机工作状态

	/* 配置DMA1通道2从SPI1数据寄存器接收3字节 */
	DMA_DeInit(DMA1_Channel2);                                      // 恢复SPI1_RX DMA通道默认状态
	DMA_InitStructure.DMA_PeripheralBaseAddr = (uint32_t)&SPI1->DR; // 固定读取SPI1数据寄存器
	DMA_InitStructure.DMA_MemoryBaseAddr = (uint32_t)Encoder_DmaBuffer; // 接收数据写入三字节共用缓冲区
	DMA_InitStructure.DMA_DIR = DMA_DIR_PeripheralSRC;              // 数据方向为外设到内存
	DMA_InitStructure.DMA_BufferSize = ENCODER_FRAME_BYTES;         // 每帧接收3字节
	DMA_InitStructure.DMA_PeripheralInc = DMA_PeripheralInc_Disable; // SPI1数据寄存器地址保持不变
	DMA_InitStructure.DMA_MemoryInc = DMA_MemoryInc_Enable;         // 缓冲区地址逐字节递增
	DMA_InitStructure.DMA_PeripheralDataSize = DMA_PeripheralDataSize_Byte; // SPI数据宽度为8位
	DMA_InitStructure.DMA_MemoryDataSize = DMA_MemoryDataSize_Byte; // 缓冲区元素宽度为8位
	DMA_InitStructure.DMA_Mode = DMA_Mode_Normal;                   // 每帧结束后在中断中重新启动DMA
	DMA_InitStructure.DMA_Priority = DMA_Priority_VeryHigh;         // 接收通道使用最高优先级避免丢数据
	DMA_InitStructure.DMA_M2M = DMA_M2M_Disable;                    // 禁止内存到内存模式
	DMA_Init(DMA1_Channel2, &DMA_InitStructure);                    // 应用SPI1_RX DMA配置

	/* 复用公共结构体配置DMA1通道3向SPI1发送3字节占位数据 */
	DMA_DeInit(DMA1_Channel3);                                      // 恢复SPI1_TX DMA通道默认状态
	DMA_InitStructure.DMA_DIR = DMA_DIR_PeripheralDST;              // 数据方向改为内存到外设
	DMA_InitStructure.DMA_Priority = DMA_Priority_High;             // 发送优先级低于接收通道
	DMA_Init(DMA1_Channel3, &DMA_InitStructure);                    // 应用SPI1_TX DMA配置

	/* 配置DMA1通道2接收完成中断，每帧结束后校验并立即启动下一帧 */
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);                  // 使用两位抢占优先级和两位响应优先级
	NVIC_InitStructure.NVIC_IRQChannel = DMA1_Channel2_IRQn;        // 选择SPI1_RX对应的DMA1通道2中断
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0U;      // 编码器帧处理使用最高抢占优先级
	NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1U;             // 响应优先级低于电流采样比较中断
	NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;                 // 使能DMA1通道2中断
	NVIC_Init(&NVIC_InitStructure);                                 // 应用DMA中断配置
	DMA_ITConfig(DMA1_Channel2, DMA_IT_TC, ENABLE);                 // 仅在三字节接收完成时进入中断

	SPI_I2S_DMACmd(SPI1, SPI_I2S_DMAReq_Rx | SPI_I2S_DMAReq_Tx, ENABLE); // 开启SPI1收发DMA请求
	SPI_Cmd(SPI1, ENABLE);                                          // 使能SPI1开始主机工作
	Encoder_StartDmaTransfer();                                     // 片选保持低并启动第一帧连续读取
}

/**
  * 函    数：DMA1通道2接收完成中断服务函数
  * 功    能：结束一帧、校验CRC、更新角度并立即开始下一帧
  */
void DMA1_Channel2_IRQHandler(void)
{
	if (DMA_GetITStatus(DMA1_IT_TC2) == SET)                        // 确认SPI1_RX已经接收完整三字节
	{
		uint32_t FrameData;                                           // 保存拼接后的24位MT6701完整帧
		uint32_t CrcInputData;                                        // 保存参与CRC计算的高18位角度和状态数据
		uint16_t AngleRaw;                                            // 保存当前帧提取出的14位绝对角度
		uint8_t MagneticStatus;                                       // 保存当前帧提取出的4位磁场状态
		uint8_t ReceivedCrc;                                          // 保存当前帧末尾携带的6位CRC
		uint8_t CalculatedCrc;                                        // 保存本地按多项式计算的6位CRC

		DMA_Cmd(DMA1_Channel2, DISABLE);                              // 停止接收DMA以冻结当前三字节数据
		DMA_Cmd(DMA1_Channel3, DISABLE);                              // 停止发送DMA并结束24个时钟
		GPIO_SetBits(GPIOA, GPIO_Pin_4);                              // CSN先拉高，明确结束本次MT6701帧

		FrameData = ((uint32_t)Encoder_DmaBuffer[0] << 16U) | ((uint32_t)Encoder_DmaBuffer[1] << 8U) | (uint32_t)Encoder_DmaBuffer[2]; // 按MSB优先拼接24位帧
		CrcInputData = (FrameData >> 6U) & 0x3FFFFUL;                 // 提取D13至Mg0共18位CRC输入数据
		AngleRaw = (uint16_t)((FrameData >> 10U) & ENCODER_ANGLE_MASK); // 提取最高14位绝对角度
		MagneticStatus = (uint8_t)((FrameData >> 6U) & 0x0FU);       // 提取角度后的4位磁场状态
		ReceivedCrc = (uint8_t)(FrameData & ENCODER_CRC_MASK);       // 提取帧末尾6位CRC
		CalculatedCrc = Encoder_CalculateCrc6(CrcInputData);          // 使用X^6+X+1计算本地CRC

		if (CalculatedCrc == ReceivedCrc)                             // 仅使用通过CRC校验的编码器数据
		{
			Encoder_AngleRaw = AngleRaw;                                // 原子更新14位绝对机械角度
			Encoder_MagneticStatus = MagneticStatus;                    // 更新磁场过强、过弱及丢轨状态
			Encoder_ValidFlag = 1U;                                     // 标记编码器已经产生有效角度
			Encoder_FrameCounter++;                                     // 累加有效帧计数供控制中断检测更新
		}

		DMA_ClearITPendingBit(DMA1_IT_GL2);                           // 清除SPI1_RX DMA通道全部中断标志
		DMA_ClearFlag(DMA1_FLAG_GL3);                                 // 清除SPI1_TX DMA通道全部状态标志
		Encoder_StartDmaTransfer();                                   // CSN重新拉低并立即启动下一帧连续读取
	}
}

uint16_t Encoder_GetAngleRaw(void)
{
	return Encoder_AngleRaw;                                        // 返回最近一次CRC正确的0～16383绝对角度
}

uint8_t Encoder_GetMagneticStatus(void)
{
	return Encoder_MagneticStatus;                                  // 返回MT6701最近一次4位磁场状态
}

uint8_t Encoder_IsValid(void)
{
	return Encoder_ValidFlag;                                       // 返回编码器是否至少收到过一帧有效数据
}

uint32_t Encoder_GetFrameCounter(void)
{
	return Encoder_FrameCounter;                                    // 返回有效帧累计计数用于检测通信停滞
}

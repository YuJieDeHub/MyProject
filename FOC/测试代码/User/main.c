#include "stm32f10x.h"                  // STM32F10x设备头文件
#include "Timer.h"                      // TIM1 PWM功能接口声明
#include "AD.h"                         // PA0和PA1双路电流采样接口声明
#include "Serial.h"                     // PA2和PA3上的USART2串口接口声明
#include "Encoder.h"                    // PA4至PA7上的MT6701 SPI1 DMA绝对角度接口声明

/**
  * 函    数：主函数
  * 功    能：通过USART2 DMA接收完整PCM音乐，播放结束后进入编码器FOC
  */
int main(void)
{
	AD_Init();                              // 初始化PA0的ADC1_IN0和PA1的ADC2_IN1
	Serial_Init();                          // 初始化PA2/PA3上的USART2为230400波特率DMA流式音频接口
	Encoder_Init();                         // 初始化MT6701的SPI1与DMA连续角度读取
	Timer_Init();                           // 初始化PA8、PA9、PA10上的10kHz PWM和编码器控制中断
	Timer_StartEncoderControl();            // 先等待并播放电脑发送的完整音乐，再对齐并进入MT6701闭环

	/* 播放期间暂停U/V电流文本，PA2仅发送协议ACK，避免污染电脑端二进制通信。 */
	while (1)
	{
		Serial_AudioProcess();               // 持续解析DMA数据包、校验CRC并填充4KB PCM播放缓冲
	}
}

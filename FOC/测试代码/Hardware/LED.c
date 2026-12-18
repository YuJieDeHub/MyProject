#include "stm32f10x.h"                  // STM32F10x设备头文件

/**
  * 函    数：LED初始化
  * 参    数：无
  * 返 回 值：无
  */
void LED_Init(void)
{
	/* 开启GPIOB外设时钟，板载状态灯连接在PB15 */
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
	
	/* 定义并配置板载状态灯的GPIO初始化结构体 */
	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;          // 配置PB15为普通推挽输出
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_15;                 // 选择板载状态灯对应的PB15
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;          // 设置GPIO输出速度为50MHz
	GPIO_Init(GPIOB, &GPIO_InitStructure);                      // 应用PB15引脚配置
	
	/* 设置GPIO初始化后的默认电平为低电平 */
	GPIO_ResetBits(GPIOB, GPIO_Pin_15);
}

/**
  * 函    数：LED开启
  * 参    数：无
  * 返 回 值：无
  */
void LED_ON(void)
{
	GPIO_SetBits(GPIOB, GPIO_Pin_15);             // 设置PB15为高电平，使状态灯进入一种稳定状态
}

/**
  * 函    数：LED关闭
  * 参    数：无
  * 返 回 值：无
  */
void LED_OFF(void)
{
	GPIO_ResetBits(GPIOB, GPIO_Pin_15);           // 设置PB15为低电平，使状态灯进入相反状态
}

/**
  * 函    数：LED状态翻转
  * 参    数：无
  * 返 回 值：无
  */
void LED_Turn(void)
{
	/* 读取PB15当前输出状态，并切换为相反电平 */
	if (GPIO_ReadOutputDataBit(GPIOB, GPIO_Pin_15) == Bit_RESET)
	{
		GPIO_SetBits(GPIOB, GPIO_Pin_15);          // 当前为低电平时切换为高电平
	}
	else
	{
		GPIO_ResetBits(GPIOB, GPIO_Pin_15);        // 当前为高电平时切换为低电平
	}
}

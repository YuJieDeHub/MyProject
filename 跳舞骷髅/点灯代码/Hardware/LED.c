#include "stm32f10x.h"                  // STM32F10x设备头文件
#include "LED.h"                         // 六路流光灯驱动接口声明

#define LED_GPIO_PORT      GPIOB           // 六路流光灯统一使用GPIOB端口
#define LED_GPIO_CLOCK     RCC_APB2Periph_GPIOB // GPIOB对应的外设时钟
#define LED_GPIO_PINS      (GPIO_Pin_10 | GPIO_Pin_11 | GPIO_Pin_12 | GPIO_Pin_13 | GPIO_Pin_14 | GPIO_Pin_15) // 六路灯对应的全部引脚

static const uint16_t LED_PinTable[LED_COUNT] =
{
	GPIO_Pin_10,                            // 第1个灯连接PB10
	GPIO_Pin_11,                            // 第2个灯连接PB11
	GPIO_Pin_12,                            // 第3个灯连接PB12
	GPIO_Pin_13,                            // 第4个灯连接PB13
	GPIO_Pin_14,                            // 第5个灯连接PB14
	GPIO_Pin_15                             // 第6个灯连接PB15
};

/**
  * 函    数：六路流光灯初始化
  * 参    数：无
  * 返 回 值：无
  */
void LED_Init(void)
{
	GPIO_InitTypeDef GPIO_InitStructure;    // 定义六路灯GPIO初始化结构体

	RCC_APB2PeriphClockCmd(LED_GPIO_CLOCK, ENABLE); // 开启GPIOB外设时钟

	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP; // 配置为普通推挽输出
	GPIO_InitStructure.GPIO_Pin = LED_GPIO_PINS;      // 同时选择PB10至PB15六个引脚
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz; // 设置GPIO输出速度为50MHz
	GPIO_Init(LED_GPIO_PORT, &GPIO_InitStructure);    // 应用六路灯GPIO配置

	LED_AllOff();                            // 上电初始化后先熄灭全部灯，避免误闪
}

/**
  * 函    数：按位掩码设置六路灯状态
  * 参    数：LedMask的bit0至bit5分别对应PB10至PB15，1为点亮，0为熄灭
  * 返 回 值：无
  */
void LED_SetMask(uint8_t LedMask)
{
	uint8_t LedIndex;                       // 当前正在更新的灯序号

	/* 依次读取掩码的六个位，并更新对应的六个GPIO输出。 */
	for (LedIndex = 0U; LedIndex < LED_COUNT; LedIndex++)
	{
		if ((LedMask & (1U << LedIndex)) != 0U)
		{
			GPIO_SetBits(LED_GPIO_PORT, LED_PinTable[LedIndex]);   // 掩码位为1时输出高电平点亮LED
		}
		else
		{
			GPIO_ResetBits(LED_GPIO_PORT, LED_PinTable[LedIndex]); // 掩码位为0时输出低电平熄灭LED
		}
	}
}

/**
  * 函    数：点亮全部六个灯
  * 参    数：无
  * 返 回 值：无
  */
void LED_AllOn(void)
{
	LED_SetMask(LED_ALL_MASK);               // 六个位全部置1以点亮所有LED
}

/**
  * 函    数：熄灭全部六个灯
  * 参    数：无
  * 返 回 值：无
  */
void LED_AllOff(void)
{
	LED_SetMask(0U);                         // 六个位全部清0以熄灭所有LED
}

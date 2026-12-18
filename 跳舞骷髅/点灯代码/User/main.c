#include "stm32f10x.h"                  // STM32F10x设备头文件
#include "Delay.h"                       // 毫秒级灯效节拍延时接口声明
#include "LED.h"                         // PB10至PB15六路流光灯接口声明

#define FLOW_DELAY_MS       85U            // 单步流光停留时间，数值越小流动越快
#define ALTERNATE_DELAY_MS  110U           // 单双灯交替闪烁的停留时间
#define DISCO_DELAY_MS      70U            // 随机蹦迪闪烁的单帧时间
#define FLASH_ON_MS         80U            // 全灯爆闪时的点亮时间
#define FLASH_OFF_MS        65U            // 全灯爆闪时的熄灭时间

static uint16_t DiscoRandomSeed = 0xACE1U; // 随机灯效使用的非零伪随机种子

/**
  * 函    数：生成六位随机灯光掩码
  * 参    数：无
  * 返 回 值：bit0至bit5对应六个灯的随机亮灭状态
  */
static uint8_t Disco_GetRandomMask(void)
{
	uint8_t RandomMask;                     // 保存本次生成的六位随机灯光状态

	DiscoRandomSeed ^= (uint16_t)(DiscoRandomSeed << 7); // 扰动种子的高低位以产生下一帧状态
	DiscoRandomSeed ^= (uint16_t)(DiscoRandomSeed >> 9); // 再次混合种子，降低相邻灯效的规律性
	DiscoRandomSeed ^= (uint16_t)(DiscoRandomSeed << 8); // 完成一轮轻量级伪随机运算
	RandomMask = (uint8_t)(DiscoRandomSeed & LED_ALL_MASK); // 只保留与六个LED对应的低六位

	if (RandomMask == 0U)
	{
		RandomMask = 0x15U;                  // 随机结果全灭时改为间隔点亮，保持蹦迪视觉效果
	}

	return RandomMask;                      // 返回本帧六路灯光状态
}

/**
  * 函    数：播放正向和反向流光
  * 参    数：无
  * 返 回 值：无
  */
static void Disco_PlayFlow(void)
{
	uint8_t StepIndex;                      // 保存当前流光移动到的灯序号

	/* 从PB10到PB15依次点亮，形成正向流动效果。 */
	for (StepIndex = 0U; StepIndex < LED_COUNT; StepIndex++)
	{
		LED_SetMask((uint8_t)(1U << StepIndex)); // 每一步只点亮当前序号对应的LED
		Delay_ms(FLOW_DELAY_MS);              // 保持当前画面后再移动到下一盏灯
	}

	/* 从PB15返回PB10依次点亮，形成反向流动效果。 */
	for (StepIndex = LED_COUNT; StepIndex > 0U; StepIndex--)
	{
		LED_SetMask((uint8_t)(1U << (StepIndex - 1U))); // 按相反方向逐个点亮LED
		Delay_ms(FLOW_DELAY_MS);              // 保持当前画面后再返回上一盏灯
	}
}

/**
  * 函    数：播放单双灯交替闪烁
  * 参    数：无
  * 返 回 值：无
  */
static void Disco_PlayAlternate(void)
{
	uint8_t RepeatIndex;                    // 保存单双灯交替闪烁的重复次数

	/* 重复切换奇数位灯和偶数位灯，形成舞池频闪效果。 */
	for (RepeatIndex = 0U; RepeatIndex < 4U; RepeatIndex++)
	{
		LED_SetMask(0x15U);                  // 点亮第1、第3和第5个灯
		Delay_ms(ALTERNATE_DELAY_MS);         // 保持奇数位灯画面
		LED_SetMask(0x2AU);                  // 点亮第2、第4和第6个灯
		Delay_ms(ALTERNATE_DELAY_MS);         // 保持偶数位灯画面
	}
}

/**
  * 函    数：播放随机蹦迪闪烁
  * 参    数：无
  * 返 回 值：无
  */
static void Disco_PlayRandom(void)
{
	uint8_t FrameIndex;                     // 保存随机闪烁动画的当前帧序号

	/* 连续生成不同的六灯组合，模拟不规则蹦迪灯光。 */
	for (FrameIndex = 0U; FrameIndex < 18U; FrameIndex++)
	{
		LED_SetMask(Disco_GetRandomMask());   // 显示本次生成的随机亮灭组合
		Delay_ms(DISCO_DELAY_MS);             // 短暂停留后切换下一帧随机灯效
	}
}

/**
  * 函    数：播放全灯爆闪
  * 参    数：无
  * 返 回 值：无
  */
static void Disco_PlayFlash(void)
{
	uint8_t FlashIndex;                     // 保存全灯爆闪的当前重复次数

	/* 快速切换全亮和全灭，作为一轮灯效的高潮段。 */
	for (FlashIndex = 0U; FlashIndex < 5U; FlashIndex++)
	{
		LED_AllOn();                          // 同时点亮全部六个LED
		Delay_ms(FLASH_ON_MS);                // 保持全亮状态
		LED_AllOff();                         // 同时熄灭全部六个LED
		Delay_ms(FLASH_OFF_MS);               // 保持全灭状态
	}
}

/**
  * 函    数：主函数
  * 功    能：循环播放六路流光、交替、随机和爆闪灯效
  */
int main(void)
{
	LED_Init();                              // 初始化PB10至PB15六路LED输出

	/* 永久循环播放完整的蹦迪灯效组合。 */
	while (1)
	{
		Disco_PlayFlow();                     // 播放往返流光效果
		Disco_PlayAlternate();                // 播放单双灯交替效果
		Disco_PlayRandom();                   // 播放随机组合闪烁效果
		Disco_PlayFlash();                    // 播放全灯快速爆闪效果
		Delay_ms(120U);                       // 每轮灯效结束后短暂停顿再重新开始
	}
}

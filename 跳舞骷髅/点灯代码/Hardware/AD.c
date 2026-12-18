#include "stm32f10x.h"                  // STM32F10x设备头文件
#include "AD.h"                         // 双路电流采样功能接口声明

#define AD_REFERENCE_MV          3300UL  // ADC参考电压，单位为毫伏
#define AD_FULL_SCALE_COUNT      4095UL  // 12位ADC满量程计数值
#define INA199A1_GAIN            50UL    // INA199A1固定电压增益为50倍
#define CURRENT_SHUNT_MILLIOHM   20UL    // 电流采样电阻阻值为20毫欧

static volatile uint16_t AD_RawU = 0U;             // 保存PA0上ADC1_IN0的U相原始采样值
static volatile uint16_t AD_RawV = 0U;             // 保存PA1上ADC2_IN1的V相原始采样值
static volatile uint32_t AD_CurrentUMilliamp = 0U; // 保存换算后的U相电流，单位为毫安
static volatile uint32_t AD_CurrentVMilliamp = 0U; // 保存换算后的V相电流，单位为毫安

/**
  * 函    数：将ADC原始值换算为电流
  * 参    数：RawValue，12位ADC原始采样值
  * 返 回 值：按INA199A1和20毫欧采样电阻换算的电流，单位为毫安
  */
static uint32_t AD_ConvertToMilliamp(uint16_t RawValue)
{
	uint32_t OutputMillivolt = (((uint32_t)RawValue * AD_REFERENCE_MV) + (AD_FULL_SCALE_COUNT / 2UL)) / AD_FULL_SCALE_COUNT; // 将ADC计数值四舍五入换算为毫伏
	uint32_t CurrentMilliamp = ((OutputMillivolt * 1000UL) + ((INA199A1_GAIN * CURRENT_SHUNT_MILLIOHM) / 2UL)) / (INA199A1_GAIN * CURRENT_SHUNT_MILLIOHM); // 根据I=V/(增益×采样电阻)换算毫安
	return CurrentMilliamp;                 // 返回最终电流值供控制与串口显示使用
}

/**
  * 函    数：初始化双路电流采样ADC
  * 引    脚：PA0对应ADC1_IN0，PA1对应ADC2_IN1
  * 返 回 值：无
  */
void AD_Init(void)
{
	GPIO_InitTypeDef GPIO_InitStructure;     // 定义电流采样GPIO初始化结构体
	ADC_InitTypeDef ADC_InitStructure;       // 定义双路ADC公共初始化结构体

	/* 开启GPIOA、ADC1和ADC2外设时钟 */
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_ADC1 | RCC_APB2Periph_ADC2, ENABLE);
	RCC_ADCCLKConfig(RCC_PCLK2_Div6);        // 将72MHz的PCLK2六分频，得到12MHz ADC时钟

	/* 将PA0和PA1配置为模拟输入，避免数字输入缓冲影响电流采样 */
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0 | GPIO_Pin_1; // 同时选择两路电流采样引脚
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AIN;          // 设置为模拟输入模式
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;      // 保持结构体字段完整，模拟输入不使用输出速度
	GPIO_Init(GPIOA, &GPIO_InitStructure);                  // 应用PA0和PA1模拟输入配置

	/* 配置ADC1与ADC2为独立、单次、软件触发转换模式 */
	ADC_InitStructure.ADC_Mode = ADC_Mode_Independent;     // 两个ADC分别独立工作
	ADC_InitStructure.ADC_ScanConvMode = DISABLE;          // 每个ADC只采样一个规则通道
	ADC_InitStructure.ADC_ContinuousConvMode = DISABLE;    // 每次由定时调度显式触发一次采样
	ADC_InitStructure.ADC_ExternalTrigConv = ADC_ExternalTrigConv_None; // 使用软件触发转换
	ADC_InitStructure.ADC_DataAlign = ADC_DataAlign_Right; // 12位结果右对齐便于整数换算
	ADC_InitStructure.ADC_NbrOfChannel = 1U;               // 每个ADC规则组仅包含一个通道
	ADC_Init(ADC1, &ADC_InitStructure);                     // 应用ADC1配置
	ADC_Init(ADC2, &ADC_InitStructure);                     // 应用ADC2配置

	/* 固定两路规则通道及采样时间 */
	ADC_RegularChannelConfig(ADC1, ADC_Channel_0, 1U, ADC_SampleTime_55Cycles5); // ADC1采PA0上的U相电流
	ADC_RegularChannelConfig(ADC2, ADC_Channel_1, 1U, ADC_SampleTime_55Cycles5); // ADC2采PA1上的V相电流

	/* 使能并依次校准两个ADC，消除芯片内部转换偏差 */
	ADC_Cmd(ADC1, ENABLE);                  // 使能ADC1
	ADC_Cmd(ADC2, ENABLE);                  // 使能ADC2
	ADC_ResetCalibration(ADC1);             // 启动ADC1校准寄存器复位
	while (ADC_GetResetCalibrationStatus(ADC1) == SET) { } // 等待ADC1校准复位完成
	ADC_StartCalibration(ADC1);             // 启动ADC1内部校准
	while (ADC_GetCalibrationStatus(ADC1) == SET) { }      // 等待ADC1校准完成
	ADC_ResetCalibration(ADC2);             // 启动ADC2校准寄存器复位
	while (ADC_GetResetCalibrationStatus(ADC2) == SET) { } // 等待ADC2校准复位完成
	ADC_StartCalibration(ADC2);             // 启动ADC2内部校准
	while (ADC_GetCalibrationStatus(ADC2) == SET) { }      // 等待ADC2校准完成
}

/**
  * 函    数：同步采样并换算两路电流
  * 调用时机：TIM1十个调度周期中的一个ADC采样周期
  */
void AD_SampleCurrent(void)
{
	ADC_SoftwareStartConvCmd(ADC1, ENABLE);  // 触发PA0上的U相电流采样
	ADC_SoftwareStartConvCmd(ADC2, ENABLE);  // 紧接着触发PA1上的V相电流采样
	while (ADC_GetFlagStatus(ADC1, ADC_FLAG_EOC) == RESET) { } // 等待U相转换完成
	while (ADC_GetFlagStatus(ADC2, ADC_FLAG_EOC) == RESET) { } // 等待V相转换完成
	AD_RawU = ADC_GetConversionValue(ADC1); // 读取并保存U相ADC原始值
	AD_RawV = ADC_GetConversionValue(ADC2); // 读取并保存V相ADC原始值
	AD_CurrentUMilliamp = AD_ConvertToMilliamp(AD_RawU); // 更新U相毫安值
	AD_CurrentVMilliamp = AD_ConvertToMilliamp(AD_RawV); // 更新V相毫安值
}

uint16_t AD_GetRawU(void)
{
	return AD_RawU;                          // 返回最近一次U相ADC原始采样值
}

uint16_t AD_GetRawV(void)
{
	return AD_RawV;                          // 返回最近一次V相ADC原始采样值
}

uint32_t AD_GetCurrentUMilliamp(void)
{
	return AD_CurrentUMilliamp;              // 返回最近一次U相电流换算结果
}

uint32_t AD_GetCurrentVMilliamp(void)
{
	return AD_CurrentVMilliamp;              // 返回最近一次V相电流换算结果
}

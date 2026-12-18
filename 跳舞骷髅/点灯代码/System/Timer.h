#ifndef __TIMER_H
#define __TIMER_H

#include "stm32f10x.h"

/* 初始化TIM1三相PWM、ADC采样时刻以及SimpleFOC控制器。 */
void Timer_Init(void);

/* 启动TIM1控制周期；SimpleFOC默认禁用，因此启动定时器不会让电机转动。 */
void Timer_Start(void);

/* 兼容旧版主程序：启动基于MT6701角度反馈的SimpleFOC控制。 */
void Timer_StartEncoderControl(void);

/* 停止TIM1并立即关闭三相PWM输出。 */
void Timer_Stop(void);

/* 兼容旧接口：同时设置三相相同的占空比，输入范围为0~100。 */
void Timer_SetDuty(uint8_t duty_percent);

/* 按百分比独立设置U、V、W三相占空比，输入范围为0~100。 */
void Timer_SetPhaseDuty(uint8_t duty_u, uint8_t duty_v, uint8_t duty_w);

/* SimpleFOC硬件抽象接口：按0.0~1.0比例设置U、V、W三相占空比。 */
void Timer_SetPhaseDutyRatio(float duty_u, float duty_v, float duty_w);

/* 获取并清除10Hz电流串口上报标志。 */
uint8_t Timer_GetCurrentReportFlag(void);

#endif

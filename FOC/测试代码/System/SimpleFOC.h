#ifndef __SIMPLE_FOC_H
#define __SIMPLE_FOC_H

#include <stdint.h>                         // 提供FOC接口使用的定宽整数类型

typedef enum
{
	SIMPLEFOC_STATE_MELODY = 0U,            // 显式启动后播放The King电机旋律的状态
	SIMPLEFOC_STATE_WAIT_SENSOR = 1U,        // 等待MT6701有效角度的安全状态
	SIMPLEFOC_STATE_ALIGN = 2U,              // 固定D轴磁场并校准电角零点的状态
	SIMPLEFOC_STATE_RUN = 3U,                // 编码器反馈SVPWM速度控制状态
	SIMPLEFOC_STATE_FAULT = 4U,              // 编码器或电流异常后的锁定停机状态
	SIMPLEFOC_STATE_DISABLED = 5U            // 上电默认三相关闭且等待显式启用的安全状态
} SimpleFOC_StateTypeDef;                  // 定义裸机SimpleFOC适配层的运行状态

void SimpleFOC_Init(void);                 // 初始化FOC状态、速度目标和控制器参数
void SimpleFOC_Enable(void);               // 显式允许转子对齐并进入FOC控制
void SimpleFOC_Disable(void);              // 立即关闭三相并返回安全禁用状态
void SimpleFOC_Loop(void);                 // 由TIM1以10kHz调用的低层FOC实时控制循环
void SimpleFOC_SetTargetVelocityRpm(float TargetRpm); // 设置速度闭环目标，单位为RPM
float SimpleFOC_GetVelocityRpm(void);       // 获取编码器估算的当前机械转速
SimpleFOC_StateTypeDef SimpleFOC_GetState(void); // 获取当前校准、运行或故障状态

#endif

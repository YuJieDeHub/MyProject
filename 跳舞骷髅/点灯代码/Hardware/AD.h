#ifndef __AD_H
#define __AD_H

#include <stdint.h>                         // 提供uint16_t和uint32_t类型定义

void AD_Init(void);                        // 初始化PA0和PA1上的双路电流采样ADC
void AD_SampleCurrent(void);               // 同步触发两路ADC并更新电流结果
uint16_t AD_GetRawU(void);                 // 获取U相电流采样的ADC1原始值
uint16_t AD_GetRawV(void);                 // 获取V相电流采样的ADC2原始值
uint32_t AD_GetCurrentUMilliamp(void);      // 获取U相电流值，单位为毫安
uint32_t AD_GetCurrentVMilliamp(void);      // 获取V相电流值，单位为毫安

#endif

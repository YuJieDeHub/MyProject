#ifndef __LED_H
#define __LED_H

#include "stm32f10x.h"                  // 引入STM32F10x基础类型和外设定义

#define LED_COUNT          6U             // 六个流光灯的总数量
#define LED_ALL_MASK       0x3FU          // 六个流光灯全部点亮时的位掩码

void LED_Init(void);                      // 初始化PB10至PB15六路灯光输出
void LED_SetMask(uint8_t LedMask);        // 按位掩码同时更新六个灯的亮灭状态
void LED_AllOn(void);                     // 点亮全部六个灯
void LED_AllOff(void);                    // 熄灭全部六个灯

#endif

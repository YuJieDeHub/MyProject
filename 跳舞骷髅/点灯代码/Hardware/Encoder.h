#ifndef __ENCODER_H
#define __ENCODER_H

#include <stdint.h>                         // 提供编码器接口使用的定宽整数类型

void Encoder_Init(void);                   // 初始化MT6701的SPI1与DMA连续读取
uint16_t Encoder_GetAngleRaw(void);         // 获取最近一次有效的14位绝对机械角度
uint8_t Encoder_GetMagneticStatus(void);    // 获取MT6701的4位磁场状态
uint8_t Encoder_IsValid(void);              // 判断是否已经收到有效编码器帧
uint32_t Encoder_GetFrameCounter(void);     // 获取有效帧计数以检测通信是否持续更新

#endif

#ifndef __SERIAL_H
#define __SERIAL_H

#include <stdio.h>

void Serial_Init(void);
void Serial_SendByte(uint8_t Byte);
void Serial_SendArray(uint8_t *Array, uint16_t Length);
void Serial_SendString(char *String);
void Serial_SendNumber(uint32_t Number, uint8_t Length);
void Serial_Printf(char *format, ...);

uint8_t Serial_GetRxFlag(void);
uint8_t Serial_GetRxData(void);

void Serial_AudioProcess(void);                         // 在主循环解析USART2 DMA收到的音乐数据帧
uint8_t Serial_AudioReadSample(int8_t *Sample);         // 在10kHz控制中断中读取一个8位有符号PCM采样
uint8_t Serial_AudioIsPlaying(void);                    // 查询音频是否已经完成预缓冲并正在播放
uint8_t Serial_AudioIsFinished(void);                   // 查询整首音频是否已经接收并播放完毕
uint16_t Serial_AudioGetBufferedBytes(void);            // 查询PCM播放环形缓冲区当前字节数

#endif

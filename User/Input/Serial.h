#ifndef __SERIAL_H
#define __SERIAL_H

#include "stm32f10x.h"   // STM32F10x 标准外设库总头文件，提供 GPIO/USART/RCC 等寄存器与库函数
#include <stdio.h>       // 标准输入输出库，为 vsnprintf 等提供函数声明

// 串口初始化：配置 USART1，波特率 115200、8 位数据、1 位停止、无校验，并开启接收中断
void Serial_Init(void);

// 发送一个字节（阻塞方式，等待上一个字节发送完成后再写入下一个）
void Serial_SendByte(uint8_t Byte);

// 发送一个字符串，自动以 '\0' 作为结束标志
void Serial_SendString(const char *String);

// 把一个无符号整数按十进制逐位发送出去
void Serial_SendNumber(uint32_t Number);

// 格式化发送，用法与 printf 类似（支持 %d、%s、%c、%x 等格式）
void Serial_Printf(const char *format, ...);

// 从接收缓冲区取出一个字节；若当前无数据则返回 -1
int Serial_GetChar(void);

#endif

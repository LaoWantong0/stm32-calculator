#ifndef __DELAY_H
#define __DELAY_H

#include "stm32f10x.h"   // 使用 SysTick 寄存器与 SystemCoreClock 变量，需要此头文件

// 毫秒级延时（基于 SysTick 定时器实现）
void Delay_ms(uint32_t ms);

// 微秒级延时（基于 SysTick 定时器实现）
void Delay_us(uint32_t us);

#endif

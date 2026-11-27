#ifndef __KEY_H
#define __KEY_H

#include "stm32f10x.h"   // 使用 GPIO 寄存器与库函数
#include "KeyLogic.h"    // 按键事件类型 KeyEvent_t（纯逻辑状态机）

// 按键初始化：3×7 矩阵键盘（行线推挽输出、列线上拉输入）
void Key_Init(void);

// 扫描按键事件（含长按识别，非阻塞）。
// 返回值：本次事件类型；若为 SHORT/LONG，则把对应按键字符写入 *outKey。
// 说明：内部每个 tick 固定延时约 10ms；短按在“松开”时上报一次，
//       长按在按住约 600ms 后上报一次，同一次按住不会既报长按又报短按。
KeyEvent_t Key_Scan(char *outKey);

// 便捷封装：只关心短按字符（无短按返回 0）。内部调用 Key_Scan，忽略长按。
char Key_Get(void);

// 读取矩阵键盘所有被按下按键的原始位置：返回 32 位掩码，
// 位 (r*6 + c) 为 1 表示第 r 行第 c 列的按键当前被按下（r=0..3, c=0..5）。
// 用途：开机自检。无按键按下时应为 0；非 0 说明有行/列被拉死（接错线/短路）
uint32_t Key_ReadRaw(void);

// 把 Key_ReadRaw() 的掩码解码成按键字符（按“行优先”顺序），写入 out 并补结尾 0；
// 退格键显示为 '#'。返回写入的字符个数（不含结尾 0）。调试/接线核对用。
int Key_DecodeRaw(uint32_t mask, char *out, int maxLen);

#endif

#ifndef __APP_LAYER_H
#define __APP_LAYER_H

#include "stm32f10x.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 当前物理层：0=基础 1..8=Fn1..Fn8 */
#define APPLAYER_BASE  0

/* 层总数（基础层 + Fn1..Fn8） */
#define APPLAYER_COUNT 9

/* 初始化：复位到基础层（静默，不打印） */
void AppLayer_Init(void);

/* 取当前层 */
uint8_t AppLayer_Get(void);

/* 切到下一层并打印该层提示（长按 C 用） */
void AppLayer_Next(void);

/* 显示当前层提示（串口文字 + 屏幕状态条），并记录为该层 */
void AppLayer_Show(uint8_t layer);

/* 静默回到基础层（执行完 Fn 动作 / 取消时用） */
void AppLayer_Reset(void);

#ifdef __cplusplus
}
#endif

#endif

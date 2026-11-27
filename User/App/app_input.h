#ifndef __APP_INPUT_H
#define __APP_INPUT_H

#include "stm32f10x.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 初始化输入系统 */
void AppInput_Init(void);

/* 轮询输入（串口+物理按键统一处理） */
void AppInput_Poll(void);

#ifdef __cplusplus
}
#endif

#endif

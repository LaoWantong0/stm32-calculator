#ifndef __APP_EXEC_H
#define __APP_EXEC_H

#include "stm32f10x.h"
#include "FnKey.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 基本操作 */
void App_Eval(void);
void App_Clear(void);
void App_Back(void);

/* 命令检查 */
uint8_t Mem_Cmd_Check(void);

/* 功能键执行 */
void FnKey_Exec(const FnKey *k, uint8_t echo);
uint8_t Fn_Run_ByName(const char *name, uint8_t echo);

#ifdef __cplusplus
}
#endif

#endif

#ifndef __APP_CMD_H
#define __APP_CMD_H

#include "stm32f10x.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 大小写不敏感比较 */
uint8_t Str_Eq_CI(const char *expr, const char *s);

/* 获取进制名称 */
const char *Base_Name(uint8_t base);

/* 记忆操作 */
void App_MemAdd(void);
void App_MemSub(void);
void App_MemClear(void);
void App_MemShow(void);

/* 变量操作 */
void App_VarStore(char v);

/* 进制转换 */
void App_BaseConv(uint8_t base);

/* 显示转换（frac/abc/dms/eng/sci） */
void App_Disp(const char *mode);

/* 统计操作 */
void App_Stat(const char *sub);

#ifdef __cplusplus
}
#endif

#endif

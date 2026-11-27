#ifndef __STUB_APP_IO_H
#define __STUB_APP_IO_H

/*
 * PC 测试桩：Serial + Ui + Key
 * ---------------------------------------------------------------
 * App 层的三个对外依赖全部在这里替换成内存实现：
 *   - Serial_Printf  -> 追加到可读文本缓冲（可断言输出内容）
 *   - Serial_GetChar -> 从预置队列取字符（-1 = 无数据）
 *   - Ui_*           -> 记录最后一次调用的参数与调用次数
 *   - Key_Scan       -> 从预置事件队列取事件（默认 KEY_EV_NONE）
 *
 * 这样 App 目录下的 .c 可以在 PC 上原样编译，不需要任何硬件或显示驱动。
 */

#include "stm32f10x.h"
#include "KeyLogic.h"    /* KeyEvent_t */

/* ---------------- 串口（输出 / 输入） ---------------- */
void        StubIo_Reset(void);                 /* 清空输出文本与输入队列 */
void        StubIo_PushChar(char c);            /* 预置一个待读串口字符 */
const char *StubIo_Text(void);                  /* Serial_Printf 的全部输出 */
int         StubIo_Contains(const char *sub);   /* 输出中是否包含子串 */
int         StubIo_Count(const char *sub);      /* 子串出现次数 */

/* ---------------- UI ---------------- */
void        StubUi_Reset(void);                 /* 清空记录（不动串口输出） */
uint8_t     StubUi_Layer(void);                 /* 最后一次 Ui_SetLayer 的参数 */
const char *StubUi_MemText(void);               /* 最后一次 Ui_SetMemText */
const char *StubUi_Expr(void);                  /* 最后一次 Ui_ShowExpr */
const char *StubUi_Result(void);                /* 最后一次 Ui_ShowResult */
const char *StubUi_Error(void);                 /* 最后一次 Ui_ShowError */
int         StubUi_ClearInfoCount(void);        /* Ui_ClearInfo 调用次数 */
int         StubUi_ShowResultCount(void);       /* Ui_ShowResult 调用次数 */

/* ---------------- 物理按键 ---------------- */
void        StubKey_Reset(void);                /* 清空事件队列 */
void        StubKey_Push(KeyEvent_t ev, char key);  /* 预置一个扫描结果 */
int         StubKey_Pending(void);              /* 队列里还剩几个事件 */

#endif

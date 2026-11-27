#ifndef __KEYLOGIC_H
#define __KEYLOGIC_H

#include <stdint.h>      // uint8_t / uint16_t（本模块不依赖任何 STM32 硬件头）

/*
 * KeyLogic：按键“短按 / 长按”判定的纯状态机。
 * ---------------------------------------------------------------
 * 与硬件完全解耦：输入是“每个固定 tick 的原始按键”（0 = 无），
 * 不涉及 GPIO、也不涉及延时代码，因此可以在 PC 上直接单元测试。
 * 由 Key.c 负责：读 GPIO 得到 rawKey、每 tick 延时约 10ms、调用本模块。
 */

/* 按键事件类型 */
typedef enum
{
    KEY_EV_NONE = 0,   // 无事件
    KEY_EV_SHORT,      // 短按（在松开时上报）
    KEY_EV_LONG        // 长按（按住达到阈值后上报一次）
} KeyEvent_t;

/* 状态机参数（单位：tick） */
typedef struct
{
    uint16_t debounce_ticks;   // 去抖：原始采样连续稳定多少个 tick 才认可
    uint16_t long_ticks;       // 长按：认可后按住多少个 tick 触发 LONG
} KeyLogicCfg;

/* 状态机的全部内部状态（字段公开，便于调试与测试） */
typedef struct
{
    const KeyLogicCfg *cfg;    // 参数指针
    char     raw;              // 上一个原始采样（0 = 无）
    uint16_t rawCnt;           // raw 已连续保持的 tick 数
    char     cur;              // 去抖后当前认可的按键（0 = 无）
    uint16_t hold;             // cur 已按住的 tick 数
    uint8_t  longSent;         // 本次按住是否已上报过 LONG
} KeyLogic;

/* 用参数初始化状态机 */
void KeyLogic_Init(KeyLogic *st, const KeyLogicCfg *cfg);

/*
 * 喂入一个 tick 的原始按键（0 = 无）。
 * 返回值：本次产生的事件；若为 SHORT/LONG，则把对应按键字符写入 *outKey。
 * 说明：短按在“认可松开”时上报；长按在按住达到 long_ticks 时上报一次；
 *       同一次按住不会既报长按又报短按。
 */
KeyEvent_t KeyLogic_Update(KeyLogic *st, char rawKey, char *outKey);

#endif

#include "KeyLogic.h"   // 本模块头文件

/* 初始化状态机 */
void KeyLogic_Init(KeyLogic *st, const KeyLogicCfg *cfg)
{
    st->cfg      = cfg;
    st->raw      = 0;
    st->rawCnt   = 0;
    st->cur      = 0;
    st->hold     = 0;
    st->longSent = 0;
}

/*
 * 状态机主体，每个 tick 调用一次。
 * 处理顺序：先对原始采样去抖 -> 得到“有效按键” -> 按键变化产生事件 -> 按住计时。
 */
KeyEvent_t KeyLogic_Update(KeyLogic *st, char rawKey, char *outKey)
{
    char effective;

    /* 1) 原始采样去抖：统计“连续相同”的 tick 数 */
    if (rawKey == st->raw)
    {
        if (st->rawCnt < 0xFFFF) st->rawCnt++;   // 防溢出
    }
    else
    {
        st->raw    = rawKey;                     // 采样变化：重新计数
        st->rawCnt = 1;
    }

    /* 连续稳定达到阈值后，采样才被认可；否则维持上一个有效按键 */
    effective = (st->rawCnt >= st->cfg->debounce_ticks) ? st->raw : st->cur;

    /* 2) 有效按键发生变化 */
    if (effective != st->cur)
    {
        KeyEvent_t ev    = KEY_EV_NONE;
        char       evKey = 0;

        /* 旧的键结束（松开或切到别的键）：若没报过长按，就补一个短按 */
        if (st->cur != 0 && !st->longSent)
        {
            ev    = KEY_EV_SHORT;
            evKey = st->cur;
        }

        st->cur      = effective;   // 切到新键（可能为 0，表示松开）
        st->hold     = 0;
        st->longSent = 0;

        if (ev != KEY_EV_NONE)
        {
            *outKey = evKey;
            return ev;
        }
        return KEY_EV_NONE;         // 新按下：本 tick 不产生事件
    }

    /* 3) 有效按键保持不变：累计按住时间 */
    if (st->cur != 0)
    {
        st->hold++;
        if (!st->longSent && st->hold >= st->cfg->long_ticks)
        {
            st->longSent = 1;       // 只上报一次
            *outKey      = st->cur;
            return KEY_EV_LONG;
        }
    }
    return KEY_EV_NONE;
}

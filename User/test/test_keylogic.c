/*
 * KeyLogic.c 的 PC 端单元测试（按键时序状态机）
 * ------------------------------------------------------------------
 * 编译（在工程根目录，或用 run_tests.ps1）：
 *     gcc -std=c99 -Wall -I User/Input -I User/test User/Input/KeyLogic.c User/test/test_keylogic.c -o test_keylogic.exe
 *
 * 原理：KeyLogic 是纯状态机，输入是“每个固定 tick 的原始按键”（0=无），
 *       不涉及 GPIO 与延时。测试直接按 tick 喂入，即可精确验证：
 *       去抖、短按、长按、长按只报一次、换键、以及参数可配置。
 */
#include <stdio.h>
#include "KeyLogic.h"

static int g_pass = 0;
static int g_total = 0;

static void ok(const char *name, int cond)
{
    g_total++;
    if (cond) { g_pass++; printf("[PASS] %s\n", name); }
    else      { printf("[FAIL] %s\n", name); }
}

/* 事件统计日志 */
typedef struct { int none; int shorts; int longs; char lastKey; } Log;

static void tick(KeyLogic *kl, char raw, Log *lg)
{
    char       k  = 0;
    KeyEvent_t ev = KeyLogic_Update(kl, raw, &k);
    if      (ev == KEY_EV_SHORT) { lg->shorts++; lg->lastKey = k; }
    else if (ev == KEY_EV_LONG)  { lg->longs++;  lg->lastKey = k; }
    else                         { lg->none++; }
}

static void ticks(KeyLogic *kl, char raw, int n, Log *lg)
{
    int i;
    for (i = 0; i < n; i++) tick(kl, raw, lg);
}

static void log_reset(Log *lg) { lg->none = lg->shorts = lg->longs = 0; lg->lastKey = 0; }

int main(void)
{
    KeyLogic kl;
    Log      lg;
    const KeyLogicCfg cfg = { 2, 60 };   /* 20ms 去抖 / 600ms 长按 */
    int i;

    printf("==== KeyLogic 单元测试 ====\n");

    /* ---------- 1) 短按：按下无事件，松开上报 ---------- */
    KeyLogic_Init(&kl, &cfg); log_reset(&lg);
    ticks(&kl, '5', 2, &lg);                       /* 去抖通过（约 20ms） */
    ok("短按: 按下阶段无事件", lg.shorts == 0 && lg.longs == 0);
    ticks(&kl, 0, 2, &lg);                         /* 松开去抖通过 */
    ok("短按: 松开上报 SHORT '5'", lg.shorts == 1 && lg.longs == 0 && lg.lastKey == '5');

    /* ---------- 2) 抖动被滤除：从未连续稳定两拍 ---------- */
    KeyLogic_Init(&kl, &cfg); log_reset(&lg);
    for (i = 0; i < 10; i++) { tick(&kl, '3', &lg); tick(&kl, 0, &lg); }
    ok("抖动被滤除: 全程无任何事件", lg.shorts == 0 && lg.longs == 0);

    /* ---------- 3) 长按：到阈值报一次，松开不再报短按 ---------- */
    KeyLogic_Init(&kl, &cfg); log_reset(&lg);
    ticks(&kl, '7', 61, &lg);                      /* 第 1 拍采样，第 2 拍认可，之后累计 */
    ok("长按: 61 拍尚未触发", lg.longs == 0);
    tick(&kl, '7', &lg);                           /* 第 62 拍达到 60 次按住 */
    ok("长按: 62 拍触发 LONG '7'", lg.longs == 1 && lg.shorts == 0 && lg.lastKey == '7');
    ticks(&kl, 0, 3, &lg);
    ok("长按后松开: 不再报 SHORT", lg.longs == 1 && lg.shorts == 0);

    /* ---------- 4) 未达长按就松开 -> 短按 ---------- */
    KeyLogic_Init(&kl, &cfg); log_reset(&lg);
    ticks(&kl, '7', 30, &lg);                      /* 按住约 28 拍，< 60 */
    ok("未达长按: 无长按事件", lg.longs == 0);
    ticks(&kl, 0, 2, &lg);
    ok("未达长按: 松开报 SHORT '7'", lg.shorts == 1 && lg.longs == 0 && lg.lastKey == '7');

    /* ---------- 5) 长按只上报一次 ---------- */
    KeyLogic_Init(&kl, &cfg); log_reset(&lg);
    ticks(&kl, '4', 200, &lg);
    ok("长按期间只报一次 LONG", lg.longs == 1);

    /* ---------- 6) 换键：旧键按短按处理 ---------- */
    KeyLogic_Init(&kl, &cfg); log_reset(&lg);
    ticks(&kl, '1', 2, &lg);                       /* 按下 '1' */
    ticks(&kl, '2', 2, &lg);                       /* 切到 '2'：旧键 '1' 报 SHORT */
    ok("换键: 旧键 '1' 报 SHORT", lg.shorts == 1 && lg.lastKey == '1');
    ticks(&kl, 0, 2, &lg);                         /* 松开 '2' */
    ok("换键: 新键 '2' 松开报 SHORT", lg.shorts == 2 && lg.lastKey == '2');

    /* ---------- 7) 参数可配置：debounce=1 / long=3 ---------- */
    {
        const KeyLogicCfg fast = { 1, 3 };
        KeyLogic_Init(&kl, &fast); log_reset(&lg);
        tick(&kl, '9', &lg);                       /* debounce=1：单拍即认可 */
        ok("debounce=1: 单拍认可且无事件", lg.shorts == 0 && lg.longs == 0);
        tick(&kl, '9', &lg);                       /* hold=1 */
        tick(&kl, '9', &lg);                       /* hold=2 */
        ok("long=3: 第 3 拍未触发", lg.longs == 0);
        tick(&kl, '9', &lg);                       /* hold=3 -> LONG */
        ok("long=3: 第 4 拍触发 LONG '9'", lg.longs == 1 && lg.lastKey == '9');
    }

    printf("-----------------------------\n%d/%d 通过\n", g_pass, g_total);
    return (g_pass == g_total) ? 0 : 1;
}

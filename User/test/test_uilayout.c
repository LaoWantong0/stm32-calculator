/*
 * UiLayout.c 的 PC 端单元测试（界面排版纯逻辑）
 * ------------------------------------------------------------------
 * 编译（在工程根目录，或用 run_tests.ps1）：
 *     gcc -std=c99 -Wall -I User/UI -I User/test User/UI/UiLayout.c User/test/test_uilayout.c -o test_uilayout.exe
 *
 * 覆盖：结果字号自适应、每行字符数、超长横向滚动偏移、右对齐起点。
 * 这些规则决定"长数字/长表达式怎么显示"，用真实台机算一遍比上屏试错快得多。
 */
#include <stdio.h>
#include "UiLayout.h"

static int g_pass = 0;
static int g_total = 0;

static void ok(const char *name, int cond)
{
    g_total++;
    if (cond) { g_pass++; printf("[PASS] %s\n", name); }
    else      { printf("[FAIL] %s\n", name); }
}

int main(void)
{
    printf("==== UiLayout 单元测试 ====\n");

    /* ---------- 结果字号自适应（按可用宽度 308px，与 Ui.c 一致） ---------- */
    ok("ResultScale: 1 字/308 -> x4",   UiLayout_ResultScale(308, 1)  == 4);
    ok("ResultScale: 9 字/308 -> x4",   UiLayout_ResultScale(308, 9)  == 4);
    ok("ResultScale: 10 字/308 -> x2",  UiLayout_ResultScale(308, 10) == 2);
    ok("ResultScale: 19 字/308 -> x2",  UiLayout_ResultScale(308, 19) == 2);
    ok("ResultScale: 20 字/308 -> x1",  UiLayout_ResultScale(308, 20) == 1);
    ok("ResultScale: 40 字/308 -> x1",  UiLayout_ResultScale(308, 40) == 1);
    ok("ResultScale: 0 字/308 -> x4",   UiLayout_ResultScale(308, 0)  == 4);
    ok("ResultScale: 整屏 320 边界 10->x4", UiLayout_ResultScale(320, 10) == 4);
    ok("ResultScale: 整屏 320 边界 20->x2", UiLayout_ResultScale(320, 20) == 2);
    ok("ResultScale: 窄区 100/3字 -> x4",   UiLayout_ResultScale(100, 3) == 4);
    ok("ResultScale: 窄区 100/4字 -> x2",   UiLayout_ResultScale(100, 4) == 2);

    /* ---------- 每行字符数 ---------- */
    ok("CharsPerLine: 320/x4 = 10", UiLayout_CharsPerLine(320, 4) == 10);
    ok("CharsPerLine: 320/x2 = 20", UiLayout_CharsPerLine(320, 2) == 20);
    ok("CharsPerLine: 320/x1 = 40", UiLayout_CharsPerLine(320, 1) == 40);
    ok("CharsPerLine: 240/x1 = 30", UiLayout_CharsPerLine(240, 1) == 30);
    ok("CharsPerLine: scale=0 安全", UiLayout_CharsPerLine(320, 0) == 0);

    /* ---------- 横向滚动偏移（保证结尾可见） ---------- */
    ok("ScrollOff: 5/10 不滚动",    UiLayout_ScrollOff(5, 10)  == 0);
    ok("ScrollOff: 10/10 边界",     UiLayout_ScrollOff(10, 10) == 0);
    ok("ScrollOff: 25/20 跳过 5",   UiLayout_ScrollOff(25, 20) == 5);
    ok("ScrollOff: 0/10",           UiLayout_ScrollOff(0, 10)  == 0);
    ok("ScrollOff: visible=0 安全", UiLayout_ScrollOff(30, 0)  == 0);

    /* ---------- 右对齐起点 ---------- */
    ok("RightX: 320 放 5 字 x4 = 160", UiLayout_RightX(320, 5, 4) == 160);
    ok("RightX: 320 放 10 字 x4 = 0",  UiLayout_RightX(320, 10, 4) == 0);
    ok("RightX: 11 字 x4 装不下=0",    UiLayout_RightX(320, 11, 4) == 0);
    ok("RightX: 320 放 20 字 x2 = 0",  UiLayout_RightX(320, 20, 2) == 0);
    ok("RightX: 320 放 19 字 x2 = 16", UiLayout_RightX(320, 19, 2) == 16);

    /* ---------- 一致性：所选字号既能放下、又是最大可用 ---------- */
    ok("一致性: 308 宽 x4 恰好 9 字符满行",
       (uint16_t)UiLayout_CharsPerLine(308, 4) == 9);
    ok("一致性: 308 宽 x2 恰好 19 字符满行",
       (uint16_t)UiLayout_CharsPerLine(308, 2) == 19);
    {
        const uint16_t W = 308;
        uint8_t l;
        int     bad = 0;
        for (l = 1; l <= 30; l++)
        {
            uint8_t sc = UiLayout_ResultScale(W, l);
            if (sc != 1 && sc != 2 && sc != 4) { bad = 1; break; }
            if (l > UiLayout_CharsPerLine(W, sc)) { bad = 1; break; }        /* 必须放得下 */
            if (sc < 4)                                                       /* 更大字号应放不下 */
            {
                uint8_t bigger = (sc == 2) ? 4 : 2;
                if ((uint32_t)l * UI_CHAR_W * bigger <= W) { bad = 1; break; }
            }
        }
        ok("一致性: 每个长度都选到'放得下且最大'的字号", !bad);
    }

    printf("-----------------------------\n%d/%d 通过\n", g_pass, g_total);
    return (g_pass == g_total) ? 0 : 1;
}

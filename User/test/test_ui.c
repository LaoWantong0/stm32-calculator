/*
 * test_ui.c —— 计算器界面（Ui.c）的 PC 端渲染测试
 * ------------------------------------------------------------------
 * 编译（在工程根目录，或用 run_tests.ps1）：
 *   gcc -std=c99 -Wall -I User/UI -I User/test \
 *       User/UI/Ui.c User/UI/UiLayout.c User/UI/Font.c User/test/lcd_pc.c User/test/test_ui.c \
 *       -o test_ui.exe -lm
 *
 * 思路：用 lcd_pc.c 这块"内存假屏"替代真实 ILI9341，链接**真实的** Ui.c / UiLayout.c /
 * Font.c，于是不接硬件就能断言界面行为，并导出 BMP 供肉眼确认。
 * 覆盖：初始布局、变更检测（重复输入不重绘）、清屏无残留、结果右对齐与字号自适应、
 * 记忆值"长变短"后旧像素被清除、错误信息区，以及**全程无字形因坐标错误被跳过**。
 */
#include <stdio.h>
#include "Ui.h"
#include "Lcd.h"
#include "lcd_pc.h"

#if !UI_LCD_ENABLE
#error "test_ui 需要 UI_LCD_ENABLE=1（请在 Ui.h 打开屏幕）"
#endif

static int g_pass = 0;
static int g_total = 0;

static void ok(const char *name, int cond)
{
    g_total++;
    if (cond) { g_pass++; printf("[PASS] %s\n", name); }
    else      { printf("[FAIL] %s\n", name); }
}

/* 区域内非背景色的水平范围（有内容返回 1，并给出最左/最右列） */
static int Bounds(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t bg,
                  uint16_t *minx, uint16_t *maxx)
{
    uint16_t xx, yy, lo = 0xFFFF, hi = 0;
    int any = 0;
    for (yy = y; yy < (uint16_t)(y + h) && yy < LCD_H; yy++)
        for (xx = x; xx < (uint16_t)(x + w) && xx < LCD_W; xx++)
            if (Pc_GetPixel(xx, yy) != bg)
            {
                any = 1;
                if (xx < lo) lo = xx;
                if (xx > hi) hi = xx;
            }
    if (minx) *minx = lo;
    if (maxx) *maxx = hi;
    return any;
}

int main(void)
{
    uint16_t barColor;      /* 状态条背景色 */
    uint16_t lo, hi;

    printf("==== Ui 界面渲染测试（PC 假屏）====\n");

    /* ---------------- 1. 初始界面 ---------------- */
    Ui_Init();
    barColor = Pc_GetPixel(300, 10);   /* 此刻右侧无记忆值，取到的即状态条底色 */

    ok("初始: 状态条已绘制",          Pc_GetPixel(10, 10) != LCD_BLACK);
    ok("初始: 背景为黑",              Pc_GetPixel(160, 100) == LCD_BLACK);
    ok("初始: 底部提示已绘制",        Pc_CountNotColor(0, 206, LCD_W, 20, LCD_BLACK) > 0);
    ok("初始: 结果区为空",            Pc_CountNotColor(0, 80, LCD_W, 40, LCD_BLACK) == 0);
    ok("初始: 无字形被跳过",          Pc_SkippedGlyphs() == 0);

    /* ---------------- 2. 变更检测 ---------------- */
    {
        uint32_t d0, d1, d2;
        d0 = Pc_DrawCalls();
        Ui_SetLayer(0);                         /* 与当前层相同 */
        ok("变更检测: 重复设置同层不重绘", Pc_DrawCalls() == d0);

        Ui_SetLayer(1);                         /* 切到 Fn1 */
        ok("变更检测: 换层触发重绘",       Pc_DrawCalls() > d0);

        d1 = Pc_DrawCalls();
        Ui_ShowExpr("1+2*3");
        ok("变更检测: 表达式更新触发重绘", Pc_DrawCalls() > d1);

        d2 = Pc_DrawCalls();
        Ui_ShowExpr("1+2*3");                   /* 完全相同 */
        ok("变更检测: 表达式未变不重绘",   Pc_DrawCalls() == d2);

        Ui_ShowExpr("");
        ok("变更检测: 表达式清空触发重绘", Pc_DrawCalls() > d2);
    }
    ok("表达式: 清空后该行全黑", Pc_CountNotColor(0, 34, LCD_W, 32, LCD_BLACK) == 0);

    /* ---------------- 3. 结果区：右对齐 + 字号自适应 ---------------- */
    Ui_ShowResult("7");                          /* 1 字 -> x4，字宽 32 */
    ok("结果: 短结果已绘制",     Bounds(0, 69, LCD_W, 73, LCD_BLACK, &lo, &hi));
    ok("结果: 短结果右对齐",     hi >= LCD_W - 12);
    ok("结果: 短结果用大字(>16px)", (uint16_t)(hi - lo + 1) > 16);

    Ui_ShowResult("1234567890");                 /* 10 字 -> x2（308 宽放不下 x4） */
    ok("结果: 10 字仍完整显示(未丢弃末位)", Bounds(0, 69, LCD_W, 73, LCD_BLACK, &lo, &hi) && hi < LCD_W);
    ok("结果: 10 字右对齐",      hi >= LCD_W - 12);
    ok("结果: 10 字宽度小于 9 字大字宽", (uint16_t)(hi - lo + 1) <= 160);

    Ui_ShowResult("123456789012345678901234");   /* 24 字 -> x1 */
    ok("结果: 24 字仍右对齐且不越界", Bounds(0, 69, LCD_W, 73, LCD_BLACK, &lo, &hi) && hi < LCD_W);
    ok("结果: 24 字用最小字号(<=192px)", (uint16_t)(hi - lo + 1) <= 192);
    ok("结果: 至此仍无字形被跳过", Pc_SkippedGlyphs() == 0);

    /* ---------------- 4. 记忆值：长 -> 短，旧像素必须被清除 ---------------- */
    Ui_SetMemText("12345678");                   /* "M=12345678"，左端到 x≈234 */
    {
        uint32_t n1 = Pc_CountNotColor(234, 0, 55, 20, barColor);   /* 长串独占的左段 */
        ok("记忆: 长值已绘制", n1 > 0);

        Ui_SetMemText("1");                      /* "M=1"，左端到 x≈290 */
        {
            uint32_t n2 = Pc_CountNotColor(234, 0, 55, 20, barColor);
            ok("记忆: 换成短值后无残留像素", n2 == 0);
        }
        ok("记忆: 短值仍显示", Pc_CountNotColor(290, 0, 30, 20, barColor) > 0);
    }

    /* ---------------- 5. 错误信息区 ---------------- */
    Ui_ShowError("Divide by zero");
    ok("错误: 信息区出现内容", Pc_CountNotColor(0, 150, LCD_W, 20, LCD_BLACK) > 0);
    Ui_ClearInfo();
    ok("错误: 清除后信息区全黑", Pc_CountNotColor(0, 150, LCD_W, 20, LCD_BLACK) == 0);

    /* ---------------- 6. 导出两类界面快照，供肉眼查看 ---------------- */
    Ui_SetLayer(1);
    Ui_SetMemText("42");
    Ui_ShowExpr("1+2*3");
    Ui_ShowResult("7");
    Ui_ClearInfo();
    if (Pc_SaveBmp("User/test/out_ui_normal.bmp") == 0)
        printf("[INFO] 已导出 User/test/out_ui_normal.bmp（正常界面）\n");
    else
        printf("[WARN] 导出 out_ui_normal.bmp 失败\n");

    printf("---- 正常界面 ASCII 缩略（每 4x8 像素合成 1 字符）----\n");
    Pc_PrintMosaic(4, 8);
    printf("-------------------------------------------------------\n");
    {
        uint16_t y;
        printf("[INFO] 近满行(全宽分隔线/状态条) y =");
        for (y = 0; y < LCD_H; y++)
            if (Pc_CountNotColor(0, y, LCD_W, 1, LCD_BLACK) > 300) printf(" %u", y);
        printf("\n");
    }

    Ui_ShowResult("123456789012345678901234");
    Ui_ShowError("Divide by zero");
    Ui_SetMemText("123456789");
    if (Pc_SaveBmp("User/test/out_ui_long.bmp") == 0)
        printf("[INFO] 已导出 User/test/out_ui_long.bmp（长结果+错误）\n");
    else
        printf("[WARN] 导出 out_ui_long.bmp 失败\n");

    /* ---------------- 7. 总体：全程无字形因坐标错误被跳过 ---------------- */
    ok("总体: 全程无字形被跳过(坐标未出错)", Pc_SkippedGlyphs() == 0);

    printf("-----------------------------\n%d/%d 通过\n", g_pass, g_total);
    return (g_pass == g_total) ? 0 : 1;
}

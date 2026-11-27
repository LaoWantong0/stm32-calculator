#ifndef __UILAYOUT_H
#define __UILAYOUT_H

#include <stdint.h>   // 纯逻辑模块：只依赖标准整型，可在 PC 上单元测试

/*
 * UiLayout：计算器界面的几何/排版纯逻辑
 * ---------------------------------------------------------------
 * 只做「算数」，不碰任何硬件、不调用 Lcd。屏幕宽高通过参数传入，
 * 因此可在 PC 上直接单元测试（见 User/test/test_uilayout.c）。
 */

/* 字体基础尺寸（与 Lcd/Font 一致）：ASCII 8x16，中文 16x16 */
#define UI_CHAR_W 8
#define UI_CHAR_H 16
#define UI_CN_W   16

/*
 * 结果区字号自适应：返回放大倍数（1/2/4）。
 * 选"能把 len 个字符完整放进 width_px 宽区域"的最大字号：
 * len*UI_CHAR_W*scale <= width_px，依次尝试 4 / 2 / 1，都不行则用 1。
 * 与 UiLayout_CharsPerLine 自洽（同宽同字号下最多能放的字数一致）。
 */
uint8_t UiLayout_ResultScale(uint16_t width_px, uint8_t len);

/* 在 width_px 宽的区域里，scale 倍字号一行能放多少个 ASCII 字符 */
uint8_t UiLayout_CharsPerLine(uint16_t width_px, uint8_t scale);

/*
 * 横向滚动偏移：当 len 个字符超过一行能显示的 visible 个时，
 * 返回需要"从左边跳过"的字符数，以便总是看到结尾（最新输入/结果）。
 */
uint8_t UiLayout_ScrollOff(uint8_t len, uint8_t visible);

/* 右对齐时的起始 x 坐标：装不下则返回 0（由调用者改用滚动显示） */
uint16_t UiLayout_RightX(uint16_t width_px, uint8_t len, uint8_t scale);

#endif

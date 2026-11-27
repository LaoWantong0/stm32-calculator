/*
 * lcd_pc.c —— ILI9341 的 PC 端桩（仅供单元测试，不进 Keil 固件工程）
 * ------------------------------------------------------------------
 * 实现 Lcd.h 的同一组接口，但不碰任何寄存器：把像素写进一块内存假屏
 * （LCD_W*LCD_H 的 RGB565 缓冲）。绘制语义与真实 Lcd.c 保持一致：
 *   - Lcd_FillRect 裁剪到屏幕内；
 *   - 字形"整字放不下就跳过"（并计入 Pc_SkippedGlyphs），用于暴露坐标错误。
 * 这样就能用真实的 Ui.c / Font.c / UiLayout.c 在 PC 上渲染界面并断言。
 */
#include "Lcd.h"       // 复用同名接口与 LCD_W/LCD_H/颜色宏
#include "Font.h"      // 字模
#include "lcd_pc.h"
#include <stdio.h>
#include <stdlib.h>

static uint16_t g_fb[LCD_W * LCD_H];   /* 假屏：RGB565 */
static uint32_t g_drawCalls;           /* Ui 层发起的绘制操作计数 */
static uint32_t g_skipped;             /* 因放不下被跳过的字形数 */

/* 窗口状态：仅为接口完整，桩不真正使用 */
static uint16_t g_wx0, g_wy0, g_wx1, g_wy1;

/* ============================ 测试辅助接口 ============================ */

void Pc_Reset(void)
{
    uint32_t i;
    for (i = 0; i < (uint32_t)LCD_W * LCD_H; i++) g_fb[i] = 0;
    g_drawCalls = 0;
    g_skipped   = 0;
}

uint16_t Pc_GetPixel(uint16_t x, uint16_t y)
{
    if (x >= LCD_W || y >= LCD_H) return 0xFFFF;   /* 越界哨兵，便于发现坐标错误 */
    return g_fb[(uint32_t)y * LCD_W + x];
}

uint32_t Pc_DrawCalls(void)       { return g_drawCalls; }
uint32_t Pc_SkippedGlyphs(void)   { return g_skipped; }

uint32_t Pc_CountNotColor(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    uint32_t n = 0;
    uint16_t xx, yy;
    for (yy = y; yy < (uint16_t)(y + h) && yy < LCD_H; yy++)
        for (xx = x; xx < (uint16_t)(x + w) && xx < LCD_W; xx++)
            if (g_fb[(uint32_t)yy * LCD_W + xx] != color) n++;
    return n;
}

/* 写 32/16 位小端 */
static void Put32(unsigned char *p, uint32_t v)
{
    p[0] = (unsigned char)(v & 0xFF);
    p[1] = (unsigned char)((v >> 8) & 0xFF);
    p[2] = (unsigned char)((v >> 16) & 0xFF);
    p[3] = (unsigned char)((v >> 24) & 0xFF);
}

void Pc_PrintMosaic(uint8_t csx, uint8_t csy)
{
    uint16_t x, y, xx, yy;
    if (csx == 0) csx = 1;
    if (csy == 0) csy = 1;
    for (y = 0; y < LCD_H; y = (uint16_t)(y + csy))
    {
        for (x = 0; x < LCD_W; x = (uint16_t)(x + csx))
        {
            int any = 0;
            for (yy = y; yy < (uint16_t)(y + csy) && yy < LCD_H && !any; yy++)
                for (xx = x; xx < (uint16_t)(x + csx) && xx < LCD_W; xx++)
                    if (g_fb[(uint32_t)yy * LCD_W + xx] != LCD_BLACK) { any = 1; break; }
            putchar(any ? '#' : '.');
        }
        putchar('\n');
    }
}

int Pc_SaveBmp(const char *path)
{
    FILE    *f;
    unsigned char hdr[54];
    int      rowSize = (LCD_W * 3 + 3) & ~3;
    int      y, x;

    f = fopen(path, "wb");
    if (!f) return -1;

    hdr[0] = 'B'; hdr[1] = 'M';
    Put32(hdr + 2,  (uint32_t)(54 + rowSize * LCD_H));
    Put32(hdr + 6,  0);
    Put32(hdr + 10, 54);
    Put32(hdr + 14, 40);
    Put32(hdr + 18, LCD_W);
    Put32(hdr + 22, LCD_H);
    hdr[26] = 1; hdr[27] = 0;                 /* planes */
    hdr[28] = 24; hdr[29] = 0;                /* bpp */
    Put32(hdr + 30, 0);
    Put32(hdr + 34, (uint32_t)(rowSize * LCD_H));
    Put32(hdr + 38, 2835);
    Put32(hdr + 42, 2835);
    Put32(hdr + 46, 0);
    Put32(hdr + 50, 0);
    fwrite(hdr, 1, 54, f);

    for (y = LCD_H - 1; y >= 0; y--)          /* BMP 自底向上 */
    {
        unsigned char *row = (unsigned char *)malloc((size_t)rowSize);
        if (!row) { fclose(f); return -1; }
        for (x = 0; x < LCD_W; x++)
        {
            uint16_t c = g_fb[(uint32_t)y * LCD_W + x];
            unsigned char r = (unsigned char)((c >> 11) & 0x1F);
            unsigned char g = (unsigned char)((c >> 5) & 0x3F);
            unsigned char b = (unsigned char)(c & 0x1F);
            row[x * 3 + 0] = (unsigned char)((b << 3) | (b >> 2));   /* BMP = BGR */
            row[x * 3 + 1] = (unsigned char)((g << 2) | (g >> 4));
            row[x * 3 + 2] = (unsigned char)((r << 3) | (r >> 2));
        }
        for (x = LCD_W * 3; x < rowSize; x++) row[x] = 0;            /* 行补齐 */
        fwrite(row, 1, (size_t)rowSize, f);
        free(row);
    }
    fclose(f);
    return 0;
}

/* ============================ Lcd.h 接口实现 ============================ */

void Lcd_Init(void)      { Pc_Reset(); }
void Lcd_SelfTest(void)  { }

void Lcd_SetWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    g_wx0 = x0; g_wy0 = y0; g_wx1 = x1; g_wy1 = y1;
}

void Lcd_FillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    uint16_t xx, yy;

    g_drawCalls++;
    if (w == 0 || h == 0) return;
    if (x >= LCD_W || y >= LCD_H) return;
    if ((uint32_t)x + w > LCD_W) w = (uint16_t)(LCD_W - x);
    if ((uint32_t)y + h > LCD_H) h = (uint16_t)(LCD_H - y);

    for (yy = y; yy < (uint16_t)(y + h); yy++)
        for (xx = x; xx < (uint16_t)(x + w); xx++)
            g_fb[(uint32_t)yy * LCD_W + xx] = color;
}

void Lcd_Fill(uint16_t color) { Lcd_FillRect(0, 0, LCD_W, LCD_H, color); }

void Lcd_DrawRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    if (w == 0 || h == 0) return;
    Lcd_FillRect(x, y, w, 1, color);
    Lcd_FillRect(x, (uint16_t)(y + h - 1), w, 1, color);
    Lcd_FillRect(x, y, 1, h, color);
    Lcd_FillRect((uint16_t)(x + w - 1), y, 1, h, color);
}

void Lcd_DrawPoint(uint16_t x, uint16_t y, uint16_t color) { Lcd_FillRect(x, y, 1, 1, color); }

/* 与真实 Lcd_DrawGlyph 同语义：整字放不下则跳过 */
static void DrawGlyph(uint16_t x, uint16_t y, const uint8_t *g,
                      uint8_t gw, uint8_t gh, uint8_t bpr,
                      uint8_t scale, uint16_t fg, uint16_t bg)
{
    uint16_t w = (uint16_t)gw * scale;
    uint16_t h = (uint16_t)gh * scale;
    uint8_t  r, c, sy, sx;

    if (scale == 0) return;
    if ((uint32_t)x + w > LCD_W || (uint32_t)y + h > LCD_H) { g_skipped++; return; }

    for (r = 0; r < gh; r++)
        for (sy = 0; sy < scale; sy++)
            for (c = 0; c < gw; c++)
            {
                uint8_t on  = (uint8_t)((g[(uint16_t)r * bpr + (c >> 3)] >> (7 - (c & 7))) & 1);
                uint16_t col = on ? fg : bg;
                for (sx = 0; sx < scale; sx++)
                    g_fb[(uint32_t)(y + (uint16_t)r * scale + sy) * LCD_W
                         + (x + (uint16_t)c * scale + sx)] = col;
            }
}

void Lcd_DrawChar(uint16_t x, uint16_t y, char c, uint8_t scale, uint16_t fg, uint16_t bg)
{
    DrawGlyph(x, y, Font_Ascii(c), FONT_ASCII_W, FONT_ASCII_H, 1, scale, fg, bg);
}

void Lcd_DrawString(uint16_t x, uint16_t y, const char *s, uint8_t scale, uint16_t fg, uint16_t bg)
{
    g_drawCalls++;
    while (*s)
    {
        Lcd_DrawChar(x, y, *s, scale, fg, bg);
        x = (uint16_t)(x + FONT_ASCII_W * scale);
        s++;
    }
}

void Lcd_DrawCn(uint16_t x, uint16_t y, const uint16_t *codes, uint8_t n,
                uint8_t scale, uint16_t fg, uint16_t bg)
{
    uint8_t i;
    g_drawCalls++;
    for (i = 0; i < n; i++)
    {
        const uint8_t *g = Font_Cn(codes[i]);
        if (g)
            DrawGlyph(x, y, g, FONT_CN_W, FONT_CN_H, 2, scale, fg, bg);
        x = (uint16_t)(x + FONT_CN_W * scale);
    }
}

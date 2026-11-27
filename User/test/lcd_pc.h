#ifndef __LCD_PC_H
#define __LCD_PC_H

#include <stdint.h>

/*
 * lcd_pc：ILI9341 的 PC 端桩（仅供单元测试）
 * ---------------------------------------------------------------
 * 用真实 Ui.c + Font.c + UiLayout.c，把界面"画"到一块内存假屏
 * （LCD_W*LCD_H 的 RGB565 缓冲），于是不接硬件也能：
 *   1) 自动断言：变更检测是否生效、旧内容是否被清除（无残影）、有无出屏被跳过的字；
 *   2) 导出 BMP：肉眼确认布局是否符合预期。
 * 本文件只进 PC 测试，不进 Keil 固件工程。
 */

/* 清屏为黑，并把所有计数器归零 */
void     Pc_Reset(void);

/* 读假屏某像素（越界返回 0xFFFF，便于发现坐标错误） */
uint16_t Pc_GetPixel(uint16_t x, uint16_t y);

/* 自上次 Pc_Reset 起，"发生过的绘制操作"次数（用于验证变更检测：内容没变就不该增加） */
uint32_t Pc_DrawCalls(void);

/* 因"整字放不下"被跳过的字形数（正常应恒为 0，非 0 说明界面算错了坐标） */
uint32_t Pc_SkippedGlyphs(void);

/* 把假屏导出为 24 位 BMP（返回 0 成功，-1 失败） */
int      Pc_SaveBmp(const char *path);

/* 统计一个矩形区域内、不等于给定颜色的像素个数（用于"是否画了东西/是否被清空"断言） */
uint32_t Pc_CountNotColor(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);

/*
 * 把假屏以粗块形式打印成 ASCII（每 csx 列、csy 行合成一个字符）：
 * 全黑处打印 '.'，否则打印 '#'。用于在没有图形界面时快速核对版面结构。
 */
void     Pc_PrintMosaic(uint8_t csx, uint8_t csy);

#endif

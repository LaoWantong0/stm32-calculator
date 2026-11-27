#ifndef __FONT_H
#define __FONT_H

#include <stdint.h>   // 纯点阵数据模块：只依赖标准整型，可 PC 编译

/*
 * Font：点阵字库访问（纯数据，无硬件依赖）
 * ---------------------------------------------------------------
 * 字模由 tools/fontgen.c 离线生成到 Font_gen.inc：
 *   - ASCII 8x16，覆盖 0x20..0x7E，每字形 16 字节（1 字节/行，MSB=最左像素）
 *   - 中文 16x16，仅必要的 8 个字，每字形 32 字节（2 字节/行，高字节=左侧 8 像素）
 * 绘制缩放（x1/x2/x3…）由 Lcd 层负责，本模块只提供原始点阵。
 */

#define FONT_ASCII_W 8
#define FONT_ASCII_H 16
#define FONT_CN_W    16
#define FONT_CN_H    16

/* 取 ASCII 字形点阵（16 字节）；不可打印字符返回 '?' 的点阵 */
const uint8_t *Font_Ascii(char c);

/* 按 Unicode 码点取中文字形点阵（32 字节）；未收录返回 0 */
const uint8_t *Font_Cn(uint16_t uni);

#endif

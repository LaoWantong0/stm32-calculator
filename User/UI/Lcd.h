#ifndef __LCD_H
#define __LCD_H

#include "stm32f10x.h"   // GPIO / SPI 寄存器与库函数
#include "board_config.h" // 板级引脚 / 旋转 / SPI 分频（换板只改这里）

/*
 * Lcd：ILI9341（2.8" TFT，SPI 4 线）驱动
 * ---------------------------------------------------------------
 * 接线（SPI1 默认引脚，无需重映射）：
 *   SCK  -> PA5      MOSI -> PA7      MISO 不接
 *   CS   -> PA3      DC   -> PA4      RST -> PA6      BLK -> PA8
 * 实际端口/引脚集中在 BSP/board_config.h，本文件的宏只是转发。
 * 说明：本驱动为「直写」模式，不使用帧缓冲（240x320x2B=150KB，
 *       远超本芯片 20KB RAM）。所有绘制都通过设置窗口后流式写入像素。
 */

/* 屏幕旋转：0/2=竖屏 240x320，1/3=横屏 320x240（默认横屏，值在 board_config.h） */
#define LCD_ROTATION BOARD_LCD_ROTATION
#if (LCD_ROTATION == 1) || (LCD_ROTATION == 3)
#define LCD_W 320
#define LCD_H 240
#else
#define LCD_W 240
#define LCD_H 320
#endif

/* SPI1 分频：_4=18MHz（默认）；若出现花屏可改为 _8=9MHz */
#define LCD_SPI_PRESCALER BOARD_LCD_SPI_PRESCALER

/*
 * 上电点屏自检：首次接线验证时置 1。
 * 启动时依次满屏刷 红/绿/蓝/白/黑（各 0.3s），再画 8 段色条与文字（2s），
 * 之后自动进入计算器界面 —— 用来确认接线、初始化、字库都正常。验证完请改回 0。
 */
#define LCD_SELFTEST 0

/*
 * 最小化点屏测试：置 1 时 main() 直接进入测试，不跑计算器。
 * 只做硬件复位 + 4 条必要命令（退出睡眠 / 16 位色 / 横屏 / 开显示），
 * 然后死循环刷满屏颜色。用来排除"初始化序列写错"这一可能。
 */
#define LCD_MIN_TEST 0

/* 引脚定义：具体端口/引脚见 BSP/board_config.h，这里保留原有宏名供文档/调用方使用 */
#define LCD_CS_PORT   BOARD_LCD_CS_PORT
#define LCD_CS_PIN    BOARD_LCD_CS_PIN
#define LCD_DC_PORT   BOARD_LCD_DC_PORT
#define LCD_DC_PIN    BOARD_LCD_DC_PIN
#define LCD_RST_PORT  BOARD_LCD_RST_PORT
#define LCD_RST_PIN   BOARD_LCD_RST_PIN
#define LCD_BLK_PORT  BOARD_LCD_BLK_PORT
#define LCD_BLK_PIN   BOARD_LCD_BLK_PIN

/* RGB565 常用颜色 */
#define LCD_BLACK   0x0000
#define LCD_WHITE   0xFFFF
#define LCD_GRAY    0x8410
#define LCD_DGRAY   0x4208
#define LCD_RED     0xF800
#define LCD_GREEN   0x07E0
#define LCD_BLUE    0x001F
#define LCD_YELLOW  0xFFE0
#define LCD_CYAN    0x07FF
#define LCD_ORANGE  0xFD20

/* 上电诊断：1 = 启动时把 RDID / MADCTL / COLMOD 读回值打到串口，用于定位白屏
 * 注意：本板 LCD_MISO 读回恒为 FF，读回值不可用于判断控制器状态，默认关闭。 */
#define LCD_DIAG 0

/* 初始化（含硬件复位、ILI9341 寄存器配置、背光点亮） */
void Lcd_Init(void);

/* 读显示 ID（04h 的 3 个返回字节，ILI9341 应为 00 93 41） */
void Lcd_ReadID(uint8_t *b);

/* 读一个寄存器的值（命令 + 1 个 dummy 字节 + 数据） */
uint8_t Lcd_ReadReg(uint8_t cmd);

/* 诊断打印：RDID / MADCTL / COLMOD / DPM 读回值（串口发 '#' 可重打） */
void Lcd_DiagPrint(void);

/* 点屏自检：仅当 LCD_SELFTEST=1 时有效，否则为空函数 */
void Lcd_SelfTest(void);

/* 最小化点屏测试（LCD_MIN_TEST=1 时由 main 调用，不会返回） */
void Lcd_MinTest(void);

/* 用纯色填满整屏 */
void Lcd_Fill(uint16_t color);

/* 设置写入窗口（含发送 RAMWR 命令，随后可直接流式写像素） */
void Lcd_SetWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);

/* 填充矩形（自动裁剪到屏幕内） */
void Lcd_FillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);

/* 画矩形边框（1 像素线宽） */
void Lcd_DrawRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);

/* 画一个像素 */
void Lcd_DrawPoint(uint16_t x, uint16_t y, uint16_t color);

/* 画一个 ASCII 字符；scale 为放大倍数（1 => 8x16） */
void Lcd_DrawChar(uint16_t x, uint16_t y, char c, uint8_t scale, uint16_t fg, uint16_t bg);

/* 画一串 ASCII（单行，不换行）；scale 为放大倍数 */
void Lcd_DrawString(uint16_t x, uint16_t y, const char *s, uint8_t scale, uint16_t fg, uint16_t bg);

/* 画 n 个中文字（Unicode 码点表）；每个字 16x16，scale 为放大倍数 */
void Lcd_DrawCn(uint16_t x, uint16_t y, const uint16_t *codes, uint8_t n,
                uint8_t scale, uint16_t fg, uint16_t bg);

#endif

#ifndef __BOARD_CONFIG_H
#define __BOARD_CONFIG_H

/*
 * board_config：板级引脚与硬件参数
 * ---------------------------------------------------------------
 * 换板 / 改接线时只改本文件；驱动层（Serial / Key / Lcd）只引用宏名。
 *
 * 当前板：STM32F103C8T6 最小系统 + ILI9341(SPI) + 3×7 矩阵键盘
 *   串口 USART1 : TX=PA9   RX=PA10
 *   键盘行      : R0=PA0  R1=PA1  R2=PA2
 *   键盘列      : C0=PB0  C1=PB1  C2=PB5  C3=PB6  C4=PB7  C5=PB8  C6=PB2
 *   TFT         : SCK=PA5 MOSI=PA7 MISO=PA6 CS=PA3 DC=PA4 RST=PB9 BLK=PA8
 *   触摸(预留)  : T_IRQ=PB11 T_CS=PB12 T_CLK=PB13 T_SDO=PB14 T_SDI=PB15
 */

#include "stm32f10x.h"

/* ============================ 串口 ============================ */

#define BOARD_SERIAL_USART       USART1
#define BOARD_SERIAL_IRQn        USART1_IRQn
#define BOARD_SERIAL_IRQ_HANDLER USART1_IRQHandler   /* 必须与启动文件的中断向量名一致 */
#define BOARD_SERIAL_BAUD        115200
#define BOARD_SERIAL_RCC         (RCC_APB2Periph_GPIOA | RCC_APB2Periph_USART1)
#define BOARD_SERIAL_TX_PORT     GPIOA
#define BOARD_SERIAL_TX_PIN      GPIO_Pin_9
#define BOARD_SERIAL_RX_PORT     GPIOA
#define BOARD_SERIAL_RX_PIN      GPIO_Pin_10

/* ========================= 3×7 矩阵键盘 ========================= */

#define BOARD_KEY_ROWS           3
#define BOARD_KEY_COLS           7
#define BOARD_KEY_RCC            (RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB)
#define BOARD_KEY_ROW_PORTS      { GPIOA, GPIOA, GPIOA }
#define BOARD_KEY_ROW_PINS       { GPIO_Pin_0, GPIO_Pin_1, GPIO_Pin_2 }
#define BOARD_KEY_COL_PORTS      { GPIOB, GPIOB, GPIOB, GPIOB, GPIOB, GPIOB, GPIOB }
#define BOARD_KEY_COL_PINS       { GPIO_Pin_0, GPIO_Pin_1, GPIO_Pin_5, GPIO_Pin_6, GPIO_Pin_7, GPIO_Pin_8, GPIO_Pin_2 }

/* ========================== ILI9341 ========================== */

#define BOARD_LCD_SPI            SPI1
#define BOARD_LCD_RCC            (RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB | RCC_APB2Periph_SPI1)
#define BOARD_LCD_GPIO           GPIOA               /* SCK/MOSI/CS/DC/BLK 在 GPIOA；RST 在 GPIOB */
#define BOARD_LCD_SCK_PIN        GPIO_Pin_5
#define BOARD_LCD_MOSI_PIN       GPIO_Pin_7
#define BOARD_LCD_MISO_PORT      GPIOA
#define BOARD_LCD_MISO_PIN       GPIO_Pin_6          /* SPI1_MISO，只写屏时不用 */
#define BOARD_LCD_CS_PORT        GPIOA
#define BOARD_LCD_CS_PIN         GPIO_Pin_3
#define BOARD_LCD_DC_PORT        GPIOA
#define BOARD_LCD_DC_PIN         GPIO_Pin_4
#define BOARD_LCD_RST_PORT       GPIOB
#define BOARD_LCD_RST_PIN        GPIO_Pin_9          /* 从 PA6 移到 PB9 */
#define BOARD_LCD_BLK_PORT       GPIOA
#define BOARD_LCD_BLK_PIN        GPIO_Pin_8

/* ===================== 触摸（硬件已接到 J_EXP，驱动暂不实现） ===================== */
#define BOARD_TOUCH_IRQ_PORT     GPIOB
#define BOARD_TOUCH_IRQ_PIN      GPIO_Pin_11         /* J_EXP.4  T_IRQ  */
#define BOARD_TOUCH_CS_PORT      GPIOB
#define BOARD_TOUCH_CS_PIN       GPIO_Pin_12         /* J_EXP.5  T_CS   */
#define BOARD_TOUCH_SCK_PORT     GPIOB
#define BOARD_TOUCH_SCK_PIN      GPIO_Pin_13         /* J_EXP.6  T_CLK  */
#define BOARD_TOUCH_MISO_PORT    GPIOB
#define BOARD_TOUCH_MISO_PIN     GPIO_Pin_14         /* J_EXP.7  T_SDO  */
#define BOARD_TOUCH_MOSI_PORT    GPIOB
#define BOARD_TOUCH_MOSI_PIN     GPIO_Pin_15         /* J_EXP.8  T_SDI  */

/* 屏幕旋转：0/2=竖屏 240x320，1/3=横屏 320x240
   屏按显示面朝上、排针在板左安装（T_IRQ 在上、VCC 在下），用 1 即可，画面不用再转 */
#define BOARD_LCD_ROTATION       1

/* SPI1 分频：_8=9MHz。ILI9341 写时序上限约 10MHz（100ns 周期），
   _4=18MHz 已超规格，可能出现不认命令/花屏，故默认降到 _8。 */
#define BOARD_LCD_SPI_PRESCALER  SPI_BaudRatePrescaler_8

#endif

#include "stm32f10x.h"      // 设备头文件（提供位定义、SysTick 等）
#include "app_config.h"     // 应用层编译期开关（KEY_DEBUG）
#include "Serial.h"         // 串口驱动：向电脑输出显示、接收电脑键盘输入
#include "Key.h"            // 按键驱动：3×7 矩阵扫描（含长按识别）
#include "Calculator.h"     // 计算器核心：表达式缓存与求值
#include "Ui.h"             // 界面层：把状态画到 ILI9341（串口输出同时保留）
#include "Lcd.h"            // 直接点屏接口（LCD_MIN_TEST 最小化测试用）
#include "app_input.h"      // 应用层输入路由：串口 + 物理按键统一分发
#include "app_layer.h"      // 应用层 Fn 层状态

/* 跳到芯片内置 ISP bootloader（System Memory 0x1FFFF000）。
 * 用途：串口发 '~' 后，主机可直接用 Tools/isp_flash.ps1 烧录，
 *       不必再手动按住 KEY2(BOOT0) 拔插 Type-C。 */
void Boot_JumpToBootloader(void)
{
    uint32_t i;
    void (*jump)(void);

    __disable_irq();
    SysTick->CTRL = 0;
    RCC_DeInit();
    for (i = 0; i < 8; i++)
    {
        NVIC->ICER[i] = 0xFFFFFFFF;
        NVIC->ICPR[i] = 0xFFFFFFFF;
    }
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1 | RCC_APB2Periph_GPIOA, ENABLE);
    __enable_irq();                 /* 必须开中断：bootloader 用 USART 中断收发，
                                        PRIMASK 不清就会“跳过去但不应答” */

    jump = (void (*)(void))(*((volatile uint32_t *)0x1FFFF004));
    __set_MSP(*((volatile uint32_t *)0x1FFFF000));
    jump();
}

int main(void)
{
    Serial_Init();                        // 初始化串口（USART1，115200）

#if LCD_MIN_TEST
    Lcd_MinTest();                        // 最小化点屏测试（不会返回）
#endif

    Key_Init();                           // 初始化 3×7 矩阵键盘

#if KEY_DEBUG
    {
        char dbg[24];                     // 解码后的按键字符缓冲
        uint32_t raw = Key_ReadRaw();     // 读取原始按键掩码
        Key_DecodeRaw(raw, dbg, sizeof(dbg));
        Serial_Printf("[KEY] boot raw=0x%08X [%s]\r\n", raw, dbg);   // 应 0x0000 []
    }
#endif

    Ui_Init();                            // 初始化屏幕（UI_LCD_ENABLE=0 时整体空实现）

#if LCD_DIAG
    Lcd_DiagPrint();                      // 上电即把屏的 ID / 关键寄存器读回值打到串口
#endif
    Calc_RandSeed(SysTick->VAL ^ 0x9E3779B9u);   // 用 SysTick 计数值给随机数播种

    AppLayer_Init();                      // 复位到基础层（静默）
    AppInput_Init();                      // 复位 {name} 记号解析状态

    /* 上电欢迎信息（串口终端即“计算器屏幕”的初始内容） */
    Serial_Printf("\r\n==== STM32 Calculator ====\r\n");
    Serial_Printf("Keys: 0-9 . + - * / ! = C  (? for help)\r\n");
    Serial_Printf("> ");

    while (1)
    {
        AppInput_Poll();                  // 统一处理串口 + 矩阵按键 + Fn 层 + {name} 记号
    }
}

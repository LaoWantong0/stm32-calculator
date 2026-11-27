#include "app_input.h"
#include "app_config.h"
#include "app_exec.h"
#include "app_layer.h"
#include "app_help.h"
#include "Serial.h"
#include "Key.h"
#include "FnKey.h"
#include "Calculator.h"
#include "Ui.h"
#include "Lcd.h"        /* 调试用：整屏填色测试 */
#include "Delay.h"      /* 调试用：Delay_ms */

/* main.c 提供：串口发 '~' 时跳到芯片内置 ISP bootloader（省去手动拨 BOOT0） */
extern void Boot_JumpToBootloader(void);

/* 串口 {name} 记号解析状态（跨调用保持） */
static FnToken s_tok;

/*
 * 连续计算：表达式为空且无新表达式时，按二元运算符自动以上次结果为起点。
 * 返回 1 表示已完成 Ans 接续（调用者仍需把该运算符写入表达式）。
 */
static void Ans_Seed_If_Needed(char key)
{
    if ((key == '+' || key == '-' || key == '*' || key == '/') &&
        Calc_GetExpr()[0] == '\0' && Calc_HasAns())
    {
        if (Calc_SeedAns()) Serial_Printf("%s", Calc_GetExpr());   // Ans 写入表达式并回显
    }
}

/* 处理一个普通输入字符（串口直输与物理基础层共用） */
static void Handle_Plain_Key(char key, uint8_t echo)
{
    if (key == '=' || key == '\r' || key == '\n') { App_Eval();  return; }   // 求值
    if (key == 'C' || key == 'c')                 { App_Clear(); return; }   // 清零
    if (key == '?' || key == 'h' || key == 'H')   { App_Help_Print(); return; }  // 帮助
    if (key == 8 || key == 127)                   { App_Back();  return; }   // 退格

    Ans_Seed_If_Needed(key);                       // 连续计算

    if (Calc_Input(key) && echo) Serial_Printf("%c", key);   // 写入表达式（物理键需回显）
    Ui_ShowExpr(Calc_GetExpr());                   // 屏幕同步表达式
}

/* ---------------- 串口输入 ---------------- */
/* 返回 1 表示本轮已消费一个串口字节（与旧版一致：此时跳过按键扫描） */
static uint8_t Poll_Serial(void)
{
    int  ch  = Serial_GetChar();                   // 非阻塞取一字节
    char key;

    if (ch < 0) return 0;                          // 无数据
    key = (char)ch;

    if (key == 'i')                                // 调试用：整屏颜色循环 + 重画 UI
    {
        Lcd_Fill(LCD_RED);   Delay_ms(600);
        Lcd_Fill(LCD_GREEN); Delay_ms(600);
        Lcd_Fill(LCD_BLUE);  Delay_ms(600);
        Lcd_Fill(LCD_WHITE); Delay_ms(600);
        Ui_Init();
        Serial_Printf("\r\n[ui] color cycle + reinit done\r\n");
        return 1;
    }

    /* 内联功能键记号 {name} */
    {
        FnTokenResult tr = FnToken_Feed(&s_tok, key);
        if (tr == FTOK_BUILD) return 1;            // 正在收集记号
        if (tr == FTOK_DONE)                       // 记号闭合，执行
        {
            if (!Fn_Run_ByName(s_tok.buf, 0))      // 静默执行（终端已回显记号）
                Serial_Printf("\r\n?unknown key\r\n> ");
            return 1;
        }
    }

    /* FTOK_NONE：普通字符；串口由终端自行回显，故 echo=0 */
    Handle_Plain_Key(key, 0);
    return 1;
}

/* ---------------- 物理按键输入 ---------------- */
static void Poll_Keys(void)
{
    char       key = 0;                            // 事件对应的按键字符
    KeyEvent_t ev  = Key_Scan(&key);               // 扫描一个 tick

#if KEY_DEBUG
    {
        static uint32_t lastRaw = 0xFFFFFFFFu;     // 上次原始掩码（变化检测用）
        uint32_t raw = Key_ReadRaw();              // 当前原始掩码
        if (raw != lastRaw)
        {
            char dbg[24];
            Key_DecodeRaw(raw, dbg, sizeof(dbg));
            Serial_Printf("[RAW] 0x%08X [%s]\r\n", raw, dbg);
            lastRaw = raw;
        }
    }
#endif

    if (ev == KEY_EV_NONE) return;                 // 无事件

#if KEY_DEBUG
    Serial_Printf("[KEY] %s '%c'\r\n", (ev == KEY_EV_LONG) ? "LONG" : "SHORT", key);
#endif

    /* 长按 C：基础层 -> Fn1 -> ... -> Fn8 -> 基础层 循环切层 */
    if ((key == 'C' || key == 'c') && ev == KEY_EV_LONG)
    {
        AppLayer_Next();
        return;
    }

    /* Fn 层：一次性执行该键的映射动作，随后静默回基础层（无映射即取消） */
    if (AppLayer_Get() != APPLAYER_BASE)
    {
        const char *name = FnKey_LayerMap(AppLayer_Get(), key);
        if (name) Fn_Run_ByName(name, 1);          // 物理键执行需回显
        AppLayer_Reset();
        return;
    }

    /* 基础层短按：与串口共用同一套处理，物理键需要回显 */
    Handle_Plain_Key(key, 1);
}

/* ---------------- 对外接口 ---------------- */
void AppInput_Init(void)
{
    FnToken_Reset(&s_tok);                         // 复位记号解析状态
}

void AppInput_Poll(void)
{
    if (Poll_Serial()) return;                     // 有串口数据时先处理，本轮不扫按键
    Poll_Keys();                                   // 否则扫描物理按键（每 tick 约 10ms）
}

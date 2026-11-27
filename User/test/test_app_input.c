/*
 * app_input.c 的 PC 端单元测试
 * ------------------------------------------------------------------
 * 覆盖：串口字符输入、{name} 记号、物理按键、Fn 层分发、
 *       串口优先级、连续计算（Ans 接续）、C 键短按/长按语义。
 * 编译（工程根目录）：
 *     gcc -std=c99 -Wall -I User/App -I User/Core -I User/Input -I User/UI -I User/test \
 *         User/App/app_input.c User/App/app_exec.c User/App/app_cmd.c \
 *         User/App/app_layer.c User/App/app_help.c \
 *         User/Core/Calculator.c User/Core/FnKey.c \
 *         User/test/stub_app_io.c User/test/test_app_input.c \
 *         -o User/test/test_app_input.exe -lm
 */
#include <stdio.h>
#include <string.h>

#include "Calculator.h"
#include "app_input.h"
#include "app_layer.h"
#include "stub_app_io.h"

static int g_pass = 0;
static int g_total = 0;

static void check(int cond, const char *name)
{
    g_total++;
    if (cond) { g_pass++; printf("[PASS] %s\n", name); }
    else      { printf("[FAIL] %s\n", name); }
}

static void env_reset(void)
{
    static const char vars[] = "ABDFXY";
    int i;

    Calc_Reset();
    Calc_MemClear();
    Calc_StatClear();
    for (i = 0; vars[i] != '\0'; i++) Calc_VarSet(vars[i], 0.0);

    StubIo_Reset();
    StubUi_Reset();
    StubKey_Reset();

    AppInput_Init();
    AppLayer_Init();

    StubIo_Reset();      /* Init 不打印，但保持断言基线干净 */
    StubUi_Reset();
}

/* 模拟串口逐字符输入（每收到一个字节调用一次 Poll，与主循环一致） */
static void feed(const char *s)
{
    while (*s)
    {
        StubIo_PushChar(*s++);
        AppInput_Poll();
    }
}

/* 模拟一次物理按键事件 */
static void press(KeyEvent_t ev, char key)
{
    StubKey_Push(ev, key);
    AppInput_Poll();
}

int main(void)
{
    int i;

    printf("==== App_input 单元测试 ====\n");

    /* ---------------- 串口普通字符 ---------------- */
    env_reset();
    feed("1");
    check(strcmp(Calc_GetExpr(), "1") == 0,             "串口: '1' 写入表达式");
    check(strcmp(StubUi_Expr(), "1") == 0,              "串口: 屏幕表达式同步");
    check(StubIo_Text()[0] == '\0',                     "串口: echo=0 不回显");

    env_reset();
    feed("1+2=");
    check(StubIo_Contains("1+2 = 3"),                   "串口: '=' 触发求值");
    check(strcmp(StubUi_Result(), "3") == 0,            "串口: 屏幕结果 3");
    check(Calc_GetExpr()[0] == '\0',                    "串口: 求值后表达式清空");

    env_reset();
    feed("9C");
    check(Calc_GetExpr()[0] == '\0',                    "串口: 'C' 清零表达式");
    check(strcmp(StubUi_Result(), "0") == 0,            "串口: 'C' 屏幕显示 0");

    env_reset();
    feed("?");
    check(StubIo_Contains("---- Help ----"),            "串口: '?' 打印帮助");

    env_reset();
    feed("h");
    check(StubIo_Contains("---- Help ----"),            "串口: 'h' 也打印帮助");

    env_reset();
    feed("12");
    StubIo_PushChar(8);                                 /* 退格 */
    AppInput_Poll();
    check(strcmp(Calc_GetExpr(), "1") == 0,             "串口: 退格 12 -> 1");

    /* ---------------- {name} 记号 ---------------- */
    env_reset();
    feed("{sqrt}");
    check(strcmp(Calc_GetExpr(), "sqrt(") == 0,         "记号: {sqrt} 插入 sqrt(");
    check(StubIo_Text()[0] == '\0',                     "记号: 串口执行保持静默");

    env_reset();
    feed("{zzz}");
    check(StubIo_Contains("?unknown key"),              "记号: 未知名给出提示");
    check(Calc_GetExpr()[0] == '\0',                    "记号: 未知名不写表达式");

    env_reset();
    feed("{pi}=");
    check(strcmp(StubUi_Result(), "3.141593") == 0,     "记号: {pi}= 求值为 3.141593");

    env_reset();
    feed("2{^}10=");
    check(strcmp(StubUi_Result(), "1024") == 0,         "记号: 2{^}10 -> 1024");

    /* ---------------- 物理按键：基础层 ---------------- */
    env_reset();
    press(KEY_EV_SHORT, '5');
    check(strcmp(Calc_GetExpr(), "5") == 0,             "按键: 短按 5 写入表达式");
    check(strcmp(StubIo_Text(), "5") == 0,              "按键: 短按需程序回显 5");
    check(strcmp(StubUi_Expr(), "5") == 0,              "按键: 屏幕表达式同步");

    env_reset();
    feed("2+3");
    StubIo_Reset();
    press(KEY_EV_SHORT, '=');
    check(StubIo_Contains("2+3 = 5"),                   "按键: '=' 触发求值");
    check(strcmp(StubUi_Result(), "5") == 0,            "按键: 求值结果 5");

    env_reset();
    feed("7");
    press(KEY_EV_SHORT, 'C');
    check(Calc_GetExpr()[0] == '\0',                    "按键: 短按 C 清零（不切层）");
    check(strcmp(StubUi_Result(), "0") == 0,            "按键: 短按 C 显示 0");
    check(AppLayer_Get() == APPLAYER_BASE,              "按键: 短按 C 仍留在基础层");

    env_reset();
    feed("7");
    press(KEY_EV_SHORT, 'c');
    check(Calc_GetExpr()[0] == '\0',                    "按键: 小写 c 短按也清零");
    check(AppLayer_Get() == APPLAYER_BASE,              "按键: 小写 c 不切层");

    /* ---------------- 物理按键：长按 C 切层 ---------------- */
    env_reset();
    press(KEY_EV_LONG, 'C');
    check(AppLayer_Get() == 1,                          "长按 C: 0 -> Fn1");
    check(StubUi_Layer() == 1,                          "长按 C: 屏幕状态条 1");

    env_reset();
    for (i = 0; i < 8; i++) press(KEY_EV_LONG, 'C');
    check(AppLayer_Get() == 8,                          "长按 C: 8 次到 Fn8");
    press(KEY_EV_LONG, 'C');
    check(AppLayer_Get() == APPLAYER_BASE,              "长按 C: Fn8 之后回基础层");

    /* ---------------- Fn 层分发 ---------------- */
    env_reset();
    press(KEY_EV_LONG, 'C');                            /* -> Fn1 */
    StubIo_Reset();
    press(KEY_EV_SHORT, '1');                           /* Fn1: 1 = sqrt */
    check(strcmp(Calc_GetExpr(), "sqrt(") == 0,         "Fn1: 键 1 插入 sqrt(");
    check(strcmp(StubIo_Text(), "sqrt(") == 0,          "Fn1: 物理键执行需回显");
    check(AppLayer_Get() == APPLAYER_BASE,              "Fn1: 执行后静默回基础层");

    env_reset();
    press(KEY_EV_LONG, 'C');
    press(KEY_EV_SHORT, '9');                           /* Fn1: 9 = ^ */
    check(strcmp(Calc_GetExpr(), "^") == 0,             "Fn1: 键 9 插入 ^");
    check(AppLayer_Get() == APPLAYER_BASE,              "Fn1: 键 9 执行后回基础层");

    env_reset();
    press(KEY_EV_LONG, 'C');
    StubIo_Reset();
    press(KEY_EV_SHORT, 'C');                           /* Fn 层短按 C = 取消 */
    check(AppLayer_Get() == APPLAYER_BASE,              "Fn1: 短按 C 取消并回基础层");
    check(Calc_GetExpr()[0] == '\0',                    "Fn1: 取消不清空表达式（本来就空）");
    check(StubIo_Text()[0] == '\0',                     "Fn1: 取消不打印清零提示");

    env_reset();
    press(KEY_EV_LONG, 'C');
    StubIo_Reset();
    press(KEY_EV_SHORT, '?');                           /* Fn1 无 ? 映射 */
    check(AppLayer_Get() == APPLAYER_BASE,              "Fn 层: 无映射键也回基础层");
    check(StubIo_Text()[0] == '\0',                     "Fn 层: 无映射键不执行帮助");

    /* ---------------- 串口优先级 ---------------- */
    env_reset();
    StubIo_PushChar('7');
    StubKey_Push(KEY_EV_SHORT, '8');
    AppInput_Poll();                                    /* 串口有数据 -> 本轮不扫按键 */
    check(strcmp(Calc_GetExpr(), "7") == 0,             "优先级: 先消费串口字符");
    check(StubKey_Pending() == 1,                       "优先级: 本轮跳过按键扫描");

    AppInput_Poll();                                    /* 串口空 -> 才扫按键 */
    check(strcmp(Calc_GetExpr(), "78") == 0,            "优先级: 下一轮再处理按键");
    check(StubKey_Pending() == 0,                       "优先级: 按键事件已被消费");

    /* ---------------- 连续计算 ---------------- */
    env_reset();
    feed("1+2=");
    feed("*2=");
    check(strcmp(StubUi_Result(), "6") == 0,            "连续计算: 3 * 2 -> 6");
    check(StubIo_Contains("3*2 = 6"),                   "连续计算: Ans 自动接续");

    /* ---------------- 空闲与调试开关 ---------------- */
    env_reset();
    AppInput_Poll();
    check(StubIo_Text()[0] == '\0',                     "空闲: 无输入时无输出");
    check(Calc_GetExpr()[0] == '\0',                    "空闲: 表达式保持为空");

    env_reset();
    press(KEY_EV_SHORT, '5');
    check(!StubIo_Contains("[KEY]"),                    "调试: KEY_DEBUG=0 无按键日志");
    check(!StubIo_Contains("[RAW]"),                    "调试: KEY_DEBUG=0 无原始掩码日志");

    printf("-----------------------------\n");
    printf("%d/%d 通过\n", g_pass, g_total);
    return (g_pass == g_total) ? 0 : 1;
}

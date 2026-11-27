/*
 * app_cmd.c 的 PC 端单元测试
 * ------------------------------------------------------------------
 * 覆盖：Str_Eq_CI / Base_Name / 记忆命令 / 变量存储 / 进制转换 /
 *       显示转换（frac abc dms eng sci）/ 统计命令。
 * 输入输出通过 stub_app_io.c 替换（串口文本可断言、UI 调用可检查）。
 * 编译（工程根目录）：
 *     gcc -std=c99 -Wall -I User/App -I User/Core -I User/test \
 *         User/App/app_cmd.c User/Core/Calculator.c User/test/stub_app_io.c \
 *         User/test/test_app_cmd.c -o User/test/test_app_cmd.exe -lm
 */
#include <stdio.h>
#include <string.h>

#include "Calculator.h"
#include "app_cmd.h"
#include "stub_app_io.h"

static int g_pass = 0;
static int g_total = 0;

static void check(int cond, const char *name)
{
    g_total++;
    if (cond) { g_pass++; printf("[PASS] %s\n", name); }
    else      { printf("[FAIL] %s\n", name); }
}

/* 直接调用核心层造一个“上次结果”（不经过 App_Eval，避免循环依赖） */
static void seed_ans(const char *expr)
{
    double v;
    Calc_Reset();
    while (*expr) Calc_Input(*expr++);
    Calc_Evaluate(&v);
    Calc_Reset();
}

static void state_reset(void)
{
    static const char vars[] = "ABDFXY";
    int i;
    Calc_Reset();
    Calc_MemClear();
    Calc_StatClear();
    for (i = 0; vars[i] != '\0'; i++) Calc_VarSet(vars[i], 0.0);
    StubIo_Reset();
    StubUi_Reset();
}

int main(void)
{
    printf("==== App_cmd 单元测试 ====\n");

    /* ---------------- “无上次结果”分支 ----------------
     * Ans 没有公开的清除接口（Calc_Reset 只清表达式），所以这几条必须
     * 放在本程序最前面：一旦执行过任何求值，Ans 就会一直存在。
     */
    state_reset();
    App_MemAdd();
    check(StubIo_Contains("No result yet"),            "M+: 无结果时提示 No result yet");

    state_reset();
    App_VarStore('A');
    check(StubIo_Contains("No result yet"),            "stoA: 无结果时提示");

    state_reset();
    App_BaseConv(16);
    check(StubIo_Contains("No result yet"),            "HEX: 无结果时提示");

    state_reset();
    App_Disp("frac");
    check(StubIo_Contains("No result yet"),            "显示转换: 无结果时提示");

    state_reset();
    App_Stat("add");
    check(StubIo_Contains("No result yet"),            "Stat add: 无结果时提示");

    /* ---------------- Str_Eq_CI ---------------- */
    state_reset();
    check(Str_Eq_CI("m+", "m+") == 1,                 "Str_Eq_CI: 完全相同");
    check(Str_Eq_CI("M+", "m+") == 1,                 "Str_Eq_CI: 大写视为相同");
    check(Str_Eq_CI("StoA", "stoA") == 1,             "Str_Eq_CI: 混合大小写");
    check(Str_Eq_CI("m-", "m+") == 0,                 "Str_Eq_CI: 内容不同");
    check(Str_Eq_CI("m+", "m") == 0,                  "Str_Eq_CI: 长度不同");
    check(Str_Eq_CI("", "") == 1,                     "Str_Eq_CI: 空串相等");

    /* ---------------- Base_Name ---------------- */
    check(strcmp(Base_Name(16), "HEX") == 0,          "Base_Name: 16 -> HEX");
    check(strcmp(Base_Name(8),  "OCT") == 0,          "Base_Name: 8  -> OCT");
    check(strcmp(Base_Name(2),  "BIN") == 0,          "Base_Name: 2  -> BIN");
    check(strcmp(Base_Name(10), "DEC") == 0,          "Base_Name: 10 -> DEC");
    check(strcmp(Base_Name(3),  "DEC") == 0,          "Base_Name: 非法进制回退 DEC");

    /* ---------------- 记忆命令 ---------------- */
    state_reset();
    seed_ans("5");
    App_MemAdd();
    check(StubIo_Contains("M = 5"),                    "M+: 5 -> M = 5");
    check(strcmp(StubUi_MemText(), "5") == 0,          "M+: 屏幕状态条同步 5");

    seed_ans("2");
    App_MemAdd();
    check(StubIo_Contains("M = 7"),                    "M+: 累加到 7");
    check(strcmp(StubUi_MemText(), "7") == 0,          "M+: 屏幕状态条同步 7");

    seed_ans("3");
    App_MemSub();
    check(StubIo_Contains("M = 4"),                    "M-: 7-3 -> 4");

    App_MemShow();
    check(StubIo_Contains("M = 4"),                    "M 显示: 读取当前记忆值");

    App_MemClear();
    check(StubIo_Contains("M cleared"),                "MC: 提示 M cleared");
    check(strcmp(StubUi_MemText(), "") == 0,           "MC: 屏幕记忆文本被清空");
    check(Calc_MemRecall() == 0.0,                     "MC: 记忆值归零");

    /* ---------------- 变量存储 ---------------- */
    state_reset();
    seed_ans("7");
    App_VarStore('A');
    check(StubIo_Contains("A = 7"),                    "stoA: 存入 7");
    check(Calc_VarGet('A') == 7.0,                     "stoA: 变量 A 可读回 7");

    seed_ans("12.5");
    App_VarStore('X');
    check(StubIo_Contains("X = 12.5"),                 "stoX: 存入 12.5");

    /* ---------------- 进制转换 ---------------- */
    state_reset();
    seed_ans("255");
    App_BaseConv(16);
    check(StubIo_Contains("[HEX] FF"),                 "HEX: 255 -> FF");
    check(strcmp(StubUi_Result(), "FF") == 0,          "HEX: 屏幕结果同步 FF");

    StubIo_Reset(); StubUi_Reset();
    App_BaseConv(8);
    check(StubIo_Contains("[OCT] 377"),                "OCT: 255 -> 377");
    check(strcmp(StubUi_Result(), "377") == 0,         "OCT: 屏幕结果同步 377");

    StubIo_Reset(); StubUi_Reset();
    App_BaseConv(2);
    check(StubIo_Contains("[BIN] 11111111"),           "BIN: 255 -> 11111111");

    StubIo_Reset(); StubUi_Reset();
    App_BaseConv(10);
    check(StubIo_Contains("[DEC] 255"),                "DEC: 255 -> 255");

    StubIo_Reset();
    seed_ans("-255");
    App_BaseConv(16);
    check(StubIo_Contains("[HEX] -FF"),                "HEX: 负数 -255 -> -FF");

    StubIo_Reset();
    seed_ans("2.5");
    App_BaseConv(16);
    check(StubIo_Contains("Needs integer"),            "HEX: 小数被拒绝");

    /* ---------------- 显示转换 ---------------- */
    state_reset();
    seed_ans("0.75");
    App_Disp("frac");
    check(StubIo_Contains("[frac] 3/4"),               "frac: 0.75 -> 3/4");
    check(strcmp(StubUi_Result(), "3/4") == 0,         "frac: 屏幕结果同步 3/4");

    StubIo_Reset(); StubUi_Reset();
    seed_ans("1.5");
    App_Disp("abc");
    check(StubIo_Contains("[abc] 1 1/2"),              "abc: 1.5 -> 1 1/2");

    StubIo_Reset(); StubUi_Reset();
    App_Disp("dms");
    check(StubIo_Contains("[dms] 1"),                  "dms: 1.5 -> 度分秒");

    StubIo_Reset(); StubUi_Reset();
    seed_ans("12345");
    App_Disp("eng");
    check(StubIo_Contains("[eng] 12.345e3"),           "eng: 12345 -> 12.345e3");

    StubIo_Reset(); StubUi_Reset();
    App_Disp("sci");
    check(StubIo_Contains("[sci] 1.2345e4"),           "sci: 12345 -> 1.2345e4");

    StubIo_Reset();
    App_Disp("bogus");
    check(StubIo_Contains("Cannot convert"),           "未知显示模式被拒绝");

    /* ---------------- 统计命令 ---------------- */
    state_reset();
    App_Stat("clr");
    check(StubIo_Contains("[Stat] cleared"),           "Stat clr: 提示已清空");
    check(Calc_StatCount() == 0,                       "Stat clr: 数据点归零");

    state_reset();
    seed_ans("4");
    App_Stat("add");
    check(StubIo_Contains("[Stat] n=1"),               "Stat add: 加入第 1 个 Y");
    check(Calc_StatCount() == 1,                       "Stat add: 计数为 1");

    seed_ans("6");
    App_Stat("add");
    check(StubIo_Contains("[Stat] n=2"),               "Stat add: 加入第 2 个 Y");
    check(Calc_StatCount() == 2,                       "Stat add: 计数为 2");

    seed_ans("10");
    App_Stat("addx");
    check(StubIo_Contains("X added (n=2)"),            "Stat addx: 加入 X 不清空 Y");
    check(Calc_StatCount() == 2,                       "Stat addx: Y 计数保持 2");

    App_Stat("clr");
    check(Calc_StatCount() == 0,                       "Stat clr: 再次清空");

    printf("-----------------------------\n");
    printf("%d/%d 通过\n", g_pass, g_total);
    return (g_pass == g_total) ? 0 : 1;
}

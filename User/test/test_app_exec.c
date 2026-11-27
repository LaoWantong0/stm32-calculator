/*
 * app_exec.c 的 PC 端单元测试
 * ------------------------------------------------------------------
 * 覆盖：App_Eval / App_Clear / App_Back / Mem_Cmd_Check /
 *       FnKey_Exec（全部动作类型）/ Fn_Run_ByName。
 * 编译（工程根目录）：
 *     gcc -std=c99 -Wall -I User/App -I User/Core -I User/test \
 *         User/App/app_exec.c User/App/app_cmd.c User/Core/Calculator.c \
 *         User/Core/FnKey.c User/test/stub_app_io.c User/test/test_app_exec.c \
 *         -o User/test/test_app_exec.exe -lm
 */
#include <stdio.h>
#include <string.h>

#include "Calculator.h"
#include "FnKey.h"
#include "app_exec.h"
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

/* 造“上次结果”并清空表达式（不走 App_Eval，避免测试互相干扰） */
static void seed_ans(const char *expr)
{
    double v;
    Calc_Reset();
    while (*expr) Calc_Input(*expr++);
    Calc_Evaluate(&v);
    Calc_Reset();
}

static void put_expr(const char *expr)
{
    Calc_Reset();
    while (*expr) Calc_Input(*expr++);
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
    printf("==== App_exec 单元测试 ====\n");

    /* Fn_Run_ByName 的 ans 在“无上次结果”时不应写表达式。
     * Ans 没有公开的清除接口（Calc_Reset 只清表达式），所以这条必须
     * 放在本程序最前面：一旦执行过任何求值，Ans 就会一直存在。 */
    state_reset();
    StubIo_Reset();
    check(Fn_Run_ByName("ans", 1) == 1,                "Fn_Run_ByName: 无结果时 ans 仍返回 1");
    check(Calc_GetExpr()[0] == '\0',                   "Fn_Run_ByName: 无结果时 ans 不写表达式");
    check(StubIo_Text()[0] == '\0',                    "Fn_Run_ByName: 无上次结果时 ans 无动作");

    /* ---------------- App_Eval ---------------- */
    state_reset();
    App_Eval();
    check(StubIo_Text()[0] == '\0',                    "App_Eval: 空表达式无输出");

    state_reset();
    put_expr("1+2");
    App_Eval();
    check(StubIo_Contains("1+2 = 3"),                  "App_Eval: 1+2 = 3");
    check(strcmp(StubUi_Result(), "3") == 0,           "App_Eval: 屏幕结果 3");
    check(Calc_GetExpr()[0] == '\0',                   "App_Eval: 求值后表达式清空");

    state_reset();
    put_expr("1/0");
    App_Eval();
    check(StubIo_Contains("Divide by zero"),           "App_Eval: 除零错误提示");
    check(strcmp(StubUi_Result(), "") == 0,            "App_Eval: 出错时清空屏幕结果");
    check(strcmp(StubUi_Error(), "Divide by zero") == 0, "App_Eval: 错误写入信息区");

    state_reset();
    put_expr("1+");
    App_Eval();
    check(StubIo_Contains("Syntax error"),             "App_Eval: 语法错误提示");

    state_reset();
    seed_ans("5");
    put_expr("m+");
    App_Eval();
    check(StubIo_Contains("M = 5"),                    "App_Eval: 整条 m+ 走记忆命令");
    check(!StubIo_Contains("m+ = "),                   "App_Eval: 记忆命令不打印表达式等号");
    check(Calc_GetExpr()[0] == '\0',                   "App_Eval: 记忆命令后表达式清空");

    state_reset();
    put_expr("mc");
    App_Eval();
    check(StubIo_Contains("M cleared"),                "App_Eval: 整条 mc 走记忆清零");

    state_reset();
    seed_ans("9");
    put_expr("stoA");
    App_Eval();
    check(StubIo_Contains("A = 9"),                    "App_Eval: 整条 stoA 走变量存储");
    check(Calc_VarGet('A') == 9.0,                     "App_Eval: 变量 A = 9");

    /* ---------------- App_Clear / App_Back ---------------- */
    state_reset();
    put_expr("123");
    App_Clear();
    check(StubIo_Contains("0"),                        "App_Clear: 串口输出 0");
    check(Calc_GetExpr()[0] == '\0',                   "App_Clear: 表达式清空");
    check(strcmp(StubUi_Expr(), "") == 0,              "App_Clear: 屏幕表达式清空");
    check(strcmp(StubUi_Result(), "0") == 0,           "App_Clear: 屏幕结果显示 0");

    state_reset();
    put_expr("12");
    StubIo_Reset();
    App_Back();
    check(strcmp(Calc_GetExpr(), "1") == 0,            "App_Back: 12 -> 1");
    check(StubIo_Contains("\b \b"),                    "App_Back: 串口输出退格序列");
    check(strcmp(StubUi_Expr(), "1") == 0,             "App_Back: 屏幕表达式同步 1");

    state_reset();
    StubIo_Reset();
    App_Back();
    check(StubIo_Text()[0] == '\0',                    "App_Back: 空表达式无输出");

    /* ---------------- Mem_Cmd_Check ---------------- */
    state_reset();
    seed_ans("6");
    put_expr("m+");
    check(Mem_Cmd_Check() == 1,                        "Mem_Cmd_Check: m+ 识别成功");
    check(Calc_MemRecall() == 6.0,                     "Mem_Cmd_Check: m+ 执行了记忆加");
    check(strcmp(Calc_GetExpr(), "m+") == 0,           "Mem_Cmd_Check: 自身不清表达式");

    state_reset();
    seed_ans("5");
    App_MemAdd();                                      /* 先让记忆 = 5 */
    put_expr("MC");
    check(Mem_Cmd_Check() == 1,                        "Mem_Cmd_Check: 大小写不敏感 MC");
    check(Calc_MemRecall() == 0.0,                     "Mem_Cmd_Check: MC 清零记忆");

    state_reset();
    seed_ans("3");
    put_expr("stoA");
    check(Mem_Cmd_Check() == 1,                        "Mem_Cmd_Check: stoA 识别成功");
    check(Calc_VarGet('A') == 3.0,                     "Mem_Cmd_Check: stoA 已写入变量");

    put_expr("stoZ");
    check(Mem_Cmd_Check() == 0,                        "Mem_Cmd_Check: stoZ 未识别");

    put_expr("1+2");
    check(Mem_Cmd_Check() == 0,                        "Mem_Cmd_Check: 普通表达式不拦截");

    /* ---------------- FnKey_Exec: INSERT ---------------- */
    state_reset();
    FnKey_Exec(FnKey_Find("sqrt"), 1);
    check(strcmp(Calc_GetExpr(), "sqrt(") == 0,        "FnKey_Exec: sqrt 插入 sqrt(");
    check(strcmp(StubIo_Text(), "sqrt(") == 0,         "FnKey_Exec: echo=1 回显全部字符");

    state_reset();
    FnKey_Exec(FnKey_Find("sqrt"), 0);
    check(strcmp(Calc_GetExpr(), "sqrt(") == 0,        "FnKey_Exec: echo=0 仍插入");
    check(StubIo_Text()[0] == '\0',                    "FnKey_Exec: echo=0 不回显");

    state_reset();
    FnKey_Exec(FnKey_Find("A"), 1);
    check(strcmp(Calc_GetExpr(), "A") == 0,            "FnKey_Exec: 变量键插入 A");

    /* ---------------- Fn_Run_ByName ---------------- */
    state_reset();
    check(Fn_Run_ByName("sqrt", 1) == 1,               "Fn_Run_ByName: 已知名返回 1");
    check(strcmp(Calc_GetExpr(), "sqrt(") == 0,        "Fn_Run_ByName: 已执行插入");

    state_reset();
    check(Fn_Run_ByName("nope", 1) == 0,               "Fn_Run_ByName: 未知名返回 0");
    check(StubIo_Text()[0] == '\0',                    "Fn_Run_ByName: 未知名无副作用");

    state_reset();
    put_expr("2+3");
    check(Fn_Run_ByName("=", 1) == 1,                  "Fn_Run_ByName: = 执行求值");
    check(StubIo_Contains("2+3 = 5"),                  "Fn_Run_ByName: 求值结果为 5");
    check(Calc_GetExpr()[0] == '\0',                   "Fn_Run_ByName: 求值后表达式清空");

    state_reset();
    put_expr("45");
    check(Fn_Run_ByName("c", 1) == 1,                  "Fn_Run_ByName: c 执行清零");
    check(Calc_GetExpr()[0] == '\0',                   "Fn_Run_ByName: 清零后表达式为空");

    state_reset();
    put_expr("12");
    StubIo_Reset();
    check(Fn_Run_ByName("bs", 1) == 1,                 "Fn_Run_ByName: bs 执行退格");
    check(strcmp(Calc_GetExpr(), "1") == 0,            "Fn_Run_ByName: 退格后 12 -> 1");

    state_reset();
    seed_ans("3");
    StubIo_Reset();
    check(Fn_Run_ByName("ans", 1) == 1,                "Fn_Run_ByName: ans 执行成功");
    check(strcmp(Calc_GetExpr(), "3") == 0,            "Fn_Run_ByName: ans 写入上次结果 3");
    check(strcmp(StubIo_Text(), "3") == 0,             "Fn_Run_ByName: ans echo=1 回显");

    state_reset();
    seed_ans("3");
    StubIo_Reset();
    Fn_Run_ByName("ans", 0);
    check(strcmp(Calc_GetExpr(), "3") == 0,            "Fn_Run_ByName: ans echo=0 仍写入");
    check(StubIo_Text()[0] == '\0',                    "Fn_Run_ByName: ans echo=0 不回显");

    /* ---------------- FnKey_Exec: 其余动作 ---------------- */
    state_reset();
    Fn_Run_ByName("deg", 1);
    check(StubIo_Contains("[Angle: DEG]"),             "FnKey_Exec: deg 切到角度制");
    check(Calc_GetAngle() == 1,                        "FnKey_Exec: 角度状态为 DEG");
    Fn_Run_ByName("rad", 1);
    check(StubIo_Contains("[Angle: RAD]"),             "FnKey_Exec: rad 切回弧度制");
    check(Calc_GetAngle() == 0,                        "FnKey_Exec: 角度状态为 RAD");

    state_reset();
    seed_ans("4");
    Fn_Run_ByName("m+", 1);
    check(StubIo_Contains("M = 4"),                    "FnKey_Exec: m+ 记忆加");

    seed_ans("2");
    Fn_Run_ByName("m-", 1);
    check(StubIo_Contains("M = 2"),                    "FnKey_Exec: m- 记忆减");

    Fn_Run_ByName("mc", 1);
    check(StubIo_Contains("M cleared"),                "FnKey_Exec: mc 记忆清零");

    state_reset();
    seed_ans("8");
    Fn_Run_ByName("stoA", 1);
    check(StubIo_Contains("A = 8"),                    "FnKey_Exec: stoA 存变量");

    state_reset();
    seed_ans("255");
    Fn_Run_ByName("hex", 1);
    check(StubIo_Contains("[HEX] FF"),                 "FnKey_Exec: hex 进制转换");

    seed_ans("0.75");
    Fn_Run_ByName("frac", 1);
    check(StubIo_Contains("[frac] 3/4"),               "FnKey_Exec: frac 分数转换");

    state_reset();
    seed_ans("2");
    Fn_Run_ByName("data", 1);
    check(StubIo_Contains("[Stat] n=1"),               "FnKey_Exec: data 加统计点");
    Fn_Run_ByName("sclr", 1);
    check(StubIo_Contains("[Stat] cleared"),           "FnKey_Exec: sclr 清统计");

    /* 直接构造 FnKey，覆盖 insert 为 NULL 的默认分支 */
    {
        FnKey k;
        k.name = "synthetic";
        k.insert = 0;

        state_reset();
        seed_ans("1");
        k.kind = FNKT_STAT;
        FnKey_Exec(&k, 1);
        check(StubIo_Contains("[Stat] n=1"),           "FnKey_Exec: STAT insert=NULL 默认 add");

        state_reset();
        seed_ans("0.5");
        k.kind = FNKT_DISP;
        FnKey_Exec(&k, 1);
        check(StubIo_Contains("[frac] 1/2"),           "FnKey_Exec: DISP insert=NULL 默认 frac");

        state_reset();
        seed_ans("16");
        k.kind = FNKT_BASE;
        k.insert = "16";
        FnKey_Exec(&k, 1);
        check(StubIo_Contains("[HEX] 10"),             "FnKey_Exec: BASE 解析多字符进制值");

        state_reset();
        seed_ans("5");
        k.kind = FNKT_STORE;
        k.insert = "D";
        FnKey_Exec(&k, 1);
        check(StubIo_Contains("D = 5"),                "FnKey_Exec: STORE 存到变量 D");
    }

    printf("-----------------------------\n");
    printf("%d/%d 通过\n", g_pass, g_total);
    return (g_pass == g_total) ? 0 : 1;
}

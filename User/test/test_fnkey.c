/*
 * FnKey.c 的 PC 端单元测试（功能键纯逻辑）
 * ------------------------------------------------------------------
 * 编译（在工程根目录，或用 run_tests.ps1）：
 *     gcc -std=c99 -Wall -I User/Core -I User/test User/Core/Calculator.c User/Core/FnKey.c User/test/test_fnkey.c -o test_fnkey.exe -lm
 *
 * 覆盖三块：
 *   1) FnKey_Find        —— 按名查表（含大小写不敏感、未知名返回 NULL）
 *   2) FnKey_LayerMap    —— 物理 Fn 层映射（层号越界、未映射键返回 NULL；映射名都能查到）
 *   3) FnToken_Feed      —— 串口 {name} 记号解析（正常/未闭合/超长）
 *   再加上一组「端到端」用例：喂入带 {name} 的串口串，展开后交给 Calculator 求值。
 */
#include <stdio.h>
#include <string.h>
#include "Calculator.h"
#include "FnKey.h"

static int g_pass = 0;
static int g_total = 0;

static void ok(const char *name, int cond)
{
    g_total++;
    if (cond) { g_pass++; printf("[PASS] %s\n", name); }
    else      { printf("[FAIL] %s\n", name); }
}

/* 模拟 main.c 的串口处理：逐字符喂入，{name} 记号展开为插入文本，普通字符直接写入表达式 */
static void feed(const char *s)
{
    FnToken t;
    int i;
    FnToken_Reset(&t);

    for (i = 0; s[i] != '\0'; i++)
    {
        FnTokenResult r = FnToken_Feed(&t, s[i]);
        if (r == FTOK_BUILD) continue;                 /* 记号收集中 */
        if (r == FTOK_DONE)                            /* 记号闭合：插入类则写入表达式 */
        {
            const FnKey *k = FnKey_Find(t.buf);
            if (k && k->kind == FNKT_INSERT)
            {
                const char *p = k->insert;
                while (*p) Calc_Input(*p++);
            }
            continue;
        }
        Calc_Input(s[i]);                              /* 普通字符 */
    }
}

/* 把带 {name} 的串口串展开并求值，结果格式化为字符串 */
static void eval_to(const char *input, char *out)
{
    double r;
    Calc_Reset();
    feed(input);
    if (Calc_Evaluate(&r)) Calc_FloatToString(r, out);
    else                   strcpy(out, "Error");
}

int main(void)
{
    const FnKey *k;
    const char  *n;
    int i;
    FnToken      t;
    FnTokenResult r;
    char         out[64];

    printf("==== FnKey 单元测试 ====\n");

    /* ---------- 1) FnKey_Find ---------- */
    k = FnKey_Find("sqrt");
    ok("Find sqrt = 插入 \"sqrt(\"", k && k->kind == FNKT_INSERT && strcmp(k->insert, "sqrt(") == 0);

    ok("大小写不敏感 SQRt", FnKey_Find("SQRt") == FnKey_Find("sqrt"));

    k = FnKey_Find("m+");
    ok("Find m+ 为控制类 MPLUS", k && k->kind == FNKT_MPLUS);

    k = FnKey_Find("backspace");
    ok("Find backspace 为 BACK", k && k->kind == FNKT_BACK);

    k = FnKey_Find("pi");
    ok("Find pi = 插入 \"pi\"", k && k->kind == FNKT_INSERT && strcmp(k->insert, "pi") == 0);

    k = FnKey_Find("!");
    ok("Find ! = 插入 \"!\"", k && k->kind == FNKT_INSERT && strcmp(k->insert, "!") == 0);

    k = FnKey_Find("dr");
    ok("Find dr 为 ANGLE", k && k->kind == FNKT_ANGLE);

    k = FnKey_Find("A");
    ok("Find A = 插入 \"A\"", k && k->kind == FNKT_INSERT && strcmp(k->insert, "A") == 0);

    k = FnKey_Find("stoA");
    ok("Find stoA 为 STORE/\"A\"", k && k->kind == FNKT_STORE && strcmp(k->insert, "A") == 0);

    k = FnKey_Find("hex");
    ok("Find hex 为 BASE/\"16\"", k && k->kind == FNKT_BASE && strcmp(k->insert, "16") == 0);

    k = FnKey_Find("gcd");
    ok("Find gcd 插入 \"gcd\"", k && k->kind == FNKT_INSERT && strcmp(k->insert, "gcd") == 0);
    k = FnKey_Find("nPr");
    ok("Find nPr 插入 \"nPr\"", k && k->kind == FNKT_INSERT && strcmp(k->insert, "nPr") == 0);

    k = FnKey_Find("frac");
    ok("Find frac 为 DISP/\"frac\"", k && k->kind == FNKT_DISP && strcmp(k->insert, "frac") == 0);
    k = FnKey_Find("dms");
    ok("Find dms 为 DISP/\"dms\"", k && k->kind == FNKT_DISP && strcmp(k->insert, "dms") == 0);

    k = FnKey_Find("rand");
    ok("Find rand 插入 \"rand\"", k && k->kind == FNKT_INSERT && strcmp(k->insert, "rand") == 0);
    k = FnKey_Find("randint");
    ok("Find randint 插入 \"randint(\"", k && k->kind == FNKT_INSERT && strcmp(k->insert, "randint(") == 0);
    k = FnKey_Find("mean");
    ok("Find mean 插入 \"mean\"", k && k->kind == FNKT_INSERT && strcmp(k->insert, "mean") == 0);
    k = FnKey_Find("data");
    ok("Find data 为 STAT/\"add\"", k && k->kind == FNKT_STAT && strcmp(k->insert, "add") == 0);
    k = FnKey_Find("sclr");
    ok("Find sclr 为 STAT/\"clr\"", k && k->kind == FNKT_STAT && strcmp(k->insert, "clr") == 0);

    k = FnKey_Find("eng");
    ok("Find eng 为 DISP/\"eng\"", k && k->kind == FNKT_DISP && strcmp(k->insert, "eng") == 0);
    k = FnKey_Find("sci");
    ok("Find sci 为 DISP/\"sci\"", k && k->kind == FNKT_DISP && strcmp(k->insert, "sci") == 0);

    k = FnKey_Find("slope");
    ok("Find slope 插入 \"slope\"", k && k->kind == FNKT_INSERT && strcmp(k->insert, "slope") == 0);
    k = FnKey_Find("lin");
    ok("Find lin 插入 \"lin(\"", k && k->kind == FNKT_INSERT && strcmp(k->insert, "lin(") == 0);
    k = FnKey_Find("quad");
    ok("Find quad 插入 \"quad(\"", k && k->kind == FNKT_INSERT && strcmp(k->insert, "quad(") == 0);
    k = FnKey_Find("quadm");
    ok("Find quadm 插入 \"quadm(\"", k && k->kind == FNKT_INSERT && strcmp(k->insert, "quadm(") == 0);
    k = FnKey_Find("disc");
    ok("Find disc 插入 \"disc(\"", k && k->kind == FNKT_INSERT && strcmp(k->insert, "disc(") == 0);
    k = FnKey_Find("cre");
    ok("Find cre 插入 \"cre(\"", k && k->kind == FNKT_INSERT && strcmp(k->insert, "cre(") == 0);
    k = FnKey_Find("cim");
    ok("Find cim 插入 \"cim(\"", k && k->kind == FNKT_INSERT && strcmp(k->insert, "cim(") == 0);
    k = FnKey_Find("cub");
    ok("Find cub 插入 \"cub(\"", k && k->kind == FNKT_INSERT && strcmp(k->insert, "cub(") == 0);
    k = FnKey_Find("cubm");
    ok("Find cubm 插入 \"cubm(\"", k && k->kind == FNKT_INSERT && strcmp(k->insert, "cubm(") == 0);
    k = FnKey_Find("cubl");
    ok("Find cubl 插入 \"cubl(\"", k && k->kind == FNKT_INSERT && strcmp(k->insert, "cubl(") == 0);
    k = FnKey_Find("comma");
    ok("Find comma 插入 \",\"", k && k->kind == FNKT_INSERT && strcmp(k->insert, ",") == 0);
    k = FnKey_Find("xdata");
    ok("Find xdata 为 STAT/\"addx\"", k && k->kind == FNKT_STAT && strcmp(k->insert, "addx") == 0);

    ok("未知名返回 NULL", FnKey_Find("zzz") == NULL);
    ok("空名返回 NULL",   FnKey_Find("") == NULL);

    /* ---------- 2) FnKey_LayerMap ---------- */
    n = FnKey_LayerMap(1, '1'); ok("Fn1 1 -> sqrt", n && strcmp(n, "sqrt") == 0);
    n = FnKey_LayerMap(1, '0'); ok("Fn1 0 -> dot",  n && strcmp(n, "dot") == 0);
    n = FnKey_LayerMap(1, '9'); ok("Fn1 9 -> ^",    n && strcmp(n, "^") == 0);
    n = FnKey_LayerMap(1, '+'); ok("Fn1 + -> (",    n && strcmp(n, "(") == 0);
    n = FnKey_LayerMap(1, '='); ok("Fn1 = -> e",    n && strcmp(n, "e") == 0);
    n = FnKey_LayerMap(1, 'C'); ok("Fn1 C 无映射(取消)", n == NULL);

    n = FnKey_LayerMap(2, '0'); ok("Fn2 0 -> mr",   n && strcmp(n, "mr") == 0);
    n = FnKey_LayerMap(2, '4'); ok("Fn2 4 -> ans",  n && strcmp(n, "ans") == 0);
    n = FnKey_LayerMap(2, '7'); ok("Fn2 7 -> atan", n && strcmp(n, "atan") == 0);
    n = FnKey_LayerMap(2, 'C'); ok("Fn2 C 无映射(取消)", n == NULL);

    n = FnKey_LayerMap(3, '0'); ok("Fn3 0 -> dr",   n && strcmp(n, "dr") == 0);
    n = FnKey_LayerMap(3, '1'); ok("Fn3 1 -> !",    n && strcmp(n, "!") == 0);
    n = FnKey_LayerMap(3, '2'); ok("Fn3 2 无映射(取消)", n == NULL);

    n = FnKey_LayerMap(4, '1'); ok("Fn4 1 -> A",    n && strcmp(n, "A") == 0);
    n = FnKey_LayerMap(4, '6'); ok("Fn4 6 -> Y",    n && strcmp(n, "Y") == 0);
    n = FnKey_LayerMap(4, '7'); ok("Fn4 7 -> stoA", n && strcmp(n, "stoA") == 0);
    n = FnKey_LayerMap(4, '-'); ok("Fn4 - -> stoY", n && strcmp(n, "stoY") == 0);

    n = FnKey_LayerMap(5, '1'); ok("Fn5 1 -> hex",  n && strcmp(n, "hex") == 0);
    n = FnKey_LayerMap(5, '2'); ok("Fn5 2 -> dec",  n && strcmp(n, "dec") == 0);
    n = FnKey_LayerMap(5, '3'); ok("Fn5 3 -> oct",  n && strcmp(n, "oct") == 0);
    n = FnKey_LayerMap(5, '4'); ok("Fn5 4 -> bin",  n && strcmp(n, "bin") == 0);
    n = FnKey_LayerMap(5, '5'); ok("Fn5 5 -> frac", n && strcmp(n, "frac") == 0);
    n = FnKey_LayerMap(5, '6'); ok("Fn5 6 -> abc",  n && strcmp(n, "abc") == 0);
    n = FnKey_LayerMap(5, '7'); ok("Fn5 7 -> dms",  n && strcmp(n, "dms") == 0);
    n = FnKey_LayerMap(5, '8'); ok("Fn5 8 -> eng",  n && strcmp(n, "eng") == 0);
    n = FnKey_LayerMap(5, '9'); ok("Fn5 9 -> sci",  n && strcmp(n, "sci") == 0);
    n = FnKey_LayerMap(5, '0'); ok("Fn5 0 无映射(取消)", n == NULL);

    n = FnKey_LayerMap(6, '7'); ok("Fn6 7 -> nPr",  n && strcmp(n, "nPr") == 0);
    n = FnKey_LayerMap(6, '8'); ok("Fn6 8 -> nCr",  n && strcmp(n, "nCr") == 0);
    n = FnKey_LayerMap(6, '9'); ok("Fn6 9 -> gcd",  n && strcmp(n, "gcd") == 0);
    n = FnKey_LayerMap(6, '0'); ok("Fn6 0 -> lcm",  n && strcmp(n, "lcm") == 0);
    n = FnKey_LayerMap(6, '1'); ok("Fn6 1 无映射(取消)", n == NULL);

    n = FnKey_LayerMap(7, '0'); ok("Fn7 0 -> randint", n && strcmp(n, "randint") == 0);
    n = FnKey_LayerMap(7, '1'); ok("Fn7 1 -> rand",    n && strcmp(n, "rand") == 0);
    n = FnKey_LayerMap(7, '2'); ok("Fn7 2 -> sum",     n && strcmp(n, "sum") == 0);
    n = FnKey_LayerMap(7, '9'); ok("Fn7 9 -> data",    n && strcmp(n, "data") == 0);
    n = FnKey_LayerMap(7, '+'); ok("Fn7 + -> sclr",    n && strcmp(n, "sclr") == 0);
    n = FnKey_LayerMap(7, 'C'); ok("Fn7 C 无映射(取消)", n == NULL);

    n = FnKey_LayerMap(8, '1'); ok("Fn8 1 -> slope",   n && strcmp(n, "slope") == 0);
    n = FnKey_LayerMap(8, '2'); ok("Fn8 2 -> icpt",    n && strcmp(n, "icpt") == 0);
    n = FnKey_LayerMap(8, '3'); ok("Fn8 3 -> corr",    n && strcmp(n, "corr") == 0);
    n = FnKey_LayerMap(8, '4'); ok("Fn8 4 -> lin",     n && strcmp(n, "lin") == 0);
    n = FnKey_LayerMap(8, '5'); ok("Fn8 5 -> quad",    n && strcmp(n, "quad") == 0);
    n = FnKey_LayerMap(8, '6'); ok("Fn8 6 -> quadm",   n && strcmp(n, "quadm") == 0);
    n = FnKey_LayerMap(8, '7'); ok("Fn8 7 -> disc",    n && strcmp(n, "disc") == 0);
    n = FnKey_LayerMap(8, '8'); ok("Fn8 8 -> xdata",   n && strcmp(n, "xdata") == 0);
    n = FnKey_LayerMap(8, '0'); ok("Fn8 0 -> comma",   n && strcmp(n, "comma") == 0);
    n = FnKey_LayerMap(8, '9'); ok("Fn8 9 -> cre",     n && strcmp(n, "cre") == 0);
    n = FnKey_LayerMap(8, '+'); ok("Fn8 + -> cim",     n && strcmp(n, "cim") == 0);
    n = FnKey_LayerMap(8, '-'); ok("Fn8 - -> cub",     n && strcmp(n, "cub") == 0);
    n = FnKey_LayerMap(8, '*'); ok("Fn8 * -> cubm",    n && strcmp(n, "cubm") == 0);
    n = FnKey_LayerMap(8, '/'); ok("Fn8 / -> cubl",    n && strcmp(n, "cubl") == 0);
    n = FnKey_LayerMap(8, '='); ok("Fn8 = 无映射(取消)", n == NULL);

    ok("层号越界返回 NULL", FnKey_LayerMap(9, '1') == NULL && FnKey_LayerMap(0, '1') == NULL);

    /* 一致性：各层里所有非空映射名都必须能在功能键表里查到 */
    {
        const char *bases = "0123456789+-*/=C";
        int layer, allok = 1;
        for (layer = 1; layer <= 8; layer++)
            for (i = 0; bases[i] != '\0'; i++)
            {
                n = FnKey_LayerMap((uint8_t)layer, bases[i]);
                if (n && !FnKey_Find(n)) allok = 0;   /* 映射到不存在的功能键 */
            }
        ok("所有 Fn 层映射名均可查到", allok);
    }

    /* 文档 7.2 中列出的 {name} 记号都必须能在功能键表里找到 */
    {
        static const char *docTokens[] = {
            "sqrt","sin","cos","tan","asin","acos","atan",
            "log","ln","exp","abs","pi","e","^","%","(",")",".",
            "c","bs","=","m+","m-","mc","mr","ans",
            "hex","dec","oct","bin","frac","abc","dms","data","sclr","xdata",
            "eng","sci","!","dr"
        };
        int allok = 1, j;
        for (j = 0; j < (int)(sizeof(docTokens) / sizeof(docTokens[0])); j++)
            if (!FnKey_Find(docTokens[j])) allok = 0;
        ok("文档 7.2 的 {name} 记号全部可识别", allok);
    }

    /* ---------- 3) FnToken_Feed ---------- */
    FnToken_Reset(&t);
    ok("普通字符 -> FTOK_NONE", FnToken_Feed(&t, 'a') == FTOK_NONE);

    FnToken_Reset(&t);
    { const char *s = "{sqrt}"; r = FTOK_NONE;
      for (i = 0; s[i] != '\0'; i++) r = FnToken_Feed(&t, s[i]);
      ok("{sqrt} 解析为 DONE/sqrt", r == FTOK_DONE && strcmp(t.buf, "sqrt") == 0); }

    FnToken_Reset(&t);
    { const char *s = "{m+}"; r = FTOK_NONE;
      for (i = 0; s[i] != '\0'; i++) r = FnToken_Feed(&t, s[i]);
      ok("{m+} 解析为 DONE/m+", r == FTOK_DONE && strcmp(t.buf, "m+") == 0); }

    FnToken_Reset(&t);
    r = FnToken_Feed(&t, '{');
    r = FnToken_Feed(&t, 's');
    r = FnToken_Feed(&t, '\n');                    /* 未闭合 + 回车 -> 放弃 */
    ok("未闭合记号遇回车 -> NONE 且复位", r == FTOK_NONE && t.in == 0);
    ok("放弃后可重新开始", FnToken_Feed(&t, '{') == FTOK_BUILD);

    FnToken_Reset(&t);
    { int j; FnToken_Feed(&t, '{');
      for (j = 0; j < 20; j++) FnToken_Feed(&t, 'a');   /* 超长内容 */
      r = FnToken_Feed(&t, '}');
      ok("超长记号被截断不越界", r == FTOK_DONE && (int)strlen(t.buf) == FNTOK_MAX - 1); }

    /* ---------- 4) 端到端：带 {name} 的串口串 ---------- */
    printf("---- 端到端({name} 展开后求值) ----\n");

    eval_to("{sqrt}9)",              out); ok("{sqrt}9)      -> 3",        strcmp(out, "3") == 0);
    eval_to("{acos}0{)}",            out); ok("{acos}0)      -> 1.570796", strcmp(out, "1.570796") == 0);
    eval_to("{atan}1{)}",            out); ok("{atan}1)      -> 0.785398", strcmp(out, "0.785398") == 0);
    eval_to("{log}1000{)}",          out); ok("{log}1000)    -> 3",        strcmp(out, "3") == 0);
    eval_to("{ln}{e}{)}",            out); ok("{ln}{e})      -> 1",        strcmp(out, "1") == 0);
    eval_to("{exp}0{)}",             out); ok("{exp}0)       -> 1",        strcmp(out, "1") == 0);
    eval_to("{abs}-5{)}",            out); ok("{abs}-5)      -> 5",        strcmp(out, "5") == 0);
    eval_to("5{!}",                  out); ok("5{!}          -> 120",      strcmp(out, "120") == 0);
    eval_to("10{.}5",                out); ok("10{.}5        -> 10.5",     strcmp(out, "10.5") == 0);
    eval_to("2{^}10",                out); ok("2{^}10        -> 1024",     strcmp(out, "1024") == 0);
    eval_to("{pi}",                  out); ok("{pi}          -> 3.141593", strcmp(out, "3.141593") == 0);
    eval_to("{sin}{pi}/2{)}",        out); ok("{sin}{pi}/2{)} -> 1",      strcmp(out, "1") == 0);
    eval_to("10{dot}5",              out); ok("10{dot}5      -> 10.5",     strcmp(out, "10.5") == 0);
    eval_to("2{+}3",                 out); ok("2{+}3         -> 5",        strcmp(out, "5") == 0);
    eval_to("{sqrt}{sqrt}16{)}{)}",  out); ok("{sqrt}{sqrt}16{)}{)} -> 2", strcmp(out, "2") == 0);
    eval_to("5!",                    out); ok("5!            -> 120",     strcmp(out, "120") == 0);
    eval_to("3!+2",                  out); ok("3!+2          -> 8",       strcmp(out, "8") == 0);
    eval_to("{zzz}1+2",              out); ok("未知记号 {zzz} 被忽略 -> 3", strcmp(out, "3") == 0);

    Calc_VarSet('A', 7.0);                       /* 预设变量 A = 7 */
    eval_to("A+1",                   out); ok("变量 A=7, A+1 -> 8",   strcmp(out, "8") == 0);

    printf("-----------------------------\n%d/%d 通过\n", g_pass, g_total);
    return (g_pass == g_total) ? 0 : 1;
}

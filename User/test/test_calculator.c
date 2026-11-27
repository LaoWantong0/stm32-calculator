/*
 * Calculator.c 的 PC 端单元测试
 * ------------------------------------------------------------------
 * 编译（在工程根目录，或用 run_tests.ps1）：
 *     gcc -std=c99 -Wall -I User/Core -I User/test User/Core/Calculator.c User/test/test_calculator.c -o test.exe -lm
 * 运行：
 *     .\test.exe
 *
 * 原理：Calculator.c 不依赖任何硬件，只用到标准整型与 <math.h>。
 *       用 User/test/stm32f10x.h 桩头替代真实硬件头，即可在 PC 上编译运行。
 * 流程：完全复刻 main.c —— 逐字符 Calc_Input → Calc_Evaluate → Calc_FloatToString，
 *       再与期望字符串比对。
 */
#include <stdio.h>
#include <string.h>
#include "Calculator.h"

/* 复刻 main.c 的处理流程：逐字符喂入表达式，然后求值并格式化 */
static void run_expr(const char *expr, char *out)
{
    int i;
    double result;

    Calc_Reset();                         /* 清空表达式 */
    for (i = 0; expr[i] != '\0'; i++)     /* 逐字符输入 */
    {
        Calc_Input(expr[i]);
    }

    if (Calc_Evaluate(&result))           /* 求值成功 */
    {
        Calc_FloatToString(result, out);  /* 结果转字符串 */
    }
    else
    {
        strcpy(out, "Error");             /* 求值失败显示 Error */
    }
}

int main(void)
{
    /* 用例：表达式 -> 期望输出字符串 */
    struct { const char *expr; const char *expect; } tests[] = {
        /* ---- 基础四则与括号 ---- */
        { "1+2*3",      "7"      },   /* 先乘后加 */
        { "(2+3)*4",    "20"     },   /* 括号 */
        { "10/4",       "2.5"    },   /* 小数去尾零（曾有的 bug） */
        { "2*-3",       "-6"     },   /* 一元负号 */
        { "1/0",        "Error"  },   /* 除零 */
        { "-3+5",       "2"      },   /* 前导负号 */
        { "1+2",        "3"      },   /* 基本加法 */
        { "100-250",    "-150"   },   /* 负结果 */
        { "3.14*2",     "6.28"   },   /* 浮点乘法去尾零 */
        { "0.125",      "0.125"  },   /* 纯小数 */
        { "0.1+0.2",    "0.3"    },   /* 浮点舍入 */
        { "2-2",        "0"      },   /* 结果为零 */
        { "1+2*3-4/2",  "5"      },   /* 混合优先级 */

        /* ---- 科学函数 ---- */
        { "sqrt(9)",     "3"         },   /* 平方根 */
        { "sqrt(16)+1",  "5"         },   /* 函数结果继续参与运算 */
        { "sin(pi/2)",   "1"         },   /* 三角 + pi 常数 */
        { "cos(0)",      "1"         },
        { "tan(0)",      "0"         },
        { "log(1000)",   "3"         },   /* 以 10 为底 */
        { "ln(e)",       "1"         },   /* 自然对数 + e 常数 */
        { "exp(0)",      "1"         },
        { "abs(-5)",     "5"         },
        { "asin(1)",     "1.570796"  },   /* 反三角（弧度） */
        { "acos(0)",     "1.570796"  },   /* 反余弦 */
        { "atan(1)",     "0.785398"  },   /* 反正切 */
        { "sqrt(-1)",    "nan"       },   /* 定义域外 -> nan */
        { "foo(1)",      "Error"     },   /* 未知函数名 */

        /* ---- 幂与优先级 ---- */
        { "2^10",        "1024"      },   /* 幂 */
        { "2^3^2",       "512"       },   /* ^ 右结合：2^(3^2) */
        { "-2^2",        "-4"        },   /* 一元负号优先级低于 ^ */
        { "2^-3",        "0.125"     },   /* 指数可为负 */

        /* ---- 大数格式化（曾因整体放大 1e6 溢出而输出空串） ---- */
        { "2^44",        "17592186044416" },   /* 1.76e13，仍应正常显示 */
        { "2^50",        "inf"            },   /* >=1e15 按既有约定显示 inf */
        { "0.9999999",   "1"              },   /* 六位小数四舍五入后进位 */

        /* ---- 百分号 ---- */
        { "50%",         "0.5"       },   /* % = 除以 100 */
        { "200*10%",     "20"        },   /* 后缀优先级高 */

        /* ---- 常数参与运算 ---- */
        { "3*pi",        "9.424778"  },   /* pi 精度到 6 位小数 */

        /* ---- 阶乘 ! ---- */
        { "5!",          "120"    },   /* 5! = 120 */
        { "0!",          "1"      },   /* 0! = 1 */
        { "3!+2",        "8"      },   /* 阶乘参与运算 */
        { "5!/2",        "60"     },   /* 后缀优先级：先 ! 再 / */
        { "2.5!",        "Error"  },   /* 非整数 -> 语法错误 */
        { "171!",        "Error"  },   /* 超出可算范围 */
    };
    int n = (int)(sizeof(tests) / sizeof(tests[0]));
    int i;
    int pass = 0;
    char out[64];

    printf("==== Calculator 单元测试 ====\n");
    for (i = 0; i < n; i++)
    {
        run_expr(tests[i].expr, out);
        if (strcmp(out, tests[i].expect) == 0)
        {
            printf("[PASS] %-12s = %-10s\n", tests[i].expr, out);
            pass++;
        }
        else
        {
            printf("[FAIL] %-12s = %-10s (期望 %s)\n",
                   tests[i].expr, out, tests[i].expect);
        }
    }

    /* 附加用例 1：连续计算（Ans 复用）—— 1+2=3，再 *2 应为 6 */
    {
        int    ok;
        double r;
        run_expr("1+2", out);                 /* 先算出 3，记录 ans */
        ok = (strcmp(out, "3") == 0) && Calc_HasAns();
        Calc_Reset();                         /* 清空表达式，保留 ans */
        ok = ok && Calc_SeedAns();            /* 用 ans=3 起头 */
        Calc_Input('*'); Calc_Input('2');     /* 补成 "3*2" */
        if (Calc_Evaluate(&r)) { Calc_FloatToString(r, out); }
        else                   { strcpy(out, "Error"); }
        ok = ok && (strcmp(out, "6") == 0);
        printf("[%s] Ans 连续计算    : 1+2=3, *2 -> %s (期望 6)\n", ok ? "PASS" : "FAIL", out);
        if (ok) pass++;
        n++;
    }

    /* 附加用例 2：错误提示能区分“除零” */
    {
        int ok;
        run_expr("1/0", out);                 /* 触发除零 */
        ok = (strcmp(Calc_LastError(), "Divide by zero") == 0);
        printf("[%s] 除零错误提示    : \"%s\" (期望 Divide by zero)\n",
               ok ? "PASS" : "FAIL", Calc_LastError());
        if (ok) pass++;
        n++;
    }

    /* 附加用例 3：错误提示能区分“语法错误”（未知函数） */
    {
        int ok;
        run_expr("foo(1)", out);
        ok = (strcmp(Calc_LastError(), "Syntax error") == 0);
        printf("[%s] 语法错误提示    : \"%s\" (期望 Syntax error)\n",
               ok ? "PASS" : "FAIL", Calc_LastError());
        if (ok) pass++;
        n++;
    }

    /* 附加用例 4：记忆功能 M+ / MR / M- / MC */
    {
        int    ok;
        double ans;
        Calc_MemClear();                       /* 先清记忆 */

        run_expr("5+1", out);                  /* 得到结果 6，并记为 ans */
        ok = (strcmp(out, "6") == 0) && Calc_GetAns(&ans) && (ans == 6.0);
        if (ok) Calc_MemAdd(ans);              /* M+ : 记忆 = 6 */

        run_expr("mr+5", out);                 /* 用 MR 取记忆：6+5 = 11 */
        ok = ok && (strcmp(out, "11") == 0);

        Calc_MemSub(11.0);                     /* M- : 记忆 6 - 11 = -5 */
        ok = ok && (Calc_MemRecall() == -5.0);

        Calc_MemClear();                       /* MC : 记忆清零 */
        ok = ok && (Calc_MemRecall() == 0.0);

        printf("[%s] 记忆 M+/MR/M-/MC: mr+5 -> %s, 校验记忆增减\n",
               ok ? "PASS" : "FAIL", out);
        if (ok) pass++;
        n++;
    }

    /* 附加用例 5：角度单位 DEG/RAD 切换 */
    {
        int ok;
        Calc_ToggleAngle();                    /* RAD -> DEG */
        ok = (Calc_GetAngle() == 1);

        run_expr("sin(30)", out);              /* DEG: sin30 = 0.5 */
        ok = ok && (strcmp(out, "0.5") == 0);

        run_expr("cos(60)", out);              /* DEG: cos60 = 0.5 */
        ok = ok && (strcmp(out, "0.5") == 0);

        run_expr("tan(45)", out);              /* DEG: tan45 = 1 */
        ok = ok && (strcmp(out, "1") == 0);

        run_expr("asin(0.5)", out);            /* DEG: asin0.5 = 30 */
        ok = ok && (strcmp(out, "30") == 0);

        run_expr("acos(0.5)", out);            /* DEG: acos0.5 = 60 */
        ok = ok && (strcmp(out, "60") == 0);

        run_expr("atan(1)", out);              /* DEG: atan1 = 45 */
        ok = ok && (strcmp(out, "45") == 0);

        Calc_ToggleAngle();                    /* DEG -> RAD 复原 */
        ok = ok && (Calc_GetAngle() == 0);

        run_expr("sin(pi/2)", out);            /* RAD: sin(pi/2) = 1 */
        ok = ok && (strcmp(out, "1") == 0);

        printf("[%s] 角度单位 DEG/RAD: sin(30)->%s, asin(0.5)->30, 复原RAD\n",
               ok ? "PASS" : "FAIL", out);
        if (ok) pass++;
        n++;
    }

    /* 附加用例 6：变量存储 A B D F X Y */
    {
        int  ok;
        char v1[64], v2[64];

        run_expr("A+1", out);                  /* 变量默认值为 0 -> 1 */
        ok = (strcmp(out, "1") == 0);

        run_expr("2+3", out);                  /* 得到 5，记为 ans */
        ok = ok && (strcmp(out, "5") == 0);
        ok = ok && Calc_VarStore('A');         /* stoA : A = 5 */
        ok = ok && (Calc_VarGet('A') == 5.0);

        run_expr("A*4", v1);                   /* 5*4 = 20 */
        ok = ok && (strcmp(v1, "20") == 0);

        ok = ok && Calc_VarSet('X', 2.5);      /* 直接设置 X */
        run_expr("X+A", v2);                   /* 2.5 + 5 = 7.5 */
        ok = ok && (strcmp(v2, "7.5") == 0);

        run_expr("a", out);                    /* 小写 a 即变量 A（大小写不敏感） */
        ok = ok && (strcmp(out, "5") == 0);

        ok = ok && !Calc_VarSet('Z', 1.0);     /* 非法变量名 -> 失败 */
        ok = ok && !Calc_VarStore('P');

        printf("[%s] 变量 A/B/D/F/X/Y : A*4 -> %s, X+A -> %s\n",
               ok ? "PASS" : "FAIL", v1, v2);
        if (ok) pass++;
        n++;
    }

    /* 附加用例 7：进制转换 DEC / HEX / OCT / BIN */
    {
        int    ok;
        double ans;
        char   b2[64];

        run_expr("255", out);                  /* 得到结果 255，记为 ans */
        ok = (strcmp(out, "255") == 0) && Calc_GetAns(&ans);

        ok = ok && Calc_ToBase(ans, 2,  b2) && (strcmp(b2, "11111111") == 0);   /* BIN */
        ok = ok && Calc_ToBase(ans, 8,  b2) && (strcmp(b2, "377") == 0);        /* OCT */
        ok = ok && Calc_ToBase(ans, 16, out) && (strcmp(out, "FF") == 0);       /* HEX */
        ok = ok && Calc_ToBase(ans, 10, b2) && (strcmp(b2, "255") == 0);        /* DEC */

        ok = ok && Calc_ToBase(-255.0, 16, b2) && (strcmp(b2, "-FF") == 0);     /* 负数 */
        ok = ok && Calc_ToBase(0.0, 2, b2)     && (strcmp(b2, "0") == 0);       /* 零 */
        ok = ok && !Calc_ToBase(2.5, 16, b2);                                   /* 非整数 -> 失败 */
        ok = ok && !Calc_ToBase(5.0, 3, b2);                                    /* 非法进制 -> 失败 */

        printf("[%s] 进制转换 255 -> %s (HEX)\n", ok ? "PASS" : "FAIL", out);
        if (ok) pass++;
        n++;
    }

    /* 附加用例 8：排列组合 / 数论 gcd lcm nPr nCr */
    {
        int ok;

        run_expr("12gcd8", out);  ok  = (strcmp(out, "4") == 0);         /* 最大公约数 */
        run_expr("4lcm6",  out);  ok  = ok && (strcmp(out, "12") == 0);  /* 最小公倍数 */
        run_expr("5nPr2",  out);  ok  = ok && (strcmp(out, "20") == 0);  /* 排列 */
        run_expr("5nCr2",  out);  ok  = ok && (strcmp(out, "10") == 0);  /* 组合 */
        run_expr("10nCr3", out);  ok  = ok && (strcmp(out, "120") == 0);
        run_expr("2nPr5",  out);  ok  = ok && (strcmp(out, "Error") == 0); /* k>n -> 错误 */

        printf("[%s] 排列组合 5nPr2=20 / 5nCr2=10 / 12gcd8=4\n", ok ? "PASS" : "FAIL");
        if (ok) pass++;
        n++;
    }

    /* 附加用例 9：分数 / 度分秒 */
    {
        int  ok;
        char b2[64];

        ok  = Calc_ToFrac(0.5,  10000, out, 0) && (strcmp(out, "1/2") == 0);    /* 真分数 */
        ok  = ok && Calc_ToFrac(1.5, 10000, out, 0) && (strcmp(out, "3/2") == 0);     /* 假分数 */
        ok  = ok && Calc_ToFrac(1.5, 10000, out, 1) && (strcmp(out, "1 1/2") == 0);   /* 带分数 */
        ok  = ok && Calc_ToFrac(4.0, 10000, out, 0) && (strcmp(out, "4") == 0);       /* 整数 */
        ok  = ok && Calc_ToFrac(-0.25, 10000, out, 0) && (strcmp(out, "-1/4") == 0);  /* 负数 */

        ok  = ok && Calc_ToDms(1.5,  b2) && (strcmp(b2, "1\xC2\xB0" "30'0\"") == 0);
        ok  = ok && Calc_ToDms(12.25, b2) && (strcmp(b2, "12\xC2\xB0" "15'0\"") == 0);
        /* 超过 32 位有符号 long 上限，验证内部使用 long long（ARM 上 long=32 位） */
        ok  = ok && Calc_ToFrac(3000000000.5, 10000, out, 0) &&
              (strcmp(out, "6000000001/2") == 0);
        ok  = ok && Calc_ToDms(3000000000.5, b2) &&
              (strcmp(b2, "3000000000\xC2\xB0" "30'0\"") == 0);

        printf("[%s] 分数 -1/4 / 度分秒 12°15'0\"\n", ok ? "PASS" : "FAIL");
        if (ok) pass++;
        n++;
    }

    /* 附加用例 10：统计与随机数 */
    {
        int    ok;
        double r;

        Calc_StatClear();
        ok = (Calc_StatCount() == 0);

        Calc_StatAdd(2.0);                    /* 2、4、6 */
        Calc_StatAdd(4.0);
        Calc_StatAdd(6.0);
        ok = ok && (Calc_StatCount() == 3);

        run_expr("sum",  out); ok = ok && (strcmp(out, "12") == 0);        /* 2+4+6 */
        run_expr("mean", out); ok = ok && (strcmp(out, "4") == 0);
        run_expr("ssum", out); ok = ok && (strcmp(out, "56") == 0);        /* 4+16+36 */
        run_expr("min",  out); ok = ok && (strcmp(out, "2") == 0);
        run_expr("max",  out); ok = ok && (strcmp(out, "6") == 0);
        run_expr("cnt",  out); ok = ok && (strcmp(out, "3") == 0);
        run_expr("sd",   out); ok = ok && (strcmp(out, "1.632993") == 0);  /* σ = sqrt(8/3) */

        Calc_StatClear();
        ok = ok && (Calc_StatCount() == 0);

        Calc_RandSeed(1u);
        r = Calc_Rand();
        ok = ok && (r >= 0.0 && r < 1.0);
        Calc_RandSeed(1u);
        ok = ok && (Calc_Rand() == r);                 /* 同种子可复现 */
        run_expr("randint(1)", out); ok = ok && (strcmp(out, "0") == 0);
        run_expr("rand*0",     out); ok = ok && (strcmp(out, "0") == 0);   /* rand 可用于表达式 */

        printf("[%s] 统计 sum=12 mean=4 sd=1.632993; 随机可复现\n", ok ? "PASS" : "FAIL");
        if (ok) pass++;
        n++;
    }

    /* 附加用例 11：工程/科学记数法与百分号语义 */
    {
        int  ok;
        char b2[64];

        run_expr("200+10%", out); ok  = (strcmp(out, "220") == 0);          /* 左操作数的百分比 */
        run_expr("200-10%", out); ok  = ok && (strcmp(out, "180") == 0);
        run_expr("200*10%", out); ok  = ok && (strcmp(out, "20") == 0);
        run_expr("50%",     out); ok  = ok && (strcmp(out, "0.5") == 0);

        ok = ok && Calc_ToSci(12345.0,  b2) && (strcmp(b2, "1.2345e4") == 0);
        ok = ok && Calc_ToEng(12345.0,  b2) && (strcmp(b2, "12.345e3") == 0);
        ok = ok && Calc_ToEng(0.001,    b2) && (strcmp(b2, "1e-3") == 0);
        ok = ok && Calc_ToSci(0.0,      b2) && (strcmp(b2, "0") == 0);
        ok = ok && Calc_ToSci(-2500.0,  b2) && (strcmp(b2, "-2.5e3") == 0);

        printf("[%s] 百分号 200+10%%=220; 记数法 12345=12.345e3\n", ok ? "PASS" : "FAIL");
        if (ok) pass++;
        n++;
    }

    /* 附加用例 12：线性拟合与一元二次方程（含逗号多参数解析） */
    {
        int ok;

        /* x^2 - 3x + 2 = 0 -> 根 2 与 1，判别式 1 */
        run_expr("disc(1,-3,2)",  out); ok  = (strcmp(out, "1") == 0);
        run_expr("quad(1,-3,2)",  out); ok  = ok && (strcmp(out, "2") == 0);   /* 较大根 */
        run_expr("quadm(1,-3,2)", out); ok  = ok && (strcmp(out, "1") == 0);   /* 较小根 */
        run_expr("quad(1,2*0+(-3),2)", out); ok = ok && (strcmp(out, "2") == 0); /* 逗号内可含表达式 */

        /* x^2 + 1 = 0 -> 判别式 -4，实根不存在 */
        run_expr("disc(1,0,1)", out);   ok  = ok && (strcmp(out, "-4") == 0);
        run_expr("quad(1,0,1)", out);   ok  = ok && (strcmp(out, "Error") == 0);

        /* a=0 退化为一次方程 2x - 4 = 0 -> 2 */
        run_expr("quad(0,2,-4)", out);  ok  = ok && (strcmp(out, "2") == 0);

        /* 线性拟合 y = 1 + 2x（显式给出 X 列表） */
        Calc_StatClear();
        Calc_StatAddX(1); Calc_StatAddX(2); Calc_StatAddX(3);
        Calc_StatAdd(3);  Calc_StatAdd(5);  Calc_StatAdd(7);
        run_expr("slope",  out); ok = ok && (strcmp(out, "2") == 0);
        run_expr("icpt",   out); ok = ok && (strcmp(out, "1") == 0);
        run_expr("corr",   out); ok = ok && (strcmp(out, "1") == 0);
        run_expr("lin(10)", out); ok = ok && (strcmp(out, "21") == 0);

        /* X 列表为空时用序号 1..n：(1,2)(2,4)(3,6) -> y = 2x */
        Calc_StatClear();
        Calc_StatAdd(2); Calc_StatAdd(4); Calc_StatAdd(6);
        run_expr("slope", out); ok = ok && (strcmp(out, "2") == 0);
        run_expr("icpt",  out); ok = ok && (strcmp(out, "0") == 0);
        run_expr("lin(5)", out); ok = ok && (strcmp(out, "10") == 0);

        Calc_StatClear();

        printf("[%s] 二次方程 quad/quadm/disc; 线性拟合 slope/icpt/corr/lin\n", ok ? "PASS" : "FAIL");
        if (ok) pass++;
        n++;
    }

    /* 附加用例 13：复数根与一元三次方程 */
    {
        int ok;

        /* x^2 + x + 1 = 0 -> D=-3<0 -> quad Error；复根 -0.5 ± i·√3/2 */
        run_expr("quad(1,1,1)", out);  ok  = (strcmp(out, "Error") == 0);
        run_expr("cre(1,1,1)",  out);  ok  = ok && (strcmp(out, "-0.5") == 0);
        run_expr("cim(1,1,1)",  out);  ok  = ok && (strcmp(out, "0.866025") == 0);  /* √3/2 */

        /* D>=0 时 cre=对称轴、cim=0 */
        run_expr("cre(1,-3,2)", out);  ok  = ok && (strcmp(out, "1.5") == 0);
        run_expr("cim(1,-3,2)", out);  ok  = ok && (strcmp(out, "0") == 0);

        /* x^3 - 6x^2 + 11x - 6 = 0 -> 根 1、2、3 */
        run_expr("cub(1,-6,11,-6)",  out); ok = ok && (strcmp(out, "3") == 0);   /* 最大 */
        run_expr("cubm(1,-6,11,-6)", out); ok = ok && (strcmp(out, "2") == 0);   /* 中间 */
        run_expr("cubl(1,-6,11,-6)", out); ok = ok && (strcmp(out, "1") == 0);   /* 最小 */

        /* x^3 + x - 2 = 0 -> 单实根 1（其余为复根） */
        run_expr("cub(1,0,1,-2)",  out); ok = ok && (strcmp(out, "1") == 0);
        run_expr("cubl(1,0,1,-2)", out); ok = ok && (strcmp(out, "nan") == 0);   /* 无第二实根 */

        printf("[%s] 复数根 cre/cim; 三次方程 cub/cubm/cubl\n", ok ? "PASS" : "FAIL");
        if (ok) pass++;
        n++;
    }

    printf("-----------------------------\n%d/%d 通过\n", pass, n);
    return (pass == n) ? 0 : 1;           /* 全部通过返回 0，否则返回 1 */
}

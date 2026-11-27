#include "Calculator.h"   // 本模块头文件
#include <math.h>         // sqrt/sin/cos/tan/log/exp/pow 等科学函数

/*
 * ================== Calculator.c 模块总览 ==================
 * 职责：保存用户输入的表达式，并把中缀表达式求值为 double 结果；
 *       同时提供记忆、变量、角度单位、进制/分数/科学记数法转换、
 *       统计与随机数等计算器常用功能。
 *
 * 设计要点：
 *   1) 表达式以字符串形式缓存在 s_expr[]，Calc_Input 逐字符追加、Calc_Backspace 删除；
 *      求值由 Calc_Evaluate 用“双栈法”（操作数栈 + 运算符栈）完成，不需要动态内存。
 *   2) 函数/运算符统一用单字符编码存于运算符栈（见下方“运算符/函数编码说明”），
 *      多参数函数用 ',' 分隔、由 func_argc 决定参数个数。
 *   3) 显示格式转换（进制/分数/度分秒/科学·工程记数）均为纯函数：输入一个 double、
 *      输出字符串，不改变内部状态。
 *   4) 本文件不含任何硬件依赖，可在 PC 上单独编译测试（见 User/test/）。
 * ==========================================================
 */

#define EXPR_MAX 64       // 表达式缓冲区最大长度（含结束符），可存放最多 63 个字符

#ifndef M_PI
#define M_PI 3.14159265358979323846   // 圆周率
#endif
#ifndef M_E
#define M_E  2.71828182845904523536   // 自然常数 e
#endif

/* 当前表达式缓冲区及有效长度（对外不暴露，模块内私用） */
static char    s_expr[EXPR_MAX];   // 表达式字符串，以 '\0' 结尾
static uint8_t s_len = 0;          // 当前已输入的字符个数

/* 上次求值的结果，用于“连续计算”（按运算符时自动作为新表达式的开头） */
static double  s_ans    = 0.0;     // 上次计算结果
static uint8_t s_hasAns = 0;       // 是否已有可用的上次结果

/* 错误信息：区分“除零”与“语法错误”，供界面显示 */
static uint8_t s_divByZero = 0;    // 本次求值是否因除零失败
static const char *s_errMsg = "";  // 上次求值的错误描述（成功时为空串）

/* 记忆寄存器（M+ / M- / MR / MC） */
static double  s_mem = 0.0;        // 记忆值，默认 0

/* 角度单位：0 = 弧度 RAD（默认），1 = 角度 DEG（影响 sin/cos/tan 与反三角） */
static uint8_t s_angleDeg = 0;

/* 变量存储 A B D F X Y（下标 A=0 B=1 D=2 F=3 X=4 Y=5；E 为常数 e、C 为清零键，故不复用） */
static double  s_vars[6] = { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };

/* 统计数据列表（供 sum/mean/sd/min/max/cnt 与线性拟合使用，最多 64 个） */
#define STAT_MAX 64
static double  s_stat[STAT_MAX];    // Y 数据（主列表）
static uint8_t s_statN = 0;
static double  s_statx[STAT_MAX];   // X 数据（可选，用于线性拟合 A+Bx）
static uint8_t s_statxN = 0;

/* 伪随机数发生器状态（线性同余，参考 glibc） */
static uint32_t s_randState = 12345u;

/*
 * 运算符/函数编码说明（存放在运算符栈 ops[] 中）：
 *   '+' '-' '*' '/' 二元运算符；'^' 幂（右结合）；'~' 一元负号；'(' 左括号；',' 参数分隔
 *   函数用一个小写字母编码：
 *     q=sqrt  s=sin  c=cos  t=tan  l=log10  n=ln  e=exp  a=abs  i=asin  o=acos  x=atan
 *     j=randint  w=lin（线性拟合预测）
 *   三参数函数（用逗号分隔参数）：
 *     h=disc(a,b,c)  k=quad(a,b,c)  v=quadm(a,b,c)  r=cre(a,b,c)  m=cim(a,b,c)
 *   四参数函数（用逗号分隔参数）：
 *     b=cub(a,b,c,d)  d=cubm(a,b,c,d)  f=cubl(a,b,c,d)
 *   双参数函数（中缀二元运算，优先级同乘除）用大写字母编码：
 *     G=gcd  L=lcm  P=nPr(排列)  C=nCr(组合)
 */

/* 函数编码对应的参数个数；0 表示不是函数（运算符/括号） */
static int func_argc(char op)
{
    switch (op)
    {
        case 'h': case 'k': case 'v':            // disc / quad / quadm
        case 'r': case 'm':                      // cre / cim（复数根实部/虚部）
                                  return 3;
        case 'b': case 'd': case 'f':            // cub / cubm / cubl
                                  return 4;
        case 'q': case 's': case 'c': case 't': case 'l': case 'n':
        case 'e': case 'a': case 'i': case 'o': case 'x': case 'j':
        case 'w':                                 return 1;   // 一元函数
        default:                                  return 0;
    }
}

static int is_func_char(char c)
{
    return func_argc(c) != 0;
}

/* 生成 NaN（用 volatile 避免编译期常量折叠报警告） */
static double calc_nan(void)
{
    volatile double z = 0.0;
    return z / z;
}

/* 立方根（支持负数）：cbrt_(x) */
static double cbrt_(double x)
{
    if (x < 0.0) return -pow(-x, 1.0 / 3.0);
    return pow(x, 1.0 / 3.0);
}

/* 把三个数升序排序（NaN 排在最后；用“小于”交换，避免 NaN 比较异常） */
static void sort3(double *a, double *b, double *c)
{
    double t;
    if (*b < *a) { t = *a; *a = *b; *b = t; }
    if (*c < *b) { t = *b; *b = *c; *c = t; }
    if (*b < *a) { t = *a; *a = *b; *b = t; }
}

/* 小写化（用于标识符大小写不敏感匹配） */
static char lower(char c)
{
    return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
}

/* 变量名 -> 下标；非法名返回 -1（单字母，大小写不敏感） */
static int var_index(char c)
{
    switch (lower(c))
    {
        case 'a': return 0;
        case 'b': return 1;
        case 'd': return 2;
        case 'f': return 3;
        case 'x': return 4;
        case 'y': return 5;
        default:  return -1;
    }
}

/* 返回运算符优先级：+ - = 1；* / = 2；一元负号 ~ = 3；幂 ^ = 4 */
static int prec(char op)
{
    switch (op)
    {
        case '+': case '-': return 1;
        case '*': case '/': return 2;
        case '~':           return 3;
        case '^':           return 4;
        case 'G': case 'L':
        case 'P': case 'C': return 2;   // gcd/lcm/nPr/nCr：与乘除同优先级
        default:            return 0;
    }
}

/* 非负整数判定（0 .. 4294967295），成功写入 *u 并返回 1 */
static int as_uint(double v, unsigned long *u)
{
    if (v < 0 || v > 4294967295.0) return 0;
    if ((double)(unsigned long)v != v) return 0;
    *u = (unsigned long)v;
    return 1;
}

/* 最大公约数（欧几里得算法） */
static unsigned long gcd_ul(unsigned long a, unsigned long b)
{
    while (b) { unsigned long t = a % b; a = b; b = t; }
    return a;
}

/* n!（n <= 170，结果仍在 double 范围内） */
static double fact_ul(unsigned long n)
{
    double r = 1.0;
    while (n > 1) { r *= (double)n; n--; }
    return r;
}

/* ===== 统计辅助（内部，供 match_ident 的常量使用） ===== */

/* Σx：Y 列表所有元素之和；空列表返回 0 */
static double stat_sum(void)
{
    double s = 0.0; uint8_t i;                       // 累加器、下标
    for (i = 0; i < s_statN; i++) s += s_stat[i];    // 逐一累加
    return s;
}

/* Σx²：Y 列表所有元素的平方和 */
static double stat_sumsq(void)
{
    double s = 0.0; uint8_t i;
    for (i = 0; i < s_statN; i++) s += s_stat[i] * s_stat[i];   // 累加平方
    return s;
}

/* 平均值 Σx/n；空列表返回 0 */
static double stat_mean(void)
{
    return s_statN ? stat_sum() / (double)s_statN : 0.0;
}

/* 总体标准差 sqrt(Σ(x-μ)²/n)；空列表返回 0 */
static double stat_sd(void)                 // 总体标准差
{
    double m, acc = 0.0;
    uint8_t i;
    if (s_statN == 0) return 0.0;            // 无数据
    m = stat_sum() / (double)s_statN;        // 均值 μ
    for (i = 0; i < s_statN; i++) { double d = s_stat[i] - m; acc += d * d; }   // 累加偏差平方
    return sqrt(acc / (double)s_statN);      // 开方得标准差
}

/* 最小值；空列表返回 0 */
static double stat_min(void)
{
    double m; uint8_t i;
    if (s_statN == 0) return 0.0;            // 无数据
    m = s_stat[0];                           // 以首元素为初始最小
    for (i = 1; i < s_statN; i++) if (s_stat[i] < m) m = s_stat[i];   // 线性扫描
    return m;
}

/* 最大值；空列表返回 0 */
static double stat_max(void)
{
    double m; uint8_t i;
    if (s_statN == 0) return 0.0;            // 无数据
    m = s_stat[0];                           // 以首元素为初始最大
    for (i = 1; i < s_statN; i++) if (s_stat[i] > m) m = s_stat[i];   // 线性扫描
    return m;
}

/*
 * stat_fit：线性最小二乘拟合 y = A + B*x。
 *   X 取 s_statx[]；若 X 列表为空则用序号 1..n 作为 x。
 *   成功写入 *B（斜率）、*A（截距）、*R（相关系数）并返回 1；数据不足/退化返回 0。
 */
static int stat_fit(double *B, double *A, double *R)
{
    uint8_t i;
    double sx = 0, sy = 0, sxx = 0, sxy = 0, syy = 0, dx, dy, den;   // Σx Σy Σx² Σxy Σy² 及各中间量
    double n = (double)s_statN;                    // 数据点个数

    for (i = 0; i < s_statN; i++)
    {
        double x = (s_statxN > i) ? s_statx[i] : (double)(i + 1);   // X：有则用 X 列表，否则用序号 1..n
        double y = s_stat[i];                                        // Y 数据
        sx += x; sy += y; sxx += x * x; sxy += x * y; syy += y * y;  // 累加各阶统计量
    }
    den = n * sxx - sx * sx;                       // 分母 n·Σx²-(Σx)²
    if (s_statN < 2 || den == 0.0) return 0;       // 点数不足或所有 x 相同（退化）
    *B = (n * sxy - sx * sy) / den;                // 斜率 B
    *A = (sy - *B * sx) / n;                       // 截距 A = (Σy - B·Σx)/n
    dx = den;                       // n*Σx² - (Σx)²
    dy = n * syy - sy * sy;         // n*Σy² - (Σy)²
    *R = (dx * dy > 0.0) ? (n * sxy - sx * sy) / sqrt(dx * dy) : 0.0;   // 相关系数 r
    return 1;
}

/*
 * apply_op：弹栈执行一次运算，把结果压回操作数栈。
 *   - 一元函数编码：对一个操作数求函数值
 *   - 三参数函数编码（disc/quad/quadm）：弹出三个操作数
 *   - '~'：一元负号
 *   - 其它：二元运算符 + - * / ^
 * 成功返回 1；栈内元素不足、除零、非法运算符返回 0。
 */
static int apply_op(double *v, int *vt, char op)
{
    double a, b, r;

    if (func_argc(op) == 1)                     // 一元函数
    {
        if (*vt < 0) return 0;                  // 没有操作数
        a = v[*vt];
        switch (op)
        {
            case 'q': r = sqrt(a);  break;      // 平方根
            case 's': r = sin(s_angleDeg ? a * (M_PI / 180.0) : a); break;  // 正弦（随角度单位）
            case 'c': r = cos(s_angleDeg ? a * (M_PI / 180.0) : a); break;  // 余弦（随角度单位）
            case 't': r = tan(s_angleDeg ? a * (M_PI / 180.0) : a); break;  // 正切（随角度单位）
            case 'l': r = log10(a); break;      // 常用对数
            case 'n': r = log(a);   break;      // 自然对数
            case 'e': r = exp(a);   break;      // e 的幂
            case 'a': r = fabs(a);  break;      // 绝对值
            case 'i': r = asin(a) * (s_angleDeg ? (180.0 / M_PI) : 1.0); break;  // 反正弦
            case 'o': r = acos(a) * (s_angleDeg ? (180.0 / M_PI) : 1.0); break;  // 反余弦
            case 'x': r = atan(a) * (s_angleDeg ? (180.0 / M_PI) : 1.0); break;  // 反正切
            case 'j':                                                             // randint(n): [0,n) 内整数
                if (!(a >= 1.0)) return 0;
                r = floor(Calc_Rand() * a);
                break;
            case 'w':                                                             // lin(x): 线性拟合预测 A+B*x
            {
                double B, A, R;
                if (!stat_fit(&B, &A, &R)) return 0;
                r = A + B * a;
                break;
            }
            default:  return 0;
        }
        v[*vt] = r;                             // 结果写回栈顶
        return 1;
    }

    if (func_argc(op) == 3)                     // 三参数函数：disc / quad / quadm / cre / cim
    {
        double A, B, C, D;
        if (*vt < 2) return 0;
        C = v[(*vt)--];                         // 第三个参数
        B = v[(*vt)--];                         // 第二个参数
        A = v[(*vt)--];                         // 第一个参数
        D = B * B - 4.0 * A * C;                // 判别式
        if (op == 'h') { r = D; }               // disc：返回判别式
        else if (op == 'r')                     // cre：两根的实部 = -b/(2a)
        {
            if (A == 0.0) { if (B == 0.0) return 0; r = -C / B; }
            else r = -B / (2.0 * A);
        }
        else if (op == 'm')                     // cim：共轭虚部 = sqrt(-D)/(2a)（D>=0 时为 0）
        {
            if (A == 0.0) r = 0.0;
            else r = (D < 0.0) ? sqrt(-D) / (2.0 * A) : 0.0;
        }
        else if (A == 0.0)                      // 退化为一次方程 bx + c = 0
        {
            if (B == 0.0) return 0;
            r = -C / B;
        }
        else if (D < 0.0) { return 0; }         // 无实根 -> 用 cre/cim 求复数根
        else
        {
            double sd = sqrt(D);
            r = (op == 'k') ? (-B + sd) / (2.0 * A) : (-B - sd) / (2.0 * A);
        }
        v[++(*vt)] = r;
        return 1;
    }

    if (func_argc(op) == 4)                     // 四参数函数：一元三次方程 cub/cubm/cubl
    {
        double A, B, C, D, Bn, Cn, Dn, p, q, disc;
        double lo, mid, hi;
        if (*vt < 3) return 0;
        D = v[(*vt)--]; C = v[(*vt)--]; B = v[(*vt)--]; A = v[(*vt)--];
        if (A == 0.0) return 0;                 // 不是三次方程
        Bn = B / A; Cn = C / A; Dn = D / A;     // 首项归一
        p = Cn - Bn * Bn / 3.0;                 // 降次后 t^3 + p t + q = 0
        q = 2.0 * Bn * Bn * Bn / 27.0 - Bn * Cn / 3.0 + Dn;
        disc = q * q / 4.0 + p * p * p / 27.0;  // 判别式
        if (disc > 0.0)                         // 一个实根 + 两个共轭复根
        {
            double sq = sqrt(disc);
            double root = cbrt_(-q / 2.0 + sq) + cbrt_(-q / 2.0 - sq) - Bn / 3.0;
            r = (op == 'b') ? root : calc_nan();    // 只存在“最大实根”
            v[++(*vt)] = r;
            return 1;
        }
        if (disc == 0.0)                        // 重根：单根 2u 与二重根 -u
        {
            double u = cbrt_(-q / 2.0);
            lo = mid = -u - Bn / 3.0;
            hi = 2.0 * u - Bn / 3.0;
        }
        else                                    // 三个不同实根（三角函数解法）
        {
            double amp = 2.0 * sqrt(-p / 3.0);              // 振幅 2√(-p/3)
            double R   = -q / (2.0 * pow(-p / 3.0, 1.5));   // cos(3θ) 的入参
            double th;                                      // θ
            if (R >  1.0) R =  1.0;                         // 数值误差封顶，避免 acos 域外
            if (R < -1.0) R = -1.0;                         // 数值误差封底
            th = acos(R) / 3.0;                             // θ = acos(R)/3
            lo  = amp * cos(th)                     - Bn / 3.0;   // 三根（未排序）
            mid = amp * cos(th - 2.0 * M_PI / 3.0)  - Bn / 3.0;   // 相位相差 120°
            hi  = amp * cos(th - 4.0 * M_PI / 3.0)  - Bn / 3.0;   // 相位相差 240°
        }
        sort3(&lo, &mid, &hi);                  // 升序：lo<=mid<=hi
        r = (op == 'b') ? hi : (op == 'd') ? mid : lo;  // cub=最大根, cubm=中间, cubl=最小
        v[++(*vt)] = r;
        return 1;
    }

    if (op == '~')                              // 一元负号
    {
        if (*vt < 0) return 0;
        v[*vt] = -v[*vt];
        return 1;
    }

    if (*vt < 1) return 0;                       // 二元运算需要两个操作数
    b = v[(*vt)--];                              // 右操作数
    a = v[(*vt)--];                              // 左操作数
    switch (op)
    {
        case '+': r = a + b; break;
        case '-': r = a - b; break;
        case '*': r = a * b; break;
        case '/':
            if (b == 0.0) { s_divByZero = 1; return 0; }   // 除零
            r = a / b;
            break;
        case '^': r = pow(a, b); break;          // 幂
        case 'G':                                 // gcd(a, b)：最大公约数
        {
            unsigned long x, y;
            if (!as_uint(a, &x) || !as_uint(b, &y)) return 0;
            r = (double)gcd_ul(x, y);
            break;
        }
        case 'L':                                 // lcm(a, b)：最小公倍数
        {
            unsigned long x, y, g;
            if (!as_uint(a, &x) || !as_uint(b, &y)) return 0;
            if (x == 0 || y == 0) { r = 0.0; break; }
            g = gcd_ul(x, y);
            r = (double)(x / g) * (double)y;
            break;
        }
        case 'P':                                 // nPr = n!/(n-r)!
        {
            unsigned long n, k;
            if (!as_uint(a, &n) || !as_uint(b, &k) || n > 170 || k > n) return 0;
            r = fact_ul(n) / fact_ul(n - k);
            break;
        }
        case 'C':                                 // nCr = n!/(k!(n-k)!)
        {
            unsigned long n, k;
            if (!as_uint(a, &n) || !as_uint(b, &k) || n > 170 || k > n) return 0;
            r = fact_ul(n) / (fact_ul(k) * fact_ul(n - k));
            break;
        }
        default:  return 0;
    }
    v[++(*vt)] = r;                              // 结果压回栈
    return 1;
}

/* 判断标识符 id 是否等于关键字 kw（大小写不敏感，kw 为小写） */
static int id_eq(const char *id, const char *kw)
{
    int i = 0;
    while (kw[i] != '\0')
    {
        if (lower(id[i]) != kw[i]) return 0;
        i++;
    }
    return id[i] == '\0';
}

/*
 * match_ident：匹配标识符。
 *   常量 -> 返回 1 并把数值写入 *val
 *   函数 -> 返回 2 并把函数编码写入 *code
 *   二元运算符 -> 返回 3 并把编码写入 *code（gcd/lcm/nPr/nCr）
 *   未知 -> 返回 0
 */
static int match_ident(const char *id, double *val, char *code)
{
    if (id_eq(id, "pi"))  { *val = M_PI;  return 1; }   // 圆周率
    if (id_eq(id, "e"))   { *val = M_E;   return 1; }   // 自然常数
    if (id_eq(id, "mr"))  { *val = s_mem; return 1; }   // 记忆值

    if (id_eq(id, "rand")) { *val = Calc_Rand();  return 1; }   // 随机数 [0,1)
    if (id_eq(id, "sum"))  { *val = stat_sum();   return 1; }   // 统计：Σx
    if (id_eq(id, "ssum")) { *val = stat_sumsq(); return 1; }   // 统计：Σx²
    if (id_eq(id, "mean")) { *val = stat_mean();  return 1; }   // 统计：平均
    if (id_eq(id, "sd"))   { *val = stat_sd();    return 1; }   // 统计：标准差（总体）
    if (id_eq(id, "min"))  { *val = stat_min();   return 1; }   // 统计：最小值
    if (id_eq(id, "max"))  { *val = stat_max();   return 1; }   // 统计：最大值
    if (id_eq(id, "cnt"))  { *val = (double)s_statN; return 1; } // 统计：数据个数

    /* 线性拟合 y = A + B*x（基于统计列表；X 为空则用序号） */
    if (id_eq(id, "slope")) { double B, A, R; *val = stat_fit(&B, &A, &R) ? B : calc_nan(); return 1; }
    if (id_eq(id, "icpt"))  { double B, A, R; *val = stat_fit(&B, &A, &R) ? A : calc_nan(); return 1; }
    if (id_eq(id, "corr"))  { double B, A, R; *val = stat_fit(&B, &A, &R) ? R : calc_nan(); return 1; }

    if (id_eq(id, "gcd")) { *code = 'G'; return 3; }    // 最大公约数
    if (id_eq(id, "lcm")) { *code = 'L'; return 3; }    // 最小公倍数
    if (id_eq(id, "npr")) { *code = 'P'; return 3; }    // 排列 nPr
    if (id_eq(id, "ncr")) { *code = 'C'; return 3; }    // 组合 nCr

    if (id[1] == '\0')                                  // 单字母：变量 A B D F X Y
    {
        int vi = var_index(id[0]);
        if (vi >= 0) { *val = s_vars[vi]; return 1; }
    }

    if (id_eq(id, "sqrt")) { *code = 'q'; return 2; }
    if (id_eq(id, "sin"))  { *code = 's'; return 2; }
    if (id_eq(id, "cos"))  { *code = 'c'; return 2; }
    if (id_eq(id, "tan"))  { *code = 't'; return 2; }
    if (id_eq(id, "log"))  { *code = 'l'; return 2; }   // 以 10 为底
    if (id_eq(id, "ln"))   { *code = 'n'; return 2; }   // 以 e 为底
    if (id_eq(id, "exp"))  { *code = 'e'; return 2; }
    if (id_eq(id, "abs"))  { *code = 'a'; return 2; }
    if (id_eq(id, "asin")) { *code = 'i'; return 2; }
    if (id_eq(id, "acos")) { *code = 'o'; return 2; }
    if (id_eq(id, "atan")) { *code = 'x'; return 2; }
    if (id_eq(id, "randint")) { *code = 'j'; return 2; }   // 随机整数 randint(n)
    if (id_eq(id, "lin"))   { *code = 'w'; return 2; }      // 线性拟合预测 lin(x)
    if (id_eq(id, "disc"))  { *code = 'h'; return 2; }      // 判别式 disc(a,b,c)
    if (id_eq(id, "quad"))  { *code = 'k'; return 2; }      // 一元二次方程较大根 quad(a,b,c)
    if (id_eq(id, "quadm")) { *code = 'v'; return 2; }      // 一元二次方程较小根 quadm(a,b,c)
    if (id_eq(id, "cre"))   { *code = 'r'; return 2; }      // 复根实部 cre(a,b,c)
    if (id_eq(id, "cim"))   { *code = 'm'; return 2; }      // 复根虚部 cim(a,b,c)
    if (id_eq(id, "cub"))   { *code = 'b'; return 2; }      // 三次方程最大实根 cub(a,b,c,d)
    if (id_eq(id, "cubm"))  { *code = 'd'; return 2; }      // 三次方程中间实根 cubm(a,b,c,d)
    if (id_eq(id, "cubl"))  { *code = 'f'; return 2; }      // 三次方程最小实根 cubl(a,b,c,d)
    return 0;
}

/* 清空表达式 */
void Calc_Reset(void)
{
    s_len     = 0;      // 长度归零
    s_expr[0] = '\0';   // 首字符置结束符，表示空串
}

/* 追加字符到表达式，返回是否成功 */
uint8_t Calc_Input(char c)
{
    if (s_len >= EXPR_MAX - 1) return 0;   // 缓冲区已满，拒绝追加

    /* 接受：数字、小数点、运算符(含 ^)、括号、分隔符逗号、百分号、字母（函数名/常数） */
    if (!((c >= '0' && c <= '9') || c == '.' || c == '+' || c == '-' || c == '*' ||
          c == '/' || c == '^' || c == '(' || c == ')' || c == ',' || c == '%' ||
          c == '!' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')))
    {
        return 0;   // 非法字符
    }

    s_expr[s_len++] = c;    // 写入字符并增加长度
    s_expr[s_len]   = '\0'; // 保持字符串结束符
    return 1;               // 追加成功
}

/* 删除最后一个字符 */
void Calc_Backspace(void)
{
    if (s_len > 0)          // 非空才可删除
    {
        s_len--;            // 长度减一
        s_expr[s_len] = '\0';// 覆盖为结束符
    }
}

/* 返回表达式字符串指针 */
const char *Calc_GetExpr(void)
{
    return s_expr;
}

/*
 * Calc_Evaluate：使用“双栈法”（操作数栈 + 运算符栈）求中缀表达式的值。
 * 相比基础版新增：
 *   - 科学函数（读到标识符后，其右括号闭合时对栈顶值求函数）
 *   - 常数 pi / e、记忆值 mr
 *   - 幂运算 ^（右结合，优先级最高）
 *   - 一元负号 '~'（优先级低于 ^，故 -2^2 = -4）
 *   - 百分号 %（后缀，等价于除以 100）
 * 成功返回 1 并输出结果；任何语法错误、除零、结果非唯一都返回 0。
 */
uint8_t Calc_Evaluate(double *result)
{
    double  values[EXPR_MAX];   // 操作数栈
    char    ops[EXPR_MAX];      // 运算符/函数栈
    int     vtop = -1;          // 操作数栈顶索引
    int     otop = -1;          // 运算符栈顶索引
    int     i    = 0;           // 扫描下标
    int     expectOperand = 1;  // 是否正期待一个操作数
    uint8_t err  = 0;           // 错误标志

    s_divByZero = 0;            // 清除除零标记

    while (s_expr[i] != '\0')
    {
        char c = s_expr[i];

        if (c == ' ')                            // 跳过空格
        {
            i++;
        }
        else if (c == '(')                       // 左括号
        {
            ops[++otop]   = '(';
            expectOperand = 1;
            i++;
        }
        else if (c == ')')                       // 右括号：结算到左括号
        {
            while (otop >= 0 && ops[otop] != '(' && !is_func_char(ops[otop]))
            {
                if (!apply_op(values, &vtop, ops[otop--])) { err = 1; break; }
            }
            if (err || otop < 0) { err = 1; break; }    // 括号不匹配
            otop--;                                     // 弹出 '('
            if (otop >= 0 && is_func_char(ops[otop]))   // 若 '(' 下方是函数，则对其参数求值
            {
                if (!apply_op(values, &vtop, ops[otop--])) { err = 1; break; }
            }
            expectOperand = 0;
            i++;
        }
        else if (c == ',')                       // 参数分隔（仅用于多参数函数）
        {
            while (otop >= 0 && ops[otop] != '(' && !is_func_char(ops[otop]))
            {
                if (!apply_op(values, &vtop, ops[otop--])) { err = 1; break; }
            }
            if (err || otop < 0) { err = 1; break; }    // 逗号必须位于某函数括号内
            expectOperand = 1;                          // 逗号后期待下一个操作数
            i++;
        }
        else if ((c >= '0' && c <= '9') || c == '.')    // 数字或小数点
        {
            double num = 0.0, frac = 0.1;               // 数值、小数位权（0.1,0.01,...）
            int    hasDot = 0;                          // 是否已遇到小数点

            while ((s_expr[i] >= '0' && s_expr[i] <= '9') || s_expr[i] == '.')
            {
                if (s_expr[i] == '.')
                {
                    if (hasDot) { err = 1; break; }      // 第二个小数点，非法
                    hasDot = 1;                          // 标记已见小数点
                }
                else if (!hasDot) num = num * 10.0 + (s_expr[i] - '0');   // 整数部分：左移一位加新数字
                else { num += (s_expr[i] - '0') * frac; frac *= 0.1; }    // 小数部分：按位权累加
                i++;
            }
            if (err) break;
            values[++vtop] = num;                        // 完整数字压入操作数栈
            expectOperand  = 0;                          // 已取得操作数
        }
        else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))   // 标识符
        {
            char idbuf[16];
            int  k = 0;
            double cval;
            char   code;
            int    m;

            while ((s_expr[i] >= 'a' && s_expr[i] <= 'z') ||
                   (s_expr[i] >= 'A' && s_expr[i] <= 'Z'))
            {
                if (k < 15) idbuf[k++] = s_expr[i];     // 收集字母（限长防溢出）
                i++;
            }
            idbuf[k] = '\0';                            // 标识符结束

            m = match_ident(idbuf, &cval, &code);       // 识别常量/函数/二元运算符
            if (m == 1) { values[++vtop] = cval; expectOperand = 0; }   // 常数：直接压栈
            else if (m == 2) { ops[++otop] = code; expectOperand = 1; } // 函数（等待其后括号）
            else if (m == 3)                                            // 二元运算符 gcd/lcm/nPr/nCr
            {
                if (expectOperand) { err = 1; break; }                  // 左侧缺少操作数
                while (otop >= 0 && ops[otop] != '(' && !is_func_char(ops[otop]) &&
                       (prec(ops[otop]) >= prec(code)))                 // 优先级 >= 的先结算
                {
                    if (!apply_op(values, &vtop, ops[otop--])) { err = 1; break; }
                }
                if (err) break;
                ops[++otop]   = code;
                expectOperand = 1;
            }
            else { err = 1; break; }                                    // 未知标识符
        }
        else if (c == '%')                       // 百分号（后缀）：B/100；紧跟 + - 时取左操作数的百分比
        {
            if (expectOperand || vtop < 0) { err = 1; break; }
            if (otop >= 0 && vtop >= 1 && (ops[otop] == '+' || ops[otop] == '-'))
                values[vtop] = values[vtop - 1] * values[vtop] / 100.0;  // A + B% = A + A*B/100
            else
                values[vtop] /= 100.0;                                   // 其余：B/100
            i++;
        }
        else if (c == '!')                       // 阶乘：后缀，作用于栈顶（要求 0..170 的整数）
        {
            double x, f = 1.0;
            long   k;
            if (expectOperand || vtop < 0) { err = 1; break; }
            x = values[vtop];
            if (x < 0.0 || x > 170.0 || (double)(long)x != x) { err = 1; break; }
            for (k = 2; k <= (long)x; k++) f *= (double)k;
            values[vtop] = f;
            i++;
        }
        else if (c == '+' || c == '-' || c == '*' || c == '/' || c == '^')
        {
            if (expectOperand)                   // 期待操作数：此处 +/- 为一元符号
            {
                if (c == '-') { ops[++otop] = '~'; i++; }   // 一元负号入栈
                else if (c == '+') { i++; }                 // 一元正号忽略
                else { err = 1; break; }                    // 其它运算符位置非法
            }
            else                                 // 二元运算符
            {
                while (otop >= 0 && ops[otop] != '(' && !is_func_char(ops[otop]) &&
                       ((c == '^') ? (prec(ops[otop]) > prec(c))    // ^ 右结合
                                   : (prec(ops[otop]) >= prec(c))))
                {
                    if (!apply_op(values, &vtop, ops[otop--])) { err = 1; break; }
                }
                if (err) break;
                ops[++otop]   = c;
                expectOperand = 1;
                i++;
            }
        }
        else                                     // 无法识别的字符
        {
            err = 1;
            break;
        }
    }

    if (!err)                                    // 结算栈中剩余运算符
    {
        while (otop >= 0)
        {
            if (ops[otop] == '(' || is_func_char(ops[otop])) { err = 1; break; }  // 未闭合
            if (!apply_op(values, &vtop, ops[otop--])) { err = 1; break; }
        }
    }

    if (err || vtop != 0)                        // 出错或表达式不完整
    {
        s_errMsg = s_divByZero ? "Divide by zero" : "Syntax error";
        return 0;
    }

    *result  = values[vtop];                     // 输出结果
    s_ans    = values[vtop];                     // 记录“上次结果”
    s_hasAns = 1;
    s_errMsg = "";
    return 1;
}

/*
 * Calc_FloatToString：把浮点数转成字符串输出。
 * 规则：最多保留 6 位小数，四舍五入，去掉末尾多余的 0。
 * 特殊情况：NaN 输出 "nan"，过大或无穷输出 "inf"。
 */
void Calc_FloatToString(double value, char *out)
{
    int       p = 0;          // 输出缓冲区下标
    int       i;              // 循环变量
    int       ip = 0;         // 整数部分数字个数
    int       fp = 0;         // 小数部分数字个数
    char      ibuf[24];       // 整数部分临时缓冲（逆序存放）
    char      fbuf[8];        // 小数部分临时缓冲（逆序存放）
    long long intpart = 0;    // 整数部分
    long long fracInt = 0;    // 小数部分（放大 1e6 后的整数）
    int       hasFrac = 0;    // 是否有小数部分

    if (value != value)       // NaN 判断：NaN 不等于自身
    {
        out[0] = 'n'; out[1] = 'a'; out[2] = 'n'; out[3] = '\0';
        return;
    }

    if (value < 0)            // 处理负号（也涵盖 -inf）
    {
        out[p++] = '-';
        value = -value;
    }

    if (value >= 1e15)        // 数值过大（或正无穷）
    {
        out[p++] = 'i'; out[p++] = 'n'; out[p++] = 'f'; out[p] = '\0';
        return;
    }

    {
        /* 整数与小数分开取整：value 可到 1e15，若整体放大 1e6 会超过
         * 64 位整数上限（约 9.2e18），导致大数输出为空/乱码。 */
        intpart = (long long)value;                                  // 整数部分（<1e15，安全）
        fracInt = (long long)((value - (double)intpart) * 1000000.0 + 0.5);  // 小数部分四舍五入
        if (fracInt >= 1000000)                                      // 小数进位（如 0.9999999）
        {
            fracInt -= 1000000;
            intpart += 1;
        }
        hasFrac = 1;
    }

    if (intpart == 0) ibuf[ip++] = '0';
    while (intpart > 0)
    {
        ibuf[ip++] = (char)('0' + (intpart % 10));
        intpart /= 10;
    }
    while (ip > 0) out[p++] = ibuf[--ip];

    if (hasFrac && fracInt > 0)
    {
        int start = 0;                         // 小数中第一个有效（非零）位
        for (i = 0; i < 6; i++)                // 逐位取出 6 位小数（低位先进数组）
        {
            fbuf[fp++] = (char)('0' + (fracInt % 10));
            fracInt /= 10;
        }
        /* fbuf 低位在前，故小数末尾的 0 位于数组开头，需从前往后跳过 */
        while (start < fp && fbuf[start] == '0') start++;
        if (start < fp)
        {
            out[p++] = '.';
            for (i = fp - 1; i >= start; i--) out[p++] = fbuf[i];
        }
    }

    out[p] = '\0';
}

/* 是否存在可复用的上次结果 */
uint8_t Calc_HasAns(void)
{
    return s_hasAns;
}

/* 取出上次结果；成功返回 1 */
uint8_t Calc_GetAns(double *out)
{
    if (!s_hasAns) return 0;
    *out = s_ans;
    return 1;
}

/*
 * Calc_SeedAns：把上次结果作为新表达式的开头，实现“连续计算”。
 * 仅当结果能由普通字符表示（数字/负号/小数点）时才成功；nan/inf 返回 0。
 */
uint8_t Calc_SeedAns(void)
{
    char buf[64];
    int  i;

    if (!s_hasAns) return 0;

    Calc_FloatToString(s_ans, buf);

    for (i = 0; buf[i] != '\0'; i++)
    {
        char c = buf[i];
        if (!((c >= '0' && c <= '9') || c == '.' || c == '-')) return 0;   // nan/inf 不延续
    }
    for (i = 0; buf[i] != '\0'; i++) Calc_Input(buf[i]);
    return 1;
}

/* 返回上次求值的错误描述；成功时为空串 */
const char *Calc_LastError(void)
{
    return s_errMsg;
}

/* ===== 记忆功能：M+ / M- / MR / MC ===== */

void Calc_MemClear(void)          { s_mem = 0.0; }        // MC：清零
void Calc_MemAdd(double v)        { s_mem += v; }         // M+：加上一个值
void Calc_MemSub(double v)        { s_mem -= v; }         // M-：减去一个值
double Calc_MemRecall(void)       { return s_mem; }       // MR：读取记忆值

/* ===== 角度单位：DEG / RAD ===== */

uint8_t Calc_GetAngle(void)       { return s_angleDeg; }                       // 当前单位
uint8_t Calc_ToggleAngle(void)    { s_angleDeg = (uint8_t)(s_angleDeg ? 0 : 1); return s_angleDeg; }

/* ===== 变量存储 A B D F X Y ===== */

double Calc_VarGet(char name)
{
    int vi = var_index(name);
    return (vi >= 0) ? s_vars[vi] : 0.0;
}

uint8_t Calc_VarSet(char name, double v)
{
    int vi = var_index(name);
    if (vi < 0) return 0;                  // 非法变量名
    s_vars[vi] = v;
    return 1;
}

uint8_t Calc_VarStore(char name)
{
    if (!s_hasAns) return 0;               // 还没有可存的结果
    return Calc_VarSet(name, s_ans);
}

/* ===== 进制转换（DEC / HEX / OCT / BIN） ===== */

/* 数字 -> 单字符（0-9 A-F） */
static char base_digit(unsigned long d)
{
    return (d < 10) ? (char)('0' + d) : (char)('A' + (d - 10));
}

/*
 * Calc_ToBase：把整数 v 转换为 base（2/8/10/16）进制字符串写入 out。
 * 仅支持 32 位无符号范围内的整数（-4294967295 .. 4294967295），负号原样输出。
 * 成功返回 1；base 非法、非整数或超范围返回 0。
 */
uint8_t Calc_ToBase(double v, uint8_t base, char *out)
{
    char          tmp[40];
    int           p = 0, i, neg = 0;
    unsigned long u;
    double        av;

    if (base != 2 && base != 8 && base != 10 && base != 16) return 0;   // 仅支持 2/8/10/16
    if (v != v) return 0;                                               // NaN
    if (v < 0) { neg = 1; av = -v; } else av = v;
    if (av > 4294967295.0) return 0;                                    // 超出 32 位无符号
    if ((double)(unsigned long)av != av) return 0;                     // 非整数
    u = (unsigned long)av;

    if (u == 0) { out[0] = '0'; out[1] = '\0'; return 1; }
    while (u > 0) { tmp[p++] = base_digit(u % base); u /= base; }       // 低位在前

    i = 0;
    if (neg) out[i++] = '-';                                            // 负号
    while (p > 0) out[i++] = tmp[--p];                                 // 逆序输出
    out[i] = '\0';
    return 1;
}

/* ===== 分数 / 度分秒 ===== */

/* 把非负整数 v 追加到 out（从位置 p 起），返回新的写入位置（并补 '\0'） */
static int append_long(char *out, int p, long long v)
{
    char tmp[24];
    int  i;
    Calc_FloatToString((double)v, tmp);
    for (i = 0; tmp[i] != '\0'; i++) out[p++] = tmp[i];
    out[p] = '\0';
    return p;
}

/*
 * to_exp_notation：科学/工程记数法的公共实现。
 *   eng=0：科学记数，尾数 [1,10)，如 12345 -> "1.2345e4"
 *   eng=1：工程记数，指数取 3 的倍数、尾数 [1,1000)，如 12345 -> "12.345e3"
 * 0 直接输出 "0"；NaN/过大返回 0。
 */
static uint8_t to_exp_notation(double v, char *out, uint8_t eng)
{
    int    neg = 0, p = 0, e, expo, q, i;
    double a;
    char   m[32];

    if (v != v || v > 1e308 || v < -1e308) return 0;      // NaN / inf
    if (v == 0.0) { out[0] = '0'; out[1] = '\0'; return 1; }
    if (v < 0) { neg = 1; v = -v; }

    e = (int)floor(log10(v));
    if (eng)
    {
        q = e / 3;                                        // 向下取到 3 的倍数
        if (e < 0 && (e % 3) != 0) q--;
        expo = q * 3;
    }
    else expo = e;

    a = v / pow(10.0, (double)expo);
    while (a >= (eng ? 1000.0 : 10.0)) { a /= 10.0; expo++; }   // 浮点误差修正
    while (a < 1.0) { a *= 10.0; expo--; }

    Calc_FloatToString(a, m);
    if (neg) out[p++] = '-';
    for (i = 0; m[i] != '\0'; i++) out[p++] = m[i];
    out[p++] = 'e';
    if (expo < 0) { out[p++] = '-'; expo = -expo; }
    append_long(out, p, (long)expo);
    return 1;
}

uint8_t Calc_ToSci(double v, char *out) { return to_exp_notation(v, out, 0); }
uint8_t Calc_ToEng(double v, char *out) { return to_exp_notation(v, out, 1); }

/*
 * Calc_ToFrac：把 v 用连分数最佳逼近写成分数。
 *   maxden：分母上限（如 10000）
 *   mixed：1 = 带分数 a b/c，0 = 假分数 a/b
 * 成功返回 1；非有限值或过大返回 0。
 */
uint8_t Calc_ToFrac(double v, long maxden, char *out, uint8_t mixed)
{
    long long h1 = 0, k1 = 1, h = 1, k = 0;   // 收敛项：h/k=p[n-1]/q[n-1], h1/k1=p[n-2]/q[n-2]
    int    neg = 0, guard = 0;
    double x;

    if (v != v || v > 1e15 || v < -1e15) return 0;   // NaN / 过大
    if (maxden < 1) maxden = 1;
    if (v < 0) { neg = 1; v = -v; }
    x = v;

    while (guard++ < 64)
    {
        long long a  = (long long)x;       // 当前整数部分（用 long long：32 位平台上 long 只有 31 位有效）
        long long hn = a * h + h1;         // 新收敛项
        long long kn = a * k + k1;
        if (kn > (long long)maxden) break; // 分母超限，停止
        h1 = h; k1 = k;
        h  = hn; k = kn;
        {
            double fr = x - (double)a;     // 小数部分
            if (fr < 1e-12) break;         // 已到整数，结束
            x = 1.0 / fr;
        }
    }

    if (k == 1)                            // 整数：直接输出
    {
        int p = 0;
        if (neg) out[p++] = '-';
        append_long(out, p, h);
        return 1;
    }

    if (mixed && h > k)                    // 带分数 a b/c
    {
        int p = 0;
        if (neg) out[p++] = '-';
        p = append_long(out, p, h / k);
        out[p++] = ' ';
        p = append_long(out, p, h % k);
        out[p++] = '/';
        append_long(out, p, k);
        return 1;
    }

    {   /* 假分数 h/k */
        int p = 0;
        if (neg) out[p++] = '-';
        p = append_long(out, p, h);
        out[p++] = '/';
        append_long(out, p, k);
    }
    return 1;
}

/*
 * Calc_ToDms：把十进制角度 v 转成度分秒 "D°M'S""（秒四舍五入）。
 * 成功返回 1；非有限值/过大返回 0。
 */
uint8_t Calc_ToDms(double v, char *out)
{
    int    neg = 0, p = 0;
    long long dd, mm, ss;          // 用 long long：32 位平台上 long 放不下大角度
    double mdfrac;

    if (v != v || v > 1e15 || v < -1e15) return 0;
    if (v < 0) { neg = 1; v = -v; }

    dd     = (long long)floor(v);                             // 度
    mdfrac = (v - (double)dd) * 60.0;                         // 分（实数）
    mm     = (long long)floor(mdfrac);                        // 分
    ss     = (long long)floor((mdfrac - (double)mm) * 60.0 + 0.5); // 秒（四舍五入）
    if (ss >= 60) { ss -= 60; mm += 1; }                      // 进位
    if (mm >= 60) { mm -= 60; dd += 1; }

    if (neg) out[p++] = '-';
    p = append_long(out, p, dd);
    out[p++] = (char)0xC2; out[p++] = (char)0xB0;          // UTF-8 度符号 °
    p = append_long(out, p, mm);
    out[p++] = '\'';
    p = append_long(out, p, ss);
    out[p++] = '"';
    out[p]   = '\0';
    return 1;
}

/* ===== 统计 / 随机数（公共接口） ===== */

void Calc_StatAdd(double v)
{
    if (s_statN < STAT_MAX) s_stat[s_statN++] = v;   // 最多 64 个，超出忽略
}

void Calc_StatAddX(double v)
{
    if (s_statxN < STAT_MAX) s_statx[s_statxN++] = v;  // 拟合用 X 列表
}

void Calc_StatClear(void)
{
    s_statN  = 0;
    s_statxN = 0;
}

uint8_t Calc_StatCount(void)
{
    return s_statN;
}

void Calc_RandSeed(uint32_t s)
{
    s_randState = (s == 0u) ? 1u : s;                // 0 视为 1，避免退化
}

double Calc_Rand(void)
{
    s_randState = s_randState * 1103515245u + 12345u;   // 线性同余
    return (double)((s_randState >> 16) & 0x7FFFu) / 32768.0;   // [0,1)
}

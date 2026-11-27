#include "FnKey.h"   // 本模块接口：FnKey 结构、FnKey_Find / FnKey_LayerMap / FnToken_*

/*
 * 名字比较：大小写不敏感（用于 {name} 记号与 Fn 层名字匹配）。
 * a：待比较的名字；b：字面量名字（约定已小写）。
 * 返回 1 = 相等，0 = 不等。
 */
static uint8_t Name_Eq_CI(const char *a, const char *b)
{
    int i = 0;                              // 字符下标
    for (;;)                                // 逐字符比较，直到同时结束
    {
        char x = a[i];                      // 取 a 的第 i 个字符
        char y = b[i];                      // 取 b 的第 i 个字符
        if (x >= 'A' && x <= 'Z') x = (char)(x + 32);   // a 中的大写统一转小写
        if (y >= 'A' && y <= 'Z') y = (char)(y + 32);   // b 中的大写统一转小写（防御性）
        if (x != y) return 0;               // 任一字符不同 → 不相等
        if (x == '\0') return 1;            // 同时到达结尾 → 相等
        i++;                                // 继续比较下一字符
    }
}

/*
 * 功能键定义表。
 * 覆盖：数字/小数点、运算符/括号、科学函数、常数/记忆、控制类动作。
 * 插入类用 insert 文本（写入表达式缓冲）；控制类 insert = NULL，由 kind 区分。
 * 表中 name 一律小写，匹配时大小写不敏感。
 */
static const FnKey s_fnKeys[] = {
    /* ---- 数字与小数点 ---- */
    {"0", FNKT_INSERT, "0"}, {"1", FNKT_INSERT, "1"}, {"2", FNKT_INSERT, "2"},
    {"3", FNKT_INSERT, "3"}, {"4", FNKT_INSERT, "4"}, {"5", FNKT_INSERT, "5"},
    {"6", FNKT_INSERT, "6"}, {"7", FNKT_INSERT, "7"}, {"8", FNKT_INSERT, "8"},
    {"9", FNKT_INSERT, "9"},
    {"dot", FNKT_INSERT, "."}, {".", FNKT_INSERT, "."},   // 小数点（名字/符号两种写法）
    /* ---- 运算符、括号、幂、百分号 ---- */
    {"+", FNKT_INSERT, "+"}, {"-", FNKT_INSERT, "-"},
    {"*", FNKT_INSERT, "*"}, {"/", FNKT_INSERT, "/"},
    {"plus", FNKT_INSERT, "+"}, {"minus", FNKT_INSERT, "-"},   // 符号的英文别名
    {"times", FNKT_INSERT, "*"}, {"div", FNKT_INSERT, "/"},
    {"^", FNKT_INSERT, "^"}, {"%", FNKT_INSERT, "%"},          // 幂 / 百分号
    {"(", FNKT_INSERT, "("}, {")", FNKT_INSERT, ")"},          // 左右括号
    /* ---- 科学函数（insert 文本自带左括号，插入后等待用户输入参数） ---- */
    {"sqrt", FNKT_INSERT, "sqrt("}, {"sin", FNKT_INSERT, "sin("},
    {"cos", FNKT_INSERT, "cos("},   {"tan", FNKT_INSERT, "tan("},
    {"asin", FNKT_INSERT, "asin("}, {"acos", FNKT_INSERT, "acos("},
    {"atan", FNKT_INSERT, "atan("}, {"log", FNKT_INSERT, "log("},
    {"ln", FNKT_INSERT, "ln("},     {"exp", FNKT_INSERT, "exp("},
    {"abs", FNKT_INSERT, "abs("},
    /* ---- 常数与记忆取值、阶乘 ---- */
    {"pi", FNKT_INSERT, "pi"}, {"e", FNKT_INSERT, "e"}, {"mr", FNKT_INSERT, "mr"},
    {"!", FNKT_INSERT, "!"},                                    // 阶乘后缀
    /* ---- 变量读取 A B D F X Y（E 为常数 e、C 为清零键，故不复用） ---- */
    {"A", FNKT_INSERT, "A"}, {"B", FNKT_INSERT, "B"}, {"D", FNKT_INSERT, "D"},
    {"F", FNKT_INSERT, "F"}, {"X", FNKT_INSERT, "X"}, {"Y", FNKT_INSERT, "Y"},
    /* ---- 变量存入（把上次结果 Ans 写入变量；insert 存变量字母） ---- */
    {"stoA", FNKT_STORE, "A"}, {"stoB", FNKT_STORE, "B"}, {"stoD", FNKT_STORE, "D"},
    {"stoF", FNKT_STORE, "F"}, {"stoX", FNKT_STORE, "X"}, {"stoY", FNKT_STORE, "Y"},
    /* ---- 进制转换（把上次结果按进制显示；insert 为进制字符串） ---- */
    {"hex", FNKT_BASE, "16"}, {"dec", FNKT_BASE, "10"},
    {"oct", FNKT_BASE, "8"},  {"bin", FNKT_BASE, "2"},
    /* ---- 分数 / 度分秒显示（把上次结果转换显示；insert 为模式名） ---- */
    {"frac", FNKT_DISP, "frac"}, {"abc", FNKT_DISP, "abc"}, {"dms", FNKT_DISP, "dms"},
    /* ---- 工程 / 科学记数法显示 ---- */
    {"eng", FNKT_DISP, "eng"}, {"sci", FNKT_DISP, "sci"},
    /* ---- 统计取值 / 随机数（插入标识符，参与表达式求值） ---- */
    {"sum", FNKT_INSERT, "sum"}, {"ssum", FNKT_INSERT, "ssum"},
    {"mean", FNKT_INSERT, "mean"}, {"sd", FNKT_INSERT, "sd"},
    {"min", FNKT_INSERT, "min"}, {"max", FNKT_INSERT, "max"},
    {"cnt", FNKT_INSERT, "cnt"},
    {"rand", FNKT_INSERT, "rand"}, {"randint", FNKT_INSERT, "randint("},
    /* ---- 统计操作：把上次结果加入列表 / 清空列表 / 加入 X 列表 ---- */
    {"data", FNKT_STAT, "add"}, {"sclr", FNKT_STAT, "clr"},
    {"xdata", FNKT_STAT, "addx"},
    /* ---- 线性拟合（基于统计列表；插入标识符求值） ---- */
    {"slope", FNKT_INSERT, "slope"}, {"icpt", FNKT_INSERT, "icpt"},
    {"corr", FNKT_INSERT, "corr"},   {"lin", FNKT_INSERT, "lin("},
    /* ---- 一元二次方程 / 判别式 / 复数根（insert 自带左括号，逗号分隔参数） ---- */
    {"disc", FNKT_INSERT, "disc("}, {"quad", FNKT_INSERT, "quad("},
    {"quadm", FNKT_INSERT, "quadm("},
    {"cre", FNKT_INSERT, "cre("},   {"cim", FNKT_INSERT, "cim("},
    /* ---- 一元三次方程（实根） ---- */
    {"cub", FNKT_INSERT, "cub("},   {"cubm", FNKT_INSERT, "cubm("},
    {"cubl", FNKT_INSERT, "cubl("},
    /* ---- 分隔符（多参数函数用逗号分隔参数） ---- */
    {"comma", FNKT_INSERT, ","}, {",", FNKT_INSERT, ","},
    /* ---- 排列组合 / 数论（中缀二元运算：5nPr2、12gcd8） ---- */
    {"gcd", FNKT_INSERT, "gcd"}, {"lcm", FNKT_INSERT, "lcm"},
    {"nPr", FNKT_INSERT, "nPr"}, {"nCr", FNKT_INSERT, "nCr"},
    /* ---- 控制类动作（insert = NULL，由 kind 区分） ---- */
    {"=", FNKT_EQ, 0},        {"enter", FNKT_EQ, 0},       // 求值
    {"c", FNKT_CLEAR, 0},     {"clear", FNKT_CLEAR, 0},    // 清零
    {"bs", FNKT_BACK, 0},     {"back", FNKT_BACK, 0},      // 退格
    {"backspace", FNKT_BACK, 0},
    {"m+", FNKT_MPLUS, 0},    {"m-", FNKT_MMINUS, 0},      // 记忆加减
    {"mc", FNKT_MC, 0},       {"ans", FNKT_ANS, 0},        // 记忆清零 / 上次结果
    /* ---- 角度单位（切换类） ---- */
    {"deg", FNKT_ANGLE, 0},   {"rad", FNKT_ANGLE, 0},
    {"dr", FNKT_ANGLE, 0},    {"angle", FNKT_ANGLE, 0},
};

#define FNKEY_COUNT (sizeof(s_fnKeys) / sizeof(s_fnKeys[0]))  // 表项个数（自动计算）

/* 按名字查功能键；命中返回表项指针，未命中返回 0 */
const FnKey *FnKey_Find(const char *name)
{
    uint8_t i;                                              // 表项下标
    for (i = 0; i < FNKEY_COUNT; i++)                       // 线性遍历整张表
    {
        if (Name_Eq_CI(name, s_fnKeys[i].name)) return &s_fnKeys[i];  // 名字匹配
    }
    return 0;                                               // 未找到
}

/*
 * 把「物理层号 + 基础键字符」映射为功能键名字。
 * layer：1..8 对应 Fn1..Fn8；base：基础层按键字符（'0'..'9'、'+'、'-' 等）。
 * 返回该层该键对应的功能键名字（供 FnKey_Find 使用）；无映射返回 0（表示取消）。
 */
const char *FnKey_LayerMap(uint8_t layer, char base)
{
    if (layer == 1)                    // Fn1：函数 / 括号 / 常数 / 小数点
    {
        switch (base)
        {
            case '0': return "dot";    // 小数点
            case '1': return "sqrt";   // 平方根
            case '2': return "sin";    // 正弦
            case '3': return "cos";    // 余弦
            case '4': return "tan";    // 正切
            case '5': return "log";    // 常用对数（以 10 为底）
            case '6': return "ln";     // 自然对数
            case '7': return "exp";    // 指数 e^x
            case '8': return "abs";    // 绝对值
            case '9': return "^";      // 幂
            case '+': return "(";      // 左括号
            case '-': return ")";      // 右括号
            case '*': return "%";      // 百分号
            case '/': return "pi";     // 圆周率
            case '=': return "e";      // 自然常数 e
            /* 'C'：无映射 -> 取消 */
        }
    }
    else if (layer == 2)               // Fn2：记忆 / 反三角 / Ans
    {
        switch (base)
        {
            case '0': return "mr";     // 读取记忆
            case '1': return "m+";     // 记忆累加
            case '2': return "m-";     // 记忆累减
            case '3': return "mc";     // 清空记忆
            case '4': return "ans";    // 上次结果
            case '5': return "asin";   // 反正弦
            case '6': return "acos";   // 反余弦
            case '7': return "atan";   // 反正切
            /* 'C'：无映射 -> 取消 */
        }
    }
    else if (layer == 3)               // Fn3：角度单位 / 阶乘
    {
        switch (base)
        {
            case '0': return "dr";     // 切换 DEG / RAD
            case '1': return "!";      // 阶乘
            /* 其余键：无映射 -> 取消 */
        }
    }
    else if (layer == 4)               // Fn4：变量读取 / 存入
    {
        switch (base)
        {
            case '1': return "A";      // 读取变量 A
            case '2': return "B";      // 读取变量 B
            case '3': return "D";      // 读取变量 D
            case '4': return "F";      // 读取变量 F
            case '5': return "X";      // 读取变量 X
            case '6': return "Y";      // 读取变量 Y
            case '7': return "stoA";   // 把 Ans 存入 A
            case '8': return "stoB";   // 把 Ans 存入 B
            case '9': return "stoD";   // 把 Ans 存入 D
            case '0': return "stoF";   // 把 Ans 存入 F
            case '+': return "stoX";   // 把 Ans 存入 X
            case '-': return "stoY";   // 把 Ans 存入 Y
            /* 其余键：无映射 -> 取消 */
        }
    }
    else if (layer == 5)               // Fn5：进制转换 / 显示格式
    {
        switch (base)
        {
            case '1': return "hex";    // 十六进制
            case '2': return "dec";    // 十进制
            case '3': return "oct";    // 八进制
            case '4': return "bin";    // 二进制
            case '5': return "frac";   // 分数（假分数）
            case '6': return "abc";    // 带分数
            case '7': return "dms";    // 度分秒
            case '8': return "eng";    // 工程记数法
            case '9': return "sci";    // 科学记数法
            /* 其余键：无映射 -> 取消 */
        }
    }
    else if (layer == 6)               // Fn6：排列组合 / 数论
    {
        switch (base)
        {
            case '7': return "nPr";    // 排列（中缀）
            case '8': return "nCr";    // 组合
            case '9': return "gcd";    // 最大公约数
            case '0': return "lcm";    // 最小公倍数
            /* 其余键：无映射 -> 取消 */
        }
    }
    else if (layer == 7)               // Fn7：统计 / 随机数
    {
        switch (base)
        {
            case '0': return "randint"; // 0..n-1 随机整数
            case '1': return "rand";    // [0,1) 随机数
            case '2': return "sum";     // Σx
            case '3': return "mean";    // 平均值
            case '4': return "sd";      // 标准差
            case '5': return "ssum";    // 平方和
            case '6': return "min";     // 最小值
            case '7': return "max";     // 最大值
            case '8': return "cnt";     // 数据个数
            case '9': return "data";    // 把上次结果加入 Y 列表
            case '+': return "sclr";    // 清空列表
            /* 其余键：无映射 -> 取消 */
        }
    }
    else if (layer == 8)               // Fn8：线性拟合 / 二次·三次方程
    {
        switch (base)
        {
            case '1': return "slope";   // 拟合斜率 B
            case '2': return "icpt";    // 拟合截距 A
            case '3': return "corr";    // 相关系数 r
            case '4': return "lin";     // 预测 lin(x)
            case '5': return "quad";    // ax²+bx+c=0 较大根
            case '6': return "quadm";   // 较小根
            case '7': return "disc";    // 判别式
            case '8': return "xdata";   // 把上次结果加入 X 列表
            case '0': return "comma";   // 参数分隔逗号
            case '9': return "cre";     // 复根实部
            case '+': return "cim";     // 复根虚部
            case '-': return "cub";     // 三次方程最大实根
            case '*': return "cubm";    // 中间实根
            case '/': return "cubl";    // 最小实部根
            /* 其余键：无映射 -> 取消 */
        }
    }
    return 0;                          // 无映射（该键在该层取消）
}

/* ================= 记号解析 ================= */

/* 复位记号解析状态（丢弃未完成的记号） */
void FnToken_Reset(FnToken *t)
{
    t->len = 0;            // 已收集字符数清零
    t->in  = 0;            // 不在记号内
    t->buf[0] = '\0';      // 缓冲区置空串
}

/*
 * 逐字符喂入记号解析器：
 *   遇到 '{' 开始收集，收集到 '}' 结束并返回 FTOK_DONE；
 *   普通字符返回 FTOK_NONE（调用者按普通输入处理）；
 *   收集中间遇到回车/换行则放弃记号（返回 FTOK_NONE，让回车正常触发求值）。
 * 返回值含义见 FnTokenResult：NONE=普通字符，BUILD=正在收集，DONE=记号完成。
 */
FnTokenResult FnToken_Feed(FnToken *t, char c)
{
    if (!t->in)                                    // 当前不在记号内
    {
        if (c == '{') { t->in = 1; t->len = 0; return FTOK_BUILD; }   // '{' 开始收集
        return FTOK_NONE;                          // 其余字符按普通输入处理
    }

    if (c == '}')                                  // 记号闭合
    {
        t->buf[t->len] = '\0';                     // 补结尾 0，得到完整名字
        t->in = 0;                                 // 退出收集态
        return FTOK_DONE;                          // 通知调用者执行该记号
    }
    if (c == '\r' || c == '\n')                    // 未闭合就遇到回车：放弃
    {
        t->in  = 0;                                // 退出收集态
        t->len = 0;                                // 丢弃已收集内容
        return FTOK_NONE;                          // 让回车按普通输入（求值）处理
    }
    if (t->len < FNTOK_MAX - 1)                    // 未溢出则收集该字符（超出则静默丢弃）
    {
        t->buf[t->len++] = c;
    }
    return FTOK_BUILD;                             // 继续收集
}

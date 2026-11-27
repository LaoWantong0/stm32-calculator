#ifndef __CALCULATOR_H
#define __CALCULATOR_H

#include "stm32f10x.h"   // 使用 uint8_t 等标准类型定义

// 清空当前表达式（不清除上次结果，也不清记忆）
void        Calc_Reset(void);

// 向表达式追加一个字符；成功返回 1，字符非法或已满返回 0
// 可接受：数字 0-9、小数点、+ - * / ^、括号、百分号 %、阶乘 !、字母（函数名/常数 pi e mr/变量 A B D F X Y）
uint8_t     Calc_Input(char c);

// 删除表达式最后一个字符（退格）
void        Calc_Backspace(void);

// 获取当前表达式字符串（用于显示）
const char *Calc_GetExpr(void);

// 计算当前表达式的值；成功返回 1 并把结果写入 *result，失败（语法/除零）返回 0
// 支持：+ - * / ^、括号、一元负号、百分号、阶乘 !、科学函数、常数 pi/e、记忆值 mr、变量 A B D F X Y
uint8_t     Calc_Evaluate(double *result);

// 把浮点数格式化为字符串（最多保留 6 位小数，自动去掉末尾多余的 0）
void        Calc_FloatToString(double value, char *out);

// 上次求值是否成功过（存在可复用的结果）
uint8_t     Calc_HasAns(void);

// 取出上次结果；成功返回 1
uint8_t     Calc_GetAns(double *out);

// 以上次结果作为新表达式的开头（用于“连续计算”）；成功返回 1
uint8_t     Calc_SeedAns(void);

// 返回上次求值的错误信息；成功或无错误时返回空串 ""
const char *Calc_LastError(void);

/* ===== 记忆功能 M+ / M- / MR / MC ===== */
void        Calc_MemClear(void);          // MC：记忆清零
void        Calc_MemAdd(double v);        // M+：把 v 加到记忆
void        Calc_MemSub(double v);        // M-：从记忆减去 v
double      Calc_MemRecall(void);         // MR：读取记忆值

/* ===== 角度单位（作用于三角函数 sin/cos/tan 与反三角） ===== */
uint8_t     Calc_GetAngle(void);          // 0 = 弧度 RAD（默认），1 = 角度 DEG
uint8_t     Calc_ToggleAngle(void);       // 切换并返回新值




/* ===== 变量存储 A / B / D / F / X / Y =====
 * 说明：E 已用作自然常数 e，C 已用作清零键，故变量只用这 6 个字母。
 * 变量可在表达式中直接引用（大小写不敏感），默认值为 0。 */
double      Calc_VarGet(char name);            // 读取变量值；非法名返回 0
uint8_t     Calc_VarSet(char name, double v);  // 设置变量值；非法名返回 0
uint8_t     Calc_VarStore(char name);          // 把上次结果(Ans)存入变量；无结果或非法名返回 0

/* ===== 进制转换（DEC / HEX / OCT / BIN） ===== */
// 把整数 v 转成 base（2/8/10/16）进制字符串写入 out；
// 支持 32 位无符号范围内整数（含负号）；base 非法/非整数/超范围返回 0
uint8_t     Calc_ToBase(double v, uint8_t base, char *out);

/* ===== 分数 / 度分秒（对上次结果做显示转换） ===== */
// v 的连分数最佳逼近 p/q（q <= maxden）；mixed=1 输出带分数 "q r/p"，否则 "p/q"
uint8_t     Calc_ToFrac(double v, long maxden, char *out, uint8_t mixed);
// 把十进制角度 v 转成度分秒字符串 "D°M'S""（秒四舍五入）
uint8_t     Calc_ToDms(double v, char *out);

/* ===== 工程 / 科学记数法 ===== */
// 科学记数：尾数 [1,10)，如 12345 -> "1.2345e4"；0 -> "0"
uint8_t     Calc_ToSci(double v, char *out);
// 工程记数：指数为 3 的倍数、尾数 [1,1000)，如 12345 -> "12.345e3"
uint8_t     Calc_ToEng(double v, char *out);

/* ===== 统计（数据列表：表达式里用 sum/ssum/mean/sd/min/max/cnt 读取） ===== */
void        Calc_StatAdd(double v);   // 添加一个数据点（Y 列表，最多 64 个，超出忽略）
void        Calc_StatAddX(double v);  // 添加一个 X 数据点（线性拟合用）
void        Calc_StatClear(void);     // 清空数据列表（Y 与 X 一并清空）
uint8_t     Calc_StatCount(void);     // 返回数据个数

/* ===== 随机数（表达式里用 rand 读取 [0,1)；randint(n) 取 [0,n) 内整数） ===== */
void        Calc_RandSeed(uint32_t s);   // 设置随机种子（0 视为 1）
double      Calc_Rand(void);             // 返回 [0,1) 均匀随机数

#endif

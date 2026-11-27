#ifndef __FNKEY_H
#define __FNKEY_H

#include "stm32f10x.h"   // uint8_t 等类型

/*
 * FnKey：功能键的“纯逻辑”层。
 * 只包含：功能键定义表、按名查表、物理 Fn 层映射、串口 {name} 记号解析。
 * 不依赖 Serial / Calculator / 硬件，因此可在 PC 上直接单元测试。
 * 真正的“执行动作”（插入/求值/记忆…）由 main.c 完成。
 */

/* 功能键动作类型 */
typedef enum
{
    FNKT_INSERT = 0,   // 往表达式插入文本（insert 字段）
    FNKT_EQ,           // 求值（= / Enter）
    FNKT_CLEAR,        // 清零
    FNKT_BACK,         // 退格
    FNKT_MPLUS,        // 记忆加（M+）
    FNKT_MMINUS,       // 记忆减（M-）
    FNKT_MC,           // 记忆清零（MC）
    FNKT_ANS,          // 插入上次结果（Ans）
    FNKT_ANGLE,        // 切换角度单位（DEG / RAD）
    FNKT_STORE,        // 把上次结果存入变量（insert 字段为变量字母）
    FNKT_BASE,         // 进制转换（insert 字段为进制：2/8/10/16）
    FNKT_DISP,         // 显示转换（insert 字段为模式：frac/abc/dms/eng/sci）
    FNKT_STAT          // 统计操作（insert 字段为子命令：add 加 Y / addx 加 X / clr 清空）
} FnKeyKind;

typedef struct
{
    const char *name;    // 记号名（比较时不区分大小写）
    FnKeyKind   kind;    // 动作类型
    const char *insert;  // kind == FNKT_INSERT 时要插入的文本；否则 NULL
} FnKey;

/* 按名字查表；命中返回条目指针，未找到返回 NULL */
const FnKey *FnKey_Find(const char *name);

/* 物理 Fn 层映射：返回基础键 base 在 layer 层对应的功能键名；该层无此键则 NULL。
 * layer: 1 = 函数层，2 = 记忆层，3 = 高级层（角度/阶乘），4 = 变量层（A/B/D/F/X/Y），5 = 进制层（HEX/DEC/OCT/BIN），6 = 排列组合/数论层（nPr/nCr/gcd/lcm），7 = 统计/随机层（sum/mean/sd/rand…），8 = 拟合/方程层（slope/icpt/corr/lin/quad/quadm/cre/cim/cub/cubm/cubl/disc/xdata）；其余值返回 NULL。 */
const char *FnKey_LayerMap(uint8_t layer, char base);

/* ================= 串口 {name} 记号解析（自定界） ================= */

#define FNTOK_MAX 16   // 记号名缓冲大小（含结束符）

typedef struct
{
    char    buf[FNTOK_MAX];   // 收集到的记号名
    uint8_t len;              // 当前长度
    uint8_t in;               // 是否正在收集（已遇到 '{'）
} FnToken;

typedef enum
{
    FTOK_NONE  = 0,   // 该字符不属于记号：调用者按普通输入处理
    FTOK_BUILD = 1,   // 该字符已被记号吸收（继续收集）
    FTOK_DONE  = 2    // 记号刚闭合：名字已写入 t->buf
} FnTokenResult;

/* 复位解析状态 */
void          FnToken_Reset(FnToken *t);

/* 喂入一个字符，返回本次处理结果（见 FnTokenResult） */
FnTokenResult FnToken_Feed(FnToken *t, char c);

#endif

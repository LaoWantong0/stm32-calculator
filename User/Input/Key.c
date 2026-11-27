#include "Key.h"         // 本模块对外接口：Key_Init / Key_Scan / Key_Get / Key_ReadRaw / Key_DecodeRaw
#include "board_config.h" // 板级引脚 / 行列数（换板只改这里）
#include "Delay.h"       // 扫描时的微秒级稳定延时（Delay_us）

/*
 * ============ 3×7 矩阵键盘 ============
 * 把 21 个按键排成 3 行 × 7 列，只需 3 根行线 + 7 根列线（共 10 个 IO），
 * 比每个键独立占一个引脚（原方案 21 个 IO）大幅节省引脚。
 *
 * 扫描原理（逐行扫描法）：
 *   1) 行线配置为推挽输出，列线配置为上拉输入；
 *   2) 平时所有行输出高电平，列因上拉也为高；
 *   3) 依次把“某一行”拉低、其余行保持高，再读 7 根列线：
 *      若某列为低，说明“该行 × 该列”交叉点的按键被按下。
 *
 * 引脚分配（详见 BSP/board_config.h；避开 PA3-PA8=LCD、PA9/PA10=串口、PA13/PA14=SWD）：
 *   行 R0..R2 = PA0, PA1, PA2
 *   列 C0..C6 = PB0, PB1, PB5, PB6, PB7, PB8, PB2
 * 矩阵按键按下时把对应行与列短接（一端接行、一端接列）。
 */

/* 行线端口表：R0..R2 全部在 GPIOA */
static GPIO_TypeDef * const s_rowPort[BOARD_KEY_ROWS] = BOARD_KEY_ROW_PORTS;
/* 行线引脚掩码表：对应 PA0 / PA1 / PA2 */
static const uint16_t       s_rowPin [BOARD_KEY_ROWS] = BOARD_KEY_ROW_PINS;
/* 列线端口表：C0..C6 全部在 GPIOB */
static GPIO_TypeDef * const s_colPort[BOARD_KEY_COLS] = BOARD_KEY_COL_PORTS;
/* 列线引脚掩码表：对应 PB0 / PB1 / PB5 / PB6 / PB7 / PB8 / PB2 */
static const uint16_t       s_colPin [BOARD_KEY_COLS] = BOARD_KEY_COL_PINS;

/* 键值表：[行][列] -> 字符（0 表示该位置为空焊盘/未使用） */
static const char s_keymap[BOARD_KEY_ROWS][BOARD_KEY_COLS] = {
    { '7', '8', '9', '/', '*', 'C', '\b' },   // R0：7 8 9 / * C 退格
    { '4', '5', '6', '-', '+', '(', ')'  },   // R1：4 5 6 - + ( )
    { '1', '2', '3', '0', '.', '=', '^'  },   // R2：1 2 3 0 . = ^
};

/*
 * 把所有行线输出高电平（空闲状态）。
 * 作用：不扫描时让所有行保持高，列被上拉也为高，行列之间无压差，
 *       任何按键都不会把列拉低，从而避免误触发、也避免悬空。
 */
static void Key_AllRowsHigh(void)
{
    uint8_t r;                                  // 行索引
    for (r = 0; r < BOARD_KEY_ROWS; r++)              // 遍历每一行
        GPIO_SetBits(s_rowPort[r], s_rowPin[r]); // 把该行置为高电平
}

/* 按键初始化：行=推挽输出(高)，列=上拉输入 */
void Key_Init(void)
{
    GPIO_InitTypeDef gpio;                      // GPIO 初始化结构体（复用配置行/列）
    uint8_t i;                                  // 循环变量

    /* 使能 GPIOA、GPIOB 时钟（未使能时钟时写寄存器无效） */
    RCC_APB2PeriphClockCmd(BOARD_KEY_RCC, ENABLE);

    /* ---- 配置行线：推挽输出，初始输出高 ---- */
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;         // 行线：推挽输出（可主动拉低/拉高）
    gpio.GPIO_Speed = GPIO_Speed_2MHz;          // 2MHz 足够（键盘扫描频率很低）
    for (i = 0; i < BOARD_KEY_ROWS; i++)
    {
        gpio.GPIO_Pin = s_rowPin[i];            // 选择当前行引脚
        GPIO_Init(s_rowPort[i], &gpio);         // 应用到对应端口
    }
    Key_AllRowsHigh();                          // 配置完成后立即置于空闲高电平

    /* ---- 配置列线：上拉输入（平时高，按下被行拉低） ---- */
    gpio.GPIO_Mode = GPIO_Mode_IPU;             // 列线：上拉输入
    for (i = 0; i < BOARD_KEY_COLS; i++)
    {
        gpio.GPIO_Pin = s_colPin[i];            // 选择当前列引脚
        GPIO_Init(s_colPort[i], &gpio);         // 应用到对应端口
    }
}

/*
 * 逐行扫描，返回第一个被按下的按键字符（0 = 无按键）；不做去抖。
 * 返回值为键值表中的字符（如 '7'、'='、'\b'），供上层状态机 KeyLogic 处理。
 */
static char Read_RawKey(void)
{
    uint8_t r, c;                               // 行、列索引
    char hit = 0;                               // 命中的按键字符（0 = 尚未命中）

    for (r = 0; r < BOARD_KEY_ROWS; r++)              // 逐行扫描
    {
        Key_AllRowsHigh();                      // 先把所有行置高（消除上一行的残留）
        GPIO_ResetBits(s_rowPort[r], s_rowPin[r]);   // 仅把当前行拉低
        Delay_us(5);                            // 等待行/列电平稳定（消隐线间电容效应）
        for (c = 0; c < BOARD_KEY_COLS; c++)          // 读取本行对应的 7 根列线
        {
            /* 该位置有键 且 列线被拉低（Bit_RESET）→ 说明此交叉点按键被按下 */
            if (s_keymap[r][c] && GPIO_ReadInputDataBit(s_colPort[c], s_colPin[c]) == Bit_RESET)
            {
                hit = s_keymap[r][c];           // 记录命中的按键字符
                break;                          // 本行已找到，跳出列循环
            }
        }
        if (hit) break;                         // 已命中则无需再扫描其余行
    }
    Key_AllRowsHigh();                          // 扫描结束，恢复空闲高电平
    return hit;                                 // 返回命中的键（0 = 无）
}

/*
 * 按键状态机参数（单位：tick，每 tick 约 10ms）：
 *   debounce_ticks = 2  -> 约 20ms 去抖（连续两次采样一致才认可）
 *   long_ticks     = 60 -> 约 600ms 判定长按
 */
static const KeyLogicCfg s_keyCfg = { 2, 60 };   // 去抖 2 tick、长按 60 tick
static KeyLogic          s_keyLogic;             // 状态机实例（跨调用保持状态）
static uint8_t           s_keyLogicReady = 0;    // 是否已初始化（首次调用时懒初始化）

/*
 * 扫描按键事件（非阻塞，含去抖与长按识别）。
 * 每个 tick 固定延时约 10ms，把当前采样交给 KeyLogic 处理，
 * 由状态机负责去抖与“短按/长按”判定。
 * 返回本次事件类型；若为 SHORT/LONG，则把对应按键字符写入 *outKey。
 */
KeyEvent_t Key_Scan(char *outKey)
{
    char       evKey = 0;   // 事件对应的按键字符（仅在有事件时有效）
    char       raw;         // 本 tick 的原始采样（0 = 无键）
    KeyEvent_t ev;          // 本 tick 产生的事件

    if (!s_keyLogicReady)                     // 首次调用时初始化状态机（只做一次）
    {
        KeyLogic_Init(&s_keyLogic, &s_keyCfg);
        s_keyLogicReady = 1;
    }

    raw = Read_RawKey();                      // 1) 采样当前按下的键
    Delay_ms(10);                             // 2) 固定延时，形成一个 ≈10ms 的 tick
    ev = KeyLogic_Update(&s_keyLogic, raw, &evKey);  // 3) 交给状态机去抖/判定

    if (ev != KEY_EV_NONE) *outKey = evKey;   // 有事件才把按键字符写回调用者
    return ev;                                // 返回事件类型
}

/* 便捷封装：只返回短按字符（忽略长按事件）；无短按返回 0 */
char Key_Get(void)
{
    char evKey = 0;                           // 暂存事件按键字符
    if (Key_Scan(&evKey) == KEY_EV_SHORT) return evKey;  // 仅短按才返回字符
    return 0;                                 // 无短按（含长按/无事件）
}

/*
 * 读取当前所有被按下按键的原始位置，返回 32 位掩码：
 * 位 (r*BOARD_KEY_COLS + c) 为 1 = 第 r 行第 c 列的按键当前被按下。
 * 用途：开机自检。无按键时返回值应为 0；非 0 表示有行/列被拉死（接错线/短路）。
 */
uint32_t Key_ReadRaw(void)
{
    uint32_t mask = 0;                          // 结果掩码，初始全 0
    uint8_t  r, c;                              // 行、列索引

    for (r = 0; r < BOARD_KEY_ROWS; r++)              // 逐行扫描（与 Read_RawKey 类似，但整表采集）
    {
        Key_AllRowsHigh();                      // 所有行先置高
        GPIO_ResetBits(s_rowPort[r], s_rowPin[r]);   // 当前行拉低
        Delay_us(5);                            // 稳定延时
        for (c = 0; c < BOARD_KEY_COLS; c++)          // 逐列读取
        {
            /* 该位置有键 且 被按下 → 在掩码中置对应位 */
            if (s_keymap[r][c] && GPIO_ReadInputDataBit(s_colPort[c], s_colPin[c]) == Bit_RESET)
                mask |= (1u << (r * BOARD_KEY_COLS + c));
        }
    }
    Key_AllRowsHigh();                          // 恢复空闲
    return mask;                                // 返回按键位置掩码
}

/*
 * 调试辅助：把 Key_ReadRaw() 的掩码翻译成可读字符串，
 * 按行序把当前按下的按键字符写入 out（以 '\0' 结尾）。
 * 退格键（\b）显示为 '#'，便于在串口终端观察。
 * 返回写入的字符个数（不含结尾 0）；out 至少需 maxLen 字节。
 */
int Key_DecodeRaw(uint32_t mask, char *out, int maxLen)
{
    int n = 0;                                  // 已写入的字符数
    uint8_t r, c;                               // 行、列索引

    if (maxLen <= 0) return 0;                  // 缓冲区过小，直接返回空串

    for (r = 0; r < BOARD_KEY_ROWS; r++)              // 按行序遍历
    {
        for (c = 0; c < BOARD_KEY_COLS; c++)          // 按列序遍历
        {
            char ch = s_keymap[r][c];           // 取该位置字符
            if (ch == 0) continue;              // 空位跳过
            if (mask & (1u << (r * BOARD_KEY_COLS + c)))   // 该位置被按下
            {
                if (n >= maxLen - 1) { out[n] = '\0'; return n; }  // 放不下则提前截断收尾
                out[n++] = (ch == '\b') ? '#' : ch;               // 退格用 '#' 代替，便于观察
            }
        }
    }
    out[n] = '\0';                              // 结尾补 0
    return n;                                   // 返回字符个数
}

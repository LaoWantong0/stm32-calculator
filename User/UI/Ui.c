#include "Ui.h"        // 本模块接口 + UI_LCD_ENABLE 开关

#if UI_LCD_ENABLE

#include "Lcd.h"       // 绘制原语
#include "UiLayout.h"  // 排版纯逻辑（字号/滚动/右对齐）

/* ============================ 布局常量 ============================ */

#define UI_MARGIN     6                       // 左右边距
#define UI_BAR_SPLIT  48                      // 状态条分界：左侧留给层标签，右侧给记忆值

#define UI_BAR_H      24                      // 状态条高度
#define UI_EXPR_Y     34                      // 表达式行顶部
#define UI_EXPR_SC    2                       // 表达式字号（16x32）
#define UI_DIV1_Y     (UI_EXPR_Y + UI_CHAR_H * UI_EXPR_SC + 2)   // 第一道分隔线
#define UI_RES_TOP    (UI_DIV1_Y + 1)         // 结果区顶
#define UI_RES_BOTTOM 142                     // 结果区底（基线）
#define UI_DIV2_Y     (UI_RES_BOTTOM + 2)     // 第二道分隔线
#define UI_INFO_Y     (UI_DIV2_Y + 8)         // 信息区
#define UI_HINT_Y     206                     // 底部提示

/* ============================ 配色 ============================ */

#define C_BG      LCD_BLACK
#define C_BAR     0x1A8C      // 深青绿状态条
#define C_TEXT    LCD_WHITE
#define C_RES     LCD_CYAN    // 结果配色
#define C_ERR     LCD_RED
#define C_DIM     LCD_GRAY
#define C_DIV     LCD_DGRAY

/* ============================ 中文标签（Unicode 码点） ============================ */

static const uint16_t L_BASE[2] = {0x57FA, 0x7840};   /* 基础 */
static const uint16_t L_FN[2]   = {0x51FD, 0x6570};   /* 函数 */
static const uint16_t L_MEM[2]  = {0x8BB0, 0x5FC6};   /* 记忆 */
static const uint16_t L_ERR[2]  = {0x9519, 0x8BEF};   /* 错误 */

/* ============================ 小工具（避免引入 string.h） ============================ */

static uint8_t Str_Len(const char *s)
{
    uint8_t n = 0;
    while (s[n]) n++;
    return n;
}

static uint8_t Str_Same(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return (*a == *b);
}

static void Str_Copy(char *dst, const char *src, uint8_t cap)
{
    uint8_t i = 0;
    while (src[i] && i < (uint8_t)(cap - 1)) { dst[i] = src[i]; i++; }
    dst[i] = '\0';
}

/* ============================ 变更缓存 ============================ */

static uint8_t s_lastLayer = 0xFF;      // 0xFF 保证首次必定刷新
static char    s_lastExpr[64];
static char    s_lastResult[24];
static char    s_lastMem[24];

/* ============================ 实现 ============================ */

void Ui_Init(void)
{
    Lcd_Init();                                    // 点屏
    Lcd_SelfTest();                                // 可选点屏自检（LCD_SELFTEST=1 时生效）
    Lcd_Fill(C_BG);                                // 清屏
    Lcd_FillRect(0, 0, LCD_W, UI_BAR_H, C_BAR);    // 状态条
    Lcd_FillRect(0, UI_BAR_H, LCD_W, 1, C_DIV);    // 分隔线
    Lcd_FillRect(0, UI_DIV1_Y, LCD_W, 1, C_DIV);
    Lcd_FillRect(0, UI_DIV2_Y, LCD_W, 1, C_DIV);

    Lcd_DrawString(UI_MARGIN, UI_HINT_Y, "hold C = fn layer   {name} via serial", 1, C_DIM, C_BG);

    /* 清空缓存，强制首次刷新 */
    s_lastLayer   = 0xFF;
    s_lastExpr[0] = '\0';
    s_lastResult[0] = '\0';
    s_lastMem[0]  = '\0';
    Ui_SetLayer(0);
}

void Ui_SetLayer(uint8_t layer)
{
    if (layer == s_lastLayer) return;
    s_lastLayer = layer;

    Lcd_FillRect(0, 0, UI_BAR_SPLIT, UI_BAR_H, C_BAR);    // 清左侧层标签区
    if      (layer == 1) Lcd_DrawCn(UI_MARGIN, 4, L_FN,  2, 1, C_TEXT, C_BAR);
    else if (layer == 2) Lcd_DrawCn(UI_MARGIN, 4, L_MEM, 2, 1, C_TEXT, C_BAR);
    else if (layer == 3) Lcd_DrawString(UI_MARGIN, 4, "Fn3", 1, C_TEXT, C_BAR);
    else if (layer == 4) Lcd_DrawString(UI_MARGIN, 4, "Fn4", 1, C_TEXT, C_BAR);
    else if (layer == 5) Lcd_DrawString(UI_MARGIN, 4, "Fn5", 1, C_TEXT, C_BAR);
    else if (layer == 6) Lcd_DrawString(UI_MARGIN, 4, "Fn6", 1, C_TEXT, C_BAR);
    else if (layer == 7) Lcd_DrawString(UI_MARGIN, 4, "Fn7", 1, C_TEXT, C_BAR);
    else if (layer == 8) Lcd_DrawString(UI_MARGIN, 4, "Fn8", 1, C_TEXT, C_BAR);
    else                 Lcd_DrawCn(UI_MARGIN, 4, L_BASE, 2, 1, C_TEXT, C_BAR);
}

void Ui_SetMemText(const char *numText)
{
    char    buf[32];
    uint8_t i = 0;
    uint8_t len;
    uint16_t x;

    if (!numText) numText = "";
    if (Str_Same(numText, s_lastMem)) return;
    Str_Copy(s_lastMem, numText, sizeof(s_lastMem));

    Lcd_FillRect(UI_BAR_SPLIT, 0, LCD_W - UI_BAR_SPLIT, UI_BAR_H, C_BAR);  // 清右侧记忆区
    if (numText[0] == '\0') return;                       // 无记忆则不显示

    buf[i++] = 'M';                                       // 组装 "M=" + 数值
    buf[i++] = '=';
    while (numText[0] && i < (uint8_t)(sizeof(buf) - 1))
        buf[i++] = *numText++;
    buf[i] = '\0';

    len = i;
    x = (uint16_t)(LCD_W - UI_MARGIN - (uint16_t)len * UI_CHAR_W);
    Lcd_DrawString(x, 4, buf, 1, C_TEXT, C_BAR);
}

void Ui_ShowExpr(const char *expr)
{
    uint8_t len, visible, off;

    if (!expr) expr = "";
    if (Str_Same(expr, s_lastExpr)) return;               // 未变化不重画
    Str_Copy(s_lastExpr, expr, sizeof(s_lastExpr));

    Lcd_FillRect(0, UI_EXPR_Y, LCD_W, (uint16_t)UI_CHAR_H * UI_EXPR_SC, C_BG);

    len     = Str_Len(expr);
    visible = UiLayout_CharsPerLine((uint16_t)(LCD_W - 2 * UI_MARGIN), UI_EXPR_SC);
    off     = UiLayout_ScrollOff(len, visible);           // 超长则显示结尾

    Lcd_DrawString(UI_MARGIN, UI_EXPR_Y, expr + off, UI_EXPR_SC, C_TEXT, C_BG);
}

void Ui_ShowResult(const char *result)
{
    uint8_t  len, sc;
    uint16_t x, y;

    if (!result) result = "";
    if (Str_Same(result, s_lastResult)) return;
    Str_Copy(s_lastResult, result, sizeof(s_lastResult));

    Lcd_FillRect(0, UI_RES_TOP, LCD_W, (uint16_t)(UI_RES_BOTTOM - UI_RES_TOP), C_BG);
    len = Str_Len(result);
    if (len == 0) return;                                 // 空串 = 仅清除

    sc = UiLayout_ResultScale((uint16_t)(LCD_W - 2 * UI_MARGIN), len);   // 字号自适应
    x  = (uint16_t)(UiLayout_RightX((uint16_t)(LCD_W - 2 * UI_MARGIN), len, sc) + UI_MARGIN);
    y  = (uint16_t)(UI_RES_BOTTOM - (uint16_t)UI_CHAR_H * sc);

    Lcd_DrawString(x, y, result, sc, C_RES, C_BG);
}

void Ui_ShowError(const char *msg)
{
    if (!msg) msg = "";
    Lcd_FillRect(0, UI_INFO_Y, LCD_W, UI_CHAR_H, C_BG);
    Lcd_DrawCn(UI_MARGIN, UI_INFO_Y, L_ERR, 2, 1, C_ERR, C_BG);
    Lcd_DrawString((uint16_t)(UI_MARGIN + 2 * UI_CN_W + 4), UI_INFO_Y, msg, 1, C_ERR, C_BG);
}

void Ui_ClearInfo(void)
{
    Lcd_FillRect(0, UI_INFO_Y, LCD_W, UI_CHAR_H, C_BG);
}

#else   /* UI_LCD_ENABLE == 0：整体关闭屏幕，空实现（计算器仍走串口） */

void Ui_Init(void) {}
void Ui_SetLayer(uint8_t layer) { (void)layer; }
void Ui_SetMemText(const char *numText) { (void)numText; }
void Ui_ShowExpr(const char *expr) { (void)expr; }
void Ui_ShowResult(const char *result) { (void)result; }
void Ui_ShowError(const char *msg) { (void)msg; }
void Ui_ClearInfo(void) {}

#endif

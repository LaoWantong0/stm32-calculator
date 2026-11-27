#include "UiLayout.h"   // 本模块接口

/*
 * 结果区字号：选能把 len 个字完整放进 width_px 的最大字号。
 * 例（本工程结果区可用宽 308px）：<=9 字 x4、<=19 字 x2、更长 x1。
 * 与 CharsPerLine 自洽 —— 避免"选了 x4 却放不下第 10 个字、末位被丢弃"。
 */
uint8_t UiLayout_ResultScale(uint16_t width_px, uint8_t len)
{
    if (len == 0) return 4;
    if ((uint32_t)len * UI_CHAR_W * 4 <= width_px) return 4;
    if ((uint32_t)len * UI_CHAR_W * 2 <= width_px) return 2;
    return 1;
}

/* 一行能放多少个字符：区域宽 / 单字像素宽 */
uint8_t UiLayout_CharsPerLine(uint16_t width_px, uint8_t scale)
{
    if (scale == 0) return 0;
    return (uint8_t)(width_px / ((uint16_t)UI_CHAR_W * scale));
}

/* 超长时把左侧多出来的字符跳掉，保证结尾可见 */
uint8_t UiLayout_ScrollOff(uint8_t len, uint8_t visible)
{
    if (visible == 0) return 0;      // 一个字都放不下，谈不上偏移
    if (len <= visible) return 0;    // 放得下，不滚动
    return (uint8_t)(len - visible);
}

/* 右对齐起点：总像素宽装得下就从右边对齐，否则返回 0 */
uint16_t UiLayout_RightX(uint16_t width_px, uint8_t len, uint8_t scale)
{
    uint16_t w = (uint16_t)len * UI_CHAR_W * scale;   // 整行像素宽
    if (w >= width_px) return 0;
    return (uint16_t)(width_px - w);
}

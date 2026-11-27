#include "Font.h"          // 本模块接口
#include "Font_gen.inc"    // 自动生成的字模数组（tools/fontgen.c）

/* 字形个数（由生成文件中的数组长度推导） */
#define FONT_ASCII_COUNT 95
#define FONT_CN_COUNT    (sizeof(Font_Cn_Codes) / sizeof(Font_Cn_Codes[0]))

/* 取 ASCII 字形：越界一律回退到 '?'，保证任何输入都能画出东西 */
const uint8_t *Font_Ascii(char c)
{
    if (c < 0x20 || c > 0x7E) c = '?';
    return &Font_Ascii_8x16[(uint8_t)(c - 0x20) * FONT_ASCII_H];
}

/* 按 Unicode 码点线性查找中文字形；未收录返回 0 */
const uint8_t *Font_Cn(uint16_t uni)
{
    uint8_t i;   // 字表很小（10 个），线性扫描足够
    for (i = 0; i < FONT_CN_COUNT; i++)
    {
        if (Font_Cn_Codes[i] == uni)
            return &Font_Cn_Bits[i * 32];
    }
    return 0;
}

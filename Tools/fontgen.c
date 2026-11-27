/*
 * fontgen.c —— 主机端点阵字库生成工具（仅 Windows，不进 Keil 工程）
 *
 * 编译运行：
 *   cd tools
 *   gcc -O2 -o fontgen.exe fontgen.c -lgdi32
 *   ./fontgen.exe ..\User
 *
 * 原理：用系统字体 SimHei（16px，非抗锯齿）逐字符渲染到 1bpp 位图，
 *      再按行提取为点阵字节，输出两个 C 数组到 <outdir>/Font_gen.inc：
 *        Font_Ascii_8x16[95*16]   ASCII 0x20..0x7E，1 字节/行（MSB=最左像素）
 *        Font_Cn_Codes[10]        中文字符的 Unicode 码点表
 *        Font_Cn_Bits[10*32]      对应点阵，2 字节/行（高字节=最左 8 像素）
 *      同时在控制台打印若干字形的预览，便于人工确认取模正确。
 *
 * 说明：本机 Python 不可用（WindowsApps 占位符，exit 9009），
 *      因此改用 Win32 GDI 做离线取模。
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* 需要的中文字符（只保留"必要的"8 个，其余标签一律英文） */
static const unsigned short CN_CODES[] = {
    0x57FA, /* 基 */ 0x7840, /* 础 */
    0x51FD, /* 函 */ 0x6570, /* 数 */
    0x8BB0, /* 记 */ 0x5FC6, /* 忆 */
    0x9519, /* 错 */ 0x8BEF, /* 误 */
};
#define CN_COUNT ((int)(sizeof(CN_CODES) / sizeof(CN_CODES[0])))

#define FONT_PX    16      /* 字体高度（像素） */
#define PREVIEW_N  6       /* 预览前几个中文字符 */

/* 创建非抗锯齿 SimHei 字体 */
static HFONT MakeFont(int px)
{
    return CreateFontW(px, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       NONANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
                       L"SimHei");
}

/*
 * 把单个字符渲染成 w x h 的 1bpp 点阵，写入 out：
 *   isCn=0 -> 1 字节/行，MSB 为最左像素
 *   isCn=1 -> 2 字节/行，高字节为最左 8 像素
 * 返回 0 成功；字体缺字时返回非 0。
 */
static int RenderGlyph(HDC hdc, HFONT font, int w, int h, int isCn,
                       unsigned short uni, unsigned char *out)
{
    BITMAPINFO *bi;
    void       *bits = NULL;   /* 位图像素缓冲（CreateDIBSection 出参） */
    HBITMAP     hbm  = NULL;   /* 位图句柄（用于 Select/Delete） */
    HDC         mem   = CreateCompatibleDC(hdc);
    HGDIOBJ     oldF, oldB;
    int         stride, x, y, ret = -1;
    TEXTMETRICW tm;
    int         yc;

    bi = (BITMAPINFO *)calloc(1, sizeof(BITMAPINFO) + 2 * sizeof(RGBQUAD));
    if (!mem || !bi) goto done;

    /* 1bpp、自上而下（负高度）、黑/白两色调色板 */
    bi->bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bi->bmiHeader.biWidth       = w;
    bi->bmiHeader.biHeight      = -h;
    bi->bmiHeader.biPlanes      = 1;
    bi->bmiHeader.biBitCount    = 1;
    bi->bmiHeader.biCompression = BI_RGB;
    bi->bmiHeader.biClrUsed     = 2;
    bi->bmiColors[0].rgbBlue = bi->bmiColors[0].rgbGreen = bi->bmiColors[0].rgbRed = 0;
    bi->bmiColors[1].rgbBlue = bi->bmiColors[1].rgbGreen = bi->bmiColors[1].rgbRed = 255;

    hbm = CreateDIBSection(mem, bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!hbm || !bits) goto done;

    oldB = SelectObject(mem, hbm);
    PatBlt(mem, 0, 0, w, h, BLACKNESS);          /* 先铺黑底 */

    oldF = SelectObject(mem, font);
    SetBkMode(mem, TRANSPARENT);
    SetTextColor(mem, RGB(255, 255, 255));       /* 白色字 = 调色板索引 1 */
    SetTextAlign(mem, TA_LEFT | TA_TOP);

    GetTextMetricsW(mem, &tm);
    yc = (h - ((int)tm.tmAscent + (int)tm.tmDescent)) / 2;   /* 垂直居中 */

    if (isCn)
    {
        wchar_t wc = (wchar_t)uni;
        if (!TextOutW(mem, 0, yc, &wc, 1)) goto done;
    }
    else
    {
        wchar_t wc = (wchar_t)uni;
        if (!TextOutW(mem, 0, yc, &wc, 1)) goto done;
    }

    /* 提取点阵 */
    stride = ((w + 31) / 32) * 4;                /* 每行按 4 字节对齐 */
    {
        const unsigned char *p = (const unsigned char *)bits;
        for (y = 0; y < h; y++)
        {
            const unsigned char *row = p + y * stride;
            if (isCn)
            {
                unsigned char hi = 0, lo = 0;
                for (x = 0; x < 8;  x++) if ((row[x >> 3] >> (7 - (x & 7))) & 1) hi |= (unsigned char)(0x80 >> x);
                for (x = 8; x < 16; x++) if ((row[x >> 3] >> (7 - (x & 7))) & 1) lo |= (unsigned char)(0x80 >> (x - 8));
                out[y * 2]     = hi;
                out[y * 2 + 1] = lo;
            }
            else
            {
                unsigned char b = 0;
                for (x = 0; x < 8; x++) if ((row[x >> 3] >> (7 - (x & 7))) & 1) b |= (unsigned char)(0x80 >> x);
                out[y] = b;
            }
        }
    }
    ret = 0;

    SelectObject(mem, oldF);
    SelectObject(mem, oldB);

done:
    if (hbm)  DeleteObject(hbm);
    if (mem)  DeleteDC(mem);
    free(bi);
    return ret;
}

/* 控制台预览：16x16 或 8x16 点阵打印成 #/. 便于人工检查 */
static void Preview(const char *tag, const unsigned char *g, int w, int h, int bytesPerRow)
{
    int y, b;
    printf("  %s\n", tag);
    for (y = 0; y < h; y++)
    {
        printf("   ");
        for (b = 0; b < bytesPerRow; b++)
        {
            int bit;
            for (bit = 7; bit >= 0; bit--)
                putchar(((g[y * bytesPerRow + b] >> bit) & 1) ? '#' : '.');
        }
        putchar('\n');
    }
}

int main(int argc, char **argv)
{
    const char *outdir = (argc > 1) ? argv[1] : "..\\User";
    char        path[MAX_PATH];
    FILE       *f;
    HDC         hdc;
    HFONT       font;
    int         i, y;
    unsigned char g[64];
    unsigned short ascii;

    setvbuf(stdout, NULL, _IONBF, 0);   /* 关缓冲：崩溃时也能看到已打印内容 */
    printf("==== fontgen ====\n");

    hdc  = GetDC(NULL);
    font = MakeFont(FONT_PX);
    if (!hdc || !font) { printf("ERROR: GDI 初始化失败\n"); return 1; }

    snprintf(path, MAX_PATH, "%s\\Font_gen.inc", outdir);
    f = fopen(path, "wb");
    if (!f) { printf("ERROR: 无法写入 %s\n", path); return 1; }

    fprintf(f, "/* 本文件由 tools/fontgen.c 自动生成，请勿手工修改 */\n\n");

    /* ---------- ASCII 8x16 ---------- */
    fprintf(f, "/* ASCII 0x20..0x7E, 95 glyphs, 8x16, 1 byte/row (MSB=left) */\n");
    fprintf(f, "const uint8_t Font_Ascii_8x16[95 * 16] = {\n");
    for (ascii = 0x20; ascii <= 0x7E; ascii++)
    {
        if (RenderGlyph(hdc, font, 8, 16, 0, ascii, g)) { printf("ERROR: ASCII 0x%02X 渲染失败\n", ascii); return 1; }
        fprintf(f, "    /* 0x%02X '%c' */ ", ascii, (ascii >= 32 && ascii < 127) ? (char)ascii : ' ');
        for (y = 0; y < 16; y++) fprintf(f, "0x%02X,%s", g[y], (y == 15) ? "\n" : " ");
    }
    fprintf(f, "};\n\n");

    /* ---------- 中文 16x16 ---------- */
    fprintf(f, "/* %d CJK glyphs, 16x16, 2 bytes/row (hi byte = left 8 px) */\n", CN_COUNT);
    fprintf(f, "const uint16_t Font_Cn_Codes[%d] = {", CN_COUNT);
    for (i = 0; i < CN_COUNT; i++) fprintf(f, "0x%04X,%s", CN_CODES[i], ((i + 1) % 6) ? " " : "\n ");
    fprintf(f, "};\n\n");
    fprintf(f, "const uint8_t Font_Cn_Bits[%d * 32] = {\n", CN_COUNT);
    for (i = 0; i < CN_COUNT; i++)
    {
        if (RenderGlyph(hdc, font, 16, 16, 1, CN_CODES[i], g)) { printf("ERROR: 中文 U+%04X 渲染失败\n", CN_CODES[i]); return 1; }
        fprintf(f, "    /* U+%04X */ ", CN_CODES[i]);
        for (y = 0; y < 16; y++) fprintf(f, "0x%02X,0x%02X,%s", g[y * 2], g[y * 2 + 1], (y == 15) ? "\n" : " ");
    }
    fprintf(f, "};\n");

    fclose(f);
    printf("OK  已生成 %s\n", path);
    printf("    ASCII 8x16 : %d 字形 = %d 字节\n", 95, 95 * 16);
    printf("    中文 16x16 : %d 字形 = %d 字节\n\n", CN_COUNT, CN_COUNT * 32);

    /* ---------- 人工核对用预览 ---------- */
    printf("---- 预览: ASCII ----\n");
    RenderGlyph(hdc, font, 8, 16, 0, (unsigned short)'A', g); Preview("'A'", g, 8, 16, 1);
    RenderGlyph(hdc, font, 8, 16, 0, (unsigned short)'8', g); Preview("'8'", g, 8, 16, 1);
    RenderGlyph(hdc, font, 8, 16, 0, (unsigned short)'=', g); Preview("'='", g, 8, 16, 1);

    printf("---- 预览: 中文 (前 %d 个) ----\n", PREVIEW_N);
    for (i = 0; i < CN_COUNT && i < PREVIEW_N; i++)
    {
        RenderGlyph(hdc, font, 16, 16, 1, CN_CODES[i], g);
        sprintf(path, "U+%04X", CN_CODES[i]);
        Preview(path, g, 16, 16, 2);
    }

    DeleteObject(font);
    ReleaseDC(NULL, hdc);
    return 0;
}

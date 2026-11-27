#include "Lcd.h"      // 本模块接口与引脚定义
#include "Delay.h"    // Delay_ms：复位与上电时序
#include "Font.h"     // 点阵字库
#include "Serial.h"   // 诊断打印（LCD_DIAG）

/* 旋转方向对应的 MADCTL 值（含 BGR 位，适配常见模块配色） */
#if   (BOARD_LCD_ROTATION == 0)
#define LCD_MADCTL 0x48
#elif (BOARD_LCD_ROTATION == 1)
#define LCD_MADCTL 0x28
#elif (BOARD_LCD_ROTATION == 2)
#define LCD_MADCTL 0x88
#else
#define LCD_MADCTL 0xE8
#endif

/* 片选 / 数据命令 引脚快速操作 */
#define CS_LOW()   GPIO_ResetBits(BOARD_LCD_CS_PORT,  BOARD_LCD_CS_PIN)
#define CS_HIGH()  GPIO_SetBits(BOARD_LCD_CS_PORT,    BOARD_LCD_CS_PIN)
#define DC_CMD()   GPIO_ResetBits(BOARD_LCD_DC_PORT,  BOARD_LCD_DC_PIN)   // DC=0 -> 命令
#define DC_DATA()  GPIO_SetBits(BOARD_LCD_DC_PORT,    BOARD_LCD_DC_PIN)   // DC=1 -> 数据

/* ILI9341 初始化序列项：一条命令 + n 个参数 */
typedef struct
{
    uint8_t cmd;        // 命令字
    uint8_t n;          // 参数个数
    uint8_t d[15];      // 参数（最多 15 个）
} LcdInitItem;

/* 经典 ILI9341 初始化序列（电源/时序/Gamma/像素格式/MADCTL） */
static const LcdInitItem s_init[] = {
    {0xCF, 3,  {0x00, 0xC1, 0x30}},                              /* Power control B */
    {0xED, 4,  {0x64, 0x03, 0x12, 0x81}},                        /* Power on sequence */
    {0xE8, 3,  {0x85, 0x00, 0x78}},                              /* Driver timing A */
    {0xCB, 5,  {0x39, 0x2C, 0x00, 0x34, 0x02}},                  /* Power control A */
    {0xF7, 1,  {0x20}},                                          /* Pump ratio */
    {0xEA, 2,  {0x00, 0x00}},                                    /* Driver timing B */
    {0xC0, 1,  {0x23}},                                          /* Power control 1 */
    {0xC1, 1,  {0x10}},                                          /* Power control 2 */
    {0xC5, 2,  {0x3E, 0x28}},                                    /* VCOM control 1 */
    {0xC7, 1,  {0x86}},                                          /* VCOM control 2 */
    {0x36, 1,  {LCD_MADCTL}},                                    /* Memory access control（旋转） */
    {0x3A, 1,  {0x55}},                                          /* Pixel format = 16bpp RGB565 */
    {0xB1, 2,  {0x00, 0x18}},                                    /* Frame rate */
    {0xB6, 3,  {0x08, 0x82, 0x27}},                              /* Display function */
    {0xF2, 1,  {0x00}},                                          /* 3G Gamma disable */
    {0x26, 1,  {0x01}},                                          /* Gamma set */
    {0xE0, 15, {0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 0x4E, 0xF1,
                0x37, 0x07, 0x10, 0x03, 0x0E, 0x09, 0x00}},      /* Positive gamma */
    {0xE1, 15, {0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 0x31, 0xC1,
                0x48, 0x08, 0x0F, 0x0C, 0x31, 0x36, 0x0F}},      /* Negative gamma */
};

/* ============================ 底层 SPI ============================ */

/* 阻塞发送一个字节（只等发送寄存器空，保证吞吐） */
static void Spi_Tx(uint8_t d)
{
    while (SPI_I2S_GetFlagStatus(BOARD_LCD_SPI, SPI_I2S_FLAG_TXE) == RESET);
    SPI_I2S_SendData(BOARD_LCD_SPI, d);
}

/* 等待最后一个字节真正发完（拉高 CS 前调用） */
static void Spi_Wait(void)
{
    while (SPI_I2S_GetFlagStatus(BOARD_LCD_SPI, SPI_I2S_FLAG_BSY) == SET);
}

/* 发命令 */
static void Lcd_WrCmd(uint8_t c)
{
    CS_LOW(); DC_CMD(); Spi_Tx(c); Spi_Wait(); CS_HIGH();
}

/* 发一个数据字节 */
static void Lcd_WrData(uint8_t d)
{
    CS_LOW(); DC_DATA(); Spi_Tx(d); Spi_Wait(); CS_HIGH();
}

/* 全双工收发一个字节（发 0xFF 换回 1 字节，用于读回显存/寄存器）
 * 注意：全双工下每个发送字节都会同时收到一个字节，写屏时这些字节堆在 DR/OVR 里，
 *       所以读之前必须先清空接收流水，否则读到的是陈旧的垃圾值。 */
static void Spi_Drain(void)
{
    while (SPI_I2S_GetFlagStatus(BOARD_LCD_SPI, SPI_I2S_FLAG_RXNE) == SET)
        (void)SPI_I2S_ReceiveData(BOARD_LCD_SPI);
    (void)SPI_I2S_GetFlagStatus(BOARD_LCD_SPI, SPI_I2S_FLAG_OVR);   /* 读 SR+DR 清 OVR */
    (void)SPI_I2S_ReceiveData(BOARD_LCD_SPI);
}

static uint8_t Spi_Rx(void)
{
    Spi_Drain();
    while (SPI_I2S_GetFlagStatus(BOARD_LCD_SPI, SPI_I2S_FLAG_TXE) == RESET);
    SPI_I2S_SendData(BOARD_LCD_SPI, 0xFF);
    while (SPI_I2S_GetFlagStatus(BOARD_LCD_SPI, SPI_I2S_FLAG_RXNE) == RESET);
    return (uint8_t)SPI_I2S_ReceiveData(BOARD_LCD_SPI);
}

/* 读 04h：3 个字节（dummy + 2 字节 ID）。ILI9341 正常应为 00 93 41 */
void Lcd_ReadID(uint8_t *b)
{
    CS_LOW(); DC_CMD(); Spi_Tx(0x04); Spi_Wait();
    DC_DATA();
    b[0] = Spi_Rx();
    b[1] = Spi_Rx();
    b[2] = Spi_Rx();
    Spi_Wait(); CS_HIGH();
}

/* 读一个寄存器：命令 + 1 个 dummy 字节 + 数据 */
uint8_t Lcd_ReadReg(uint8_t cmd)
{
    uint8_t v;
    CS_LOW(); DC_CMD(); Spi_Tx(cmd); Spi_Wait();
    DC_DATA();
    (void)Spi_Rx();                 /* dummy */
    v = Spi_Rx();                   /* 数据 */
    Spi_Wait(); CS_HIGH();
    return v;
}

/* 诊断打印：把 RDID 与写入过的寄存器读回值打到串口（串口发 '#' 可随时重打） */
void Lcd_DiagPrint(void)
{
    uint8_t id[3];

    Lcd_ReadID(id);
    Serial_Printf("\r\n[LCD] RDID=%02X %02X %02X", id[0], id[1], id[2]);
    Serial_Printf(" MADCTL(read)=%02X COLMOD(read)=%02X",
                  Lcd_ReadReg(0x0B), Lcd_ReadReg(0x0C));
    Serial_Printf(" DPM(read)=%02X\r\n", Lcd_ReadReg(0x0A));
}

/* 发一个 16 位数据（高字节在前） */
static void Lcd_WrData16(uint16_t v)
{
    Lcd_WrData((uint8_t)(v >> 8));
    Lcd_WrData((uint8_t)(v & 0xFF));
}

/* 连续写入 n 个相同颜色的像素（CS 全程拉低，效率高） */
static void Lcd_WriteColorN(uint16_t color, uint32_t n)
{
    uint8_t hi = (uint8_t)(color >> 8);
    uint8_t lo = (uint8_t)(color & 0xFF);

    CS_LOW(); DC_DATA();
    while (n--) { Spi_Tx(hi); Spi_Tx(lo); }
    Spi_Wait(); CS_HIGH();
}

/* ============================ 硬件初始化 ============================ */

static void Lcd_GpioInit(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(BOARD_LCD_RCC, ENABLE);

    /* SCK / MOSI：复用推挽 */
    gpio.GPIO_Pin   = BOARD_LCD_SCK_PIN | BOARD_LCD_MOSI_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BOARD_LCD_GPIO, &gpio);

    /* MISO：浮空输入（SPI1 全双工；只写屏时不用，留给触摸/回读） */
    gpio.GPIO_Pin   = BOARD_LCD_MISO_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_IN_FLOATING;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BOARD_LCD_MISO_PORT, &gpio);

    /* CS/DC/BLK：推挽输出（GPIOA） */
    gpio.GPIO_Pin   = BOARD_LCD_CS_PIN | BOARD_LCD_DC_PIN | BOARD_LCD_BLK_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BOARD_LCD_GPIO, &gpio);

    /* RST：PB9 推挽输出（从 PA6 移过来，PA6 改作 SPI1_MISO） */
    gpio.GPIO_Pin   = BOARD_LCD_RST_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BOARD_LCD_RST_PORT, &gpio);

    CS_HIGH();                    /* 未选中 */
    DC_DATA();
    GPIO_SetBits(BOARD_LCD_RST_PORT, BOARD_LCD_RST_PIN);      /* 复位脚先置高 */
    GPIO_ResetBits(BOARD_LCD_BLK_PORT, BOARD_LCD_BLK_PIN);    /* 背光先关，避免上电白屏闪烁 */
}

static void Lcd_SpiInit(void)
{
    SPI_InitTypeDef spi;

    spi.SPI_Direction         = SPI_Direction_2Lines_FullDuplex;
    spi.SPI_Mode              = SPI_Mode_Master;
    spi.SPI_DataSize          = SPI_DataSize_8b;
    spi.SPI_CPOL              = SPI_CPOL_Low;
    spi.SPI_CPHA              = SPI_CPHA_1Edge;
    spi.SPI_NSS               = SPI_NSS_Soft;
    spi.SPI_BaudRatePrescaler = BOARD_LCD_SPI_PRESCALER;
    spi.SPI_FirstBit          = SPI_FirstBit_MSB;
    spi.SPI_CRCPolynomial     = 7;
    SPI_Init(BOARD_LCD_SPI, &spi);

    /* 软件 NSS 时内部 SSI 必须置高，否则主机模式会误判为多主冲突 */
    SPI_NSSInternalSoftwareConfig(BOARD_LCD_SPI, SPI_NSSInternalSoft_Set);

    SPI_Cmd(BOARD_LCD_SPI, ENABLE);
}

/* ============================ 对外绘制接口 ============================ */

void Lcd_SetWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    Lcd_WrCmd(0x2A); Lcd_WrData16(x0); Lcd_WrData16(x1);   /* Column address set */
    Lcd_WrCmd(0x2B); Lcd_WrData16(y0); Lcd_WrData16(y1);   /* Page address set   */
    Lcd_WrCmd(0x2C);                                       /* Memory write       */
}

void Lcd_FillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    if (w == 0 || h == 0) return;
    if (x >= LCD_W || y >= LCD_H) return;
    if ((uint32_t)x + w > LCD_W) w = (uint16_t)(LCD_W - x);
    if ((uint32_t)y + h > LCD_H) h = (uint16_t)(LCD_H - y);

    Lcd_SetWindow(x, y, (uint16_t)(x + w - 1), (uint16_t)(y + h - 1));
    Lcd_WriteColorN(color, (uint32_t)w * h);
}

void Lcd_Fill(uint16_t color)
{
    Lcd_FillRect(0, 0, LCD_W, LCD_H, color);
}

void Lcd_DrawRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    if (w == 0 || h == 0) return;
    Lcd_FillRect(x, y, w, 1, color);                 /* 上 */
    Lcd_FillRect(x, (uint16_t)(y + h - 1), w, 1, color);  /* 下 */
    Lcd_FillRect(x, y, 1, h, color);                 /* 左 */
    Lcd_FillRect((uint16_t)(x + w - 1), y, 1, h, color);  /* 右 */
}

void Lcd_DrawPoint(uint16_t x, uint16_t y, uint16_t color)
{
    Lcd_FillRect(x, y, 1, 1, color);
}

/*
 * 画一个 1bpp 字形（通用，供 ASCII 与中文共用）。
 * gw/gh 为字形宽高，bpr 为每行字节数；scale 为整数倍放大（最近邻）。
 * 整字在一个窗口内流式写入，避免逐像素设置窗口带来的巨大开销。
 */
static void Lcd_DrawGlyph(uint16_t x, uint16_t y, const uint8_t *g,
                          uint8_t gw, uint8_t gh, uint8_t bpr,
                          uint8_t scale, uint16_t fg, uint16_t bg)
{
    uint16_t w = (uint16_t)gw * scale;
    uint16_t h = (uint16_t)gh * scale;
    uint8_t  fgHi = (uint8_t)(fg >> 8), fgLo = (uint8_t)(fg & 0xFF);
    uint8_t  bgHi = (uint8_t)(bg >> 8), bgLo = (uint8_t)(bg & 0xFF);
    uint8_t  r, c, sy, sx;

    if (scale == 0) return;
    if ((uint32_t)x + w > LCD_W || (uint32_t)y + h > LCD_H) return;   /* 超出屏幕则不画 */

    Lcd_SetWindow(x, y, (uint16_t)(x + w - 1), (uint16_t)(y + h - 1));
    CS_LOW(); DC_DATA();

    for (r = 0; r < gh; r++)                       /* 逐行 */
    {
        for (sy = 0; sy < scale; sy++)             /* 每行纵向放大 scale 次 */
        {
            for (c = 0; c < gw; c++)               /* 逐列 */
            {
                uint8_t on = (uint8_t)((g[(uint16_t)r * bpr + (c >> 3)] >> (7 - (c & 7))) & 1);
                uint8_t hi = on ? fgHi : bgHi;
                uint8_t lo = on ? fgLo : bgLo;
                for (sx = 0; sx < scale; sx++)     /* 每列横向放大 scale 次 */
                {
                    Spi_Tx(hi);
                    Spi_Tx(lo);
                }
            }
        }
    }
    Spi_Wait(); CS_HIGH();
}

void Lcd_DrawChar(uint16_t x, uint16_t y, char c, uint8_t scale, uint16_t fg, uint16_t bg)
{
    Lcd_DrawGlyph(x, y, Font_Ascii(c), FONT_ASCII_W, FONT_ASCII_H, 1, scale, fg, bg);
}

void Lcd_DrawString(uint16_t x, uint16_t y, const char *s, uint8_t scale, uint16_t fg, uint16_t bg)
{
    while (*s)
    {
        Lcd_DrawChar(x, y, *s, scale, fg, bg);
        x = (uint16_t)(x + FONT_ASCII_W * scale);
        s++;
    }
}

void Lcd_DrawCn(uint16_t x, uint16_t y, const uint16_t *codes, uint8_t n,
                uint8_t scale, uint16_t fg, uint16_t bg)
{
    uint8_t i;
    for (i = 0; i < n; i++)
    {
        const uint8_t *g = Font_Cn(codes[i]);
        if (g)
            Lcd_DrawGlyph(x, y, g, FONT_CN_W, FONT_CN_H, 2, scale, fg, bg);
        x = (uint16_t)(x + FONT_CN_W * scale);
    }
}



void Lcd_Init(void)
{
    uint8_t i, j;

    Lcd_GpioInit();
    Lcd_SpiInit();

    /* 硬件复位脉冲 */
    GPIO_ResetBits(BOARD_LCD_RST_PORT, BOARD_LCD_RST_PIN);
    Delay_ms(20);
    GPIO_SetBits(BOARD_LCD_RST_PORT, BOARD_LCD_RST_PIN);
    Delay_ms(150);

    /* 再补一次软件复位：RST 脚若虚接/悬空，靠这条也能把控制器拉回确定状态 */
    Lcd_WrCmd(0x01);
    Delay_ms(150);

    /* 初始化寄存器序列 */
    for (i = 0; i < sizeof(s_init) / sizeof(s_init[0]); i++)
    {
        Lcd_WrCmd(s_init[i].cmd);
        for (j = 0; j < s_init[i].n; j++)
            Lcd_WrData(s_init[i].d[j]);
    }

    Lcd_WrCmd(0x11);   Delay_ms(120);   /* Sleep out */
    Lcd_WrCmd(0x29);   Delay_ms(50);    /* Display on */

    GPIO_SetBits(BOARD_LCD_BLK_PORT, BOARD_LCD_BLK_PIN);   /* 背光常亮 */
}

#if LCD_MIN_TEST
/*
 * 最小化点屏测试：硬件复位后只发 4 条命令，然后死循环刷色。
 * 不含软复位(0x01)、不含电源/Gamma 长序列、不调用任何 UI —— 只验证
 * "字节写进显存后能不能出颜色"。
 */
void Lcd_MinTest(void)
{
    static const uint16_t cols[5] = { LCD_RED, LCD_GREEN, LCD_BLUE, LCD_WHITE, LCD_BLACK };
    uint8_t  i = 0;
    uint16_t n = 0;

    Lcd_GpioInit();
    Lcd_SpiInit();

    GPIO_ResetBits(BOARD_LCD_RST_PORT, BOARD_LCD_RST_PIN);   /* 硬件复位脉冲 */
    Delay_ms(50);
    GPIO_SetBits(BOARD_LCD_RST_PORT, BOARD_LCD_RST_PIN);
    Delay_ms(200);

    Lcd_WrCmd(0x11);  Delay_ms(300);      /* Sleep out        */
    Lcd_WrCmd(0x3A);  Lcd_WrData(0x55);   /* 16bpp RGB565     */
    Delay_ms(60);
    Lcd_WrCmd(0x36);  Lcd_WrData(0x28);   /* 横屏 + BGR       */
    Delay_ms(60);
    Lcd_WrCmd(0x29);  Delay_ms(200);      /* Display on       */
    GPIO_SetBits(BOARD_LCD_BLK_PORT, BOARD_LCD_BLK_PIN);      /* 背光开 */

    Serial_Printf("\r\n[MIN] minimal init done (slow SPI 1.1MHz)\r\n");
    while (1)
    {
        Lcd_Fill(cols[i]);
        Delay_ms(600);
        Serial_Printf("[MIN] #%u fill=%u\r\n", (unsigned)n, (unsigned)i);
        n++;
        i = (uint8_t)((i + 1) % 5);
    }
}
#endif

#if LCD_SELFTEST
/* 点屏自检：满屏纯色 -> 色条 -> 文字，用于首次接线验证 */
void Lcd_SelfTest(void)
{
    static const uint16_t bar[8] = {
        LCD_WHITE, LCD_YELLOW, LCD_CYAN, LCD_GREEN,
        LCD_RED, LCD_BLUE, LCD_GRAY, LCD_ORANGE
    };
    uint8_t i;

    Lcd_Fill(LCD_RED);   Delay_ms(300);   /* 纯色：验证初始化与背光 */
    Lcd_Fill(LCD_GREEN); Delay_ms(300);
    Lcd_Fill(LCD_BLUE);  Delay_ms(300);
    Lcd_Fill(LCD_WHITE); Delay_ms(300);
    Lcd_Fill(LCD_BLACK); Delay_ms(300);

    for (i = 0; i < 8; i++)               /* 8 段色条：验证列地址与配色 */
        Lcd_FillRect((uint16_t)(i * (LCD_W / 8)), 0, (uint16_t)(LCD_W / 8),
                     (uint16_t)(LCD_H / 2), bar[i]);

    Lcd_DrawString(8, 130, "0123456789", 2, LCD_WHITE, LCD_BLACK);   /* 验证字库 */
    Lcd_DrawString(8, 170, "ILI9341 SPI OK", 1, LCD_CYAN, LCD_BLACK);
    Delay_ms(2000);
}
#else
void Lcd_SelfTest(void) {}   /* 关闭时不占空间 */
#endif

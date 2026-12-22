/*====================================================================*
 * bsp_ili9341_lcd.c —— 野火指南者 ILI9341 TFT LCD 驱动 (FSMC 16bit)
 * 依据野火指南者原理图 FSMC 网络表编写。
 *====================================================================*/
#include "bsp_ili9341_lcd.h"
#include "font_ascii.h"
#include "stm32f10x_fsmc.h"

/* 引脚宏（FSMC 固定映射，不可更改） */
#define LCD_CS_PORT   GPIOD
#define LCD_CS_PIN    GPIO_Pin_7    /* FSMC_NE1 */
#define LCD_RS_PORT   GPIOD
#define LCD_RS_PIN    GPIO_Pin_11   /* FSMC_A16 */
#define LCD_RD_PORT   GPIOD
#define LCD_RD_PIN    GPIO_Pin_4    /* FSMC_NOE */
#define LCD_WR_PORT   GPIOD
#define LCD_WR_PIN    GPIO_Pin_5    /* FSMC_NWE */
#define LCD_RST_PORT  GPIOE
#define LCD_RST_PIN   GPIO_Pin_1
#define LCD_BL_PORT   GPIOD
#define LCD_BL_PIN    GPIO_Pin_12

#define LCD_RST_SET()  GPIO_SetBits(LCD_RST_PORT, LCD_RST_PIN)
#define LCD_RST_CLR()  GPIO_ResetBits(LCD_RST_PORT, LCD_RST_PIN)
/* 野火指南者 3.2寸屏：LCD_BK(PD12) 经 NPN 三极管驱动，低电平点亮背光。
   之前极性写反导致初始化后背光被关 -> 全黑。 */
#define LCD_BL_ON()    GPIO_ResetBits(LCD_BL_PORT, LCD_BL_PIN)   /* 低电平点亮 */
#define LCD_BL_OFF()   GPIO_SetBits(LCD_BL_PORT, LCD_BL_PIN)     /* 高电平熄灭 */

/* 简单延时（调度器启动前调用，不依赖 RTOS） */
static void lcd_delay_ms(volatile uint32_t n)
{
    volatile uint32_t i;
    while (n--)
    {
        for (i = 0u; i < 8000u; i++) { }
    }
}

/*==================== GPIO + FSMC 初始化 ====================*/
static void LCD_GPIO_Config(void)
{
    GPIO_InitTypeDef g;

    /* 时钟：GPIOB/D/E + AFIO + FSMC
       注意：此工程所用标准库版本中 FSMC 时钟在 RCC->AHBENR 的 bit8
       (RCC_AHBENR_FSMCEN)，而非新版库的 AHB3。 */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB | RCC_APB2Periph_GPIOD |
                           RCC_APB2Periph_GPIOE | RCC_APB2Periph_AFIO, ENABLE);
    RCC->AHBENR |= RCC_AHBENR_FSMCEN;

    /* FSMC 数据线 D0-D3: PD14,PD15,PD0,PD1 */
    g.GPIO_Pin = GPIO_Pin_14 | GPIO_Pin_15 | GPIO_Pin_0 | GPIO_Pin_1;
    g.GPIO_Mode = GPIO_Mode_AF_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOD, &g);

    /* FSMC 数据线 D13-D15: PD8,PD9,PD10 */
    g.GPIO_Pin = GPIO_Pin_8 | GPIO_Pin_9 | GPIO_Pin_10;
    GPIO_Init(GPIOD, &g);

    /* FSMC 控制线：NE1(CS)=PD7, NOE(RD)=PD4, NWE(WR)=PD5, A16(RS)=PD11
       注意：PD5(NWE) 是写信号，必须配成复用推挽，否则屏幕收不到命令全黑 */
    g.GPIO_Pin = GPIO_Pin_7 | GPIO_Pin_4 | GPIO_Pin_5 | GPIO_Pin_11;
    GPIO_Init(GPIOD, &g);

    /* FSMC 数据线 D4-D12: PE7..PE15 */
    g.GPIO_Pin = GPIO_Pin_7  | GPIO_Pin_8  | GPIO_Pin_9  | GPIO_Pin_10 |
                 GPIO_Pin_11 | GPIO_Pin_12 | GPIO_Pin_13 | GPIO_Pin_14 |
                 GPIO_Pin_15;
    GPIO_Init(GPIOE, &g);

    /* CS=PD7 已在上面 FSMC 控制线中配置为复用推挽（FSMC_NE1），
       不再使用 PB1（PB1 并非 FSMC 引脚，之前的配置无效）。 */

    /* 普通 GPIO：RST=PE1, BL=PD12 推挽输出 */
    g.GPIO_Pin = GPIO_Pin_1;
    g.GPIO_Mode = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOE, &g);

    g.GPIO_Pin = GPIO_Pin_12;
    GPIO_Init(GPIOD, &g);

    LCD_BL_OFF();
}

static void LCD_FSMC_Config(void)
{
    FSMC_NORSRAMInitTypeDef  fsmc;
    FSMC_NORSRAMTimingInitTypeDef timing;

    timing.FSMC_AddressSetupTime      = 0x02u;
    timing.FSMC_AddressHoldTime       = 0x00u;
    timing.FSMC_DataSetupTime         = 0x05u;
    timing.FSMC_BusTurnAroundDuration = 0x00u;
    timing.FSMC_CLKDivision           = 0x00u;
    timing.FSMC_DataLatency           = 0x00u;
    timing.FSMC_AccessMode            = FSMC_AccessMode_B;

    fsmc.FSMC_Bank                  = FSMC_Bank1_NORSRAM1;
    fsmc.FSMC_DataAddressMux        = FSMC_DataAddressMux_Disable;
    fsmc.FSMC_MemoryType            = FSMC_MemoryType_NOR;
    fsmc.FSMC_MemoryDataWidth       = FSMC_MemoryDataWidth_16b;
    fsmc.FSMC_BurstAccessMode       = FSMC_BurstAccessMode_Disable;
    fsmc.FSMC_WaitSignalPolarity    = FSMC_WaitSignalPolarity_Low;
    fsmc.FSMC_WrapMode              = FSMC_WrapMode_Disable;
    fsmc.FSMC_WaitSignalActive      = FSMC_WaitSignalActive_BeforeWaitState;
    fsmc.FSMC_WriteOperation        = FSMC_WriteOperation_Enable;
    fsmc.FSMC_WaitSignal            = FSMC_WaitSignal_Disable;
    fsmc.FSMC_ExtendedMode          = FSMC_ExtendedMode_Disable;
    fsmc.FSMC_WriteBurst            = FSMC_WriteBurst_Disable;
    fsmc.FSMC_ReadWriteTimingStruct = &timing;
    fsmc.FSMC_WriteTimingStruct     = &timing;

    FSMC_NORSRAMInit(&fsmc);
    FSMC_NORSRAMCmd(FSMC_Bank1_NORSRAM1, ENABLE);
}

/*==================== 底层读写 ====================*/
static void LCD_WR_REG(uint16_t reg)
{
    FSMC_LCD_CMD_ADDR = reg;
}

static void LCD_WR_DATA(uint16_t data)
{
    FSMC_LCD_DATA_ADDR = data;
}

/*==================== ILI9341 初始化序列 ====================*/
static void LCD_ILI9341_Init(void)
{
    /* 硬件复位 */
    LCD_RST_SET(); lcd_delay_ms(10);
    LCD_RST_CLR(); lcd_delay_ms(50);
    LCD_RST_SET(); lcd_delay_ms(120);

    /* 以下为野火官方 ILI9341/ST7789V 通用初始化序列（经过验证）。
       原序列的 0xCF/0xED/0xE8 参数错乱，导致屏幕上电电压错误而全黑。 */
    LCD_WR_REG(0xCF);
    LCD_WR_DATA(0x00); LCD_WR_DATA(0x81); LCD_WR_DATA(0x30);

    LCD_WR_REG(0xED);
    LCD_WR_DATA(0x64); LCD_WR_DATA(0x03); LCD_WR_DATA(0x12); LCD_WR_DATA(0x81);

    LCD_WR_REG(0xE8);
    LCD_WR_DATA(0x85); LCD_WR_DATA(0x10); LCD_WR_DATA(0x78);

    LCD_WR_REG(0xCB);
    LCD_WR_DATA(0x39); LCD_WR_DATA(0x2C); LCD_WR_DATA(0x00);
    LCD_WR_DATA(0x34); LCD_WR_DATA(0x02);

    LCD_WR_REG(0xF7); LCD_WR_DATA(0x20);

    LCD_WR_REG(0xEA);
    LCD_WR_DATA(0x00); LCD_WR_DATA(0x00);

    LCD_WR_REG(0xC0); LCD_WR_DATA(0x1B);   /* Power control VRH */

    LCD_WR_REG(0xC1); LCD_WR_DATA(0x01);   /* Power control SAP/BT */

    LCD_WR_REG(0xC5);                       /* VCM control */
    LCD_WR_DATA(0x30); LCD_WR_DATA(0x2C);

    LCD_WR_REG(0xC7); LCD_WR_DATA(0xB7);   /* VCM control2 */

    /* 横屏 320x240 (MADCTL)：0x08=横屏, MY/MX 按野火默认 */
    LCD_WR_REG(0x36); LCD_WR_DATA(0xC8);

    /* 16 位色 RGB565 */
    LCD_WR_REG(0x3A); LCD_WR_DATA(0x55);

    LCD_WR_REG(0xB1);
    LCD_WR_DATA(0x00); LCD_WR_DATA(0x1A);

    LCD_WR_REG(0xB6);                       /* Display Function Control */
    LCD_WR_DATA(0x0A); LCD_WR_DATA(0x82);

    LCD_WR_REG(0xF2); LCD_WR_DATA(0x00);   /* 3Gamma function disable */
    LCD_WR_REG(0x26); LCD_WR_DATA(0x01);   /* Gamma curve select */

    /* Gamma +（野火官方标准值） */
    LCD_WR_REG(0xE0);
    LCD_WR_DATA(0x1F); LCD_WR_DATA(0x1A); LCD_WR_DATA(0x18); LCD_WR_DATA(0x0A);
    LCD_WR_DATA(0x0F); LCD_WR_DATA(0x06); LCD_WR_DATA(0x45); LCD_WR_DATA(0x87);
    LCD_WR_DATA(0x32); LCD_WR_DATA(0x0A); LCD_WR_DATA(0x13); LCD_WR_DATA(0x05);
    LCD_WR_DATA(0x0A); LCD_WR_DATA(0x09); LCD_WR_DATA(0x00);

    /* Gamma -（野火官方标准值） */
    LCD_WR_REG(0xE1);
    LCD_WR_DATA(0x00); LCD_WR_DATA(0x26); LCD_WR_DATA(0x29); LCD_WR_DATA(0x07);
    LCD_WR_DATA(0x10); LCD_WR_DATA(0x09); LCD_WR_DATA(0x3A); LCD_WR_DATA(0x78);
    LCD_WR_DATA(0x4D); LCD_WR_DATA(0x06); LCD_WR_DATA(0x0D); LCD_WR_DATA(0x1A);
    LCD_WR_DATA(0x1E); LCD_WR_DATA(0x17); LCD_WR_DATA(0x1F);

    LCD_WR_REG(0x11); lcd_delay_ms(120);   /* Sleep out */
    LCD_WR_REG(0x29);                       /* Display on */
}

void LCD_Init(void)
{
    LCD_GPIO_Config();
    LCD_FSMC_Config();
    LCD_ILI9341_Init();
    LCD_SetBacklight(1);
    LCD_Clear(LCD_COLOR_BLACK);
}

void LCD_SetBacklight(uint8_t on)
{
    if (on) { LCD_BL_ON(); } else { LCD_BL_OFF(); }
}

/* 读驱动芯片 ID：发 0xD3 后连续读 4 次，取第 2、3 字节拼成 0x9341。
   若读到 0x0000/0xFFFF 说明 FSMC 读不到屏幕，多为接触不良或型号不符。 */
uint16_t LCD_ReadID(void)
{
    uint16_t a, b;

    LCD_WR_REG(0xD3u);
    (void)FSMC_LCD_DATA_ADDR;   /* dummy read */
    a = FSMC_LCD_DATA_ADDR;     /* 0x00 */
    b = FSMC_LCD_DATA_ADDR;     /* 0x93 */
    a = FSMC_LCD_DATA_ADDR;     /* 0x93 */
    b = FSMC_LCD_DATA_ADDR;     /* 0x41 */
    return (uint16_t)((a << 8) | b);
}

/* 诊断：读取多种 LCD 驱动芯片的 ID 命令原始返回，用于识别屏幕型号。
   buf 至少 24 个 uint16_t；每 4 个依次为一条命令的第 1~4 个返回值。
   命令顺序: 0xD3(ILI9341/9488), 0x04(ST7789/7735), 0x00(ILI9325),
             0xDA/0xDB/0xDC(NT35510, 4.3寸电容屏)。 */
void LCD_ProbeIDs(uint16_t *buf)
{
    static const uint8_t cmds[6] = {0xD3u, 0x04u, 0x00u, 0xDAu, 0xDBu, 0xDCu};
    uint8_t c, i;
    for (c = 0u; c < 6u; c++)
    {
        LCD_WR_REG(cmds[c]);
        (void)FSMC_LCD_DATA_ADDR;                 /* dummy read */
        for (i = 0u; i < 4u; i++)
        {
            buf[(uint16_t)c * 4u + i] = FSMC_LCD_DATA_ADDR;
        }
    }
}

/* 设置GRAM地址窗口 */
static void LCD_SetWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    LCD_WR_REG(0x2A);
    LCD_WR_DATA((uint16_t)(x0 >> 8)); LCD_WR_DATA((uint16_t)(x0 & 0xFF));
    LCD_WR_DATA((uint16_t)(x1 >> 8)); LCD_WR_DATA((uint16_t)(x1 & 0xFF));

    LCD_WR_REG(0x2B);
    LCD_WR_DATA((uint16_t)(y0 >> 8)); LCD_WR_DATA((uint16_t)(y0 & 0xFF));
    LCD_WR_DATA((uint16_t)(y1 >> 8)); LCD_WR_DATA((uint16_t)(y1 & 0xFF));

    LCD_WR_REG(0x2C);
}

void LCD_Clear(uint16_t color)
{
    LCD_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, color);
}

void LCD_FillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    uint32_t total;
    uint32_t i;

    LCD_SetWindow(x, y, (uint16_t)(x + w - 1u), (uint16_t)(y + h - 1u));
    total = (uint32_t)w * (uint32_t)h;
    for (i = 0u; i < total; i++)
    {
        LCD_WR_DATA(color);
    }
}

/* 显示 16x16 点阵字符：font 为 32 字节，行优先，每行2字节(hi,lo)，bit15=最左列 */
void LCD_ShowChar16(uint16_t x, uint16_t y, const uint8_t *font,
                    uint16_t fg, uint16_t bg)
{
    uint8_t row, col;
    uint8_t hi, lo;
    uint8_t on;

    LCD_SetWindow(x, y, (uint16_t)(x + 15u), (uint16_t)(y + 15u));
    for (row = 0u; row < 16u; row++)
    {
        hi = font[row * 2u];
        lo = font[row * 2u + 1u];
        for (col = 0u; col < 16u; col++)
        {
            if (col < 8u) { on = (uint8_t)((lo >> col) & 0x01u); }
            else          { on = (uint8_t)((hi >> (col - 8u)) & 0x01u); }
            LCD_WR_DATA(on ? fg : bg);
        }
    }
}

void LCD_ShowString16(uint16_t x, uint16_t y,
                      const uint8_t *fonts[], uint16_t len,
                      uint16_t fg, uint16_t bg)
{
    uint16_t i;
    for (i = 0u; i < len; i++)
    {
        LCD_ShowChar16((uint16_t)(x + i * 16u), y, fonts[i], fg, bg);
    }
}

/* 显示 16x16 中文点阵：字模为标准取模（行优先，每行2字节，高字节在前，bit15=最左列）。
   LCD_ShowChar16 是 ASCII 的 LSB-first 格式，直接用于中文字库会水平镜像，故单独解析。 */
void LCD_ShowChinese16(uint16_t x, uint16_t y, const uint8_t *font,
                       uint16_t fg, uint16_t bg)
{
    uint8_t row, col;
    uint8_t b0, b1;
    uint8_t on;

    LCD_SetWindow(x, y, (uint16_t)(x + 15u), (uint16_t)(y + 15u));
    for (row = 0u; row < 16u; row++)
    {
        b0 = font[row * 2u];       /* 高字节：左半边 col0..col7，bit7=col0 */
        b1 = font[row * 2u + 1u];  /* 低字节：右半边 col8..col15，bit7=col8 */
        for (col = 0u; col < 16u; col++)
        {
            if (col < 8u) { on = (uint8_t)((b0 >> (7u - col)) & 0x01u); }
            else          { on = (uint8_t)((b1 >> (15u - col)) & 0x01u); }
            LCD_WR_DATA(on ? fg : bg);
        }
    }
}

void LCD_ShowChineseString16(uint16_t x, uint16_t y,
                             const uint8_t *fonts[], uint16_t len,
                             uint16_t fg, uint16_t bg)
{
    uint16_t i;
    for (i = 0u; i < len; i++)
    {
        LCD_ShowChinese16((uint16_t)(x + i * 16u), y, fonts[i], fg, bg);
    }
}

/* 直接显示 ASCII 字符串：自动查字库，超出字库范围的字符按空格处理 */
void LCD_ShowStr(uint16_t x, uint16_t y, const char *s,
                 uint16_t fg, uint16_t bg)
{
    uint16_t i = 0u;
    char ch;
    uint8_t idx;

    while (*s != '\0')
    {
        ch = *s++;
        idx = (uint8_t)(((uint8_t)ch >= FONT_ASCII_FIRST) &&
                        ((uint8_t)ch < (uint8_t)(FONT_ASCII_FIRST + FONT_ASCII_COUNT)))
              ? (uint8_t)((uint8_t)ch - FONT_ASCII_FIRST) : 0u;   /* 0 = 空格 */
        LCD_ShowChar16((uint16_t)(x + i * 16u), y, g_ascii_font[idx], fg, bg);
        i++;
    }
}

void LCD_DrawHLine(uint16_t x, uint16_t y, uint16_t w, uint16_t color)
{
    LCD_FillRect(x, y, w, 1u, color);
}

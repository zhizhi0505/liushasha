#ifndef __BSP_ILI9341_LCD_H
#define __BSP_ILI9341_LCD_H

#include "stm32f10x.h"

/*====================================================================*
 * 野火指南者 STM32F103ZE 板载 ILI9341 TFT LCD 驱动（FSMC 16 位并口）
 *
 * 引脚（依据 野火_指南者原理图_2020-05-06.pdf，FSMC 网络表）：
 *   FSMC_D0..D3   = PD14,PD15,PD0,PD1
 *   FSMC_D4..D12  = PE7..PE15
 *   FSMC_D13..D15 = PD8,PD9,PD10
 *   FSMC_NE1 (CS) = PB1     FSMC_A16 (RS) = PD11
 *   FSMC_NOE (RD) = PD7     FSMC_NWE (WR) = PD4
 *   LCD_RST       = PE1
 *   LCD_BL        = PD12 (背光，高电平点亮)
 *
 * FSMC Bank1 NORSRAM1 基址 0x60000000，A16 接 RS：
 *   RS=0 -> 命令  写 0x60000000
 *   RS=1 -> 数据  写 0x60020000 (A16=1 -> 地址 + 2^16)
 *====================================================================*/

/* FSMC Bank1 region1 (NE1) 的读写地址 */
#define FSMC_LCD_CMD_ADDR    (*((volatile uint16_t *)0x60000000))
#define FSMC_LCD_DATA_ADDR   (*((volatile uint16_t *)0x60020000))

/* 屏幕分辨率（横屏 320x240） */
#define LCD_WIDTH    320
#define LCD_HEIGHT   240

/* 常用颜色 RGB565 */
#define LCD_COLOR_BLACK    0x0000
#define LCD_COLOR_WHITE    0xFFFF
#define LCD_COLOR_RED      0xF800
#define LCD_COLOR_GREEN    0x07E0
#define LCD_COLOR_BLUE     0x001F
#define LCD_COLOR_YELLOW   0xFFE0
#define LCD_COLOR_CYAN     0x07FF
#define LCD_COLOR_MAGENTA  0xF81F

void LCD_Init(void);
uint16_t LCD_ReadID(void);   /* 读驱动芯片ID: ILI9341应返回0x9341, 用于诊断 */
void LCD_ProbeIDs(uint16_t *buf); /* 探测多种芯片ID命令原始返回, 识别屏幕型号 */
void LCD_Clear(uint16_t color);
void LCD_FillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);
void LCD_SetBacklight(uint8_t on);

/* 显示一个 16x16 点阵字符（字模为行优先、每行2字节、bit15=最左列） */
void LCD_ShowChar16(uint16_t x, uint16_t y, const uint8_t *font,
                    uint16_t fg, uint16_t bg);

/* 显示一行字串：fonts 为字模数组指针数组，len 为字符个数 */
void LCD_ShowString16(uint16_t x, uint16_t y,
                      const uint8_t *fonts[], uint16_t len,
                      uint16_t fg, uint16_t bg);

/* 显示中文点阵字符串（标准取模 bit15=最左列，避免水平镜像） */
void LCD_ShowChineseString16(uint16_t x, uint16_t y,
                             const uint8_t *fonts[], uint16_t len,
                             uint16_t fg, uint16_t bg);

/* 直接显示 ASCII 字符串（自动查 g_ascii_font 字库，字符宽 16px） */
void LCD_ShowStr(uint16_t x, uint16_t y, const char *s,
                 uint16_t fg, uint16_t bg);

/* 画一条水平分隔线（单色实心，用于界面分区） */
void LCD_DrawHLine(uint16_t x, uint16_t y, uint16_t w, uint16_t color);

#endif /* __BSP_ILI9341_LCD_H */

/*
 * RGB LED driver implementation - Wildfire "Guide" board (STM32F103VET6)
 *
 * Common-anode RGB LED: GPIO LOW = on, HIGH = off.
 *   LED_R = PB5, LED_G = PB0, LED_B = PB1
 *
 * This is a module file: it has no main() and can be added to any project
 * together with your existing main.c.
 * Pure ASCII, safe with any Keil editor encoding.
 */

#include "bsp_led.h"

/* System clock used by the delay routine; Wildfire Guide runs at 72 MHz */
#define LED_SYSCLK      72000000UL

/*
 * Seven colors: red, yellow, green, cyan, blue, magenta, white.
 * Each item is {R, G, B}, 1 = on, 0 = off.
 */
static const uint8_t LED_COLORS[7][3] = {
    {1, 0, 0},   /* red */
    {1, 1, 0},   /* yellow  = red + green */
    {0, 1, 0},   /* green */
    {0, 1, 1},   /* cyan    = green + blue */
    {0, 0, 1},   /* blue */
    {1, 0, 1},   /* magenta = red + blue */
    {1, 1, 1}    /* white   = all three */
};

/*
 * Poll-based SysTick delay (no interrupt).
 * Safe to use together with an existing SysTick_Handler.
 */
void LED_Delay_ms(uint32_t ms)
{
    uint32_t i;

    SysTick->LOAD = (LED_SYSCLK / 1000) - 1;        /* 1 ms reload value */
    SysTick->VAL  = 0;
    SysTick->CTRL = (1 << 2) | (1 << 0);            /* core clock, enable, no IRQ */

    for (i = 0; i < ms; i++) {
        while ((SysTick->CTRL & (1 << 16)) == 0) {  /* wait COUNTFLAG */
        }
    }

    SysTick->CTRL = 0;                              /* stop SysTick */
}

void LED_GPIO_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(LED_GPIO_CLK, ENABLE);

    /* Drive all pins HIGH (LEDs off) before switching to output mode */
    LED_ALL_OFF;

    GPIO_InitStructure.GPIO_Pin   = LED_R_PIN | LED_G_PIN | LED_B_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(LED_GPIO_PORT, &GPIO_InitStructure);

    LED_ALL_OFF;
}

/* Set the color by R/G/B flags, 1 = on, 0 = off */
void LED_SetColor(uint8_t r, uint8_t g, uint8_t b)
{
    if (r) { LED_R_ON; } else { LED_R_OFF; }
    if (g) { LED_G_ON; } else { LED_G_OFF; }
    if (b) { LED_B_ON; } else { LED_B_OFF; }
}

/* Run the seven-color sequence once; hold_ms is the time per color */
void LED_ColorCycle(uint16_t hold_ms)
{
    uint8_t i;

    for (i = 0; i < 7; i++) {
        LED_SetColor(LED_COLORS[i][0], LED_COLORS[i][1], LED_COLORS[i][2]);
        LED_Delay_ms(hold_ms);
    }
}

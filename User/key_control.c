/*
 * Key control demo - Wildfire "Guide" board (STM32F103VET6)
 * SINGLE FILE VERSION: RGB LED driver + keys + buzzer all in this file.
 *
 * K1 (PA0)  : start / stop the 7-color LED cycle
 * K2 (PC13) : play the buzzer sequence once
 *
 * Hardware (from the Wildfire Guide schematic):
 *   K1/K2 are tied to 3V3, pressed reads HIGH -> GPIO input pull-down (IPD)
 *   RGB LED is common anode: PB5 = R, PB0 = G, PB1 = B, LOW = on
 *   Buzzer is PA8 via S8550 (PNP), LOW = on
 *
 * PROJECT SETTINGS REQUIRED (Options for Target -> C/C++):
 *   Define       : USE_STDPERIPH_DRIVER, STM32F10X_HD
 *   Include Paths: ..\STM32F10x_FWLib\inc
 *                  ..\CMSIS\CM3\CoreSupport
 *                  ..\CMSIS\CM3\DeviceSupport\ST\STM32F10x
 *                  ..\User
 *
 * Only needs "stm32f10x.h" from the StdPeriph library.
 * Put this one file in the project; no other .c file is required.
 * Pure ASCII, safe with any Keil editor encoding.
 */

#include <stdint.h>          /* uint8_t / uint32_t, in case core_cm3.h is not found */
#include "stm32f10x.h"

/* ==================== delay ==================== */
#define SYS_CLK_HZ      72000000UL

static void Delay_ms(uint32_t ms)
{
    uint32_t i;

    SysTick->LOAD = (SYS_CLK_HZ / 1000) - 1;        /* 1 ms reload */
    SysTick->VAL  = 0;
    SysTick->CTRL = (1 << 2) | (1 << 0);            /* core clock, enable, no IRQ */

    for (i = 0; i < ms; i++) {
        while ((SysTick->CTRL & (1 << 16)) == 0) {  /* wait COUNTFLAG */
        }
    }

    SysTick->CTRL = 0;
}

/* ==================== RGB LED ==================== */
#define LED_PORT     GPIOB
#define LED_CLK      RCC_APB2Periph_GPIOB
#define LED_R_PIN    GPIO_Pin_5
#define LED_G_PIN    GPIO_Pin_0
#define LED_B_PIN    GPIO_Pin_1

#define LED_R_ON     GPIO_ResetBits(LED_PORT, LED_R_PIN)
#define LED_R_OFF    GPIO_SetBits(LED_PORT, LED_R_PIN)
#define LED_G_ON     GPIO_ResetBits(LED_PORT, LED_G_PIN)
#define LED_G_OFF    GPIO_SetBits(LED_PORT, LED_G_PIN)
#define LED_B_ON     GPIO_ResetBits(LED_PORT, LED_B_PIN)
#define LED_B_OFF    GPIO_SetBits(LED_PORT, LED_B_PIN)

/* All LEDs off. Written as a function instead of a do{}while(0) macro,
   because some compiler / syntax-checker combinations complain about it. */
static void LED_AllOff(void)
{
    LED_R_OFF;
    LED_G_OFF;
    LED_B_OFF;
}

/* Seven colors: R, G, B. 1 = on, 0 = off (common anode, LOW = on) */
static const uint8_t LED_COLORS[7][3] = {
    {1, 0, 0},   /* red */
    {1, 1, 0},   /* yellow   = red + green */
    {0, 1, 0},   /* green */
    {0, 1, 1},   /* cyan     = green + blue */
    {0, 0, 1},   /* blue */
    {1, 0, 1},   /* magenta  = red + blue */
    {1, 1, 1}    /* white    = all three */
};

static uint8_t led_color_index = 0;

static void LED_SetColor(uint8_t r, uint8_t g, uint8_t b)
{
    if (r) { LED_R_ON; } else { LED_R_OFF; }
    if (g) { LED_G_ON; } else { LED_G_OFF; }
    if (b) { LED_B_ON; } else { LED_B_OFF; }
}

static void LED_NextColor(void)
{
    LED_SetColor(LED_COLORS[led_color_index][0],
                 LED_COLORS[led_color_index][1],
                 LED_COLORS[led_color_index][2]);

    led_color_index++;
    if (led_color_index >= 7) {
        led_color_index = 0;
    }
}

static void LED_GPIO_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(LED_CLK, ENABLE);

    LED_AllOff();       /* drive pins high (LEDs off) before output mode */

    GPIO_InitStructure.GPIO_Pin   = LED_R_PIN | LED_G_PIN | LED_B_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(LED_PORT, &GPIO_InitStructure);

    LED_AllOff();
}

/* ==================== buzzer ==================== */
#define BEEP_PORT    GPIOA
#define BEEP_CLK     RCC_APB2Periph_GPIOA
#define BEEP_PIN     GPIO_Pin_8
#define BEEP_ON      GPIO_ResetBits(BEEP_PORT, BEEP_PIN)
#define BEEP_OFF     GPIO_SetBits(BEEP_PORT, BEEP_PIN)

#define SHORT_MS        150
#define LONG_MS         2000
#define BEEP_GAP_MS     500
#define SECTION_GAP_MS  1000
#define GROUP_GAP_MS    1000
#define BEEP_REPEAT     3

static void BEEP_GPIO_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(BEEP_CLK, ENABLE);

    BEEP_OFF;           /* pre-set ODR high before switching to output */

    GPIO_InitStructure.GPIO_Pin   = BEEP_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BEEP_PORT, &GPIO_InitStructure);

    BEEP_OFF;
}

static void BEEP_Play(void)
{
    uint8_t i;

    for (i = 0; i < BEEP_REPEAT; i++) {
        /* three short beeps */
        BEEP_ON;  Delay_ms(SHORT_MS);  BEEP_OFF;  Delay_ms(BEEP_GAP_MS);
        BEEP_ON;  Delay_ms(SHORT_MS);  BEEP_OFF;  Delay_ms(BEEP_GAP_MS);
        BEEP_ON;  Delay_ms(SHORT_MS);  BEEP_OFF;  Delay_ms(SECTION_GAP_MS);

        /* three long beeps, 2 s each */
        BEEP_ON;  Delay_ms(LONG_MS);   BEEP_OFF;  Delay_ms(BEEP_GAP_MS);
        BEEP_ON;  Delay_ms(LONG_MS);   BEEP_OFF;  Delay_ms(BEEP_GAP_MS);
        BEEP_ON;  Delay_ms(LONG_MS);   BEEP_OFF;  Delay_ms(SECTION_GAP_MS);

        /* three short beeps */
        BEEP_ON;  Delay_ms(SHORT_MS);  BEEP_OFF;  Delay_ms(BEEP_GAP_MS);
        BEEP_ON;  Delay_ms(SHORT_MS);  BEEP_OFF;  Delay_ms(BEEP_GAP_MS);
        BEEP_ON;  Delay_ms(SHORT_MS);  BEEP_OFF;  Delay_ms(GROUP_GAP_MS);
    }
}

/* ==================== keys ==================== */
#define KEY1_PORT    GPIOA
#define KEY1_CLK     RCC_APB2Periph_GPIOA
#define KEY1_PIN     GPIO_Pin_0

#define KEY2_PORT    GPIOC
#define KEY2_CLK     RCC_APB2Periph_GPIOC
#define KEY2_PIN     GPIO_Pin_13

static void KEY_GPIO_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(KEY1_CLK, ENABLE);
    RCC_APB2PeriphClockCmd(KEY2_CLK, ENABLE);

    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPD;   /* pulled down, pressed = 1 */

    GPIO_InitStructure.GPIO_Pin = KEY1_PIN;
    GPIO_Init(KEY1_PORT, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = KEY2_PIN;
    GPIO_Init(KEY2_PORT, &GPIO_InitStructure);
}

/* returns 1 once per press-and-release */
static uint8_t KEY1_Pressed(void)
{
    if (GPIO_ReadInputDataBit(KEY1_PORT, KEY1_PIN) != 1) {
        return 0;
    }

    Delay_ms(20);                                    /* debounce */
    if (GPIO_ReadInputDataBit(KEY1_PORT, KEY1_PIN) != 1) {
        return 0;
    }

    while (GPIO_ReadInputDataBit(KEY1_PORT, KEY1_PIN) == 1) {
        Delay_ms(5);                                 /* wait for release */
    }

    return 1;
}

static uint8_t KEY2_Pressed(void)
{
    if (GPIO_ReadInputDataBit(KEY2_PORT, KEY2_PIN) != 1) {
        return 0;
    }

    Delay_ms(20);                                    /* debounce */
    if (GPIO_ReadInputDataBit(KEY2_PORT, KEY2_PIN) != 1) {
        return 0;
    }

    while (GPIO_ReadInputDataBit(KEY2_PORT, KEY2_PIN) == 1) {
        Delay_ms(5);                                 /* wait for release */
    }

    return 1;
}

/* ==================== main ==================== */
int main(void)
{
    uint8_t  led_running = 0;
    uint16_t tick = 0;

    LED_GPIO_Config();
    KEY_GPIO_Config();
    BEEP_GPIO_Config();

    while (1) {
        if (KEY1_Pressed()) {
            led_running = (led_running == 0) ? 1 : 0;
            tick = 0;
            if (led_running == 0) {
                LED_AllOff();
            }
        }

        if (KEY2_Pressed()) {
            BEEP_Play();
        }

        if (led_running) {
            tick += 20;
            if (tick >= 500) {
                tick = 0;
                LED_NextColor();
            }
        }

        Delay_ms(20);                                /* 20 ms loop tick */
    }
}

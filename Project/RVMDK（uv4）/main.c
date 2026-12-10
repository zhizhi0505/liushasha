#include "stm32f10x.h"

extern uint32_t SystemCoreClock;   /* from system_stm32f10x.c */

/* Wildfire "???" beeper: PA8 -> R19 1K -> Q4 (S8550, PNP) -> BEEP1 */
/* PNP logic: PA8 LOW = beep ON, PA8 HIGH = beep OFF */
#define BEEP_GPIO_PORT   GPIOA
#define BEEP_GPIO_CLK    RCC_APB2Periph_GPIOA
#define BEEP_GPIO_PIN    GPIO_Pin_8

#define BEEP_ON          GPIO_ResetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN)
#define BEEP_OFF         GPIO_SetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN)

/* ---- Timing (ms) ---- */
#define SHORT_MS     200
#define LONG_MS      800
#define GAP_MS       150
#define GROUP_GAP    800

/* Poll-based SysTick delay: no interrupt, will not conflict with SysTick_Handler */
static void BEEP_Delay_ms(uint32_t ms)
{
    uint32_t i;
    SysTick->LOAD = (SystemCoreClock / 1000) - 1;   /* 1 ms */
    SysTick->VAL  = 0;
    SysTick->CTRL = (1 << 2) | (1 << 0);            /* core clock, enable, no IRQ */
    for (i = 0; i < ms; i++) {
        while ((SysTick->CTRL & (1 << 16)) == 0);   /* wait COUNTFLAG */
    }
    SysTick->CTRL = 0;                              /* stop SysTick */
}

static void BEEP_GPIO_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(BEEP_GPIO_CLK, ENABLE);

    /* R12 pulls base LOW: pre-set ODR HIGH before configuring as output,
       otherwise the beeper sounds for a moment at power-on */
    BEEP_OFF;

    GPIO_InitStructure.GPIO_Pin   = BEEP_GPIO_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BEEP_GPIO_PORT, &GPIO_InitStructure);

    BEEP_OFF;   /* keep OFF during the 1s silence */
}

int main(void)
{
    uint8_t i;

    BEEP_GPIO_Config();
    BEEP_Delay_ms(1000);            /* silent 1s after power on */

    for (i = 0; i < 3; i++) {       /* three cycles */
        BEEP_ON;  BEEP_Delay_ms(SHORT_MS);  BEEP_OFF;  BEEP_Delay_ms(GAP_MS);
        BEEP_ON;  BEEP_Delay_ms(SHORT_MS);  BEEP_OFF;  BEEP_Delay_ms(GAP_MS);
        BEEP_ON;  BEEP_Delay_ms(LONG_MS);   BEEP_OFF;  BEEP_Delay_ms(GROUP_GAP);
    }

    while (1);                      /* stop after 3 cycles */
}

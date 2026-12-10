#include "stm32f10x.h"
#include "beeper.h"
#include "bsp_led.h"
#include "app_key.h"

/*
 * Main program - Fire "Zhizhe" (Guide) board, STM32F103VET6
 *
 * K1 (PA0)  : start / stop the 7-color RGB LED cycle (500 ms per color)
 * K2 (PC13) : play the buzzer pattern once (3 short -> 3 long -> 3 short, x3)
 *
 * Comments are pure ASCII on purpose, so there is no garbled text in Keil
 * no matter which editor encoding is selected.
 */

int main(void)
{
    /* Configure RGB LED (PB5/PB0/PB1), buzzer (PA8) and keys (PA0/PC13) */
    APP_KEY_Init();

    while (1)
    {
        /* Scan the keys and advance the LED color every 500 ms */
        APP_KEY_Task();
    }
}

/*********************************************END OF FILE**********************/

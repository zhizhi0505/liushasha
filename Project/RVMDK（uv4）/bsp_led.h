/*
 * RGB LED driver header - Wildfire "Guide" board (STM32F103VET6)
 *
 * Hardware: common-anode RGB LED (RGBLED_5MM), common pin to 3V3.
 *   LED_R -> PB5, LED_G -> PB0, LED_B -> PB1
 *   GPIO LOW turns a channel on, HIGH turns it off.
 *
 * This file is pure ASCII, so it displays correctly in Keil uVision
 * no matter which editor encoding is selected.
 */

#ifndef __BSP_LED_H
#define __BSP_LED_H

#include "stm32f10x.h"

/* ---- RGB LED pins ---- */
#define LED_GPIO_PORT   GPIOB
#define LED_GPIO_CLK    RCC_APB2Periph_GPIOB
#define LED_R_PIN       GPIO_Pin_5
#define LED_G_PIN       GPIO_Pin_0
#define LED_B_PIN       GPIO_Pin_1

/* ---- Common anode: LOW level turns the LED on ---- */
#define LED_R_ON        GPIO_ResetBits(LED_GPIO_PORT, LED_R_PIN)
#define LED_R_OFF       GPIO_SetBits(LED_GPIO_PORT, LED_R_PIN)
#define LED_G_ON        GPIO_ResetBits(LED_GPIO_PORT, LED_G_PIN)
#define LED_G_OFF       GPIO_SetBits(LED_GPIO_PORT, LED_G_PIN)
#define LED_B_ON        GPIO_ResetBits(LED_GPIO_PORT, LED_B_PIN)
#define LED_B_OFF       GPIO_SetBits(LED_GPIO_PORT, LED_B_PIN)

#define LED_ALL_OFF     do { LED_R_OFF; LED_G_OFF; LED_B_OFF; } while (0)

/* ---- Public functions ---- */
void LED_GPIO_Config(void);
void LED_Delay_ms(uint32_t ms);
void LED_SetColor(uint8_t r, uint8_t g, uint8_t b);
void LED_NextColor(void);                /* switch to the next color, non-blocking */
void LED_ColorCycle(uint16_t hold_ms);   /* run the 7-color sequence once */

#endif

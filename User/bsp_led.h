#ifndef __BSP_LED_H
#define __BSP_LED_H

#include "stm32f10x.h"

/*
 * 野火「指南者」STM32F103VET6 板载 RGB LED
 * 原理图依据：野火_指南者原理图_2020-05-06.pdf 第 2 页
 *   LED_R -> PB5 (经 R26 470R)
 *   LED_G -> PB0 (经 R24 330R)
 *   LED_B -> PB1 (经 R44 100R)
 * 三个 LED 阳极共同接 3V3（共阳），因此【低电平点亮、高电平熄灭】。
 */
#define LED_ON    0
#define LED_OFF   1

#define LED_R_GPIO_PORT   GPIOB
#define LED_R_GPIO_PIN    GPIO_Pin_5
#define LED_G_GPIO_PORT   GPIOB
#define LED_G_GPIO_PIN    GPIO_Pin_0
#define LED_B_GPIO_PORT   GPIOB
#define LED_B_GPIO_PIN    GPIO_Pin_1
#define LED_GPIO_CLK      RCC_APB2Periph_GPIOB
#define LED_GPIO_PORT     GPIOB

#define LED_WRITE(port, pin, level)  GPIO_WriteBit((port), (pin), (BitAction)(level))

void LED_GPIO_Config(void);
/* r/g/b 参数：1 = 点亮，0 = 熄灭 */
void LED_RGB(uint8_t r, uint8_t g, uint8_t b);

#endif /* __BSP_LED_H */

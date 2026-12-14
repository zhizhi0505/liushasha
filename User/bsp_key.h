#ifndef __BSP_KEY_H
#define __BSP_KEY_H

#include "stm32f10x.h"

/*
 * 野火「指南者」两个轻触按键
 * 原理图依据：野火_指南者原理图_2020-05-06.pdf 第 2 页
 *   K1 (KEY1) -> PA0
 *   K2 (KEY2) -> PC13
 * 电路：按键一端接 3V3，另一端经 1K 串阻进 GPIO，
 *      外部 4.7K 下拉到 GND，并有 104 电容硬件消抖。
 * 因此【按下 = 高电平】，松开 = 低电平。
 */
#define K1_PORT       GPIOA
#define K1_PIN        GPIO_Pin_0
#define K1_CLK        RCC_APB2Periph_GPIOA

#define K2_PORT       GPIOC
#define K2_PIN        GPIO_Pin_13
#define K2_CLK        RCC_APB2Periph_GPIOC

#define KEY_PRESSED(port, pin)  (GPIO_ReadInputDataBit((port), (pin)) == Bit_SET)

void KEY_GPIO_Config(void);
/* 返回 1 表示本次检测到一次新的按下动作（已消抖），否则返回 0 */
uint8_t KEY1_PressEvent(void);
uint8_t KEY2_PressEvent(void);

#endif /* __BSP_KEY_H */

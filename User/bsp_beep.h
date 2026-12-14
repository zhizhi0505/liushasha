#ifndef __BSP_BEEP_H
#define __BSP_BEEP_H

#include "stm32f10x.h"

/* 蜂鸣器驱动 —— 同时驱动两个引脚，兼容两种野火板：
     - 霸道板：蜂鸣器接 PC0（官方：PC0 置高响）
     - 指南者板：蜂鸣器接 PA8（官方：PA8 置高响）
   两个引脚都配置为推挽输出，响的期间一起输出方波，
   这样无论实际是哪块板、有源还是无源蜂鸣器，都能响。 */
#define BEEP_PORT_A     GPIOA
#define BEEP_PIN_A      GPIO_Pin_8
#define BEEP_CLK_A      RCC_APB2Periph_GPIOA

#define BEEP_PORT_C     GPIOC
#define BEEP_PIN_C      GPIO_Pin_0
#define BEEP_CLK_C      RCC_APB2Periph_GPIOC

#define BEEP_A_ON()     GPIO_SetBits(BEEP_PORT_A, BEEP_PIN_A)
#define BEEP_A_OFF()    GPIO_ResetBits(BEEP_PORT_A, BEEP_PIN_A)
#define BEEP_C_ON()     GPIO_SetBits(BEEP_PORT_C, BEEP_PIN_C)
#define BEEP_C_OFF()    GPIO_ResetBits(BEEP_PORT_C, BEEP_PIN_C)

/* 同时翻转两个引脚 */
#define BEEP_ALL_ON()   do { BEEP_A_ON();  BEEP_C_ON();  } while(0)
#define BEEP_ALL_OFF()  do { BEEP_A_OFF(); BEEP_C_OFF(); } while(0)

void BEEP_GPIO_Config(void);

#endif /* __BSP_BEEP_H */

#ifndef __BSP_TIM_H
#define __BSP_TIM_H

#include "stm32f10x.h"

/*
 * TIM2 定时中断驱动蜂鸣器间断发声
 *   定时器每 1 ms 产生一次更新中断，在中断里切换蜂鸣器状态：
 *   响 BEEP_ON_MS 毫秒 -> 停 BEEP_OFF_MS 毫秒 -> 循环
 * 需要改变节奏时，只需修改下面两个宏。
 */
#define BEEP_ON_MS      500u        /* 响 500 ms */
#define BEEP_OFF_MS     500u        /* 停 500 ms */

void BEEP_TIM_Interrupt_Config(void);

/* 按键程序用：启动 / 彻底停止间断发声
 *   BEEP_TIM_BeepStop() 会关掉蜂鸣器并置禁止标志，
 *   此后 TIM2 中断只清标志、不再翻转蜂鸣器，直到再次调用 Start。
 */
void BEEP_TIM_BeepStart(void);
void BEEP_TIM_BeepStop(void);

#endif /* __BSP_TIM_H */

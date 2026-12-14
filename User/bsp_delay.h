#ifndef __BSP_DELAY_H
#define __BSP_DELAY_H

#include "stm32f10x.h"

/* 节奏时长，单位：毫秒（SysTick 精确延时） */
#define DELAY_SHORT         100U     /* 短响 100 ms */
#define DELAY_GAP           150U     /* 间隔 150 ms */
#define DELAY_LONG          300U     /* 长响 300 ms */
#define DELAY_ROUND_END    1500U     /* 一轮结束停 1500 ms */

/* 蜂鸣器方波频率：约 2.5 kHz（半周期 200 us）
   无源蜂鸣器必须靠方波才响，有源蜂鸣器给方波也能响，
   因此用方波驱动可兼容两种蜂鸣器。 */
#define BEEP_HALF_PERIOD_US  200U

void Delay_ms(uint32_t ms);
void Delay_us(uint32_t us);

#endif /* __BSP_DELAY_H */

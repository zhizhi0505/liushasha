#include "bsp_tim.h"
#include "bsp_beep.h"

/* 中断里使用的变量必须加 volatile */
static volatile uint16_t s_ms_count   = 0u;   /* 当前状态已经持续的毫秒数 */
static volatile uint8_t  s_beep_on    = 0u;   /* 1 = 当前处于"响"状态 */
static volatile uint8_t  s_beep_en    = 0u;   /* 1 = 允许中断翻转蜂鸣器（K2 按下后清零） */

/**
 * @brief  TIM2 更新中断服务程序：每 1 ms 进入一次
 * @note   每进一次中断就让计数加 1，达到设定时间就翻转蜂鸣器
 */
void TIM2_IRQHandler(void)
{
    if (TIM_GetITStatus(TIM2, TIM_IT_Update) != RESET)
    {
        TIM_ClearITPendingBit(TIM2, TIM_IT_Update);   /* 必须清中断标志 */

        /* K2 已关闭蜂鸣器：只清标志，不再翻转，保持静音 */
        if (s_beep_en == 0u)
        {
            return;
        }

        s_ms_count++;

        if (s_beep_on)
        {
            /* 响够了 -> 关闭 */
            if (s_ms_count >= BEEP_ON_MS)
            {
                BEEP_ALL_OFF();
                s_beep_on  = 0u;
                s_ms_count = 0u;
            }
        }
        else
        {
            /* 停够了 -> 打开 */
            if (s_ms_count >= BEEP_OFF_MS)
            {
                BEEP_ALL_ON();
                s_beep_on  = 1u;
                s_ms_count = 0u;
            }
        }
    }
}

/**
 * @brief  配置 TIM2：1 ms 更新中断 + NVIC，并启动蜂鸣器间断发声
 * @note   SystemCoreClock 通常为 72 MHz：
 *         72 MHz / (72-1+1) = 1 MHz -> 每 1 us 计一个数
 *         重装值 1000-1 -> 1 ms 溢出一次并产生更新中断
 */
void BEEP_TIM_Interrupt_Config(void)
{
    TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;
    NVIC_InitTypeDef        NVIC_InitStructure;

    /* 使能 TIM2 时钟（TIM2 挂在 APB1 上） */
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);

    /* 时基：1 ms 更新一次 */
    TIM_TimeBaseStructure.TIM_Period        = 1000u - 1u;
    TIM_TimeBaseStructure.TIM_Prescaler     = (uint16_t)(SystemCoreClock / 1000000u) - 1u;
    TIM_TimeBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseStructure.TIM_CounterMode   = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TIM2, &TIM_TimeBaseStructure);

    /* 允许更新中断，先清掉可能存在的标志 */
    TIM_ClearFlag(TIM2, TIM_FLAG_Update);
    TIM_ITConfig(TIM2, TIM_IT_Update, ENABLE);

    /* NVIC：使能 TIM2 中断通道 */
    NVIC_InitStructure.NVIC_IRQChannel                   = TIM2_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0u;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 1u;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    /* 先让蜂鸣器响起来，再启动定时器 */
    BEEP_TIM_BeepStart();

    TIM_Cmd(TIM2, ENABLE);
}

/**
 * @brief  启动（或恢复）间断发声
 */
void BEEP_TIM_BeepStart(void)
{
    s_beep_en  = 1u;
    s_beep_on  = 1u;
    s_ms_count = 0u;
    BEEP_ALL_ON();
}

/**
 * @brief  彻底停止蜂鸣器：关输出并禁止 TIM2 中断再把它打开
 * @note   供 K2 按键调用；停止后 TIM2 仍在中断，但不再翻转蜂鸣器。
 */
void BEEP_TIM_BeepStop(void)
{
    s_beep_en  = 0u;       /* 先禁止，避免关掉后又被中断打开 */
    s_beep_on  = 0u;
    s_ms_count = 0u;
    BEEP_ALL_OFF();
}

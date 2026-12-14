#include "bsp_delay.h"

/**
  * @brief  毫秒延时（SysTick 轮询方式，不占用中断）
  * @param  ms 延时毫秒数
  * @note   时钟源为 HCLK，重装值由 SystemCoreClock 自动计算，
  *         与主频和编译优化等级无关，时长准确。
  */
void Delay_ms(uint32_t ms)
{
    uint32_t reload = SystemCoreClock / 1000U - 1U;   /* 1 ms 重装值 */

    SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk;        /* 先关闭计数器 */
    SysTick->LOAD  = reload;
    SysTick->VAL   = 0U;
    /* 时钟源 = HCLK，使能计数器，不开启中断 */
    SysTick->CTRL  = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;

    while (ms--)
    {
        /* 计数到 0 时 COUNTFLAG 置位；读 CTRL 会自动清零 */
        while ((SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) == 0U)
        {
        }
    }

    SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk;        /* 关闭计数器 */
}

/**
  * @brief  微秒延时（SysTick 轮询方式）
  * @param  us 延时的微秒数
  */
void Delay_us(uint32_t us)
{
    uint32_t ticks = (SystemCoreClock / 1000000U) * us - 1U;

    SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk;
    SysTick->LOAD  = ticks;
    SysTick->VAL   = 0U;
    SysTick->CTRL  = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;

    while ((SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) == 0U)
    {
    }

    SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk;
}

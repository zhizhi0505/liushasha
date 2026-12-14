#include "bsp_key.h"

/* 软件消抖计数：空循环实现，不使用任何定时器（TIMx / SysTick） */
#define DEBOUNCE_COUNT    50000u

static uint8_t s_key1_last = 0u;
static uint8_t s_key2_last = 0u;

/**
 * @brief  按键初始化：PA0、PC13 下拉输入
 */
void KEY_GPIO_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(K1_CLK | K2_CLK, ENABLE);

    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPD;   /* 内部下拉，配合板上 4.7K 外部下拉 */
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;

    GPIO_InitStructure.GPIO_Pin   = K1_PIN;
    GPIO_Init(K1_PORT, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin   = K2_PIN;
    GPIO_Init(K2_PORT, &GPIO_InitStructure);
}

/**
 * @brief  检测某个按键的「新按下沿」，带软件消抖
 * @param  port/pin : 按键 GPIO
 * @param  last     : 保存上一次电平状态的变量
 * @retval 1 = 本次刚按下；0 = 没有新的按下动作
 */
static uint8_t KEY_PressEvent(GPIO_TypeDef* port, uint16_t pin, uint8_t* last)
{
    volatile uint32_t i;
    uint8_t now = KEY_PRESSED(port, pin) ? 1u : 0u;

    if (now != *last)
    {
        /* 电平变化后空循环等待，再读一次确认 */
        for (i = 0u; i < DEBOUNCE_COUNT; i++)
        {
            __NOP();
        }

        now = KEY_PRESSED(port, pin) ? 1u : 0u;
        if (now != *last)
        {
            *last = now;
            return (now == 1u) ? 1u : 0u;   /* 只在按下的那一刻返回 1 */
        }
    }
    return 0u;
}

uint8_t KEY1_PressEvent(void)
{
    return KEY_PressEvent(K1_PORT, K1_PIN, &s_key1_last);
}

uint8_t KEY2_PressEvent(void)
{
    return KEY_PressEvent(K2_PORT, K2_PIN, &s_key2_last);
}

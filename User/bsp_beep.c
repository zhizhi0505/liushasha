#include "bsp_beep.h"

/**
  * @brief  初始化蜂鸣器 GPIO
  * @note   PC0（霸道）和 PA8（指南者）都配置为推挽输出，上电默认静音。
  *         同时驱动两个引脚，兼容两种板子。
  */
void BEEP_GPIO_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    /* PA8 推挽输出 */
    RCC_APB2PeriphClockCmd(BEEP_CLK_A, ENABLE);
    GPIO_InitStructure.GPIO_Pin   = BEEP_PIN_A;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BEEP_PORT_A, &GPIO_InitStructure);

    /* PC0 推挽输出 */
    RCC_APB2PeriphClockCmd(BEEP_CLK_C, ENABLE);
    GPIO_InitStructure.GPIO_Pin   = BEEP_PIN_C;
    GPIO_Init(BEEP_PORT_C, &GPIO_InitStructure);

    BEEP_ALL_OFF();                 /* 上电默认静音 */
}

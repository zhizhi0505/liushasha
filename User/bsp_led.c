#include "bsp_led.h"

/* 初始化 RGB 三色灯对应的 GPIO：PB5(R) / PB0(G) / PB1(B) 推挽输出 */
void LED_GPIO_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(LED_GPIO_CLK, ENABLE);

    GPIO_InitStructure.GPIO_Pin = LED_R_GPIO_PIN | LED_G_GPIO_PIN | LED_B_GPIO_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;   /* 推挽输出 */
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_2MHz;   /* LED 用 2MHz 足够 */
    GPIO_Init(LED_GPIO_PORT, &GPIO_InitStructure);

    /* 上电先全部熄灭 */
    LED_WRITE(LED_R_GPIO_PORT, LED_R_GPIO_PIN, LED_OFF);
    LED_WRITE(LED_G_GPIO_PORT, LED_G_GPIO_PIN, LED_OFF);
    LED_WRITE(LED_B_GPIO_PORT, LED_B_GPIO_PIN, LED_OFF);
}

/* 同时设置三种颜色的亮灭：参数 1=亮，0=灭 */
void LED_RGB(uint8_t r, uint8_t g, uint8_t b)
{
    LED_WRITE(LED_R_GPIO_PORT, LED_R_GPIO_PIN, r ? LED_ON : LED_OFF);
    LED_WRITE(LED_G_GPIO_PORT, LED_G_GPIO_PIN, g ? LED_ON : LED_OFF);
    LED_WRITE(LED_B_GPIO_PORT, LED_B_GPIO_PIN, b ? LED_ON : LED_OFF);
}

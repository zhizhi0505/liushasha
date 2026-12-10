/*
 * 野火"指南者"开发板（STM32F103VET6）蜂鸣器程序
 * 节奏：三声短鸣 → 三声长鸣 → 三声短鸣，循环三次后停止
 *       短鸣和长鸣的区别只在"蜂鸣器连续响的时间"，
 *       所有间隔统一相同，不靠间隔长短来区分。
 *       上电后立即开始播放，没有静默。
 *
 * 硬件连接（依据野火指南者原理图 2020-05-06）：
 *   PA8（网络标号 BEEP）经 R19（1K）接三极管 Q4 的基极
 *   Q4 型号 S8550，为 PNP 三极管，发射极经蜂鸣器接 3V3，集电极接地
 *   R12（10K）把基极下拉到地
 *   因此 PA8 输出低电平时蜂鸣器响，输出高电平时不响
 *
 * 重要：本文件为 GBK（ANSI）编码，在 Keil uVision 中可直接打开，
 *       中文注释不会乱码。请勿从聊天窗口复制中文注释，
 *       直接在 Keil 中打开本文件即可。
 */

#include "stm32f10x.h"

/* ---- 蜂鸣器引脚 ---- */
#define BEEP_GPIO_PORT   GPIOA
#define BEEP_GPIO_CLK    RCC_APB2Periph_GPIOA
#define BEEP_GPIO_PIN    GPIO_Pin_8

/* ---- 有效电平：PNP 驱动，低电平响 ---- */
#define BEEP_ON          GPIO_ResetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN)
#define BEEP_OFF         GPIO_SetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN)

/*
 * 主频，单位 Hz。
 * 延时直接按这个值算，不再依赖 SystemCoreClock 变量，
 * 避免工程没设置该变量时所有时长被整体压缩、长短鸣分不出来。
 * 野火指南者是 72MHz；换板子或改了主频就改这里。
 */
#define BEEP_SYSCLK      72000000UL

/* ---- 时间参数（单位：毫秒），听感不对就只改这里 ---- */
#define SHORT_MS     150        /* 短鸣：蜂鸣器连续响的时间 */
#define LONG_MS      2000       /* 长鸣：每声连续响 2 秒 */
#define LONG_GAP     500        /* 长鸣之间的停顿，不再等于长鸣时长 */
#define GAP_MS       150        /* 每两声之间的间隔，全部统一 */
#define GROUP_GAP    1000       /* 每组（三短三长三短）之间的间隔 */

/*
 * 基于 SysTick 的轮询延时（不开启中断）
 * 不会与工程中已有的 SysTick_Handler 冲突
 */
static void BEEP_Delay_ms(uint32_t ms)
{
    uint32_t i;

    SysTick->LOAD = (BEEP_SYSCLK / 1000) - 1;       /* 1 毫秒重装值 */
    SysTick->VAL  = 0;
    SysTick->CTRL = (1 << 2) | (1 << 0);            /* 内核时钟，使能，不产生中断 */

    for (i = 0; i < ms; i++) {
        while ((SysTick->CTRL & (1 << 16)) == 0) {  /* 等待计数标志 */
        }
    }

    SysTick->CTRL = 0;                              /* 停止 SysTick */
}

static void BEEP_GPIO_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(BEEP_GPIO_CLK, ENABLE);

    /*
     * R12 把基极下拉，引脚悬空时蜂鸣器会导通。
     * 所以先把输出数据寄存器置高，再配置为推挽输出，
     * 避免上电瞬间误响。
     */
    BEEP_OFF;

    GPIO_InitStructure.GPIO_Pin   = BEEP_GPIO_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BEEP_GPIO_PORT, &GPIO_InitStructure);

    BEEP_OFF;
}

int main(void)
{
    uint8_t i;

    BEEP_GPIO_Config();                  /* 上电直接开始，不静默 */

    for (i = 0; i < 3; i++) {            /* 循环三次 */
        /* 三声短鸣：每声只响 SHORT_MS */
        BEEP_ON;  BEEP_Delay_ms(SHORT_MS);  BEEP_OFF;  BEEP_Delay_ms(GAP_MS);
        BEEP_ON;  BEEP_Delay_ms(SHORT_MS);  BEEP_OFF;  BEEP_Delay_ms(GAP_MS);
        BEEP_ON;  BEEP_Delay_ms(SHORT_MS);  BEEP_OFF;  BEEP_Delay_ms(GAP_MS);

        /* 三声长鸣：每声 2 秒，之间是短停顿 */
        BEEP_ON;  BEEP_Delay_ms(LONG_MS);   BEEP_OFF;  BEEP_Delay_ms(LONG_GAP);
        BEEP_ON;  BEEP_Delay_ms(LONG_MS);   BEEP_OFF;  BEEP_Delay_ms(LONG_GAP);
        BEEP_ON;  BEEP_Delay_ms(LONG_MS);   BEEP_OFF;  BEEP_Delay_ms(GAP_MS);

        /* 三声短鸣：同样每声只响 SHORT_MS */
        BEEP_ON;  BEEP_Delay_ms(SHORT_MS);  BEEP_OFF;  BEEP_Delay_ms(GAP_MS);
        BEEP_ON;  BEEP_Delay_ms(SHORT_MS);  BEEP_OFF;  BEEP_Delay_ms(GAP_MS);
        BEEP_ON;  BEEP_Delay_ms(SHORT_MS);  BEEP_OFF;  BEEP_Delay_ms(GROUP_GAP);
    }

    while (1) {                          /* 三次后停止 */
    }
}

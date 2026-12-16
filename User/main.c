/******************************************************************************
  * @file     main.c
  * @brief    五个示例合并版 —— 通过顶部的 DEMO_SELECT 宏选择运行哪一个
  *
  *   DEMO_KEY          原 key.c   —— K1/K2 双按钮 + RGB + TIM2 间断蜂鸣
  *   DEMO_RGB          原 rgb.c   —— RGB 七色流水灯
  *   DEMO_SOS          原 sos.c   —— 摩尔斯 SOS 求救蜂鸣
  *   DEMO_BEEP_TIM     原 main.c  —— TIM2 1ms 中断驱动的间断蜂鸣
  *   DEMO_KB_BEEP_TIM  【新增示例5】复位常响常亮 / K1灭LED / K2间断响(定时器)
  *   DEMO_USART_ECHO   示例6 —— USART1 115200 串口命令控制 红灯/蜂鸣器
  *   DEMO_DHT11_USART  【新增示例7】DHT11 温湿度 -> USART1 每2秒打印到串口助手
  *
  * 用法：修改下面的 DEMO_SELECT 宏，只重新编译 main.c 即可切换示例。
  *      本文件同一时刻只编译一个 main()，不会产生多重定义。
  *      原 key.c / rgb.c / sos.c 保留在磁盘作为备份，不参与工程编译。
  *
  * 说明：示例 5 为本次新增，仅使用工程已有的 bsp_led / bsp_beep / bsp_key /
  *      bsp_tim 接口实现，未改动本文件夹中的任何其他文件。
  ******************************************************************************/
#include "stm32f10x.h"
#include "bsp_led.h"
#include "bsp_beep.h"
#include "bsp_key.h"
#include "bsp_tim.h"
#include "bsp_delay.h"
#include "bsp_dht11.h"

/*---------------------- 示例选择：改这一行即可切换 ----------------------*/
#define DEMO_KEY          1
#define DEMO_RGB          2
#define DEMO_SOS          3
#define DEMO_BEEP_TIM     4
#define DEMO_KB_BEEP_TIM  5   /* 本次新增：复位常响常亮 / K1灭LED / K2间断响 */
#define DEMO_USART_ECHO   6   /* 示例6：USART1 串口命令控制 红灯/蜂鸣器（调试助手发1/2/3/4） */
#define DEMO_DHT11_USART  7   /* 新增示例7：DHT11 温湿度经 USART1 打印到串口助手 */

#ifndef DEMO_SELECT
#define DEMO_SELECT     DEMO_DHT11_USART   /* <== 在这里选择要运行的示例 */
#endif
/*----------------------------------------------------------------------*/

#if (DEMO_SELECT != DEMO_KEY) && (DEMO_SELECT != DEMO_RGB) && \
    (DEMO_SELECT != DEMO_SOS) && (DEMO_SELECT != DEMO_BEEP_TIM) && \
    (DEMO_SELECT != DEMO_KB_BEEP_TIM) && (DEMO_SELECT != DEMO_USART_ECHO) && \
    (DEMO_SELECT != DEMO_DHT11_USART)
#error "DEMO_SELECT 必须是 DEMO_KEY / DEMO_RGB / DEMO_SOS / DEMO_BEEP_TIM / DEMO_KB_BEEP_TIM / DEMO_USART_ECHO / DEMO_DHT11_USART 之一"
#endif


/*======================================================================*
 * 示例 1：原 key.c
 *   野火「指南者」—— K1 / K2 双按钮 + TIM2 中断驱动的间断蜂鸣器
 *
 *   1. 按下 RESET（NRST）复位后：
 *        RGB 三个 LED 常亮；
 *        蜂鸣器由 TIM2 更新中断控制，响 500 ms / 停 500 ms 循环间断发声。
 *   2. 按下 K1（KEY1，PA0）：LED 全部熄灭（蜂鸣器不受影响，继续间断响）。
 *   3. 按下 K2（KEY2，PC13）：蜂鸣器彻底停止，TIM2 中断不再把它打开
 *      （LED 不受影响）。
 *
 *   节奏修改：改 bsp_tim.h 中的 BEEP_ON_MS / BEEP_OFF_MS 即可。
 *   注意：按键消抖仍用空循环，不依赖 bsp_delay.c（SysTick）。
 *======================================================================*/
#if (DEMO_SELECT == DEMO_KEY)
int main(void)
{
    /* 各模块自初始化 */
    LED_GPIO_Config();
    BEEP_GPIO_Config();
    KEY_GPIO_Config();

    /* 复位后初始状态：RGB 全亮 + 蜂鸣器间断响 */
    LED_RGB(1, 1, 1);
    BEEP_TIM_Interrupt_Config();     /* TIM2 1ms 中断，启动 500ms 响 / 500ms 停 */

    /* 一个主循环同时轮询两个按键，互不干扰 */
    while (1)
    {
        if (KEY1_PressEvent())       /* K1：只灭 LED */
        {
            LED_RGB(0, 0, 0);
        }

        if (KEY2_PressEvent())       /* K2：彻底关蜂鸣器（中断不再打开） */
        {
            BEEP_TIM_BeepStop();
        }
    }
}
#endif /* DEMO_KEY */


/*======================================================================*
 * 示例 2：原 rgb.c
 *   RGB 三色 LED 循环点亮：红 -> 绿 -> 蓝 -> 黄 -> 品红 -> 青 -> 白
 *
 *   注：原文件里的简易毫秒延时改名为 RGB_Delay_ms，
 *       避免与 bsp_delay.h 中声明的 Delay_ms 重名冲突，逻辑完全不变。
 *======================================================================*/
#if (DEMO_SELECT == DEMO_RGB)

/* 简易毫秒级延时（72MHz 主频下粗略延时；精确场合请用 SysTick） */
static void RGB_Delay_ms(uint32_t ms)
{
    volatile uint32_t i;
    while (ms--)
    {
        for (i = 0; i < 7200; i++)
        {
            __NOP();
        }
    }
}

int main(void)
{
    LED_GPIO_Config();

    while (1)
    {
        LED_RGB(1, 0, 0);   /* 红 */
        RGB_Delay_ms(1000);

        LED_RGB(0, 1, 0);   /* 绿 */
        RGB_Delay_ms(1000);

        LED_RGB(0, 0, 1);   /* 蓝 */
        RGB_Delay_ms(1000);

        LED_RGB(1, 1, 0);   /* 红 + 绿 -> 黄色 */
        RGB_Delay_ms(1000);

        LED_RGB(1, 0, 1);   /* 红 + 蓝 -> 品红 */
        RGB_Delay_ms(1000);

        LED_RGB(0, 1, 1);   /* 绿 + 蓝 -> 青色 */
        RGB_Delay_ms(1000);

        LED_RGB(1, 1, 1);   /* 红 + 绿 + 蓝 -> 白色 */
        RGB_Delay_ms(1000);
    }
}
#endif /* DEMO_RGB */


/*======================================================================*
 * 示例 3：原 sos.c
 *   SOS 求救信号蜂鸣器（标准摩尔斯电码 ... --- ...）
 *
 *   标准摩尔斯时序（1 个时间单位 = 100ms）：
 *       点   = 1 单位 (100ms)
 *       划   = 3 单位 (300ms)
 *       符号间隔 = 1 单位 (100ms)
 *       字母间隔 = 3 单位 (300ms)
 *       单词间隔 = 7 单位 (700ms)
 *   音调：约 2.5kHz 方波（半周期 200us），无源/有源蜂鸣器都能响
 *   引脚：同时驱动 PA8(指南者) 和 PC0(霸道)，兼容两种野火板
 *======================================================================*/
#if (DEMO_SELECT == DEMO_SOS)

/* 标准摩尔斯时间单位 */
#define UNIT_MS          100U
#define DOT_MS           (1U * UNIT_MS)   /* 点     100ms */
#define DASH_MS          (3U * UNIT_MS)   /* 划     300ms */
#define ELEM_GAP_MS      (1U * UNIT_MS)   /* 符号间隔 100ms */
#define CHAR_GAP_MS      (3U * UNIT_MS)   /* 字母间隔 300ms */
#define WORD_GAP_MS      (7U * UNIT_MS)   /* 单词间隔 700ms */

/**
  * @brief  响一声：精确 ms 毫秒，期间输出 2.5kHz 方波
  * @param  ms 响声时长（毫秒）
  */
static void Beep_once(uint32_t ms)
{
    uint32_t cycles = (ms * 1000U) / (2U * BEEP_HALF_PERIOD_US);  /* 完整方波周期数 */
    while (cycles--)
    {
        BEEP_ALL_ON();
        Delay_us(BEEP_HALF_PERIOD_US);   /* 200us 高 */
        BEEP_ALL_OFF();
        Delay_us(BEEP_HALF_PERIOD_US);   /* 200us 低 */
    }
}

/* 字母 S = 三短 ... */
static void Morse_S(void)
{
    Beep_once(DOT_MS);  Delay_ms(ELEM_GAP_MS);
    Beep_once(DOT_MS);  Delay_ms(ELEM_GAP_MS);
    Beep_once(DOT_MS);
}

/* 字母 O = 三长 --- */
static void Morse_O(void)
{
    Beep_once(DASH_MS); Delay_ms(ELEM_GAP_MS);
    Beep_once(DASH_MS); Delay_ms(ELEM_GAP_MS);
    Beep_once(DASH_MS);
}

int main(void)
{
    BEEP_GPIO_Config();              /* PA8 + PC0 推挽输出，默认静音 */

    while (1)
    {
        Morse_S();                   /* S: ... */
        Delay_ms(CHAR_GAP_MS);

        Morse_O();                   /* O: --- */
        Delay_ms(CHAR_GAP_MS);

        Morse_S();                   /* S: ... */
        Delay_ms(WORD_GAP_MS);       /* 一轮结束，停 700ms 再循环 */
    }
}
#endif /* DEMO_SOS */


/*======================================================================*
 * 示例 4：原 main.c
 *   蜂鸣器间断发声 —— 使用 TIM2 更新中断控制
 *
 *   原先的 SOS 程序靠软件延时产生节奏，现在改为硬件定时器中断：
 *     TIM2 每 1 ms 中断一次，在中断服务程序里切换蜂鸣器，
 *     实现 "响 500 ms -> 停 500 ms" 的间断效果。
 *     节奏可在 bsp_tim.h 中修改 BEEP_ON_MS / BEEP_OFF_MS。
 *     引脚：PA8(指南者) + PC0(霸道) 同时驱动。
 *======================================================================*/
#if (DEMO_SELECT == DEMO_BEEP_TIM)
int main(void)
{
    BEEP_GPIO_Config();          /* PA8 / PC0 推挽输出，默认静音 */

    BEEP_TIM_Interrupt_Config(); /* TIM2 1ms 中断，启动间断发声 */

    /* 发声节奏完全由 TIM2 中断控制，主循环无需做任何事 */
    while (1)
    {
    }
}
#endif /* DEMO_BEEP_TIM */


/*======================================================================*
 * 示例 5（本次新增）：复位常响常亮 + K1 灭 LED + K2 定时器间断响
 *
 *   野火「指南者」STM32F103 —— 使用定时器（TIM2）
 *
 *   1. 按下 RESET（NRST）复位后：
 *        - RGB 三个 LED 常亮；
 *        - 蜂鸣器【常响】（PA8 常开，不启动间断节拍）。
 *   2. 按下 K1（KEY1，PA0）：LED 全部熄灭（蜂鸣器不受影响，仍常响）。
 *   3. 按下 K2（KEY2，PC13）：启动 TIM2 1ms 更新中断，
 *        蜂鸣器改为【间断响】（响 BEEP_ON_MS / 停 BEEP_OFF_MS 循环，
 *        节奏在 bsp_tim.h 中修改，当前为 500ms/500ms）。
 *
 *   定时器说明：
 *       - 复位后常响阶段 TIM2 不参与，蜂鸣器由 GPIO 持续打开；
 *       - K2 按下后调用 BEEP_TIM_Interrupt_Config() 启动 TIM2，
 *         由 TIM2 中断服务程序（在 bsp_tim.c 中）产生间断节拍。
 *
 *   仅复用工程已有的 bsp_led / bsp_beep / bsp_key / bsp_tim 接口，
 *   未改动本文件夹中的任何其他文件。
 *======================================================================*/
#if (DEMO_SELECT == DEMO_KB_BEEP_TIM)
int main(void)
{
    uint8_t tim_started = 0u;   /* TIM2 是否已启动，避免 K2 连按时重复初始化 */

    /* 各模块自初始化 */
    LED_GPIO_Config();
    BEEP_GPIO_Config();
    KEY_GPIO_Config();

    /* 复位后初始状态：RGB 全亮 + 蜂鸣器常响 */
    LED_RGB(1, 1, 1);
    BEEP_ALL_ON();              /* 常响：PA8(指南者)/PC0(霸道) 持续输出 */

    while (1)
    {
        if (KEY1_PressEvent())       /* K1：只灭 LED */
        {
            LED_RGB(0, 0, 0);
        }

        if (KEY2_PressEvent())       /* K2：启动 TIM2，蜂鸣器改为间断响 */
        {
            if (tim_started == 0u)
            {
                BEEP_TIM_Interrupt_Config();  /* TIM2 1ms 中断 + 启动间断发声 */
                tim_started = 1u;
            }
            else
            {
                BEEP_TIM_BeepStart();         /* 已启动则恢复间断发声 */
            }
        }
    }
}
#endif /* DEMO_KB_BEEP_TIM */


/*======================================================================*
 * 示例 6：USART1 串口命令控制 红灯 / 蜂鸣器  —— task06-usart-control
 *
 *   硬件：野火指南者 STM32F103，USART1 = PA9(TX) / PA10(RX)
 *   参数：115200 - 8 - N - 1，APB2=72MHz，BRR=0x0271
 *
 *   功能（在野火多功能调试助手中发送单个字符）：
 *     发送 '1' -> 只有 RGB 红灯点亮（绿灯、蓝灯熄灭，蜂鸣器关闭）
 *     发送 '2' -> RGB 红灯熄灭（LED 全灭）
 *     发送 '3' -> 蜂鸣器响
 *     发送 '4' -> 蜂鸣器不响
 *     其它字符 -> 原样回显，不改变 LED / 蜂鸣器状态
 *
 *   实现：USART1 RXNE 接收中断中解析收到的字符并直接执行相应 GPIO 动作，
 *         同时把收到的字符回显到串口，便于在调试助手窗口中观察反馈。
 *
 *   注意：PA9/PA10 在 GPIOA->CRH 中的配置位 ——
 *         PA9 对应 bits[7:4]，PA10 对应 bits[8:11]。
 *         0x4B<<4 表示 PA9=0xB(复用推挽输出 TX)、PA10=0x4(浮空输入 RX)。
 *======================================================================*/
#if (DEMO_SELECT == DEMO_USART_ECHO)

/* 查询方式发送一个字符串（阻塞等待 TXE 置位） */
static void USART1_SendString(const char *str)
{
    while (*str)
    {
        while (!(USART1->SR & USART_SR_TXE)) { }
        USART1->DR = (uint16_t)(*str++);
    }
}

/* USART1 初始化：PA9=TX / PA10=RX, 115200-8N1, 使能 RXNE 中断 */
static void USART1_Init_115200(void)
{
    /* 1. 时钟：GPIOA + AFIO + USART1（均挂 APB2） */
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_AFIOEN | RCC_APB2ENR_USART1EN;

    /* 2. PA9(TX): 复用推挽输出 50MHz -> 0xB
          PA10(RX): 浮空输入          -> 0x4
          CRH 中 PA9(pin9) 占 bits[7:4]，PA10(pin10) 占 bits[11:8] */
    GPIOA->CRH &= ~((uint32_t)0xFF << 4);
    GPIOA->CRH |=  ((uint32_t)0x4B << 4);   /* PA9=0xB(TX), PA10=0x4(RX) */

    /* 3. 波特率：72MHz / 115200 = 39.0625 -> DIV mantissa=39(0x27) frac=1 -> 0x271 */
    USART1->BRR = (uint16_t)0x0271;

    /* 4. CR1: UE | TE | RE | RXNEIE */
    USART1->CR1 = (uint16_t)(USART_CR1_UE | USART_CR1_TE |
                             USART_CR1_RE | USART_CR1_RXNEIE);

    /* 5. NVIC：使能 USART1 中断 */
    {
        NVIC_InitTypeDef NVIC_InitStructure;
        NVIC_InitStructure.NVIC_IRQChannel = USART1_IRQn;
        NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
        NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
        NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
        NVIC_Init(&NVIC_InitStructure);
    }
}

int main(void)
{
    LED_GPIO_Config();
    BEEP_GPIO_Config();

    /* 上电初始状态：LED 全灭、蜂鸣器不响 */
    LED_RGB(0, 0, 0);
    BEEP_ALL_OFF();

    /* 串口初始化 + 上电只发一次的 banner */
    USART1_Init_115200();
    USART1_SendString("\r\n=== USART1 command control (115200 8-N-1) ===\r\n");
    USART1_SendString("Send '1': Red LED ON, BEEP OFF\r\n");
    USART1_SendString("Send '2': Red LED OFF\r\n");
    USART1_SendString("Send '3': Beeper ON\r\n");
    USART1_SendString("Send '4': Beeper OFF\r\n");

    /* 所有控制均在 USART1 接收中断中完成，主循环空转 */
    while (1)
    {
    }
}

/* USART1 接收中断：读 DR 清 RXNE，按字符控制红灯 / 蜂鸣器并回显 */
void USART1_IRQHandler(void)
{
    uint16_t ch;
    if (USART1->SR & USART_SR_RXNE)
    {
        ch = (uint16_t)(USART1->DR & (uint16_t)0x00FF);  /* 读 DR 自动清 RXNE */

        switch (ch)
        {
            case '1':
                LED_RGB(1, 0, 0);   /* 红灯亮，绿/蓝灭 */
                BEEP_ALL_OFF();     /* 关闭蜂鸣器：确保只有红灯亮 */
                break;
            case '2':
                LED_RGB(0, 0, 0);   /* 红灯灭（LED 全灭） */
                break;
            case '3':
                BEEP_ALL_ON();      /* 蜂鸣器响 */
                break;
            case '4':
                BEEP_ALL_OFF();     /* 蜂鸣器不响 */
                break;
            default:
                break;              /* 其它字符不改变状态 */
        }

        USART1->DR = ch;            /* 回显收到的字符 */
    }
}

#endif /* DEMO_USART_ECHO */


/*======================================================================*
 * 示例 7（新增）：DHT11 温湿度 -> USART1 打印到串口助手
 *
 *   硬件：野火指南者 STM32F103，DHT11 数据线接 PE6（JP4 的 E6，可在 bsp_dht11.h 改）
 *         USART1 = PA9(TX) / PA10(RX)，115200 - 8 - N - 1
 *   功能：
 *     1. 上电后等待 2s 让 DHT11 稳定（说明书要求初始化期 >= 2s）；
 *     2. 每 2s 读取一次温湿度，通过串口打印到野火多功能调试助手；
 *     3. 校验失败或无响应时打印错误信息，不输出错误数值。
 *
 *   注意：DHT11 两次通信间隔必须 >= 2s；读到的是上一次采样值，
 *         按说明书建议连续读 2 次取最新值，本示例已采用该做法。
 *======================================================================*/
#if (DEMO_SELECT == DEMO_DHT11_USART)

/* 查询方式发送一个字符（阻塞等待 TXE 置位） */
static void USART1_SendChar(uint16_t ch)
{
    while (!(USART1->SR & USART_SR_TXE)) { }
    USART1->DR = ch;
}

/* 发送字符串 */
static void USART1_SendString(const char *str)
{
    while (*str)
    {
        USART1_SendChar((uint16_t)*str++);
    }
}

/* 发送一个无符号整数（0~999），用于打印温湿度数值 */
static void USART1_SendNumber(uint16_t num)
{
    char buf[4];
    uint8_t i = 0u;

    if (num == 0u)
    {
        USART1_SendChar('0');
        return;
    }
    while (num > 0u)
    {
        buf[i++] = (char)('0' + (num % 10u));
        num /= 10u;
    }
    while (i > 0u)
    {
        USART1_SendChar((uint16_t)buf[--i]);
    }
}

/* USART1 初始化：PA9=TX / PA10=RX, 115200-8N1 */
static void USART1_Init_115200(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_AFIOEN | RCC_APB2ENR_USART1EN;

    GPIOA->CRH &= ~((uint32_t)0xFF << 4);
    GPIOA->CRH |=  ((uint32_t)0x4B << 4);   /* PA9=0xB(TX), PA10=0x4(RX) */

    USART1->BRR = (uint16_t)0x0271;         /* 72MHz / 115200 */

    USART1->CR1 = (uint16_t)(USART_CR1_UE | USART_CR1_TE | USART_CR1_RE);
}

/* 打印一次温湿度结果 */
static void DHT11_Print(const DHT11_Data_TypeDef *dht)
{
    USART1_SendString("Humidity: ");
    USART1_SendNumber(dht->humi_int);
    USART1_SendChar('.');
    USART1_SendNumber(dht->humi_dec);
    USART1_SendString(" %RH, Temperature: ");
    if (dht->temp_neg)
    {
        USART1_SendChar('-');
    }
    USART1_SendNumber(dht->temp_int);
    USART1_SendChar('.');
    USART1_SendNumber(dht->temp_dec);
    USART1_SendString(" C\r\n");
}

int main(void)
{
    DHT11_Data_TypeDef dht;
    uint8_t ret;

    /* 串口初始化 + 上电只发一次的 banner */
    USART1_Init_115200();
    USART1_SendString("\r\n=== DHT11 Temperature & Humidity (USART1 115200) ===\r\n");
    USART1_SendString("Read every 2s. DHT11 DATA = PE6.\r\n");

    /* DHT11 初始化，上电等待 2s 越过传感器初始化期 */
    DHT11_GPIO_Config();
    Delay_ms(2000);

    while (1)
    {
        /* 连续读 2 次：第 1 次唤醒/触发采集，取第 2 次为当前值 */
        ret = DHT11_ReadData(&dht);
        Delay_ms(2000);
        ret = DHT11_ReadData(&dht);

        if (ret == DHT11_OK)
        {
            DHT11_Print(&dht);
        }
        else if (ret == DHT11_ERR_CHECKSUM)
        {
            USART1_SendString("DHT11 checksum error, data discarded.\r\n");
        }
        else
        {
            USART1_SendString("DHT11 no response, check wiring.\r\n");
        }

        /* 两次通信间隔 >= 2s（上面已延时 2s），继续循环 */
    }
}

#endif /* DEMO_DHT11_USART */

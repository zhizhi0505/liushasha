/******************************************************************************
  * @file     main.c  ——  双模式合并版（裸机示例  +  FreeRTOS 五任务）
  *
  * 本文件用顶部的 BUILD_FREERTOS 宏在「两套完整程序」之间切换：
  *
  *   BUILD_FREERTOS = 0  -> 原裸机版：示例1~7（DEMO_SELECT 选哪一个），原代码完整保留
  *   BUILD_FREERTOS = 1  -> FreeRTOS 五任务版：按键/串口/七色灯/蜂鸣器/DHT11 并发
  *
  * 两套代码各自是完整的 main() 程序，通过 #if/#else 隔开，任何时刻只编译其中一套，
  * 不会产生 main() 重复定义。切换只需改 BUILD_FREERTOS 一个宏，重新编译即可。
  *
  * 注意：BUILD_FREERTOS=1 需要工程已包含 FreeRTOS/ 源码、FreeRTOSConfig.h，
  *       且 stm32f10x_it.c 已移除 SVC/PendSV/SysTick 三个空中断函数。
  ******************************************************************************/

#ifndef BUILD_FREERTOS
#define BUILD_FREERTOS      1       /* <== 0=裸机示例1~7, 1=FreeRTOS五任务版 */
#endif

#if (BUILD_FREERTOS == 1)
/*##############################################################################
  #                                                                            #
  #  模式一：FreeRTOS 五任务版（按键/串口/七色灯/蜂鸣器/DHT11 并发）           #
  #                                                                            #
  ##############################################################################*/

/*============================================================================*\
 * main.c —— FreeRTOS 五功能综合演示（野火指南者 STM32F103ZE）
 *
 * 六个独立任务并发运行，由 FreeRTOS V10.5.1 调度：
 *   1) Task_LED    : RGB 七色灯循环；被手动命令打断后 5 秒自动恢复循环
 *   2) Task_BEEP   : 蜂鸣器响应（关 / 常响 / 间断响 三种模式）
 *   3) Task_DHT11  : 按需读取——仅收到 'd' 命令才读一次并打印，平时静默不刷屏
 *   4) Task_KEY    : 按键扫描  K1=蓝色亮5s  K2=LCD显示姓名学号
 *   5) Task_UART   : 串口命令解析（RXNE中断→队列→任务）
 *   6) Task_LCD    : ILI9341 LCD 显示"刘沙沙249051191042"（请求触发）
 *
 * 全局共享状态一律在 taskENTER_CRITICAL/EXIT_CRITICAL 中访问；
 * 串口输出用互斥量 g_uart_mutex 保护，避免多任务打印交错。
 *
 * 串口命令（115200-8-N-1，单字符）：
 *   '1' 红灯亮(手动,5s后恢复七色循环)   '2' 红灯灭(全灭,5s后恢复)
 *   '3' 蜂鸣器响   '4' 蜂鸣器不响   '5' 蜂鸣器间断响(响300/停700)
 *   'd' 立即读一次 DHT11 并打印        'a' 立即恢复七色循环
 *   'b' 蓝色亮(手动,5s后恢复)          'n' LCD显示"刘沙沙249051191042"
 *   K1(PA0)=蓝色亮5s   K2(PC13)=LCD显示姓名学号
 *
 * LCD：ILI9341 FSMC 16bit 并口，上电即在屏幕上显示姓名学号。
 *
 * 备份：原7个裸机示例=main_examples_backup.c；三任务基础版=main_freertos_basic_backup.c
\*============================================================================*/
#include "stm32f10x.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "bsp_led.h"
#include "bsp_beep.h"
#include "bsp_key.h"
#include "bsp_dht11.h"
#include "bsp_ili9341_lcd.h"

/* 中文点阵字模："刘沙沙249051191042"（15 字符，16x16，行优先） */
#include "font_name.h"
/* 每字符字模首地址指针数组，供 LCD_ShowString16 使用 */
static const uint8_t *g_name_fonts[15] = {
    g_name_font[0],  g_name_font[1],  g_name_font[2],  g_name_font[3],
    g_name_font[4],  g_name_font[5],  g_name_font[6],  g_name_font[7],
    g_name_font[8],  g_name_font[9],  g_name_font[10], g_name_font[11],
    g_name_font[12], g_name_font[13], g_name_font[14]
};

/* LCD 姓名显示任务标志：1=需要在 LCD 上打印姓名学号 */
static volatile uint8_t g_lcd_show_name = 0u;

/*==================== 全局共享状态（临界区保护） ====================*/
#define LED_MODE_AUTO     0u          /* 七色循环 */
#define LED_MODE_MANUAL   1u          /* 手动指定颜色 */
#define MANUAL_HOLD_MS    5000u       /* 手动优先保持时间 */

static volatile uint8_t g_led_mode = LED_MODE_AUTO;
static volatile uint8_t g_led_r = 0u, g_led_g = 0u, g_led_b = 0u; /* 手动颜色 */
static volatile TickType_t g_manual_start = 0u;   /* 进入手动模式的起始 tick */

#define BEEP_MODE_OFF     0u
#define BEEP_MODE_ON      1u
#define BEEP_MODE_BLINK   2u
static volatile uint8_t g_beep_mode = BEEP_MODE_OFF;

static volatile uint8_t g_dht_req = 0u;           /* DHT11 立即读取请求 */

static QueueHandle_t g_uart_queue = NULL;         /* 串口接收字节队列 */
static SemaphoreHandle_t g_uart_mutex = NULL;     /* 串口输出互斥量 */

/*==================== 断言失败处理（安全版） ====================*/
/* 用裸寄存器打印断言位置，不关中断、不进入死循环，避免整机冻结。
   正常情况下不会被调用；一旦打印出来说明配置有误，按提示排查。 */
void vAssertFailed(const char *file, int line)
{
    const char *p;
    (void)file;                       /* 文件名为节省篇幅不打印，只打印行号 */

    /* 裸发字符串，不依赖队列/互斥量/调度器 */
    p = "\r\n[ASSERT FAIL line ";
    while (*p) { while (!(USART1->SR & USART_SR_TXE)) { } USART1->DR = (uint16_t)*p++; }

    if (line == 0)
    {
        while (!(USART1->SR & USART_SR_TXE)) { } USART1->DR = (uint16_t)'0';
    }
    while (line > 0)
    {
        while (!(USART1->SR & USART_SR_TXE)) { }
        USART1->DR = (uint16_t)('0' + (line % 10));
        line /= 10;
    }

    p = "]\r\n";
    while (*p) { while (!(USART1->SR & USART_SR_TXE)) { } USART1->DR = (uint16_t)*p++; }
}

/*==================== 串口底层 ====================*/
static void USART1_Init_115200(void)
{
    /* PA9=TX(复用推挽), PA10=RX(浮空输入), 115200-8N1, 使能RXNE中断 */
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_AFIOEN | RCC_APB2ENR_USART1EN;
    GPIOA->CRH &= ~((uint32_t)0xFF << 4);
    GPIOA->CRH |=  ((uint32_t)0x4B << 4);
    USART1->BRR = (uint16_t)0x0271;
    USART1->CR1 = (uint16_t)(USART_CR1_UE | USART_CR1_TE |
                             USART_CR1_RE | USART_CR1_RXNEIE);

    /* NVIC：USART1 抢占优先级 6（> configMAX_SYSCALL=5，ISR中可调用FreeRTOS API） */
    {
        NVIC_InitTypeDef nvic;
        nvic.NVIC_IRQChannel                   = USART1_IRQn;
        nvic.NVIC_IRQChannelPreemptionPriority = 6;
        nvic.NVIC_IRQChannelSubPriority        = 0;
        nvic.NVIC_IRQChannelCmd                = ENABLE;
        NVIC_Init(&nvic);
    }
}

/* 裸发一个字符（调用者须已持有 g_uart_mutex） */
static void UART_PutChar(char ch)
{
    while (!(USART1->SR & USART_SR_TXE)) { }
    USART1->DR = (uint16_t)ch;
}

/* 裸发无符号整数（调用者须已持有 g_uart_mutex） */
static void UART_PutNumber_Unsafe(uint32_t num)
{
    char buf[12];
    uint8_t i = 0u;
    if (num == 0u) { UART_PutChar('0'); return; }
    while (num > 0u)
    {
        buf[i++] = (char)('0' + (num % 10u));
        num /= 10u;
    }
    while (i > 0u)
    {
        UART_PutChar(buf[--i]);
    }
}

/* 线程安全打印字符串 */
static void UART_Print(const char *s)
{
    xSemaphoreTake(g_uart_mutex, portMAX_DELAY);
    while (*s)
    {
        UART_PutChar(*s++);
    }
    xSemaphoreGive(g_uart_mutex);
}

/* 线程安全打印一行温湿度（整行一次原子输出） */
static void UART_PrintDHT(const DHT11_Data_TypeDef *d)
{
    xSemaphoreTake(g_uart_mutex, portMAX_DELAY);
    UART_PutChar('\r'); UART_PutChar('\n');
    UART_PutChar('H'); UART_PutChar('u'); UART_PutChar('m'); UART_PutChar('i');
    UART_PutChar('d'); UART_PutChar('i'); UART_PutChar('t'); UART_PutChar('y');
    UART_PutChar(':'); UART_PutChar(' ');
    UART_PutNumber_Unsafe(d->humi_int); UART_PutChar('.');
    UART_PutNumber_Unsafe(d->humi_dec);
    UART_PutChar(' '); UART_PutChar('%'); UART_PutChar('R'); UART_PutChar('H');
    UART_PutChar(','); UART_PutChar(' ');
    UART_PutChar('T'); UART_PutChar('e'); UART_PutChar('m'); UART_PutChar('p');
    UART_PutChar(':'); UART_PutChar(' ');
    if (d->temp_neg) { UART_PutChar('-'); }
    UART_PutNumber_Unsafe(d->temp_int); UART_PutChar('.');
    UART_PutNumber_Unsafe(d->temp_dec);
    UART_PutChar(' '); UART_PutChar('C');
    UART_PutChar('\r'); UART_PutChar('\n');
    xSemaphoreGive(g_uart_mutex);
}

/*==================== 工具：设置 LED 手动模式 ====================*/
static void LED_SetManual(uint8_t r, uint8_t gch, uint8_t b)
{
    taskENTER_CRITICAL();
    g_led_mode     = LED_MODE_MANUAL;
    g_led_r = r; g_led_g = gch; g_led_b = b;
    g_manual_start = xTaskGetTickCount();
    taskEXIT_CRITICAL();
}

static void LED_ResumeAuto(void)
{
    taskENTER_CRITICAL();
    g_led_mode = LED_MODE_AUTO;
    taskEXIT_CRITICAL();
}

/*==================== 任务 1：LED 七色循环 + 手动优先 ====================*/
static void Task_LED(void *arg)
{
    /* 七色序列：红 绿 蓝 黄 品红 青 白 */
    static const uint8_t colors[7][3] = {
        {1,0,0}, {0,1,0}, {0,0,1}, {1,1,0},
        {1,0,1}, {0,1,1}, {1,1,1}
    };
    uint8_t idx = 0u;
    uint8_t mode, r, gch, b;
    TickType_t start;

    (void)arg;
    while (1)
    {
        /* 读取当前模式快照（临界区内拷贝，缩短关中断时间） */
        taskENTER_CRITICAL();
        mode  = g_led_mode;
        r     = g_led_r;
        gch   = g_led_g;
        b     = g_led_b;
        start = g_manual_start;
        taskEXIT_CRITICAL();

        if (mode == LED_MODE_MANUAL)
        {
            /* 利用无符号差值判断 5s 是否到期（天然处理 tick 回绕） */
            if ((TickType_t)(xTaskGetTickCount() - start) < pdMS_TO_TICKS(MANUAL_HOLD_MS))
            {
                LED_RGB(r, gch, b);                 /* 保持手动颜色 */
                vTaskDelay(pdMS_TO_TICKS(100));
                continue;
            }
            else
            {
                LED_ResumeAuto();                   /* 到期自动恢复七色循环 */
                mode = LED_MODE_AUTO;
            }
        }

        /* 自动模式：七色循环，每 600ms 换一色，期间可被手动打断 */
        LED_RGB(colors[idx][0], colors[idx][1], colors[idx][2]);
        idx = (uint8_t)((idx + 1u) % 7u);
        vTaskDelay(pdMS_TO_TICKS(600));
    }
}

/*==================== 任务 2：蜂鸣器响应 ====================*/
static void Task_BEEP(void *arg)
{
    uint8_t mode;
    (void)arg;
    while (1)
    {
        taskENTER_CRITICAL();
        mode = g_beep_mode;
        taskEXIT_CRITICAL();

        switch (mode)
        {
            case BEEP_MODE_ON:
                BEEP_ALL_ON();
                vTaskDelay(pdMS_TO_TICKS(100));
                break;
            case BEEP_MODE_BLINK:
                BEEP_ALL_ON();
                vTaskDelay(pdMS_TO_TICKS(300));
                BEEP_ALL_OFF();
                vTaskDelay(pdMS_TO_TICKS(700));
                break;
            case BEEP_MODE_OFF:
            default:
                BEEP_ALL_OFF();
                vTaskDelay(pdMS_TO_TICKS(100));
                break;
        }
    }
}

/*==================== 任务 3：DHT11 按需读取（仅收到 'd' 命令才读一次） ====================*/
/* 改为请求驱动：平时静默，不再每 2s 刷屏报错。只有串口发 'd' 才读一次并打印，
   这样即使没接 DHT11（例如接了 MPU6050），串口窗口也不会被错误信息刷满。 */
static void Task_DHT11(void *arg)
{
    DHT11_Data_TypeDef d;
    uint8_t ret;
    uint8_t req;

    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(2000));     /* 上电等 2s 越过传感器初始化期 */

    while (1)
    {
        /* 等待读取请求：没有请求就阻塞，不占用 CPU、不打印任何内容 */
        taskENTER_CRITICAL();
        req = g_dht_req;
        g_dht_req = 0u;
        taskEXIT_CRITICAL();

        if (req)
        {
            ret = DHT11_ReadData(&d);

            if (ret == DHT11_OK)
            {
                UART_PrintDHT(&d);
            }
            else if (ret == DHT11_ERR_CHECKSUM)
            {
                UART_Print("DHT11 checksum error.\r\n");
            }
            else
            {
                UART_Print("DHT11 no response, check wiring.\r\n");
            }
        }

        vTaskDelay(pdMS_TO_TICKS(20));    /* 20ms 轮询请求标志 */
    }
}

/*==================== 任务 4：按键扫描 ====================*/
static void Task_KEY(void *arg)
{
    (void)arg;
    while (1)
    {
        if (KEY1_PressEvent())
        {
            LED_SetManual(0, 0, 1);     /* K1：蓝色亮 5s，之后恢复七色循环 */
            UART_Print("[KEY1] Blue LED ON for 5s.\r\n");
        }
        if (KEY2_PressEvent())
        {
            taskENTER_CRITICAL();
            g_lcd_show_name = 1u;       /* K2：LCD 显示"刘沙沙249051191042" */
            taskEXIT_CRITICAL();
            UART_Print("[KEY2] LCD show name.\r\n");
        }
        vTaskDelay(pdMS_TO_TICKS(20));   /* 20ms 扫描周期，兼顾按键消抖 */
    }
}

/*==================== 任务 5：串口命令解析 ====================*/
static void Task_UART(void *arg)
{
    uint8_t ch;
    (void)arg;
    while (1)
    {
        if (xQueueReceive(g_uart_queue, &ch, portMAX_DELAY) == pdTRUE)
        {
            switch (ch)
            {
                case '1':
                    LED_SetManual(1, 0, 0);
                    UART_Print("CMD: Red LED ON (auto resume in 5s)\r\n");
                    break;
                case '2':
                    LED_SetManual(0, 0, 0);
                    UART_Print("CMD: LED all OFF (auto resume in 5s)\r\n");
                    break;
                case '3':
                    taskENTER_CRITICAL();
                    g_beep_mode = BEEP_MODE_ON;
                    taskEXIT_CRITICAL();
                    UART_Print("CMD: Beeper ON\r\n");
                    break;
                case '4':
                    taskENTER_CRITICAL();
                    g_beep_mode = BEEP_MODE_OFF;
                    taskEXIT_CRITICAL();
                    UART_Print("CMD: Beeper OFF\r\n");
                    break;
                case '5':
                    taskENTER_CRITICAL();
                    g_beep_mode = BEEP_MODE_BLINK;
                    taskEXIT_CRITICAL();
                    UART_Print("CMD: Beeper blink\r\n");
                    break;
                case 'd':
                case 'D':
                    taskENTER_CRITICAL();
                    g_dht_req = 1u;
                    taskEXIT_CRITICAL();
                    UART_Print("CMD: DHT11 read requested\r\n");
                    break;
                case 'a':
                case 'A':
                    LED_ResumeAuto();
                    UART_Print("CMD: Resume 7-color cycle\r\n");
                    break;
                case 'b':
                case 'B':
                    LED_SetManual(0, 0, 1);   /* 蓝色：R灭 G灭 B亮，5s后恢复 */
                    UART_Print("CMD: Blue LED ON (auto resume in 5s)\r\n");
                    break;
                case 'n':
                case 'N':
                    taskENTER_CRITICAL();
                    g_lcd_show_name = 1u;      /* 请求 LCD 显示姓名学号 */
                    taskEXIT_CRITICAL();
                    UART_Print("CMD: LCD show name: 249051191042\r\n");
                    break;
                default:
                    break;               /* 忽略其它字符 */
            }
        }
    }
}

/*==================== 任务 6：LCD 姓名学号显示 ====================*/
static void Task_LCD(void *arg)
{
    uint8_t show;
    static const uint8_t *fonts[15];
    uint8_t i;

    (void)arg;
    while (1)
    {
        taskENTER_CRITICAL();
        show = g_lcd_show_name;
        g_lcd_show_name = 0u;          /* 取走请求 */
        taskEXIT_CRITICAL();

        if (show)
        {
            /* 清黑底，居中显示"刘沙沙249051191042"（15字符*16=240px < 320px） */
            LCD_Clear(LCD_COLOR_BLACK);
            for (i = 0u; i < 15u; i++) { fonts[i] = g_name_fonts[i]; }
            LCD_ShowString16(40u, 112u, fonts, 15u, LCD_COLOR_CYAN, LCD_COLOR_BLACK);
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

/*==================== USART1 接收中断：回显 + 蜂鸣器即时驱动 + 字节入队 ====================*/
void USART1_IRQHandler(void)
{
    uint8_t ch;
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    if (USART1->SR & USART_SR_RXNE)
    {
        ch = (uint8_t)(USART1->DR & (uint8_t)0xFF);  /* 读 DR 清 RXNE */

        /* 1) 裸回显：用寄存器直接把收到的字符发回去，不依赖队列/互斥量/调度器。
           作用：发任意命令都能立刻在窗口看到这个字符，用来确认"命令确实进了单片机"。 */
        while (!(USART1->SR & USART_SR_TXE)) { }
        USART1->DR = (uint16_t)ch;

        /* 2) 蜂鸣器命令在中断里直接驱动（复刻裸机已验证的逻辑）。
           发 3/4/5 立即响/停/间断，不依赖 Task_BEEP 轮询；
           uint8_t 单字节赋值本身是原子的，直接同步模式状态给 BEEP 任务。 */
        switch (ch)
        {
            case '3':
                g_beep_mode = BEEP_MODE_ON;
                BEEP_ALL_ON();
                break;
            case '4':
                g_beep_mode = BEEP_MODE_OFF;
                BEEP_ALL_OFF();
                break;
            case '5':
                g_beep_mode = BEEP_MODE_BLINK;
                BEEP_ALL_ON();
                break;
            default:
                break;
        }

        /* 3) 仍然把字节送入队列，Task_UART 照常解析并打印文字提示、处理 LED 命令 */
        if (g_uart_queue != NULL)
        {
            xQueueSendFromISR(g_uart_queue, &ch, &xHigherPriorityTaskWoken);
        }
        portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
    }
}

/*==================== main ====================*/
int main(void)
{
    /* 关键：NVIC 优先级分组设为 Group_4 —— 4 位全部作抢占优先级（0~15）。
       FreeRTOS 要求所有优先级位都是抢占优先级。若不设置，复位默认 Group_0
       （全子优先级），串口 IRQ 设的抢占优先级 6 会失效、实际变成 0，
       高于 configMAX_SYSCALL，导致 xQueueSendFromISR 断言失败后关中断死循环，
       整机冻结 —— 表现就是发串口命令后灯停在随机颜色、不再变化。 */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);

    /* 调度器启动前，硬件只初始化一次 */
    LED_GPIO_Config();
    BEEP_GPIO_Config();
    KEY_GPIO_Config();
    DHT11_GPIO_Config();
    USART1_Init_115200();
    LCD_Init();                         /* 初始化 ILI9341 LCD（FSMC 16bit） */

    LED_RGB(0, 0, 0);
    BEEP_ALL_OFF();

    /* 让板子亮起来：LCD 上电即显示姓名学号，LED 进入七色循环由任务驱动 */
    LCD_Clear(LCD_COLOR_BLACK);
    {
        static const uint8_t *init_fonts[15];
        uint8_t k;
        for (k = 0u; k < 15u; k++) { init_fonts[k] = g_name_fonts[k]; }
        LCD_ShowString16(40u, 112u, init_fonts, 15u, LCD_COLOR_CYAN, LCD_COLOR_BLACK);
    }

    /* 创建同步对象（必须早于任务创建，任务会用到） */
    g_uart_queue = xQueueCreate(16, sizeof(uint8_t));
    g_uart_mutex = xSemaphoreCreateMutex();

    UART_Print("\r\n=== FreeRTOS 6-in-1 Demo (STM32F103ZE) ===\r\n");
    UART_Print("CMD 1=RedLED 2=LEDOFF 3=BeepON 4=BeepOFF 5=BeepBlink d=DHT11 a=Auto\r\n");
    UART_Print("CMD b=BlueLED5s  n=LCD show name (LiuShasha 249051191042)\r\n");
    UART_Print("KEY K1=BlueLED5s  K2=LCD show name\r\n");

    /* 创建六个任务 */
    xTaskCreate(Task_LED,   "LED",   128, NULL, 2, NULL);
    xTaskCreate(Task_BEEP,  "BEEP",  128, NULL, 2, NULL);
    xTaskCreate(Task_DHT11, "DHT11", 192, NULL, 2, NULL);
    xTaskCreate(Task_KEY,   "KEY",   128, NULL, 2, NULL);
    xTaskCreate(Task_UART,  "UART",  192, NULL, 3, NULL);
    xTaskCreate(Task_LCD,   "LCD",   128, NULL, 2, NULL);

    vTaskStartScheduler();   /* 启动后不再返回 */

    while (1) { }
}

/*==================== 必需的钩子函数 ====================*/
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask;
    UART_Print("\r\n[FATAL] Stack overflow: ");
    UART_Print(pcTaskName);
    UART_Print("\r\n");
    taskDISABLE_INTERRUPTS();
    while (1) { }
}
/*##############################################################################
  #                                                                            #
  #  模式二：原裸机示例 1~7（原文件完整保留，DEMO_SELECT 选择运行哪一个）      #
  #                                                                            #
  ##############################################################################*/
#else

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

#endif /* (BUILD_FREERTOS == 1) —— 双模式合并版结束 */

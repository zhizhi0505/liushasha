#include "bsp_dht11.h"
#include "FreeRTOS.h"
#include "task.h"

/*====================================================================*
 * DHT11 单总线驱动（FreeRTOS 安全版）
 *
 * 依据：奥松电子 DHT11 说明书（2022-12）第 5 节
 *   - 主机起始信号：拉低 18~30ms（本驱动 20ms），再释放总线 10~35us
 *   - 传感器响应  ：低 83us + 高 87us
 *   - 数据 40bit  ：湿度整数(8) + 湿度小数(8) + 温度整数(8)
 *                  + 温度符号/小数(8) + 校验(8)，高位先传
 *   - 数据位 "0"  ：低 54us + 高 24us；"1"：低 54us + 高 71us
 *   - 采样点：低电平结束后延时 40us 读电平（介于 24 与 71 之间）
 *   - 两次通信间隔至少 2s；读到的为上一次采样值
 *
 * 【FreeRTOS 适配要点】
 *   1) 不用 bsp_delay.c 的 SysTick 轮询延时——SysTick 已被 FreeRTOS 用作
 *      系统节拍，重配它会打乱 RTOS 心跳。本驱动改用 Cortex-M3 的 DWT
 *      周期计数器(CYCCNT)做精确 us/ms 延时，与 RTOS 完全解耦。
 *   2) 读取 40bit 数据的关键时序段用临界区关调度保护，避免被 tick 中断
 *      或任务切换打断导致采样错误；起始信号 20ms 仍在临界区外，避免
 *      长时间关中断。
 *====================================================================*/

/*-------------------- 基于 DWT 周期计数器的精确延时 --------------------*/
/* Cortex-M3 的 DWT->CYCCNT 每个 CPU 周期 +1，72MHz 下 1us = 72 个周期 */
#define DWT_CTRL      (*(volatile uint32_t *)0xE0001000UL)
#define DWT_CYCCNT    (*(volatile uint32_t *)0xE0001004UL)
#define DEMCR         (*(volatile uint32_t *)0xE000EDFCUL)
#define DEMCR_TRCENA  (1UL << 24)
#define DWT_CYCCNTENA (1UL << 0)

/* 使能 DWT 周期计数器（在 DHT11_GPIO_Config 中调用一次） */
static void DHT11_DWT_Init(void)
{
    DEMCR      |= DEMCR_TRCENA;     /* 使能 DWT 跟踪 */
    DWT_CYCCNT  = 0UL;              /* 清零计数器 */
    DWT_CTRL   |= DWT_CYCCNTENA;    /* 启动周期计数 */
}

/* 微秒延时：忙等 CYCCNT 达到目标差值（利用 uint32 自然回绕） */
static void DHT11_Delay_us(uint32_t us)
{
    uint32_t start = DWT_CYCCNT;
    uint32_t ticks = us * (SystemCoreClock / 1000000UL);
    while ((DWT_CYCCNT - start) < ticks)
    {
    }
}

/* 毫秒延时 */
static void DHT11_Delay_ms(uint32_t ms)
{
    while (ms--)
    {
        DHT11_Delay_us(1000UL);
    }
}

/*---------------------------- 单总线 IO ----------------------------------*/
#define DHT11_DQ_HIGH()   GPIO_SetBits(DHT11_GPIO_PORT, DHT11_GPIO_PIN)
#define DHT11_DQ_LOW()    GPIO_ResetBits(DHT11_GPIO_PORT, DHT11_GPIO_PIN)
#define DHT11_DQ_READ()   GPIO_ReadInputDataBit(DHT11_GPIO_PORT, DHT11_GPIO_PIN)

/* 数据线切换为输入（空闲时由上拉保持高电平） */
static void DHT11_IO_In(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Pin   = DHT11_GPIO_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPU;   /* 内部上拉；若外接了 4.7k 可改 GPIO_Mode_IN_FLOATING */
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStructure);
}

/* 数据线切换为推挽输出 */
static void DHT11_IO_Out(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Pin   = DHT11_GPIO_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStructure);
}

void DHT11_GPIO_Config(void)
{
    RCC_APB2PeriphClockCmd(DHT11_GPIO_CLK, ENABLE);
    DHT11_IO_In();        /* 空闲状态：输入（高电平） */
    DHT11_DQ_HIGH();
    DHT11_DWT_Init();     /* 初始化 FreeRTOS 安全的延时时基 */
}

/**
  * @brief  等待数据线电平变为 level，带超时保护
  * @param  level 期望电平：0 或 1
  * @param  us    最多等待的微秒数
  * @retval 0=等到，1=超时
  */
static uint8_t DHT11_WaitLevel(uint8_t level, uint16_t us)
{
    while (DHT11_DQ_READ() != level)
    {
        DHT11_Delay_us(1UL);
        if (--us == 0u)
        {
            return 1u;
        }
    }
    return 0u;
}

/**
  * @brief  读取一个字节（高位先传）
  */
static uint8_t DHT11_ReadByte(void)
{
    uint8_t i;
    uint8_t byte = 0u;

    for (i = 0u; i < 8u; i++)
    {
        DHT11_WaitLevel(0, 100);       /* 等待本数据位的低电平到来 */
        DHT11_WaitLevel(1, 100);       /* 等待低电平结束（约 54us） */
        DHT11_Delay_us(40UL);          /* 采样：0 的高仅 24us 已变低；1 的高 71us 仍为高 */
        byte <<= 1;
        if (DHT11_DQ_READ() != 0u)
        {
            byte |= 0x01u;
        }
    }
    return byte;
}

/**
  * @brief  读取一次温湿度
  * @param  data 存放解析结果的结构体
  * @retval DHT11_OK / DHT11_ERR_TIMEOUT / DHT11_ERR_CHECKSUM
  */
uint8_t DHT11_ReadData(DHT11_Data_TypeDef *data)
{
    uint8_t buf[5];
    uint8_t i;
    uint8_t sum;

    /* 1. 主机起始信号：推挽输出拉低 20ms，然后释放并切回输入 */
    DHT11_IO_Out();
    DHT11_DQ_LOW();
    DHT11_Delay_ms(20UL);
    DHT11_DQ_HIGH();
    DHT11_IO_In();
    DHT11_Delay_us(13UL);              /* Tgo：主机释放 10~35us */

    /* 2~3. 响应检测 + 40bit 读取：进入临界区关调度，保证 us 级时序不被打断 */
    taskENTER_CRITICAL();

    if (DHT11_WaitLevel(0, 100) != 0u) /* 等响应低电平 */
    {
        taskEXIT_CRITICAL();
        return DHT11_ERR_TIMEOUT;
    }
    if (DHT11_WaitLevel(1, 200) != 0u) /* 等响应低电平结束 */
    {
        taskEXIT_CRITICAL();
        return DHT11_ERR_TIMEOUT;
    }
    if (DHT11_WaitLevel(0, 200) != 0u) /* 等响应高电平结束，随后进入数据位 */
    {
        taskEXIT_CRITICAL();
        return DHT11_ERR_TIMEOUT;
    }

    for (i = 0u; i < 5u; i++)
    {
        buf[i] = DHT11_ReadByte();
    }

    taskEXIT_CRITICAL();

    /* 4. 校验：校验字节 = 湿度高+湿度低+温度高+温度低 */
    sum = (uint8_t)(buf[0] + buf[1] + buf[2] + buf[3]);
    if (sum != buf[4])
    {
        return DHT11_ERR_CHECKSUM;
    }

    /* 5. 解析数据 */
    data->humi_int = buf[0];
    data->humi_dec = buf[1];
    data->temp_int = (uint8_t)(buf[2] & 0x7Fu);   /* 温度整数，去掉 bit7 */
    data->temp_dec = (uint8_t)(buf[3] & 0x0Fu);   /* 低 4 位为小数 */
    data->temp_neg = (uint8_t)((buf[3] & 0x80u) ? 1u : 0u);  /* bit7=1 表示负温度 */

    return DHT11_OK;
}

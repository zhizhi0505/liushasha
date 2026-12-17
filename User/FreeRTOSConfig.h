/*============================================================================*\
 * FreeRTOSConfig.h —— 野火指南者 STM32F103ZE (Cortex-M3, 72MHz) 配置
 *
 * 依据 FreeRTOS V10.5.1 官方 Cortex-M3 模板裁剪。
 * 关键：把 port.c 中的 SVC/PendSV/SysTick 处理函数映射为启动文件所用名字，
 *       因此 stm32f10x_it.c 中这三个空 handler 必须移除（否则重复定义）。
\*============================================================================*/
#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

/* 让 stdint.h 的类型在编译器下可用（Keil ARMCC 需要） */
#define configUSE_STDINT_H   1

/*---------------------------- 硬件相关 ------------------------------------*/
#define configCPU_CLOCK_HZ              ( 72000000UL )   /* HCLK = 72MHz */
#define configTICK_RATE_HZ              ( 1000U )        /* 1ms 一个 tick */
#define configMAX_PRIORITIES            ( 5U )           /* 可用优先级 0..4 */
#define configMINIMAL_STACK_SIZE        ( (uint16_t)128 )/* 空闲任务栈(字) */
#define configTOTAL_HEAP_SIZE           ( (size_t)(12 * 1024) ) /* heap_4 总堆(字节) */
#define configMAX_TASK_NAME_LEN         ( 16U )
#define configUSE_16_BIT_TICKS          0                /* 32 位 tick */
#define configIDLE_SHOULD_YIELD         1                /* 同优先级让出 CPU */
#define configUSE_TRACE_FACILITY        0
#define configUSE_STATS_FORMATTING_FUNCTIONS 0

/*---------------------------- 调度与特性 ----------------------------------*/
#define configUSE_PREEMPTION            1                /* 抢占式调度 */
#define configUSE_TIME_SLICING          1                /* 同优先级时间片轮转 */
#define configUSE_IDLE_HOOK             0
#define configUSE_TICK_HOOK             0
#define configCHECK_FOR_STACK_OVERFLOW  2                /* 栈溢出检测(完整) */
#define configUSE_MUTEXES               1
#define configUSE_RECURSIVE_MUTEXES     1
#define configUSE_COUNTING_SEMAPHORES   1
#define configQUEUE_REGISTRY_SIZE       8
#define configUSE_QUEUE_SETS            0
#define configUSE_APPLICATION_TASK_TAG  0
#define configSUPPORT_DYNAMIC_ALLOCATION 1               /* 动态创建任务/队列 */
#define configSUPPORT_STATIC_ALLOCATION  0
#define configUSE_NEWLIB_REENTRANT      0
#define configUSE_TASK_NOTIFICATIONS    1                /* 任务通知(轻量信号量) */

/*---------------------- 用到的 API 编译开关(INCLUDE_*) --------------------*/
/* 默认未定义的 INCLUDE_xxx 为 0，用到的必须置 1，否则链接报未定义 */
#define INCLUDE_vTaskDelay              1
#define INCLUDE_vTaskDelayUntil         1
#define INCLUDE_vTaskDelete             1
#define INCLUDE_vTaskSuspend            1
#define INCLUDE_vTaskResume             1
#define INCLUDE_xTaskGetTickCount       1
#define INCLUDE_vTaskPrioritySet        1
#define INCLUDE_uxTaskPriorityGet       1
#define INCLUDE_xTaskGetSchedulerState  1
#define INCLUDE_vTaskCleanUpResources   1
#define INCLUDE_xTaskGetIdleTaskHandle  1

/*---------------------------- 软件定时器 ----------------------------------*/
#define configUSE_TIMERS                1
#define configTIMER_TASK_PRIORITY       ( configMAX_PRIORITIES - 1 )
#define configTIMER_QUEUE_LENGTH        5
#define configTIMER_TASK_STACK_DEPTH    ( configMINIMAL_STACK_SIZE * 2 )

/*---------------------------- 内存分配 ------------------------------------*/
#define configHEAP_CLEAR_DATA_ON_FREE   0

/*---------------------------- 断言 ----------------------------------------*/
/* 断言失败时调用 vAssertFailed（在 main.c 实现），用裸串口打印位置后返回，
   而不是关中断死循环——避免配置失误导致整机冻结、灯停在随机颜色。 */
void vAssertFailed( const char *file, int line );
#define configASSERT( x )    if( ( x ) == 0 ) { vAssertFailed( __FILE__, __LINE__ ); }

/*---------------------------- 中断向量对接 --------------------------------*/
/* 把内核函数映射为启动文件中的异常向量名 */
#define vPortSVCHandler        SVC_Handler
#define xPortPendSVHandler     PendSV_Handler
#define xPortSysTickHandler    SysTick_Handler

/* Cortex-M3 内核优先级位数：4 位全部可编程 (0..15) */
#define configPRIO_BITS                 4

/* 内核中断使用的优先级：数值最低 = 逻辑最低 */
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY     0x0F
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY 5

/* 供 port.c 使用的偏移后优先级（ARMCC 与 GCC 的 port 均已包含这些宏，
   这里只在缺失时兜底，避免重复定义警告由 port.c 内部 #ifndef 处理） */
#define configKERNEL_INTERRUPT_PRIORITY   ( configLIBRARY_LOWEST_INTERRUPT_PRIORITY << (8 - configPRIO_BITS) )
#define configMAX_SYSCALL_INTERRUPT_PRIORITY ( configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8 - configPRIO_BITS) )

#endif /* FREERTOS_CONFIG_H */

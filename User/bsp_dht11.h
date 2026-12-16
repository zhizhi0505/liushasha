#ifndef __BSP_DHT11_H
#define __BSP_DHT11_H

#include "stm32f10x.h"
#include "bsp_delay.h"

/*====================================================================*
 * DHT11 单总线数据线（SDA）引脚定义 —— 按实际接线修改下面三个宏
 *
 *   接线：DHT11 的 VCC 接 3.3V(或5V)，GND 接地，DATA 接 DHT11_GPIO_PIN。
 *   数据线需要一个 4.7kΩ 上拉电阻到 VCC；若所购模块已自带上拉可不外接。
 *
 *   【指南者】板载 DHT11/DS18B20 接口的 DATA = PE6（见原理图），
 *            排针 JP4 上的 E6 即 PE6。默认按此配置。
 *   若接到其它引脚（如 PB12），改下面三行即可。
 *====================================================================*/
#define DHT11_GPIO_PORT    GPIOE
#define DHT11_GPIO_PIN     GPIO_Pin_6
#define DHT11_GPIO_CLK     RCC_APB2Periph_GPIOE

/* 函数返回值 */
#define DHT11_OK             0u   /* 读取成功 */
#define DHT11_ERR_TIMEOUT    1u   /* 传感器无响应 / 超时 */
#define DHT11_ERR_CHECKSUM   2u   /* 校验失败 */

/* 温湿度数据结构（数据格式依据奥松 DHT11 说明书 5.2 节） */
typedef struct {
    uint8_t humi_int;    /* 湿度整数部分，单位 %RH */
    uint8_t humi_dec;    /* 湿度小数部分（DHT11 实际恒为 0） */
    uint8_t temp_int;    /* 温度整数部分，单位 ℃（已去掉符号位） */
    uint8_t temp_dec;    /* 温度小数部分（DHT11 实际恒为 0） */
    uint8_t temp_neg;    /* 温度符号：0=正温度，1=负温度 */
} DHT11_Data_TypeDef;

void    DHT11_GPIO_Config(void);
uint8_t DHT11_ReadData(DHT11_Data_TypeDef *data);

#endif /* __BSP_DHT11_H */

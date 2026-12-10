#ifndef __HUMI_H
#define __HUMI_H
#include "stm32f10x.h"
#include "delay.h"
#include "sys.h"

/***************** 加湿器模块（原除湿器接口升级） *****************
 * 加湿器继电器 IN -> PB3
 * 说明: 原工程这里是除湿器(JSQ)，现改为加湿器(HUMI)，
 *       继电器仍接在 PB3，硬件接线不变。
 ******************************************************************/

#define HUMI_CLK          RCC_APB2Periph_GPIOB
#define HUMI_GPIO_PIN     GPIO_Pin_3	//加湿器继电器 IN -> PB3
#define HUMI_GPIO_PORT    GPIOB

#define HUMI_ON           GPIO_SetBits(HUMI_GPIO_PORT, HUMI_GPIO_PIN)
#define HUMI_OFF          GPIO_ResetBits(HUMI_GPIO_PORT, HUMI_GPIO_PIN)

void Humi_Init(void);

#endif

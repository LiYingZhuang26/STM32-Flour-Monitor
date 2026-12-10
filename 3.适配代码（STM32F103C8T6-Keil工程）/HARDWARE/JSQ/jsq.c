#include "jsq.h"

/* 加湿器初始化: PB3 推挽输出，上电默认关闭
 * 注意: PB3 复位后是 JTAG 引脚，必须先关闭 JTAG 才能当普通 IO 使用 */
void Humi_Init(void)
{
	GPIO_InitTypeDef GPIO_InitStructure;

	RCC_APB2PeriphClockCmd(HUMI_CLK, ENABLE);
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB | RCC_APB2Periph_AFIO, ENABLE);
	GPIO_PinRemapConfig(GPIO_Remap_SWJ_JTAGDisable, ENABLE);

	GPIO_InitStructure.GPIO_Pin = HUMI_GPIO_PIN;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
	GPIO_Init(HUMI_GPIO_PORT, &GPIO_InitStructure);

	HUMI_OFF;
}

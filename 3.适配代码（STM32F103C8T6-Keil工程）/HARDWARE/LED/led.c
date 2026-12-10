#include "led.h"

void LED_Init(void)
{
	GPIO_InitTypeDef GPIO_InitStructure;

	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);

	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
	GPIO_InitStructure.GPIO_Pin = LED_R_PIN | LED_G_PIN | LED_B_PIN;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA, &GPIO_InitStructure);

	// all channels low -> lamp off at power up
	GPIO_ResetBits(GPIOA, LED_R_PIN | LED_G_PIN | LED_B_PIN);
}

void LED_On(void)
{
	// common-cathode: drive all channels high -> white light
	GPIO_SetBits(GPIOA, LED_R_PIN | LED_G_PIN | LED_B_PIN);
}

void LED_Off(void)
{
	GPIO_ResetBits(GPIOA, LED_R_PIN | LED_G_PIN | LED_B_PIN);
}

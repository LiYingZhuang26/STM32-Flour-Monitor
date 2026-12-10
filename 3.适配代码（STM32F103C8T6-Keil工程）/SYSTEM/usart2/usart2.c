#include "usart2.h"

/*
 * ESP8266-01S WiFi module communication port.
 * NOTE: originally on USART2 (PA2/PA3), moved to USART1 (PA9-TX / PA10-RX)
 * because PA2 = light sensor AO (ADC2) and PA3 = RGB-R in this project.
 * Baud 9600 matches ESP8266-01S factory default.
 * Wiring: ESP8266 TXD -> PA10 (USART1_RX), ESP8266 RXD -> PA9 (USART1_TX).
 */

uint8_t Usart2_RxPacket[6];				//reserved
uint8_t Usart2_RxFlag;					//reserved

volatile uint32_t g_espRxCount = 0;		//调试用: ESP 发给 STM32 的字节数

void USART2_Config(void){
   //GPIO config
	GPIO_InitTypeDef GPIO_InitStructure;
	USART_InitTypeDef USART_InitStructure;
	NVIC_InitTypeDef NVIC_InitStructure;

	RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1 | RCC_APB2Periph_GPIOA, ENABLE);

  //USART1_TX  PA9
  GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9;
  GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
  GPIO_Init(GPIOA, &GPIO_InitStructure);

  //USART1_RX  PA10
  GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10;
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
  GPIO_Init(GPIOA, &GPIO_InitStructure);

  //NVIC config
	NVIC_InitStructure.NVIC_IRQChannel = USART1_IRQn;
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority=1;
	NVIC_InitStructure.NVIC_IRQChannelSubPriority = 2;
	NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
	NVIC_Init(&NVIC_InitStructure);

  //USART init (ESP8266 default 9600)
	USART_InitStructure.USART_BaudRate = 9600;
	USART_InitStructure.USART_WordLength = USART_WordLength_8b;
	USART_InitStructure.USART_StopBits = USART_StopBits_1;
	USART_InitStructure.USART_Parity = USART_Parity_No;
	USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
	USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;

  USART_Init(USART1, &USART_InitStructure);
  USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
  USART_Cmd(USART1, ENABLE);
}

void USART1_IRQHandler(void)                	//USART1 IRQ: 机智云 GAgent 数据入口
{
		u8 Res;
		if(USART_GetITStatus(USART1, USART_IT_RXNE) != RESET)
		{
				USART_ClearITPendingBit(USART1, USART_IT_RXNE);
				Res = USART_ReceiveData(USART1);
				g_espRxCount++;				//调试计数: 每收到一个字节加1
				// 把收到的字节交给机智云协议栈解包
				gizPutData(&Res, 1);
		}
}

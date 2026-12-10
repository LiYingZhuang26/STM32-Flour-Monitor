#ifndef	__BEEP_H
#define	__BEEP_H

#include "stm32f10x.h"                  // Device header

#define BEEP_GPIO_PROT		GPIOB
#define BEEP_GPIO_PIN	  	GPIO_Pin_0	//̶з IO  PB0

void BEEP_Init(void);
void BEEP_Toggle(void);
void BEEP_On(void);
void BEEP_Off(void);
void BEEP_Twinkle(void);
#endif

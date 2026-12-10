#ifndef	__LED_H
#define	__LED_H

#include "stm32f10x.h"                  // Device header

/***************** RGB LED (light lamp) fixed wiring *****************
 *  R -> PA3   G -> PA4   B -> PA5
 *  Common-cathode style: pin HIGH = color channel ON
 *  All channels LOW = lamp OFF
 ********************************************************************/
#define LED_R_PORT	GPIOA
#define LED_R_PIN	GPIO_Pin_3
#define LED_G_PORT	GPIOA
#define LED_G_PIN	GPIO_Pin_4
#define LED_B_PORT	GPIOA
#define LED_B_PIN	GPIO_Pin_5

void LED_Init(void);
void LED_On(void);    // light lamp ON  (white)
void LED_Off(void);   // light lamp OFF

#endif

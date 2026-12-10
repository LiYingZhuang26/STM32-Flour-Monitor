#ifndef __TIM2_H_
#define __TIM2_H_

#include "stm32f10x.h"                  // Device header
#include "key.h"   

extern volatile u32 g_msTick;		// 1ms 滴答计数，TIM2 中断里累加，供 5 秒定时上报使用

void TIM2_Init(u16 Prescaler, u16 Period);


#endif

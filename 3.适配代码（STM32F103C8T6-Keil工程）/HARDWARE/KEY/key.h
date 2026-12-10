#ifndef	__KEY_H
#define __KEY_H
#include "stm32f10x.h"                  								// Device header

/****************�췽�����ӹ�����******************
											STM32
											
*�ļ�     ��	  KEY�������̣������̰�/����/������
*�汾	    ��	V2.0
*����	    ��	2025.9.20
*MCU	    ��	STM32F103C8T6
*�ӿ�	    ��	������
*BILIBILI	��	�췽������
*С����	  ��	�췽������
*CSDN	    ��	�췽������
*��ȨIP	  ��	���絥Ƭ����ơ��췽����YFC���ӡ�������Ƭ�����

**********************BEGIN***********************/


/*�������崦*/
#define KEY1_GPIO_PIN	GPIO_Pin_12
#define KEY2_GPIO_PIN	GPIO_Pin_13
#define KEY3_GPIO_PIN	GPIO_Pin_14
#define KEY4_GPIO_PIN	GPIO_Pin_15

#define KEY_PORT	GPIOB
 
#define KEY1	GPIO_ReadInputDataBit(GPIOB, KEY1_GPIO_PIN) // ��ȡ����0
#define KEY2	GPIO_ReadInputDataBit(GPIOB, KEY2_GPIO_PIN) // ��ȡ����1
#define KEY3	GPIO_ReadInputDataBit(GPIOB, KEY3_GPIO_PIN) // ��ȡ����2
#define KEY4	GPIO_ReadInputDataBit(GPIOB, KEY4_GPIO_PIN) // ��ȡ����2

/*������ֵ*/
#define KEY_DELAY_TIME							20										  //������ʱ			   												10ms
#define KEY_LONG_TIME								1000								    //����-��ֵ		   												1000ms

#define KEY_Continue_TIME					  500								  //�̰��ͣ��ʱ��--��������������ֵ�ж�	1000ms		
#define KEY_Continue_Trigger_TIME		5											//������ֵ																10ms		

/*������*/
#define KEY1_Short								1										    		
#define KEY1_Long								  11									    	

#define KEY2_Short								2										    		
#define KEY2_Long								  2		

#define KEY3_Short								3										    		
#define KEY3_Lianji								3

#define KEY4_Short								4										    		
#define KEY4_Lianji								4

extern u8 KeyNum;

void Key_Init(void);
void Key_scan(void);

#endif

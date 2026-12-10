#ifndef __DHT11_H
#define __DHT11_H

#include "stm32f10x.h"                  // Device header
#include "delay.h"


/***************�����Լ��������****************/
//DHT11���ź궨��
#define DHT11_GPIO_PORT  GPIOA
#define DHT11_GPIO_PIN   GPIO_Pin_0	//DHT11 DATA  PA0
#define DHT11_GPIO_CLK   RCC_APB2Periph_GPIOA
/*********************END**********************/

//���״̬����
#define OUT 1
#define IN  0

//����DHT11��������ߵ͵�ƽ
#define DHT11_Low  GPIO_ResetBits(DHT11_GPIO_PORT,DHT11_GPIO_PIN)
#define DHT11_High GPIO_SetBits(DHT11_GPIO_PORT,DHT11_GPIO_PIN)


//诊断信息: 最近一次读取的原始5字节 和 错误码
//ErrCode: 0=成功 1=模块无应答 2=校验和错误(数据位读错)
extern u8 DHT11_Raw[5];
extern u8 DHT11_ErrCode;

u8 DHT11_Init(void);//��ʼ��DHT11
u8 DHT11_Read_Data(u8 *temp,u8 *humi);//��ȡ��ʪ������
u8 DHT11_Read_Byte(void);//��ȡһ���ֽڵ�����
u8 DHT11_Read_Bit(void);//��ȡһλ������
void DHT11_Mode(u8 mode);//DHT11�������ģʽ����
u8 DHT11_Check(void);//���DHT11
void DHT11_Rst(void);//��λDHT11   

#endif

#include "dht11.h"
#include "delay.h"

//诊断用: 最近一次读取的原始字节和错误码
u8 DHT11_Raw[5] = {0};
u8 DHT11_ErrCode = 0;
      
			
//��λDHT11
void DHT11_Rst(void)	   
{                 
	DHT11_Mode(OUT); 	//SET OUTPUT
	DHT11_Low; 	      //����DQ
	delay_ms(20);    	//��������18~30ms
	DHT11_High; 			//DQ=1 
	delay_us(30);     	//��������10~35us
}

//�ȴ�DHT11�Ļ�Ӧ
//����1:δ��⵽DHT11�Ĵ���
//����0:����
u8 DHT11_Check(void) 	   
{   
	u8 retry=0;
	DHT11_Mode(IN);//SET INPUT	 
    while (GPIO_ReadInputDataBit(DHT11_GPIO_PORT,DHT11_GPIO_PIN)&&retry<200)//DHT11响应拉低40~80us
	{
		retry++;
		delay_us(1);
	};	 
	if(retry>=200)return 1;
	else retry=0;
    while (!GPIO_ReadInputDataBit(DHT11_GPIO_PORT,DHT11_GPIO_PIN)&&retry<200)//DHT11拉高后再次拉低40~80us
	{
		retry++;
		delay_us(1);
	};
	if(retry>=200)return 1;	    
	return 0;
}

//��DHT11��ȡһ��λ
//����ֵ��1/0
u8 DHT11_Read_Bit(void) 			 
{
 	u8 retry=0;
	while(GPIO_ReadInputDataBit(DHT11_GPIO_PORT,DHT11_GPIO_PIN)&&retry<200)//等待变为低电平
	{
		retry++;
		delay_us(1);
	}
	retry=0;
	while(!GPIO_ReadInputDataBit(DHT11_GPIO_PORT,DHT11_GPIO_PIN)&&retry<200)//等待变高电平
	{
		retry++;
		delay_us(1);
	}
	delay_us(40);//�ȴ�40us
	if(GPIO_ReadInputDataBit(DHT11_GPIO_PORT,DHT11_GPIO_PIN))return 1;
	else return 0;		   
}

//��DHT11��ȡһ���ֽ�
//����ֵ������������
u8 DHT11_Read_Byte(void)    
{        
	u8 i,dat;
	dat=0;
	for (i=0;i<8;i++) 
	{
		dat<<=1; 
		dat|=DHT11_Read_Bit();
	}						    
	return dat;
}

//��DHT11��ȡһ������
//temp:�¶�ֵ(��Χ:0~50��)
//humi:ʪ��ֵ(��Χ:20%~90%)
//����ֵ��0,����;1,��ȡʧ��
u8 DHT11_Read_Data(u8 *temp,u8 *humi)    
{        
	u8 buf[5], res = 1;
	u8 i;

	//起始信号的低电平保持18~30ms, 这段时间允许中断, 避免长时间关中断丢串口数据
	DHT11_Mode(OUT);	//SET OUTPUT
	DHT11_Low;			//拉低DQ
	delay_ms(20);		//主机拉低至少18ms
	DHT11_High;			//DQ=1

	__disable_irq();	//关总中断: 保护后面的微秒级读时序
	delay_us(30);		//主机拉高10~35us
	DHT11_Mode(IN);		//SET INPUT
	DHT11_ErrCode = 1;	//默认: 模块无应答
	if(DHT11_Check()==0)
	{
		for(i=0;i<5;i++)//读取40位数据
		{
			buf[i]=DHT11_Read_Byte();
		}
		for(i=0;i<5;i++) DHT11_Raw[i] = buf[i];	//保存原始数据供诊断
		DHT11_ErrCode = 2;	//已应答, 先按校验失败处理
		//全0数据: 模块没真正响应(0+0+0+0=0 也会碰巧过校验), 判为无效
		if((buf[0]|buf[1]|buf[2]|buf[3]|buf[4]) == 0)
		{
			DHT11_ErrCode = 1;	//按无有效数据处理
		}
		else if((buf[0]+buf[1]+buf[2]+buf[3])==buf[4])
		{
			*humi=buf[0];
			*temp=buf[2];
			res=0;		//校验通过
		}
	}
	__enable_irq();//恢复中断
	if(res == 0) DHT11_ErrCode = 0;	//校验通过才清除错误码
	return res;
}

//��ʼ��DHT11��IO�� DQ ͬʱ���DHT11�Ĵ���
//����1:������
//����0:����    	 
u8 DHT11_Init(void)
{	 
 	GPIO_InitTypeDef  GPIO_InitStructure;	
 	RCC_APB2PeriphClockCmd(DHT11_GPIO_CLK, ENABLE);	 //ʹ��PA�˿�ʱ��
 	GPIO_InitStructure.GPIO_Pin = DHT11_GPIO_PIN;				 //PG11�˿�����
 	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP; 		 //�������
 	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
 	GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStructure);				 //��ʼ��IO��
 	GPIO_SetBits(DHT11_GPIO_PORT,DHT11_GPIO_PIN);						 //PG11 �����
			    
	DHT11_Rst();  //��λDHT11
	return DHT11_Check();//�ȴ�DHT11�Ļ�Ӧ
} 

void DHT11_Mode(u8 mode)
{
	GPIO_InitTypeDef GPIO_InitStructure;
	
	if(mode)
	{
		GPIO_InitStructure.GPIO_Pin = DHT11_GPIO_PIN;
		GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
		GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
	}
	else
	{
		GPIO_InitStructure.GPIO_Pin =  DHT11_GPIO_PIN;
		GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;	//上拉输入: 部分DHT11模块DATA无外部上拉电阻, 浮空输入会读不到应答
	}
	GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStructure);
}


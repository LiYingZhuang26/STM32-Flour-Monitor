#include "stm32f10x.h"
#include <stdio.h>
#include <string.h>
#include "led.h"
#include "beep.h"
#include "usart.h"
#include "usart2.h"
#include "usart3.h"
#include "delay.h"
#include "dht11.h"
#include "oled.h"
#include "key.h"
#include "Modules.h"
#include "TIM2.h"
#include "TIM3.h"
#include "TIM4.h"
#include "adcx.h"
#include "flash.h"
#include "jsq.h"
#include "mq2.h"
#include "fan.h"
#include "gizwits_product.h"
#include "gizwits_protocol.h"
#include "stm32f10x_iwdg.h"

/****************面粉厂环境监测系统（机智云版）*******************
 * MCU  : STM32F103C8T6
 * 固定接法:
 *   DHT11 DATA      -> PA0
 *   MQ-2  AO        -> PA1 (ADC1)
 *   光感  AO        -> PA2 (ADC2)   光感 DO -> PB5
 *   RGB灯 R/G/B     -> PA3/PA4/PA5
 *   PM2.5 AO        -> PA6 (ADC6)   PM2.5 LED -> PB10
 *   OLED SCL/SDA    -> PB6/PB7
 *   有源蜂鸣器 IO   -> PB0
 *   加湿器继电器 IN -> PB3 (原除湿器接口)
 *   风扇继电器 IN   -> PB1 (FAN)
 *   按键 KEY1-KEY4  -> PB12/PB13/PB14/PB15
 *   ESP8266 TXD/RXD -> PA10/PA9 (USART1, 9600)
 **************************************************************/

#define KEY_Long1	11

#define KEY_1	1
#define KEY_2	2
#define KEY_3	3
#define KEY_4	4

#define FLASH_START_ADDR	0x0800F000	//阈值保存地址(64K Flash 内、固件之后的一页)

//传感器数据变量
u8 temp;//温度变量
u8 humi;//湿度变量

SensorModules sensorData;								//传感器模块数据结构体变量
SensorThresholdValue Sensorthreshold;		//传感器模块阈值结构体变量
DriveModules driveData;									//驱动模块状态结构体变量

static uint8_t g_beepMode = 0;	//蜂鸣器报警方式: 0=不响 1=连续鸣叫(粉尘) 2=间断鸣叫(烟雾)
static uint8_t  g_sensorFault = 0;	//1=传感器异常(粉尘探头无输出/饱和)
static uint32_t g_dustLowTick = 0;	//粉尘输出电压过低的起始时刻
extern volatile uint32_t g_lastRxTick;	//最近一次收到 ESP 数据的毫秒时刻(在 gizwits_protocol.c 里更新)
uint8_t Gizwits_NetOnline(void);		//联网状态判断(定义在 Gizwits_Poll 后面)

/* 调试计数(定义在 gizwits_protocol.c / usart2.c), 用于诊断云端下发为什么没反应 */
extern volatile uint32_t g_espRxCount;	//ESP发给STM32的字节数
extern volatile uint32_t g_pktAll;		//成功解析的协议包数
extern volatile uint16_t g_cnt03;		//收到的0x03(下发)包数
extern volatile uint32_t g_issuedCount;	//解析出的控制命令数
extern volatile uint8_t  g_lastCmd;		//最近一个包的cmd
extern volatile uint8_t  g_dbgF1;		//最近0x03包的flags[1]
extern volatile uint8_t  g_dbgB0, g_dbgB1, g_dbgB2;	//最近0x03包载荷前3字节
extern volatile uint8_t  g_dbgCtrlFlags;	//最近"控制"包解析出的标志
extern volatile uint8_t  g_dbgCtrlVals;		//最近"控制"包的值字节
extern volatile uint8_t  g_dbgCtrlLen;		//最近"控制"包action后的长度

int mode = 0;	//系统模式  0自动  1手动  2设置

//系统动态变量
static uint8_t count_a = 1;  //自动模式计数器
 uint8_t count_m = 1;  //手动模式计数器
static uint8_t count_s = 1;	 //设置模式计数器

enum
{
	AUTO_MODE = 0,
	MANUAL_MODE,
	SETTINGS_MODE

}MODE_PAGES;

/**
  * @brief  自动模式菜单第一页(固定信息)
  */
void OLED_autoPage1(void)
{
	//显示“环境温度:”
	OLED_ShowChinese(0,0,13,16,1); 	//环
	OLED_ShowChinese(16,0,14,16,1);	//境
	OLED_ShowChinese(32,0,0,16,1);	//温
	OLED_ShowChinese(48,0,2,16,1);	//度
	OLED_ShowChar(64,0,':',16,1);

	//显示“环境湿度:”
	OLED_ShowChinese(0,16,13,16,1);	//环
	OLED_ShowChinese(16,16,14,16,1);//境
	OLED_ShowChinese(32,16,1,16,1);	//湿
	OLED_ShowChinese(48,16,2,16,1);	//度
	OLED_ShowChar(64,16,':',16,1);

	//显示“PM2.5浓度:”
	OLED_ShowString(0,32,"PM25",16,1);
	OLED_ShowChinese(32,32,12,16,1);	//浓
	OLED_ShowChinese(48,32,2,16,1);	//度
	OLED_ShowChar(64,32,':',16,1);

	//显示“烟雾浓度:”
	OLED_ShowChinese(0,48,10,16,1); //烟
	OLED_ShowChinese(16,48,11,16,1);//雾
	OLED_ShowChinese(32,48,12,16,1);//浓
	OLED_ShowChinese(48,48,2,16,1);//度
	OLED_ShowChar(64,48,':',16,1);

	OLED_Refresh();
}

/**
  * @brief  自动模式菜单第二页(光照+粉尘)
  */
void OLED_autoPage2(void)
{
	//显示“光照强度:”
	OLED_ShowChinese(0,0,3,16,1); //光
	OLED_ShowChinese(16,0,4,16,1);//照
	OLED_ShowChinese(32,0,5,16,1);//强
	OLED_ShowChinese(48,0,2,16,1);//度
	OLED_ShowChar(64,0,':',16,1);

	//显示“DUST浓度:”(粉尘)
	OLED_ShowString(0,16,"DUST",16,1);
	OLED_ShowChinese(32,16,12,16,1);//浓
	OLED_ShowChinese(48,16,2,16,1);	//度
	OLED_ShowChar(64,16,':',16,1);

	OLED_Refresh();
}

void SensorDataDisplay1(void)		//传感器数据显示第一页
{
	if(sensorData.dhtErr)
	{
		//读取失败: 显示E+错误码, 与0区分开
		//先清掉上一次显示的数字, 否则会残留成"E51"这种假象
		OLED_ShowChar(98,0,' ',16,1);
		OLED_ShowChar(98,16,' ',16,1);
		OLED_ShowString(90,0,"E",16,1);
		OLED_ShowNum(106,0,DHT11_ErrCode,1,16,1);
		OLED_ShowString(90,16,"E",16,1);
		OLED_ShowNum(106,16,DHT11_ErrCode,1,16,1);
	}
	else
	{
		OLED_ShowNum(90,0,sensorData.temp,2,16,1);
		OLED_ShowNum(90,16,sensorData.humi,2,16,1);
	}
	OLED_ShowNum(90,32,sensorData.pm25,4,16,1);
	OLED_ShowNum(90,48,sensorData.Smoge,4,16,1);
}


void SensorDataDisplay2(void)		//传感器数据显示第二页
{
	//显示光照数据
	OLED_ShowNum(90,0,sensorData.lux,4,16,1);
	//显示粉尘数据
	OLED_ShowNum(90,16,sensorData.pm25,4,16,1);
	//第3行: 粉尘探头积尘提示 / 传感器异常
	if(sensorData.dustWarn)
		OLED_ShowString(0,32,"CLEAN DUST!",16,1);
	else if(g_sensorFault)
		OLED_ShowString(0,32,"SENSOR ERR",16,1);
	else
		OLED_ShowString(0,32,"            ",16,1);

	//显示粉尘探头输出电压(毫伏), 用于零点标定
	OLED_ShowString(0,48,"V:",12,1);
	OLED_ShowNum(12,48,sensorData.dustVol,4,12,1);
	OLED_ShowString(36,48,"mV",12,1);
	//联网状态(第4行右侧): ESP 60 秒没有数据 => 未连接
	OLED_ShowString(88,48, (u8 *)(Gizwits_NetOnline() ? "NET:OK" : "NET:NO"), 12, 1);
}

/**
  * @brief  诊断页(自动模式第3页): 显示机智云串口收发计数
  *         RX=ESP发给MCU的字节数, PK=解析出的完整包数, 03=下发包数,
  *         CT=解析出的控制命令数, CMD=最近包命令字, F1/B=最近0x03包头和载荷
  */
void OLED_dbgPage(void)
{
	OLED_ShowString(0,0,"RX:",12,1);
	OLED_ShowNum(20,0,g_espRxCount,6,12,1);
	OLED_ShowString(60,0,"PK:",12,1);
	OLED_ShowNum(80,0,g_pktAll,6,12,1);

	OLED_ShowString(0,16,"03:",12,1);
	OLED_ShowNum(20,16,g_cnt03,5,12,1);
	OLED_ShowString(56,16,"CT:",12,1);
	OLED_ShowNum(76,16,g_issuedCount,5,12,1);

	OLED_ShowString(0,32,"FL:",12,1);
	OLED_ShowNum(18,32,g_dbgCtrlFlags,3,12,1);
	OLED_ShowString(42,32,"V:",12,1);
	OLED_ShowNum(54,32,g_dbgCtrlVals,3,12,1);
	OLED_ShowString(78,32,"L:",12,1);
	OLED_ShowNum(90,32,g_dbgCtrlLen,2,12,1);

	OLED_ShowString(0,48,"MO:",12,1);
	OLED_ShowNum(18,48,currentDataPoint.valuecontrol_mode,1,12,1);
	OLED_ShowString(30,48,"MD:",12,1);
	OLED_ShowNum(48,48,(uint8_t)mode,1,12,1);
	OLED_ShowString(60,48,"L:",12,1);
	OLED_ShowNum(72,48,driveData.LED_Flag,1,12,1);
	OLED_ShowString(84,48,"F:",12,1);
	OLED_ShowNum(96,48,driveData.Fan_Flag,1,12,1);
	OLED_ShowString(108,48,"J:",12,1);
	OLED_ShowNum(120,48,driveData.Humi_Flag,1,12,1);
}

/**
  * @brief  手动模式设置界面1: RGB灯/风扇/加湿器
  */
void OLED_manualPage1(void)
{
	//显示“RGB灯”
	OLED_ShowString(16,0,"RGB",16,1);
	OLED_ShowChinese(48,0,28,16,1);//灯
	OLED_ShowChar(64,0,':',16,1);

	//显示“风扇”
	OLED_ShowChinese(16,16,33,16,1);//风
	OLED_ShowChinese(32,16,34,16,1);//扇
	OLED_ShowChar(64,16,':',16,1);

	//显示“加湿器”
	OLED_ShowChinese(16,32,35,16,1);//加
	OLED_ShowChinese(32,32,36,16,1);//湿
	OLED_ShowChinese(48,32,37,16,1);//器
	OLED_ShowChar(64,32,':',16,1);
}

/**
  * @brief  手动模式设置开/闭状态显示
  */
void ManualSettingsDisplay1(void)
{
	if(driveData.LED_Flag)
	{
		OLED_ShowChinese(96,0,40,16,1); 	//开
	}
	else
	{
		OLED_ShowChinese(96,0,42,16,1); 	//关
	}

	if(driveData.Fan_Flag)
	{
		OLED_ShowChinese(96,16,40,16,1); 	//开
	}
	else
	{
		OLED_ShowChinese(96,16,42,16,1); 	//关
	}

	if(driveData.Humi_Flag)
	{
		OLED_ShowChinese(96,32,40,16,1); 	//开
	}
	else
	{
		OLED_ShowChinese(96,32,42,16,1); 	//关
	}

	/* ShowChinese 只写显存不会刷新屏幕, 这里必须刷一次,
	   否则开关状态要等下一次其它刷新才更新(表现为OLED状态滞后/显示相反) */
	OLED_Refresh();
}

/**
  * @brief  系统阈值设置界面1: 温度/湿度/PM25/烟雾
  */
void OLED_settingsPage1(void)
{
	OLED_ShowChinese(16,0,0,16,1);	//温
	OLED_ShowChinese(32,0,2,16,1);	//度
	OLED_ShowChinese(48,0,26,16,1);	//阈
	OLED_ShowChinese(64,0,27,16,1);	//值
	OLED_ShowChar(80,0,':',16,1);

	OLED_ShowChinese(16,16,36,16,1);	//湿(原“湿度阈值”)
	OLED_ShowChinese(32,16,2,16,1);	//度
	OLED_ShowChinese(48,16,26,16,1);	//阈
	OLED_ShowChinese(64,16,27,16,1);	//值
	OLED_ShowChar(80,16,':',16,1);

	OLED_ShowString(16,32,"PM25",16,1);
	OLED_ShowChinese(48,32,26,16,1);	//阈
	OLED_ShowChinese(64,32,27,16,1);	//值
	OLED_ShowChar(80,32,':',16,1);

	OLED_ShowChinese(16,48,10,16,1);	//烟
	OLED_ShowChinese(32,48,11,16,1);	//雾
	OLED_ShowChinese(48,48,26,16,1);	//阈
	OLED_ShowChinese(64,48,27,16,1);	//值
	OLED_ShowChar(80,48,':',16,1);
}

/**
  * @brief  系统阈值设置界面2: 光照阈值/粉尘阈值
  */
void OLED_settingsPage2(void)
{
	//显示“光照阈值”
	OLED_ShowChinese(16,0,3,16,1);	//光
	OLED_ShowChinese(32,0,4,16,1);	//照
	OLED_ShowChinese(48,0,26,16,1);	//阈
	OLED_ShowChinese(64,0,27,16,1);	//值
	OLED_ShowChar(80,0,':',16,1);

	//显示“DUST阈值”(粉尘)
	OLED_ShowString(16,16,"DUST",16,1);
	OLED_ShowChinese(48,16,26,16,1);//阈
	OLED_ShowChinese(64,16,27,16,1);//值
	OLED_ShowChar(80,16,':',16,1);
}

void SettingsThresholdDisplay1(void)
{
	OLED_ShowNum(90,0, Sensorthreshold.tempValue, 2,16,1);
	OLED_ShowNum(90, 16, Sensorthreshold.humiValue, 2,16,1);
	OLED_ShowNum(90, 32, Sensorthreshold.Pm25Value, 3,16,1);
	OLED_ShowNum(90, 48, Sensorthreshold.SmogeValue, 3,16,1);
}

void SettingsThresholdDisplay2(void)
{
	//显示光照阈值数值
	OLED_ShowNum(90,0, Sensorthreshold.luxValue, 4,16,1);
	//显示粉尘阈值数值
	OLED_ShowNum(90,16, Sensorthreshold.Pm25Value, 3,16,1);
}

/**
  * @brief  自动模式下翻页KEY2的处理
  */
uint8_t SetAuto(void)
{
	if(KeyNum == KEY_2)
	{
		KeyNum = 0;
		count_a++;
		if (count_a > 3)		//第3页是诊断页
		{
			count_a = 1;
		}
		OLED_Clear();
	}
	return count_a;
}

/**
  * @brief  手动模式下翻页KEY2的处理
  */
uint8_t SetManual(void)
{
	if(KeyNum == KEY_2)
	{
		KeyNum = 0;
		count_m++;
		if (count_m > 3)  		//一共可以控制的设备数量
		{
			count_m = 1;
		}
	}
	return count_m;
}
/**
  * @brief  阈值项翻页KEY2的处理(5项: 温度/湿度/PM25/烟雾/光照)
  */
uint8_t SetSelection(void)
{
	if(KeyNum == KEY_2)
	{
		KeyNum = 0;
		count_s++;
	}
	else if (count_s > 5)
	{
		OLED_Clear();
		count_s = 1;
	}
	return count_s;
}

/**
  * @brief  手动模式选项选择符
  */
void OLED_manualOption(uint8_t num)
{
	switch(num)
	{
		case 1:
			OLED_ShowChar(0, 0,'>',16,1);
			OLED_ShowChar(0,16,' ',16,1);
			OLED_ShowChar(0,32,' ',16,1);
			break;
		case 2:
			OLED_ShowChar(0, 0,' ',16,1);
			OLED_ShowChar(0,16,'>',16,1);
			OLED_ShowChar(0,32,' ',16,1);
			break;
		case 3:
			OLED_ShowChar(0, 0,' ',16,1);
			OLED_ShowChar(0,16,' ',16,1);
			OLED_ShowChar(0,32,'>',16,1);
			break;
		default: break;
	}
}

/**
  * @brief  阈值设置项选择符(2页)
  */
void OLED_settingsOption(uint8_t num)
{
	switch(num)
	{
		case 1:
			OLED_ShowChar(0, 0,'>',16,1);
			OLED_ShowChar(0,16,' ',16,1);
			OLED_ShowChar(0,32,' ',16,1);
			OLED_ShowChar(0,48,' ',16,1);
			break;
		case 2:
			OLED_ShowChar(0, 0,' ',16,1);
			OLED_ShowChar(0,16,'>',16,1);
			OLED_ShowChar(0,32,' ',16,1);
			OLED_ShowChar(0,48,' ',16,1);
			break;
		case 3:
			OLED_ShowChar(0, 0,' ',16,1);
			OLED_ShowChar(0,16,' ',16,1);
			OLED_ShowChar(0,32,'>',16,1);
			OLED_ShowChar(0,48,' ',16,1);
			break;
		case 4:
			OLED_ShowChar(0, 0,' ',16,1);
			OLED_ShowChar(0,16,' ',16,1);
			OLED_ShowChar(0,32,' ',16,1);
			OLED_ShowChar(0,48,'>',16,1);
			break;
		case 5:	//第二页第一项: 光照阈值
			OLED_ShowChar(0, 0,'>',16,1);
			OLED_ShowChar(0,16,' ',16,1);
			break;
		default: break;
	}
}

/**
  * @brief  自动模式控制函数(面粉厂逻辑)
  *         温度超阈值      -> 风扇降温
  *         烟雾超阈值      -> 风扇排风 + 蜂鸣器报警
  *         粉尘超阈值      -> 风扇通风排尘 + 蜂鸣器报警
  *         湿度超阈值      -> 风扇通风降湿
  *         湿度低于阈值    -> 加湿器加湿
  *         光照低于阈值    -> RGB灯自动开照明
  */
void AutoControl(void)
{
	/* 滞环状态: 数值在阈值附近抖动时不会每秒来回切换 */
	static uint8_t smokeAlarm = 0;	//1=烟雾报警中
	static uint8_t dustAlarm  = 0;	//1=粉尘报警中
	static uint8_t tempState  = 0;	//1=温度偏高需要排风
	static uint8_t humiHigh   = 0;	//1=湿度偏高需要除湿
	static uint8_t humiLow    = 0;	//1=湿度偏低需要加湿(带回差, 防止阈值附近来回开关)
	static uint8_t luxDark    = 0;	//1=光照不足需要开照明

	/* 优先级1: 烟雾/粉尘超标 -> 排风 + 蜂鸣器
	   烟雾超标: 间断鸣叫, 回落到 阈值-10 才解除
	   粉尘超标: 连续鸣叫, 回落到 阈值-15 才解除 */
	if(sensorData.Smoge > Sensorthreshold.SmogeValue)
		smokeAlarm = 1;
	else if(sensorData.Smoge + 10 < Sensorthreshold.SmogeValue)
		smokeAlarm = 0;

	if(sensorData.pm25 > Sensorthreshold.Pm25Value)
		dustAlarm = 1;
	else if(sensorData.pm25 + 15 < Sensorthreshold.Pm25Value)
		dustAlarm = 0;

	/* 优先级2: 温度高于阈值 -> 排风降温 (回差1度) */
	if(sensorData.temp > Sensorthreshold.tempValue)
		tempState = 1;
	else if(sensorData.temp + 1 < Sensorthreshold.tempValue)
		tempState = 0;

	/* 优先级3: 湿度高于阈值 -> 排风除湿 (回差2%) */
	if(sensorData.humi > Sensorthreshold.humiValue + 2)
		humiHigh = 1;
	else if(sensorData.humi + 2 < Sensorthreshold.humiValue)
		humiHigh = 0;

	/* 加湿需求: 低于 阈值-1 开始加湿, 一直加到 阈值 才停 (回差1%, 防止阈值附近来回跳) */
	if(0 == sensorData.humi)
		humiLow = 0;				/* DHT11读取失败, 不加湿 */
	else if(sensorData.humi + 1 < Sensorthreshold.humiValue)
		humiLow = 1;
	else if(sensorData.humi >= Sensorthreshold.humiValue)
		humiLow = 0;

	/* 每轮先清零, 再按优先级置位 */
	driveData.Fan_Flag  = 0;
	driveData.Humi_Flag = 0;
	driveData.Beep_Flag = 0;

	if(smokeAlarm || dustAlarm)
	{
		driveData.Fan_Flag  = 1;
		driveData.Beep_Flag = 1;
		if(smokeAlarm) g_beepMode = 2;	//烟雾: 间断鸣叫
		else           g_beepMode = 1;	//粉尘: 连续鸣叫
	}
	else
	{
		g_beepMode = 0;
	}
	if(tempState || humiHigh)
		driveData.Fan_Flag = 1;

	/* 优先级4: 湿度偏低 -> 加湿; 报警或排风时不加湿(避免边吹边加) */
	if((1 == humiLow)
	   && (0 == smokeAlarm) && (0 == dustAlarm) && (0 == tempState) && (0 == humiHigh))
	{
		driveData.Humi_Flag = 1;
	}

	/* 粉尘超标 -> 加湿器喷水雾降尘(与风扇同时工作) */
	if(dustAlarm)
	{
		driveData.Humi_Flag = 1;
	}

	/* 优先级5: 光照低于阈值 -> 开 RGB 灯照明
	   光照值已换算成"越大越亮", 低于阈值视为环境偏暗;
	   回升到 阈值+200 才关灯, 避免在阈值附近反复开关 */
	if(sensorData.lux < Sensorthreshold.luxValue)
		luxDark = 1;
	else if(sensorData.lux > Sensorthreshold.luxValue + 200)
		luxDark = 0;

	driveData.LED_Flag = luxDark ? 1 : 0;
}

/**
  * @brief  手动模式控制函数: KEY3开 KEY4关
  */
void ManualControl(uint8_t num)
{
	switch(num)
	{
		case 1:	//RGB灯开关
			if(KeyNum == KEY_3)
				driveData.LED_Flag = 1;
			if(KeyNum == KEY_4)
				driveData.LED_Flag = 0;
			break;
		case 2:	//风扇开关
			if(KeyNum == KEY_3)
				driveData.Fan_Flag = 1;
			if(KeyNum == KEY_4)
				driveData.Fan_Flag = 0;
			break;
		case 3:	//加湿器开关
			if(KeyNum == KEY_3)
				driveData.Humi_Flag = 1;
			if(KeyNum == KEY_4)
				driveData.Humi_Flag = 0;
			break;
		default: break;
	}
}

/**
  * @brief  控制函数: 根据标志位驱动执行器
  */
void Control_Manager(void)
{
	if(driveData.LED_Flag)//RGB灯控制
	{
		LED_On();
	}
	else
	{
		LED_Off();
	}

	if(driveData.Fan_Flag)//风扇控制
	{
		FAN_ON;
	}
	else
	{
		FAN_OFF;
	}

	if(driveData.Humi_Flag)//加湿器控制
	{
		HUMI_ON;
	}
	else
	{
		HUMI_OFF;
	}
	if(driveData.Beep_Flag)//蜂鸣器控制
	{
		if(2 == g_beepMode)	/* 烟雾报警: 间断鸣叫, 响 0.5s 停 0.5s */
		{
			if((g_msTick % 1000) < 500) BEEP_On();
			else                        BEEP_Off();
		}
		else                /* 粉尘报警: 连续鸣叫 */
		{
			BEEP_On();
		}
	}
	else
	{
		BEEP_Off();
	}
}

/**
  * @brief  阈值设置函数
  */
void ThresholdSettings(uint8_t num)
{
	switch (num)
	{
		case 1:	//温度阈值
			if (KeyNum == KEY_3)
			{
				KeyNum = 0;
				Sensorthreshold.tempValue += 1;
				if (Sensorthreshold.tempValue > 40)
				{
					Sensorthreshold.tempValue = 40;
				}
			}
			else if (KeyNum == KEY_4)
			{
				KeyNum = 0;
				Sensorthreshold.tempValue -= 1;
				if (Sensorthreshold.tempValue < 20)
				{
					Sensorthreshold.tempValue = 20;
				}
			}
			break;

		case 2:	//湿度阈值
			if (KeyNum == KEY_3)
			{
				KeyNum = 0;
				Sensorthreshold.humiValue += 1;
				if (Sensorthreshold.humiValue > 90)
				{
					Sensorthreshold.humiValue = 90;
				}
			}
			else if (KeyNum == KEY_4)
			{
				KeyNum = 0;
				Sensorthreshold.humiValue -= 1;
				if (Sensorthreshold.humiValue < 5)
				{
					Sensorthreshold.humiValue = 5;
				}
			}
			break;
		case 3:	//PM25(粉尘)阈值
			if (KeyNum == KEY_3)
			{
				KeyNum = 0;
				Sensorthreshold.Pm25Value += 10;
				if (Sensorthreshold.Pm25Value > 150)
				{
					Sensorthreshold.Pm25Value = 150;
				}
			}
			else if (KeyNum == KEY_4)
			{
				KeyNum = 0;
				Sensorthreshold.Pm25Value -= 10;
				if (Sensorthreshold.Pm25Value < 35)
				{
					Sensorthreshold.Pm25Value = 35;
				}
			}
			break;
		case 4:	//烟雾阈值
			if (KeyNum == KEY_3)
			{
				KeyNum = 0;
				Sensorthreshold.SmogeValue += 10;
				if (Sensorthreshold.SmogeValue > 300)
				{
					Sensorthreshold.SmogeValue = 300;
				}
			}
			else if (KeyNum == KEY_4)
			{
				KeyNum = 0;
				Sensorthreshold.SmogeValue -= 10;
				if (Sensorthreshold.SmogeValue < 10)
				{
					Sensorthreshold.SmogeValue = 10;
				}
			}
			break;
		case 5:	//光照阈值
			if (KeyNum == KEY_3)
			{
				KeyNum = 0;
				Sensorthreshold.luxValue += 50;
				if (Sensorthreshold.luxValue > 4000)
				{
					Sensorthreshold.luxValue = 4000;
				}
			}
			else if (KeyNum == KEY_4)
			{
				KeyNum = 0;
				Sensorthreshold.luxValue -= 50;
				if (Sensorthreshold.luxValue < 200)
				{
					Sensorthreshold.luxValue = 200;
				}
			}
			break;
		default: break;
	}
}

/**
  * @brief  机智云配网按键扫描: KEY3软AP配网 KEY4一键配网
  */
void ScanGizwitsMode(void)
{
	uint16_t t = 0;

	//上电提示: 5秒内按KEY3=热点配网, 按KEY4=一键配网
	OLED_ShowString(0,0,"KEY3:SoftAP",16,1);
	OLED_ShowString(0,32,"KEY4:AirLink",16,1);
	OLED_Refresh();

	while(t < 5000)		//上电后5秒内按KEY3=热点配网, 按KEY4=一键配网
	{
		if(!KEY3)
		{
			delay_ms(20);
			if(!KEY3)
			{
				//显示“软AP配网”
			    OLED_ShowChinese(32,16,44,16,1); 	//热
			    OLED_ShowChinese(48,16,45,16,1);	//点
			    OLED_ShowChinese(64,16,48,16,1);	//配
			    OLED_ShowChinese(80,16,49,16,1);  //网
				gizwitsSetMode(WIFI_SOFTAP_MODE);
				OLED_Refresh();
				delay_ms(2500);		//提示停留2.5秒, 方便看清
				return;
			}
		}
		else if(!KEY4)
		{
			delay_ms(20);
			if(!KEY4)
			{
				//显示“一键配网”
			    OLED_ShowChinese(32,16,46,16,1);	//一
			    OLED_ShowChinese(48,16,47,16,1);	//键
			    OLED_ShowChinese(64,16,48,16,1);	//配
			    OLED_ShowChinese(80,16,49,16,1);  //网
				gizwitsSetMode(WIFI_AIRLINK_MODE);
				OLED_Refresh();
				delay_ms(2500);		//提示停留2.5秒, 方便看清
				return;
			}
		}
		delay_ms(20);
		t += 20;
	}
}

/* ===================== 机智云上报（GAgent 方案）===================== */
void Gizwits_Poll(void)
{
	userHandle();                                    // 把传感器/执行器状态同步到数据点
	gizwitsHandle((dataPoint_t *)&currentDataPoint);  // 协议栈收发（云端下发命令在此处理）
}

/**
  * @brief  联网状态: ESP 超过 60 秒没给 MCU 发任何数据, 认为没连上云端
  */
uint8_t Gizwits_NetOnline(void)
{
	return (g_lastRxTick != 0) && ((g_msTick - g_lastRxTick) < 60000UL);
}

/**
  * @brief  传感器异常判断: 只判"物理上不可能/明显断线"的情况, 避免误报
  */
static void SensorFaultCheck(void)
{
	uint8_t bad = 0;

	if(sensorData.dhtErr) bad = 1;			//温湿度连续读取失败
	if(sensorData.Smoge >= 990) bad = 1;	//烟雾传感器饱和

	/* 粉尘探头输出长期接近 0: 多半是没插好或内部 LED 损坏 */
	if(sensorData.dustVol < 100)
	{
		if(0 == g_dustLowTick) g_dustLowTick = g_msTick;
		else if((g_msTick - g_dustLowTick) > 300000UL) bad = 1;
	}
	else
	{
		g_dustLowTick = 0;
	}
	g_sensorFault = bad;
}


void IWDG_Config(void)
{
    IWDG_WriteAccessCmd(IWDG_WriteAccess_Enable);
    IWDG_SetPrescaler(IWDG_Prescaler_64);   // 40 kHz / 64 = 625 Hz
    IWDG_SetReload(1875);                   // 1875 / 625 = 3 秒超时(主循环正常时远小于此值)
    IWDG_Enable();
}

/**
  * @brief  flash阈值读取函数(5项: 温度/湿度/PM25/烟雾/光照)
  */
void FLASH_ReadThreshold()
{
	u8 retry;
	for(retry = 0; retry < 3; retry++)
	{
		Sensorthreshold.tempValue	= FLASH_R(FLASH_START_ADDR);
		Sensorthreshold.humiValue	= FLASH_R(FLASH_START_ADDR+2);
		Sensorthreshold.Pm25Value	= FLASH_R(FLASH_START_ADDR+4);
		Sensorthreshold.SmogeValue	= FLASH_R(FLASH_START_ADDR+6);
		Sensorthreshold.luxValue	= FLASH_R(FLASH_START_ADDR+8);
		/* 旧固件的默认光照阈值(2000/500)统一升级为 1000 */
		if((2000 == Sensorthreshold.luxValue) || (500 == Sensorthreshold.luxValue))
		{
			Sensorthreshold.luxValue = 1000;
			FLASH_W(FLASH_START_ADDR, Sensorthreshold.tempValue, Sensorthreshold.humiValue,
			        Sensorthreshold.Pm25Value, Sensorthreshold.SmogeValue, 1000);
		}
		if(Sensorthreshold.tempValue <= 50 && Sensorthreshold.humiValue <= 90 &&
		   Sensorthreshold.Pm25Value <= 150 && Sensorthreshold.SmogeValue <= 300 &&
		   Sensorthreshold.luxValue <= 4000)
		{
			return;	//阈值合法
		}
		FLASH_W(FLASH_START_ADDR,28,60,75,80,1000);	//写入默认阈值(粉尘默认75ug/m3, 烟雾默认80ppm, 光照默认1000)
	}
	//flash不可用时直接使用默认值，保证系统能跑
	Sensorthreshold.tempValue = 28;
	Sensorthreshold.humiValue = 60;
	Sensorthreshold.Pm25Value = 75;
	Sensorthreshold.SmogeValue = 80;
	Sensorthreshold.luxValue = 1000;
}

int main(void)
{
	u8 dhtRes, pdLevel, puLevel;
	GPIO_InitTypeDef gpioProbe;
	/* ---- 显示刷新控制: 只在页面/数据/光标变化时重绘, 防止屏幕一直闪 ---- */
	uint8_t uiPage = 0xFF, uiCurOld = 0xFF, uiPg = 0, uiCur = 0;
	uint8_t uiL = 0xFF, uiF = 0xFF, uiJ = 0xFF;
	uint8_t uiFault = 0xFF, uiNet = 0xFF;
	uint32_t uiDbgTick = 0;
	int uiLastMode = -1;
	int32_t uiT = -1, uiH = -1, uiP = -1, uiS = -1, uiLx = -1;

  SystemInit();//配置系统时钟为72M
	delay_init(72);
	ADCx_Init();//ADC初始化
	LED_Init();//RGB灯初始化
	Key_Init();//按键初始化
	Humi_Init();//加湿器初始化(原除湿器接口PB3)
	FAN_Init();//风扇初始化
	OLED_Init();//OLED初始化

	//上电自检: 显示固件版本号, 用于确认烧录进去的是最新程序
	OLED_ShowString(0,0,"VER9",12,1);
	OLED_ShowString(16,28,"OLED OK",16,1);
	OLED_Refresh();
	delay_ms(800);
	OLED_Clear();

	//DHT11自检 + PA0电学探测(成功失败都探测, 便于定位接线问题)
	dhtRes = DHT11_Init();

	//电学探测: PA0先内部下拉读一次, 再内部上拉读一次
	//PD=0 PU=1 悬空(线没接/断线/模块没供电); PD=1 有外部上拉(模块已供电); PU=0 线被拉低(接反或短路)
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
	gpioProbe.GPIO_Pin   = GPIO_Pin_0;
	gpioProbe.GPIO_Speed = GPIO_Speed_50MHz;
	gpioProbe.GPIO_Mode  = GPIO_Mode_IPD;
	GPIO_Init(GPIOA, &gpioProbe);
	delay_ms(5);
	pdLevel = GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_0);
	gpioProbe.GPIO_Mode  = GPIO_Mode_IPU;
	GPIO_Init(GPIOA, &gpioProbe);
	delay_ms(5);
	puLevel = GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_0);

	if(dhtRes == 0)
		OLED_ShowString(0,28,"DHT11 OK",12,1);
	else
		OLED_ShowString(0,28,"DHT11 ERR",12,1);

	OLED_ShowString(0,44,"PD",12,1);
	OLED_ShowNum(20,44,pdLevel,1,12,1);
	OLED_ShowString(52,44,"PU",12,1);
	OLED_ShowNum(72,44,puLevel,1,12,1);
	OLED_Refresh();
	delay_ms(3000);
	delay_ms(300);

	OLED_Clear();//OLED清屏
	MQ2_Init();//烟雾传感器初始化
	PM25_Init();//PM2.5初始化
	BEEP_Init();//蜂鸣器初始化
	FLASH_ReadThreshold();

	TIM2_Init(72-1,1000-1);
	USART1_Config();//调试串口初始化
	USART2_Config();//串口2初始化(ESP8266)
	TIM3_Int_Init(1000-1,72-1);		//定时1ms中断
	printf("Start \n");
	OLED_Clear();

	userInit();
	gizwitsInit();   // 机智云协议栈初始化(PRODUCT_KEY / PRODUCT_SECRET 已填好)
	//配网方式由按键选择: 开机后按KEY3=软AP配网, 按KEY4=一键配网
	delay_ms(200);
	ScanGizwitsMode(); // 按键选择配网方式: 上电时按住KEY3=热点配网, 按住KEY4=一键配网
  delay_ms(500);
	OLED_Clear();

	IWDG_Config();	//独立看门狗: 3 秒内没喂狗就自动复位(程序跑飞/死循环时自动恢复)

  while (1)
  {
		IWDG_ReloadCounter();	//喂狗: 主循环正常运行就刷新看门狗
		SensorScan();	//读取传感器数据
		SensorFaultCheck();	//传感器异常判断(粉尘无输出/烟雾饱和等)
		Gizwits_Poll();	//机智云: 上报传感器数据 + 处理云端下发命令

		/* 云端切换自动/手动后, 页面已清屏, 这里强制重绘一次, 否则会一直黑屏 */
		if(mode != uiLastMode)
		{
			uiLastMode = mode;
			uiPage = 0xFF;
		}

		switch(mode)//模式选择
		{
			case AUTO_MODE://自动模式
				driveData.Mode_Flag=control_mode_VALUE0;
				uiPg = (uint8_t)(SetAuto() - 1);	//1/2/3页 -> 0/1/2
				/* 只在页面或数值变化时重绘, 避免屏幕一直闪; 诊断页每 0.5 秒刷新 */
				if(uiPg != uiPage || sensorData.temp != uiT || sensorData.humi != uiH ||
				   sensorData.pm25 != uiP || sensorData.Smoge != uiS || sensorData.lux != uiLx ||
				   uiFault != g_sensorFault || uiNet != Gizwits_NetOnline() ||
				   (2 == uiPg && (g_msTick / 500) != uiDbgTick))
				{
					if(uiPg != uiPage)
					{
						OLED_Clear();	//换页先清屏, 防止上一页的字符残留
					}
					uiPage = uiPg; uiT = sensorData.temp; uiH = sensorData.humi;
					uiP = sensorData.pm25; uiS = sensorData.Smoge; uiLx = sensorData.lux;
					uiFault = g_sensorFault; uiNet = Gizwits_NetOnline();
					if(0 == uiPg)
					{
						OLED_autoPage1();	//显示页面1固定信息
						SensorDataDisplay1();	//显示传感器1数据
					}
					else if(1 == uiPg)
					{
						OLED_autoPage2();
						SensorDataDisplay2();
					}
					else
					{
						uiDbgTick = g_msTick / 500;
						OLED_dbgPage();		//诊断页: 机智云串口收发计数
					}
				}
				AutoControl();//自动模式控制

				/*按键1短按时切换模式*/
				if (KeyNum == KEY_1)   //系统模式mode  0自动  1手动  2设置
				{
					KeyNum = 0;//清空按键值
					mode = MANUAL_MODE;//切换到手动模式
					count_m = 1;//手动模式下按键计数器初值
					OLED_Clear();//清屏
				}

				if (KeyNum == KEY_Long1)//按键1长按时
				{
					KeyNum = 0;//清空按键值
					mode = SETTINGS_MODE;//切换到阈值设置模式
					count_s = 1;//阈值切换模式下按键计数器初值
					OLED_Clear();//清屏
				}

				Control_Manager();//控制函数执行相应的执行器

				break;

			case MANUAL_MODE://手动模式
				driveData.Mode_Flag=control_mode_VALUE1;
				uiCur = SetManual();
				ManualControl(uiCur);//手动模式控制(每轮都要执行)
				/* 只在光标/按键/开关状态变化时重绘 */
				if(uiPage != 2 || uiCur != uiCurOld || KeyNum != 0 ||
				   driveData.LED_Flag != uiL || driveData.Fan_Flag != uiF || driveData.Humi_Flag != uiJ)
				{
					uiPage = 2; uiCurOld = uiCur;
					uiL = driveData.LED_Flag; uiF = driveData.Fan_Flag; uiJ = driveData.Humi_Flag;
					OLED_manualOption(uiCur);//显示手动模式选项选择符
					OLED_manualPage1();//显示手动模式设置界面
					ManualSettingsDisplay1();//显示手动模式设置开闭状态
				}

				if (KeyNum == KEY_1)   //系统模式mode  1手动  0自动
				{
					KeyNum = 0;
					mode = AUTO_MODE;//切换到自动模式
					count_a = 1;//自动模式下按键计数器初值
					OLED_Clear();//清屏
				}
				Control_Manager();//控制函数执行相应的执行器

				break;

			case SETTINGS_MODE://阈值设置模式
				uiCur = SetSelection();
				ThresholdSettings(uiCur);	//实现阈值调节功能
				uiPg = (count_s <= 4) ? 3 : 4;
				/* 只在页面/光标/按键变化时重绘 */
				if(uiPg != uiPage || uiCur != uiCurOld || KeyNum != 0)
				{
					uiPage = uiPg; uiCurOld = uiCur;
					OLED_settingsOption(uiCur);	//实现阈值项页面选择符
					if(3 == uiPg)
					{
						OLED_settingsPage1();	//显示阈值设置界面1固定信息
						SettingsThresholdDisplay1();	//显示传感器阈值1数据
					}
					else
					{
						OLED_settingsPage2();
						SettingsThresholdDisplay2();
					}
				}

				//判断是否退出阈值设置界面
				if (KeyNum == KEY_1)
				{
					KeyNum = 0;
					mode = AUTO_MODE;	//跳转到主界面
					count_a = 1;//自动模式下按键计数器初值
					OLED_Clear();	//清屏
					//存储修改的传感器阈值到flash中
					FLASH_W(FLASH_START_ADDR, Sensorthreshold.tempValue, Sensorthreshold.humiValue,
					Sensorthreshold.Pm25Value, Sensorthreshold.SmogeValue, Sensorthreshold.luxValue);
				}

				break;
			default: break;
		}

		/* 每轮结束清空按键事件, 防止没被本页处理的事件残留导致页面自己乱跳 */
		KeyNum = 0;
  }
}

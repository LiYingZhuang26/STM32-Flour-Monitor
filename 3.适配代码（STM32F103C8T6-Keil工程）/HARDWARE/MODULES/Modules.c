#include "Modules.h"
#include "adcx.h"

extern volatile u32 g_msTick;	//1ms婊寸瓟(TIM2涓柇绱姞)

/**
  * @brief  light sensor init: AO=PA2(ADC ch2), DO=PB5(input pull-up)
  */
static void Light_Init(void)
{
	GPIO_InitTypeDef GPIO_InitStructure;

	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

	// AO analog input
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AIN;
	GPIO_Init(GPIOA, &GPIO_InitStructure);

	// DO digital input, pull-up
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_5;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
	GPIO_Init(GPIOB, &GPIO_InitStructure);
}

/**
  * @brief  scan all sensors
  */
void SensorScan(void)
{
	static uint8_t first = 0;
	static uint8_t dhtFirst = 1;
	static u32 dhtLastTick = 0;
	static u8 dhtFailCnt = 0;	//DHT11杩炵画璇诲彇澶辫触娆℃暟

	if(first == 0)
	{
		Light_Init();
		first = 1;
	}

	//DHT11涓ゆ閫氫俊闂撮殧蹇呴』>=1绉?鎵嬪唽瑕佹眰), 姝ゅ闄愪负2绉? 鍚﹀垯妯″潡涓嶅簲绛?	if(dhtFirst || (g_msTick - dhtLastTick) >= 2000)
	{
		u8 t = 0, h = 0, res;

		dhtFirst = 0;
		dhtLastTick = g_msTick;
		res = DHT11_Read_Data(&t, &h);

		if(res == 0)
		{
			//璇绘垚鍔? 鏇存柊鏁板€? 澶辫触璁℃暟娓呴浂
			dhtFailCnt = 0;
			sensorData.temp = t;
			sensorData.humi = h;
			sensorData.dhtErr = 0;
		}
		else
		{
			//璇诲け璐? 鍋跺彂澶辫触缁х画鏄剧ず涓婁竴娆＄殑鏈夋晥鍊? 杩炵画3娆?绾?绉?閮藉け璐ユ墠鎶ラ敊
			if(dhtFailCnt < 255) dhtFailCnt++;
			if(dhtFailCnt >= 3) sensorData.dhtErr = res;
		}
	}

	sensorData.pm25 = PM25_Get_Density();
	sensorData.dustVol = PM25_Get_MedianVoltage();	/* 显示中值，避免单次采样乱跳 */
	sensorData.dustWarn = PM25_DriftCheck();
	{
		float ppm = MQ2_GetData_PPM();
		/* cloud datapoint max is 999; out-of-range values make Gizwits drop the whole packet */
		if(!(ppm >= 0.0f)) ppm = 0.0f;
		else if(ppm > 999.0f) ppm = 999.0f;
		sensorData.Smoge = (uint16_t)ppm;
	}

	// light sensor: raw ADC 0-4095, smaller value = brighter light
	sensorData.lux = 4095 - ADC_GetValue(ADC_Channel_2, ADC_SampleTime_239Cycles5);
	sensorData.lightDO = GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_5);
}

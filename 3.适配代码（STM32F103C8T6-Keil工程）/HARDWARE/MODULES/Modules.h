#ifndef	__MODULES_H_
#define __MODULES_H_

#include "stm32f10x.h"                  // Device header
#include "dht11.h"
#include "PM25.h"
#include "mq2.h"

typedef struct
{
	uint8_t humi;
	uint8_t temp;
	uint16_t lux;		// light sensor AO raw ADC value (PA2), smaller = brighter
	uint16_t lightDO;	// light sensor DO (PB5), 0 = dark trigger
	uint16_t Smoge;
	uint16_t pm25;
	uint16_t dustVol;	//粉尘探头输出电压(mV)
	uint8_t  dustWarn;	//1=探头积尘，需清洁
	uint8_t  dhtErr;	//1=DHT11读取失败
}SensorModules;

typedef struct
{
	uint8_t humiValue;
	uint8_t tempValue;
	uint16_t luxValue;
	uint16_t SmogeValue;
	uint16_t Pm25Value;
}SensorThresholdValue;

typedef struct
{
	uint8_t LED_Flag;
	uint8_t Fan_Flag;
	uint8_t Humi_Flag;	//加湿器(原除湿器)
	uint8_t Beep_Flag;
	uint8_t Mode_Flag;
}DriveModules;

extern SensorModules sensorData;			// sensor data
extern SensorThresholdValue Sensorthreshold;	// thresholds
extern DriveModules driveData;				// actuator states
void SensorScan(void);

#endif

#ifndef __PM25_H__
#define __PM25_H__

#include "sys.h"

/*---------------- pin / ADC channel ----------------*/
#define PM25_LED_GPIO_CLK_ENABLE             	RCC_APB2Periph_GPIOB	/* PM2.5 LED -> PB10 */
#define PM25_LED_PORT                         GPIOB
#define PM25_LED_PIN                          GPIO_Pin_10
#define PM25_LED 															PBout(10)
#define PM25_AO_ADC_CHANNEL                   ADC_Channel_6	/* PM2.5 AO -> PA6 (ADC ch6) */
#define PM25_AO_DIV_RATIO                     11	/* 驱动板AO分压: AOUT = VO * 1k/(10k+1k) = VO/11 */

/*---------------- calibration & dust protection parameters ----------------
 * PM25_ZERO_MV        : output voltage in clean air, unit mV.
 *                       Measure it with the zero-point procedure, then edit.
 * PM25_UG_PER_MV      : sensitivity, ug/m3 per 1 mV.
 *                       GP2Y1010AU0F typical: 100 ug/m3 per 500 mV -> 0.2
 * PM25_FILTER_N       : median filter sample count (odd number, >= 3)
 * PM25_CLEAN_CYCLE_MS : running time before "please clean" reminder (30 days)
 * PM25_DRIFT_LIMIT_PCT: zero drift limit in percent
 *-----------------------------------------------------------------------*/
#define PM25_ZERO_MV              800		/* 实测零点: 2026-11-28, 洁净空气V≈760~810, 取800 */
#define PM25_UG_PER_MV            0.08f	/* 实测灵敏度: 烧纸≈5865mV(约400ug/m3)、轻烟≈1600mV(约64) → 0.08 */
#define PM25_FILTER_N             31
#define PM25_CLEAN_CYCLE_MS       (30UL * 24UL * 60UL * 60UL * 1000UL)
#define PM25_DRIFT_LIMIT_PCT      20

/*---------------- functions ----------------*/
void     PM25_Init(void);
uint16_t Pm25_Get_Value(uint8_t times);	/* old interface, kept for compatibility */
uint16_t PM25_Get_Voltage(void);			/* one sample, unit mV */
uint16_t PM25_Get_MedianVoltage(void);		/* median of last round, unit mV, for display */
uint16_t PM25_Get_Density(void);			/* median filtered density, unit ug/m3 */
uint16_t PM25_Get_ZeroVoltage(void);		/* baseline voltage recorded at power-on */
uint8_t  PM25_DriftCheck(void);				/* 1 = dust accumulated, needs cleaning */
void     PM25_ResetCleanTimer(void);		/* call after cleaning the probe */

#endif

/*
 * adc.h
 *
 *  Created on: 2025年8月5日
 *      Author: da
 */

#ifndef APP_APP_LIBRARIES_ADC_H_
#define APP_APP_LIBRARIES_ADC_H_

#include "DSP2833x_Device.h"
#include "DSP2833x_Examples.h"

#define ADC_MODCLK 3

#define IIR_ALPHA 0.001f           // 平滑系数，越小越平滑，响应越慢，IIR_ALPHA = (2*pi*f_cutoff)/f_sampling

typedef struct
{
    float   CH1;
    float   CH2;
    float   CH3;
    float   CH4;
} AdcFilterState;

/*****************************采样变量结构体*****************/
typedef struct
{
    float   CH1;            // Filtered and calibrated channel values
    float   CH2;
    float   CH3;
    float   CH4;
    float   CH1_Gain;       // Value = Gain * filtered ADC voltage + Offset
    float   CH1_Offset;
    float   CH2_Gain;
    float   CH2_Offset;
    float   CH3_Gain;
    float   CH3_Offset;
    float   CH4_Gain;
    float   CH4_Offset;
    AdcFilterState ValleyFilter;
    AdcFilterState PeakFilter;
} AdcValues;

void ADC_Values_Init(AdcValues *adc);
void Process_Valley_Samples(AdcValues *adc);
void Process_Peak_Samples(AdcValues *adc);


void ADC_Init(void);
Uint16 Read_ADC_CH0_Value(void);
interrupt void  adc_isr(void);



#endif /* APP_APP_LIBRARIES_ADC_H_ */

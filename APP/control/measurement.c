/**
 * @file measurement.c
 * @brief ADC 数值处理
 * @details 对四路原始码值进行峰谷独立滤波与标定，不访问寄存器，也不规定通道物理用途。
 */

#include "measurement.h"
#include <string.h>

void ADC_Values_Init(AdcValues *adc, const MeasurementParameters *params)
{
    memset(adc, 0, sizeof(*adc));
    adc->Params = *params;
}

#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(ADC_FilterAndCalibrate, ".TI.ramfunc")
#endif
static inline float ADC_FilterAndCalibrate(float raw, float *filtered,
                                           float gain, float offset, float alpha)
{
    const float ADC_Transform = 3.0f/4095.0f;

    *filtered = (raw * ADC_Transform) * alpha + (1.0f - alpha) * *filtered;
    return gain * *filtered + offset;
}

//=================================================================================================
// Process_Valley_Samples
//=================================================================================================
/**
 * @brief     处理在PWM周期波谷(TBCTR=0)时刻采样的ADC结果。
 * @details   该函数应在ADC SEQ1中断中调用。它处理传入的原始12位ADC转换结果，应用一阶IIR
 *            低通滤波器以减少噪声，按各通道标定系数换算数值，并更新
 *            通道对象中相应的变量。
 * @param[inout] adc 通道数值、标定参数及峰谷滤波历史。
 * @note adc 中的峰值和谷值滤波历史分别保存，互不覆盖。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(Process_Valley_Samples, ".TI.ramfunc")
#endif
void Process_Valley_Samples(AdcValues *adc, const uint16_t raw[4])
{
    // 按板级 ADC 读取函数提供的通道顺序处理，峰谷历史分别保存。
    float Raw_Result_0 = (float)raw[0];
    float Raw_Result_1 = (float)raw[1];
    float Raw_Result_2 = (float)raw[2];
    float Raw_Result_3 = (float)raw[3];

    adc->CH1 = ADC_FilterAndCalibrate(Raw_Result_0,
                                      &adc->ValleyFilter.CH1,
                                      adc->Params.CH1_Gain, adc->Params.CH1_Offset, adc->Params.Alpha);
    adc->CH2 = ADC_FilterAndCalibrate(Raw_Result_1,
                                      &adc->ValleyFilter.CH2,
                                      adc->Params.CH2_Gain, adc->Params.CH2_Offset, adc->Params.Alpha);
    adc->CH3 = ADC_FilterAndCalibrate(Raw_Result_2,
                                      &adc->ValleyFilter.CH3,
                                      adc->Params.CH3_Gain, adc->Params.CH3_Offset, adc->Params.Alpha);
    adc->CH4 = ADC_FilterAndCalibrate(Raw_Result_3,
                                      &adc->ValleyFilter.CH4,
                                      adc->Params.CH4_Gain, adc->Params.CH4_Offset, adc->Params.Alpha);
}

//=================================================================================================
// Process_Peak_Samples
//=================================================================================================
/**
 * @brief     处理在PWM周期波峰(TBCTR=PRD)时刻采样的ADC结果。
 * @details   该函数应在ADC SEQ2中断中调用。与 Process_Valley_Samples 处理逻辑相同。
 * @param[inout] adc 通道数值、标定参数及峰谷滤波历史。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(Process_Peak_Samples, ".TI.ramfunc")
#endif
void Process_Peak_Samples(AdcValues *adc, const uint16_t raw[4])
{
    // 按板级 ADC 读取函数提供的通道顺序处理，峰谷历史分别保存。
    float Raw_Result_4 = (float)raw[0];
    float Raw_Result_5 = (float)raw[1];
    float Raw_Result_6 = (float)raw[2];
    float Raw_Result_7 = (float)raw[3];

    adc->CH1 = ADC_FilterAndCalibrate(Raw_Result_4,
                                      &adc->PeakFilter.CH1,
                                      adc->Params.CH1_Gain, adc->Params.CH1_Offset, adc->Params.Alpha);
    adc->CH2 = ADC_FilterAndCalibrate(Raw_Result_5,
                                      &adc->PeakFilter.CH2,
                                      adc->Params.CH2_Gain, adc->Params.CH2_Offset, adc->Params.Alpha);
    adc->CH3 = ADC_FilterAndCalibrate(Raw_Result_6,
                                      &adc->PeakFilter.CH3,
                                      adc->Params.CH3_Gain, adc->Params.CH3_Offset, adc->Params.Alpha);
    adc->CH4 = ADC_FilterAndCalibrate(Raw_Result_7,
                                      &adc->PeakFilter.CH4,
                                      adc->Params.CH4_Gain, adc->Params.CH4_Offset, adc->Params.Alpha);
}


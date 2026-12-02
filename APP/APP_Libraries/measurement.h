/**
 * @file measurement.h
 * @brief ADC 数值处理
 * @details 对四路原始码值进行峰谷独立滤波与标定，不访问寄存器，也不规定通道物理用途。
 */

#ifndef APP_CONTROL_MEASUREMENT_H_
#define APP_CONTROL_MEASUREMENT_H_

#include <stdint.h>

typedef struct
{
    float   CH1;
    float   CH2;
    float   CH3;
    float   CH4;
} AdcFilterState;

typedef struct
{
    float   CH1_Gain;       // 标定值 = 增益 × 滤波后的 ADC 电压 + 偏置
    float   CH1_Offset;
    float   CH2_Gain;
    float   CH2_Offset;
    float   CH3_Gain;
    float   CH3_Offset;
    float   CH4_Gain;
    float   CH4_Offset;
    float Alpha; // 一阶 IIR 新采样权重，默认 0.001f
} MeasurementParameters;

typedef struct
{
    float   CH1;            // 四路经过滤波、标定后的通道数值
    float   CH2;
    float   CH3;
    float   CH4;
    MeasurementParameters Params; // 四通道独立标定及滤波参数
    AdcFilterState ValleyFilter; // 谷值采样的独立滤波历史
    AdcFilterState PeakFilter; // 峰值采样的独立滤波历史
} AdcValues;

typedef struct
{
    float IL, Vout, Vin, Iout; // 电感电流(A)、输出电压(V)、输入电压(V)、输出电流(A)
} Measurements;

void ADC_Values_Init(AdcValues *adc, const MeasurementParameters *params);
void Process_Valley_Samples(AdcValues *adc, const uint16_t raw[4]);
void Process_Peak_Samples(AdcValues *adc, const uint16_t raw[4]);

#endif /* APP_CONTROL_MEASUREMENT_H_ */

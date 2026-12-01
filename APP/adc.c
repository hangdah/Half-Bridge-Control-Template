/*
 * adc.c
 *
 *  Created on: 2025年8月5日
 *      Author: da
 */

#include "adc.h"
#include "led.h"
#include "function.h" // 包含模块化后的头文件
#include "dac.h"
#include "sci.h"
#include "DSP2833x_Device.h"
#include "DSP2833x_Examples.h"
#include <string.h>



// ADC_Init 函数保持不变，因为你要求不修改初始化代码
void ADC_Init(void)
{

    // 1. 核心ADC寄存器配置
    InitAdc();

    EALLOW;

    // 2. 配置ADC时钟
    AdcRegs.ADCTRL3.bit.ADCCLKPS = ADC_MODCLK;

    // 3. 配置中断向量表
    PieVectTable.ADCINT = &adc_isr;
    PieCtrlRegs.PIEIER1.bit.INTx6 = 1;
    IER |= M_INT1;

    // 4. 设置转换模式
    AdcRegs.ADCTRL1.bit.SEQ_CASC    = 0;    // 0: 双排序器模式，SEQ1和SEQ2独立运行; 1：级联模式，SEQ1和SEQ2组成一个16状态排序器
    AdcRegs.ADCTRL1.bit.CONT_RUN    = 0;    // Continuous Run。0 = 单次运行模式。ADC排序器只在收到触发信号时运行一次。1 = 连续运行模式。ADC排序器完成一次转换后会立即自动开始下一次，忽略触发信号。
    AdcRegs.ADCTRL1.bit.ACQ_PS      = 7;    // Acquisition (Sample) Window Prescaler。采样时间 = (ACQ_PS + 1) * ADCCLK周期。
    AdcRegs.ADCTRL3.bit.SMODE_SEL   = 1;    // 0 = 顺序采样模式 (Sequential Sampling Mode)。1 = 同步采样模式 (Simultaneous Sampling Mode)

    // 5. 配置 SEQ1 (由 ePWM_SOCA 触发)
    AdcRegs.ADCMAXCONV.bit.MAX_CONV1 = 0x3;
    AdcRegs.ADCCHSELSEQ1.bit.CONV00  = 0x0;
    AdcRegs.ADCCHSELSEQ1.bit.CONV01  = 0x1;
    AdcRegs.ADCCHSELSEQ1.bit.CONV02  = 0x8;
    AdcRegs.ADCCHSELSEQ1.bit.CONV03  = 0x9;

    // 6. 配置 SEQ2 (由 ePWM_SOCB 触发)
    AdcRegs.ADCMAXCONV.bit.MAX_CONV2 = 0x3;
    AdcRegs.ADCCHSELSEQ2.bit.CONV04  = 0x0;
    AdcRegs.ADCCHSELSEQ2.bit.CONV05  = 0x1;
    AdcRegs.ADCCHSELSEQ2.bit.CONV06  = 0x8;
    AdcRegs.ADCCHSELSEQ2.bit.CONV07  = 0x9;

    // 7. 设置触发源和中断使能
    AdcRegs.ADCTRL2.bit.EPWM_SOCA_SEQ1 = 1; // 0: 禁止ePWM SOCA触发SEQ1; 1: 允许ePWM SOCA触发SEQ1
    AdcRegs.ADCTRL2.bit.INT_ENA_SEQ1   = 1; // 0: 禁止SEQ1向CPU请求中断;   1: 允许SEQ1向CPU请求中断
    AdcRegs.ADCTRL2.bit.EPWM_SOCB_SEQ2 = 1; // 0: 禁止ePWM SOCB触发SEQ2; 1: 允许ePWM SOCB触发SEQ2
    AdcRegs.ADCTRL2.bit.INT_ENA_SEQ2   = 1; // 0: 禁止SEQ2向CPU请求中断;   1: 允许SEQ2向CPU请求中断

    EDIS;
}

/**
 * @brief Initialize channel values, calibration and independent filter histories.
 * @note Default gains and offsets are inherited from the original platform.
 */
void ADC_Values_Init(AdcValues *adc)
{
    memset(adc, 0, sizeof(*adc));
    adc->CH1_Gain   = -3.6458f;
    adc->CH1_Offset =  6.1978f;
    adc->CH2_Gain   =  16.311f;
    adc->CH2_Offset = -0.7392f;
    adc->CH3_Gain   =  16.311f;
    adc->CH3_Offset = -0.7392f;
    adc->CH4_Gain   = -3.6458f;
    adc->CH4_Offset =  6.1978f;
}

#pragma CODE_SECTION(ADC_FilterAndCalibrate, ".TI.ramfunc")
static inline float ADC_FilterAndCalibrate(float raw, float *filtered,
                                           float gain, float offset)
{
    const float ADC_Transform = 3.0f/4095.0f;

    *filtered = (raw * ADC_Transform) * IIR_ALPHA + (1.0f - IIR_ALPHA) * *filtered;
    return gain * *filtered + offset;
}

//=================================================================================================
// Process_Valley_Samples
//=================================================================================================
/**
 * @brief     处理在PWM周期波谷(TBCTR=0)时刻采样的ADC结果。
 * @details   该函数应在ADC SEQ1中断中调用。它读取原始的12位ADC转换结果，应用一阶IIR
 *            低通滤波器以减少噪声，按各通道标定系数换算数值，并更新
 *            通道对象中相应的变量。
 * @param[inout] adc Channel data, calibration and filter histories.
 * @note Peak and valley filter histories are stored independently in adc.
 */
#pragma CODE_SECTION(Process_Valley_Samples, ".TI.ramfunc")
void Process_Valley_Samples(AdcValues *adc)
{
    // Keep the original result-register mapping and read order.
    float Raw_Result_0 = (float)(AdcRegs.ADCRESULT0 >> 4);
    float Raw_Result_1 = (float)(AdcRegs.ADCRESULT1 >> 4);
    float Raw_Result_2 = (float)(AdcRegs.ADCRESULT2 >> 4);
    float Raw_Result_3 = (float)(AdcRegs.ADCRESULT3 >> 4);

    adc->CH1 = ADC_FilterAndCalibrate(Raw_Result_0,
                                      &adc->ValleyFilter.CH1,
                                      adc->CH1_Gain, adc->CH1_Offset);
    adc->CH2 = ADC_FilterAndCalibrate(Raw_Result_1,
                                      &adc->ValleyFilter.CH2,
                                      adc->CH2_Gain, adc->CH2_Offset);
    adc->CH3 = ADC_FilterAndCalibrate(Raw_Result_2,
                                      &adc->ValleyFilter.CH3,
                                      adc->CH3_Gain, adc->CH3_Offset);
    adc->CH4 = ADC_FilterAndCalibrate(Raw_Result_3,
                                      &adc->ValleyFilter.CH4,
                                      adc->CH4_Gain, adc->CH4_Offset);
}

//=================================================================================================
// Process_Peak_Samples
//=================================================================================================
/**
 * @brief     处理在PWM周期波峰(TBCTR=PRD)时刻采样的ADC结果。
 * @details   该函数应在ADC SEQ2中断中调用。与 Process_Valley_Samples 处理逻辑相同。
 * @param[inout] adc Channel data, calibration and filter histories.
 */
#pragma CODE_SECTION(Process_Peak_Samples, ".TI.ramfunc")
void Process_Peak_Samples(AdcValues *adc)
{
    // Keep the original result-register mapping and read order.
    float Raw_Result_4 = (float)(AdcRegs.ADCRESULT4 >> 4);
    float Raw_Result_5 = (float)(AdcRegs.ADCRESULT5 >> 4);
    float Raw_Result_6 = (float)(AdcRegs.ADCRESULT6 >> 4);
    float Raw_Result_7 = (float)(AdcRegs.ADCRESULT7 >> 4);

    adc->CH1 = ADC_FilterAndCalibrate(Raw_Result_4,
                                      &adc->PeakFilter.CH1,
                                      adc->CH1_Gain, adc->CH1_Offset);
    adc->CH2 = ADC_FilterAndCalibrate(Raw_Result_5,
                                      &adc->PeakFilter.CH2,
                                      adc->CH2_Gain, adc->CH2_Offset);
    adc->CH3 = ADC_FilterAndCalibrate(Raw_Result_6,
                                      &adc->PeakFilter.CH3,
                                      adc->CH3_Gain, adc->CH3_Offset);
    adc->CH4 = ADC_FilterAndCalibrate(Raw_Result_7,
                                      &adc->PeakFilter.CH4,
                                      adc->CH4_Gain, adc->CH4_Offset);
}

#pragma CODE_SECTION(adc_isr, ".TI.ramfunc")
interrupt void adc_isr(void)
{
    HalfBridgeController *p = GetHalfBridgeHandle();

    if (AdcRegs.ADCST.bit.INT_SEQ1 == 1)
    {
        // 1. ADC采样
        Process_Valley_Samples(&p->adc);
        // 2. 环路计算
        Control_Loop_Compute(p);
        // 3. PWM更新
        PWM_Update(p);
        // 4. DAC数据Get
#if DAC_DEBUG_ENABLE
        DacDebug_DataGet(&DAC_Debug_1, p->pwm.Duty);
#endif

        AdcRegs.ADCST.bit.INT_SEQ1_CLR = 1;
    }
    else if (AdcRegs.ADCST.bit.INT_SEQ2 == 1)
    {
        // 1. ADC采样
        Process_Peak_Samples(&p->adc);
        // 2. 环路计算
        Control_Loop_Compute(p);
        // 3. PWM更新
        PWM_Update(p);
        // 4. DAC数据Get
#if DAC_DEBUG_ENABLE
        DacDebug_DataGet(&DAC_Debug_1, p->pwm.Duty);
#endif

        AdcRegs.ADCST.bit.INT_SEQ2_CLR = 1;
    }

#if SCI_COMM_ENABLE
    // Preserve CSV column order: CH3, CH2, CH1, CH4.
    SCIA_Debug_Capture(&SCIA_Debug_1,
                       p->adc.CH3,
                       p->adc.CH2,
                       p->adc.CH1,
                       p->adc.CH4);
#endif

    PieCtrlRegs.PIEACK.all = PIEACK_GROUP1;
}

/**
 * @file adc.c
 * @brief ADC 板级驱动
 * @details 仅配置外设、读取原始码值和处理序列标志；滤波、标定与控制调度由上层完成。
 */

#include "adc.h"

// 配置 ADC，并将中断向量绑定到调用方传入的应用入口。
void ADC_Init(PINT handler)
{

    // 1. 核心ADC寄存器配置
    InitAdc();

    EALLOW;

    // 2. 配置ADC时钟
    AdcRegs.ADCTRL3.bit.ADCCLKPS = ADC_MODCLK;

    // 3. 配置中断向量表
    PieVectTable.ADCINT = handler;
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


#pragma CODE_SECTION(ADC_GetPendingPhase, ".TI.ramfunc")
/* 检查完成标志而不清除；返回值决定本次处理谷值、峰值或无有效序列。 */
Uint16 ADC_GetPendingPhase(void)
{
    if (AdcRegs.ADCST.bit.INT_SEQ1 == 1)
        return ADC_PHASE_VALLEY;
    else if (AdcRegs.ADCST.bit.INT_SEQ2 == 1)
        return ADC_PHASE_PEAK;
    return ADC_PHASE_NONE;
}

#pragma CODE_SECTION(ADC_ReadSamples, ".TI.ramfunc")
void ADC_ReadSamples(Uint16 phase, uint16_t raw[4])
{
    /* 沿用现有结果寄存器映射和读取顺序；原始结果右移 4 位得到 12 位码值。 */
    if (phase == ADC_PHASE_VALLEY)
    {
        raw[0] = AdcRegs.ADCRESULT0 >> 4;
        raw[1] = AdcRegs.ADCRESULT1 >> 4;
        raw[2] = AdcRegs.ADCRESULT2 >> 4;
        raw[3] = AdcRegs.ADCRESULT3 >> 4;
    }
    else
    {
        raw[0] = AdcRegs.ADCRESULT4 >> 4;
        raw[1] = AdcRegs.ADCRESULT5 >> 4;
        raw[2] = AdcRegs.ADCRESULT6 >> 4;
        raw[3] = AdcRegs.ADCRESULT7 >> 4;
    }
}

#pragma CODE_SECTION(ADC_ClearSequence, ".TI.ramfunc")
/* 只清除本次已经处理的序列标志；PIE 组应答由中断适配层随后完成。 */
void ADC_ClearSequence(Uint16 phase)
{
    if (phase == ADC_PHASE_VALLEY)
        AdcRegs.ADCST.bit.INT_SEQ1_CLR = 1;
    else if (phase == ADC_PHASE_PEAK)
        AdcRegs.ADCST.bit.INT_SEQ2_CLR = 1;
}

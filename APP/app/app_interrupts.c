/**
 * @file app_interrupts.c
 * @brief 应用中断适配
 * @details 保持硬件中断的先后顺序；业务计算交给应用任务，寄存器操作交给驱动。
 */

#include "app_internal.h"
#include "board_system.h"
#include "epwm.h"
#include "led.h"

#pragma CODE_SECTION(adc_isr, ".TI.ramfunc")
interrupt void adc_isr(void)
{
    // 驱动优先检查 SEQ1；两个标志同时置位时，一次中断只处理一个序列。
    Uint16 phase = ADC_GetPendingPhase();
    if (phase == ADC_PHASE_VALLEY)
    {
        App_FastStep(phase);
        // 采样、控制、PWM 和 DAC 采集完成后，再清除本序列标志。
        ADC_ClearSequence(phase);
    }
    else if (phase == ADC_PHASE_PEAK)
    {
        App_FastStep(phase);
        ADC_ClearSequence(phase);
    }
    // 每次 ADC 中断最后采集一次 SCI 数据；没有有效序列标志时也保留此调用。
    App_CaptureSCI();
    Board_AckGroup1();
}

#pragma CODE_SECTION(Timer1_IRQn, ".TI.ramfunc")
interrupt void Timer1_IRQn(void)
{
    // 5 ms 慢速节拍：LED 心跳 → 应用状态机；保持原受保护寄存器访问边界。
    Board_ProtectedBegin();
    LED_Heartbeat();
    App_SlowStep();
    Board_ProtectedEnd();
}

interrupt void Timer0_IRQn(void)
{
    // 备用 Timer0 入口不运行控制计算；主启动流程未启用 Timer0。
    App_SampleOnly();
    Board_AckGroup1();
}

interrupt void epwm1_isr(void)
{
    EPWM_Acknowledge();
}

interrupt void EXTI1_IRQn(void)
{
    Uint32 i;
    for (i = 0; i < 10000; i++); // 保留原按键消抖延时。
    Board_AckExternalGroup1();
}

interrupt void EXTI2_IRQn(void)
{
    Uint32 i;
    for (i = 0; i < 10000; i++); // 保留原按键消抖延时。
    LED_ExternalToggle();
    Board_AckExternalGroup1();
}

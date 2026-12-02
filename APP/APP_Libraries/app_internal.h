/**
 * @file app_internal.h
 * @brief 应用层内部任务和中断入口
 * @details 供应用调度与中断适配使用，不对其他模块公开完整运行对象。
 */

#ifndef APP_APP_INTERNAL_H_
#define APP_APP_INTERNAL_H_

#include "adc.h"

/* 应用内部任务与中断入口；不通过此头文件导出应用实例。 */
void App_FastStep(Uint16 phase);
void App_SampleOnly(void);
void App_SlowStep(void);
void App_CaptureSCI(void);

interrupt void adc_isr(void);
interrupt void Timer0_IRQn(void);
interrupt void Timer1_IRQn(void);
interrupt void epwm1_isr(void);
interrupt void EXTI1_IRQn(void);
interrupt void EXTI2_IRQn(void);

#endif /* APP_APP_INTERNAL_H_ */

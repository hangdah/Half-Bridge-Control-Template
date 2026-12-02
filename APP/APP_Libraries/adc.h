/**
 * @file adc.h
 * @brief ADC 板级驱动
 * @details 仅配置外设、读取原始码值和处理序列标志；滤波、标定与控制调度由上层完成。
 */

#ifndef APP_BOARD_ADC_H_
#define APP_BOARD_ADC_H_

#include "DSP2833x_Device.h"
#include "DSP2833x_Examples.h"
#include <stdint.h>
#include "board_config.h"

/* phase 仅表示本次完成的采样阶段，不表示应用控制模式。 */
#define ADC_PHASE_NONE 0U
#define ADC_PHASE_VALLEY 1U
#define ADC_PHASE_PEAK 2U
/* handler 在原初始化位置绑定到 ADCINT，不在驱动中依赖应用函数名。 */
void ADC_Init(PINT handler);
Uint16 ADC_GetPendingPhase(void);
void ADC_ReadSamples(Uint16 phase, uint16_t raw[4]);
void ADC_ClearSequence(Uint16 phase);

#endif /* APP_BOARD_ADC_H_ */

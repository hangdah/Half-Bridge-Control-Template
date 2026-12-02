/**
 * @file epwm.h
 * @brief ePWM 板级驱动
 * @details 负责时基、动作、死区、ADC 触发及 Trip 关断；占空比到比较值的换算在应用层完成。
 */

#ifndef APP_BOARD_EPWM_H_
#define APP_BOARD_EPWM_H_

#include "DSP2833x_Device.h"
#include "DSP2833x_Examples.h"

void EPWM1_Init(Uint16 tbprd);
void EPWM_TimeBase_Freeze(void);
void EPWM_TimeBase_Start(void);
void PWM_ConfigureDeadTime(Uint16 red, Uint16 fed);
void PWM_Update(Uint16 compare);
void PWM_Disable(void);
void PWM_Enable(void);
void EPWM_Acknowledge(void);
void EPwm1A_SetCompare(Uint16 val);
void EPwm1B_SetCompare(Uint16 val);
void EPwm2A_SetCompare(Uint16 val);
void EPwm2B_SetCompare(Uint16 val);
void EPwm3A_SetCompare(Uint16 val);
void EPwm3B_SetCompare(Uint16 val);
void EPwm4A_SetCompare(Uint16 val);
void EPwm4B_SetCompare(Uint16 val);
void EPwm5A_SetCompare(Uint16 val);
void EPwm5B_SetCompare(Uint16 val);
void EPwm6A_SetCompare(Uint16 val);
void EPwm6B_SetCompare(Uint16 val);

#endif /* APP_BOARD_EPWM_H_ */

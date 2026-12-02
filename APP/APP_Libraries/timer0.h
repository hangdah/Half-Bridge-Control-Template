/**
 * @file timer0.h
 * @brief 备用 CPU Timer0 驱动
 * @details 保留现有时钟、周期及中断配置；当前主启动流程未启用此模块。
 */

/*
 * timer0.h
 *
 *  Created on: 2025年8月5日
 *      Author: da
 */

#ifndef APP_BOARD_TIMER0_H_
#define APP_BOARD_TIMER0_H_

#include "DSP2833x_Device.h"
#include "DSP2833x_Examples.h"

void Timer0_Init(float Freq, float Period, PINT handler);




#endif /* APP_BOARD_TIMER0_H_ */

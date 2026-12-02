/**
 * @file timer1.h
 * @brief CPU Timer1 慢速任务时钟
 * @details 初始化后保持停止；应用统一启动时，每 5 ms 执行状态机等慢速任务。
 */

/*
 * timer1.h
 *
 *  Created on: 2025年8月5日
 *      Author: da
 */

#ifndef APP_BOARD_TIMER1_H_
#define APP_BOARD_TIMER1_H_

#include "DSP2833x_Device.h"
#include "DSP2833x_Examples.h"


void Timer1_Init(float Freq, float Period, PINT handler);
void Timer1_Start(void);
void Timer1_Freeze(void);




#endif /* APP_BOARD_TIMER1_H_ */

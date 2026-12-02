/**
 * @file exit.h
 * @brief 外部中断驱动
 * @details 保留按键引脚与触发配置，初始化时绑定应用中断入口，当前主流程未启用。
 */

/*
 * exit.h
 *
 *  Created on: 2025年8月5日
 *      Author: da
 */

#ifndef APP_BOARD_EXIT_H_
#define APP_BOARD_EXIT_H_

#include "DSP2833x_Device.h"
#include "DSP2833x_Examples.h"

void EXTI1_Init(PINT handler);

void EXTI2_Init(PINT handler);




#endif /* APP_BOARD_EXIT_H_ */

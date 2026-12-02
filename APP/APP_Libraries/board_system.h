/**
 * @file board_system.h
 * @brief DSP 系统启动与中断基础操作
 * @details 负责 RAM 函数复制、PIE 初始化和时基启动，全局中断开关仍在 main 中。
 */

#ifndef APP_BOARD_BOARD_SYSTEM_H_
#define APP_BOARD_BOARD_SYSTEM_H_

#include "DSP2833x_Device.h"
#include "DSP2833x_Examples.h"
#include "board_config.h"

void Board_System_Init(void);
void Board_Start(void);
void Board_AckGroup1(void);
void Board_AckExternalGroup1(void);
void Board_ProtectedBegin(void);
void Board_ProtectedEnd(void);

#endif /* APP_BOARD_BOARD_SYSTEM_H_ */

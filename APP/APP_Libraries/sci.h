/**
 * @file sci.h
 * @brief SCI-A 串口驱动
 * @details 负责串口配置及字节收发；数据快照、CSV 转换和发送请求在调试服务中处理。
 */

#ifndef APP_BOARD_SCI_H_
#define APP_BOARD_SCI_H_

#include "DSP2833x_Device.h"
#include "DSP2833x_Examples.h"
#include "board_config.h"

#if SCI_COMM_ENABLE
void SCIA_Init(Uint32 baud);
void SCIA_SendByte(Uint16 data);
void SCIA_SendString(const char *message);
Uint16 SCIA_TryReceiveByte(Uint16 *data);
#endif

#endif /* APP_BOARD_SCI_H_ */

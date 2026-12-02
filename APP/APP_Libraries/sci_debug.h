/**
 * @file sci_debug.h
 * @brief SCI 波形调试服务
 * @details 中断内分频保存快照，后台完成 CSV 格式化和发送，发送完成前保持快照不被覆盖。
 */

#ifndef APP_SERVICES_SCI_DEBUG_H_
#define APP_SERVICES_SCI_DEBUG_H_

#include "sci.h"

/**
 * @brief SCI波形调试数据对象。
 * @note  ISR只更新快照和请求标志，字符串转换与发送由后台任务完成。
 */
typedef struct
{
    volatile float data_1;
    volatile float data_2;
    volatile float data_3;
    volatile float data_4;

    volatile Uint16 Request;
    Uint16 Prescaler;
    Uint16 UpdateDiv;
    volatile Uint16 DroppedFrames;
} SCIA_Debug;

#if SCI_COMM_ENABLE
void SCIA_Debug_Init(SCIA_Debug *p_debug, Uint16 updateDiv);
void SCIA_Debug_Capture(SCIA_Debug *p_debug,
                        float data_1,
                        float data_2,
                        float data_3,
                        float data_4);
void SCIA_Debug_Service(SCIA_Debug *p_debug);

#endif

#endif /* APP_SERVICES_SCI_DEBUG_H_ */

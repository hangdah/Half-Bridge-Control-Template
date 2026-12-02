/**
 * @file telemetry.c
 * @brief 调试服务统一入口
 * @details 管理 SCI/DAC 调试对象的初始化、采集与后台发送；仅通过板级接口访问硬件。
 */

#include "telemetry.h"

void Telemetry_Init(TelemetryContext *telemetry)
{
#if SCI_COMM_ENABLE
    SCIA_Init(SCIA_DEFAULT_BAUD);
    SCIA_Debug_Init(&telemetry->SCI, SCIA_DEBUG_UPDATE_DIV);
#endif
#if DAC_DEBUG_ENABLE
    TLV5620_Init();
    DacDebug_Init(&telemetry->DAC, DAC_DEBUG_MIN, DAC_DEBUG_MAX,
                  DAC_DEBUG_UPDATE_DIV, DAC_DEBUG_CHANNEL, DAC_DEBUG_RANGE);
#endif
    (void)telemetry;
}

#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(Telemetry_CaptureDuty, ".TI.ramfunc")
#endif
void Telemetry_CaptureDuty(TelemetryContext *telemetry, float duty)
{
#if DAC_DEBUG_ENABLE
    DacDebug_DataGet(&telemetry->DAC, duty);
#else
    (void)telemetry;
    (void)duty;
#endif
}

#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(Telemetry_CaptureChannels, ".TI.ramfunc")
#endif
void Telemetry_CaptureChannels(TelemetryContext *telemetry,
                               float ch1, float ch2, float ch3, float ch4)
{
#if SCI_COMM_ENABLE
    // 保持原 CSV 列顺序：CH3、CH2、CH1、CH4。
    SCIA_Debug_Capture(&telemetry->SCI, ch3, ch2, ch1, ch4);
#else
    (void)telemetry;
    (void)ch1;
    (void)ch2;
    (void)ch3;
    (void)ch4;
#endif
}

void Telemetry_Service(TelemetryContext *telemetry)
{
#if DAC_DEBUG_ENABLE
    DacDebug_Service(&telemetry->DAC);
#endif
#if SCI_COMM_ENABLE
    // SCI字符串转换和发送仅在后台执行
    SCIA_Debug_Service(&telemetry->SCI);
#endif
    (void)telemetry;
}

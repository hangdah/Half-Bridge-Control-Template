/**
 * @file telemetry.h
 * @brief 调试服务统一入口
 * @details 管理 SCI/DAC 调试对象的初始化、采集与后台发送；仅通过板级接口访问硬件。
 */

#ifndef APP_SERVICES_TELEMETRY_H_
#define APP_SERVICES_TELEMETRY_H_

#include "sci_debug.h"
#include "dac_debug.h"

typedef struct
{
    SCIA_Debug SCI; // 中断填充四通道快照，后台完成字符串发送
    _DacDebug DAC; // 中断更新码值与请求，后台完成 SPI 发送
} TelemetryContext;

void Telemetry_Init(TelemetryContext *telemetry);
void Telemetry_CaptureDuty(TelemetryContext *telemetry, float duty);
void Telemetry_CaptureChannels(TelemetryContext *telemetry,
                               float ch1, float ch2, float ch3, float ch4);
void Telemetry_Service(TelemetryContext *telemetry);

#endif /* APP_SERVICES_TELEMETRY_H_ */

/**
 * @file protection.h
 * @brief 软件保护检测
 * @details 维护过流、过压、欠压的连续计数及短路判断，返回关断请求，不直接写 PWM 寄存器。
 */

#ifndef APP_CONTROL_PROTECTION_H_
#define APP_CONTROL_PROTECTION_H_

#include <stdint.h>
#include "measurement.h"

/*****************************故障类型*****************/
#define     Error_NOERR         0x0000//无故障
#define     Error_OVP           0x0001//输出过压
#define     Error_OCP           0x0002//输出过流
#define     Error_OUT_SHORT     0x0004//输出短路
#define     Error_UVP           0x0008//输出欠压

#define     Error_CTRL_MODE     0x0010//控制模式或软启动配置错误

#define setRegBits(reg, mask)               (reg |= (unsigned int)(mask))


typedef struct
{
    uint16_t Error; // 故障位标志；短路保护保留原来的覆盖赋值语义
} FaultStatus;

typedef struct
{
    // 依次为过流(A)、过压(V)、欠压(V)、短路电流(A)和短路电压(V)阈值。
    float MaxCurrent, MaxVoltage, MinVoltage, ShortCurrent, ShortVoltage;
    uint16_t OCPDelay, OVPDelay, UVPDelay; // 连续检测次数门限，不是毫秒数
} ProtectionParameters;

typedef struct
{
    ProtectionParameters Params;
    uint16_t OCPCnt, OVPCnt, UVPCnt; // 当前连续故障计数，各保护实例独立
} ProtectionContext;

/* 返回需要执行的单次 Trip 关断次数，由应用层负责调度并写入硬件。 */
uint16_t SlowP(ProtectionContext *protection, const Measurements *measurement,
              uint16_t *state, FaultStatus *faults);
uint16_t ShortOff(ProtectionContext *protection, const Measurements *measurement,
                 uint16_t *state, FaultStatus *faults);

#endif /* APP_CONTROL_PROTECTION_H_ */

/**
 * @file control_loop.h
 * @brief 控制环路调度
 * @details 根据开环、单环、双环及 PI/SMC 配置计算输出，只使用物理测量值和自身运行状态。
 */

#ifndef APP_CONTROL_CONTROL_LOOP_H_
#define APP_CONTROL_CONTROL_LOOP_H_

#include <stdint.h>
#include "pi.h"
#include "smc_boost.h"
#include "measurement.h"

typedef enum
{
    INNER_LOOP_PI  = 0,  // PI 电流内环
    INNER_LOOP_SMC = 1   // SMC 电流内环
}INNER_LOOP_MODE;

typedef enum
{
    OUTER_LOOP_PI  = 0,  // PI 电压外环
    OUTER_LOOP_SMC = 1   // SMC 电压外环
}OUTER_LOOP_MODE;

typedef enum
{
    CTRL_MODE_DUAL_LOOP   = 0,  // 电压电流双环
    CTRL_MODE_SINGLE_LOOP = 1,  // 电流单环
    CTRL_MODE_OPEN_LOOP   = 2   // 开环
}CTRL_MODE;

typedef struct
{
    uint16_t InnerLoopMode, OuterLoopMode, CtrlMode; // 内环、外环算法与主控制模式
    uint16_t VoltageLoopDivider; // 外环 SMC 调用分频系数；PI 外环不使用此分频
    float MAX_Duty, MIN_Duty, Cout; // 占空比上下限、输出电容(F)
} ControlParameters;

typedef struct
{
    ControlParameters Params; // 启动时的默认模式和限幅配置，随后复制到运行上下文
    PIParameters I_PI, V_PI;
    SMCParameters I_SMC, V_SMC;
} ControlDefaults;

typedef struct
{
    float V_Ref, I_Ref, Duty; // 电压参考(V)、电流参考(A)、开环占空比参考
} ControlReferences;

typedef struct
{
    ControlParameters Params; // 实际运行参数，可在 CCS 中查看和调参
    PIController V_Loop, I_Loop;
    SMController I_SMC_Loop, V_SMC_Loop;
    uint16_t VoltageLoopCounter;
    float VoltageLoopTs; // 外环 SMC 使用的时间步长(s)，保留原计算公式
    float Ts; // 快速控制采样周期(s)，初始化后不自动重算
    float u; // 最终控制占空比，应用层据此更新 PWM
} ControlContext;

void Control_Init(ControlContext *control, const ControlDefaults *defaults, float Ts);
void Control_Reset(ControlContext *control);
void Control_Loop_Compute(ControlContext *control, const Measurements *measurement,
                          ControlReferences *refs, float previousDuty);

#endif /* APP_CONTROL_CONTROL_LOOP_H_ */

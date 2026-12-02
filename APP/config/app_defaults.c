/**
 * @file app_defaults.c
 * @brief 应用默认参数
 * @details 集中设置标定、控制、软启动和保护默认值，启动时装入运行对象；不保存算法历史。
 */

#include "app_defaults.h"
#include <string.h>

// Rise状态下各控制模式的软启动参数
#define RISE_V_REF_START    12.0f    // 双环模式电压参考初值
#define RISE_V_TARGET       24.0f   // 双环模式电压参考目标值
#define RISE_V_REF_STEP     0.24f    // 每次状态机调用的电压参考步长
#define RISE_I_REF_START    0.6f    // 单环模式电流参考初值
#define RISE_I_TARGET       2.0f    // 单环模式电流参考目标值
#define RISE_I_REF_STEP     0.02f   // 每次状态机调用的电流参考步长
#define RISE_D_TARGET       0.5f    // 开环模式占空比目标值
#define RISE_D_STEP         0.005f   // 每次状态机调用的占空比步长

/* 默认值继承自 Boost 平台；此处仅集中配置，尚未完成半桥参数验证。 */
void App_Defaults_Init(AppDefaults *defaults, float tbprd, float Ts)
{
    memset(defaults, 0, sizeof(*defaults));
    defaults->Control.Params.InnerLoopMode = INNER_LOOP_PI;
    defaults->Control.Params.OuterLoopMode = OUTER_LOOP_PI;
    defaults->Control.Params.CtrlMode = CTRL_MODE_DUAL_LOOP;
    defaults->Control.Params.MAX_Duty = 0.7f;
    defaults->Control.Params.MIN_Duty = 0.1f;

    // 电流内环参数
    defaults->Control.I_PI.Ki       = 1143478.4318f / tbprd;
    defaults->Control.I_PI.Ki_Ts    = defaults->Control.I_PI.Ki * Ts;
    defaults->Control.I_PI.Kp       = 487.0020f / tbprd;

    // 电压外环参数
    defaults->Control.V_PI.Ki       = 80.5714;
    defaults->Control.V_PI.Ki_Ts    = defaults->Control.V_PI.Ki * Ts;
    defaults->Control.V_PI.Kp       = 0.3583f;

    // 电压外环限幅
    defaults->Control.V_PI.OutMax   = 3.0f;   // 电流参考上限 3 A
    defaults->Control.V_PI.OutMin   = 0.0f;
    defaults->Control.V_PI.ErrMax   = 5.0f;   // 电压误差钳位 ±5V
    defaults->Control.V_PI.ErrMin   = -5.0f;

    // 电流内环限幅
    defaults->Control.I_PI.OutMax   = 0.7f;   // 最大占空比
    defaults->Control.I_PI.OutMin   = 0.1f;   // 最小占空比
    defaults->Control.I_PI.ErrMax   = 0.0f;   // 不限幅 (ErrMax=0 && ErrMin=0)
    defaults->Control.I_PI.ErrMin   = 0.0f;

    // 电流内环SMC：输出Duty，保持现有参数
    defaults->Control.I_SMC.K       = 0.05f;           // 切换增益: ±5%占空比调节能力
    defaults->Control.I_SMC.Phi     = 0.5f;            // 边界层: ±0.5A电流误差内线性控制
    defaults->Control.I_SMC.Lambda  = 0.0f;
    defaults->Control.I_SMC.IntegralMax = 0.0f;
    defaults->Control.I_SMC.IntegralMin = 0.0f;
    defaults->Control.I_SMC.OutMax  = defaults->Control.Params.MAX_Duty; // 与PI内环一致
    defaults->Control.I_SMC.OutMin  = defaults->Control.Params.MIN_Duty; // 与PI内环一致

    // 电压外环SMC：输出I_Ref，以下参数仅供低功率初调
    defaults->Control.V_SMC.K       = 100.0f;         // 初始趋近增益，需重新标定
    defaults->Control.V_SMC.Phi     = 1.0f;           // 电压边界层，单位V
    defaults->Control.V_SMC.Lambda  = 50.0f;          // 积分滑模面系数，单位1/s
    defaults->Control.V_SMC.IntegralMax = 0.1f;       // 电压误差积分上限，单位V*s
    defaults->Control.V_SMC.IntegralMin = -0.1f;
    defaults->Control.V_SMC.OutMax  = 2.4f;           // 初始电流参考上限，单位A
    defaults->Control.V_SMC.OutMin  = 0.0f;

    defaults->Control.Params.VoltageLoopDivider = 20U;            // 40kHz控制调用分频到约2kHz
    defaults->Control.Params.Cout = 1.0e-3f;                      // 初始占位值1mF，需按实际硬件修改

    defaults->Measurement.CH1_Gain   = -3.6458f;
    defaults->Measurement.CH1_Offset =  6.1978f;
    defaults->Measurement.CH2_Gain   =  16.311f;
    defaults->Measurement.CH2_Offset = -0.7392f;
    defaults->Measurement.CH3_Gain   =  16.311f;
    defaults->Measurement.CH3_Offset = -0.7392f;
    defaults->Measurement.CH4_Gain   = -3.6458f;
    defaults->Measurement.CH4_Offset =  6.1978f;
    defaults->Measurement.Alpha = 0.001f;
    defaults->State.SoftStartEn = SOFTSTART_ENABLE;
    defaults->State.WaitTicks = 300U;
    defaults->State.VStart = RISE_V_REF_START;
    defaults->State.VTarget = RISE_V_TARGET;
    defaults->State.VStep = RISE_V_REF_STEP;
    defaults->State.IStart = RISE_I_REF_START;
    defaults->State.ITarget = RISE_I_TARGET;
    defaults->State.IStep = RISE_I_REF_STEP;
    defaults->State.DutyTarget = RISE_D_TARGET;
    defaults->State.DutyStep = RISE_D_STEP;
    defaults->Protection.MaxCurrent = 15.0f;
    defaults->Protection.MaxVoltage = 150.0f;
    defaults->Protection.MinVoltage = 25.0f;
    defaults->Protection.ShortCurrent = 15.0f;
    defaults->Protection.ShortVoltage = 7.5f;
    defaults->Protection.OCPDelay = 100U;
    defaults->Protection.OVPDelay = 20U;
    defaults->Protection.UVPDelay = 100U;
}

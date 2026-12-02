/**
 * @file control_loop.c
 * @brief 控制环路调度
 * @details 根据开环、单环、双环及 PI/SMC 配置计算输出，只使用物理测量值和自身运行状态。
 */

#include "control_loop.h"
#include <string.h>

/* 装入参数并清零历史，仅用于初始化；不会自动根据 CCS 改动重算派生参数。 */
void Control_Init(ControlContext *control, const ControlDefaults *defaults, float Ts)
{
    memset(control, 0, sizeof(*control));
    control->Params = defaults->Params;
    control->I_Loop.Params = defaults->I_PI;
    control->V_Loop.Params = defaults->V_PI;
    control->I_SMC_Loop.Params = defaults->I_SMC;
    control->V_SMC_Loop.Params = defaults->V_SMC;
    control->I_SMC_Loop.RawOut = control->Params.MIN_Duty;
    control->I_SMC_Loop.Out = control->Params.MIN_Duty;
    control->Ts = Ts;
    /* 保留继承的外环 SMC 时间步长计算；本次不修改原公式。 */
    control->VoltageLoopTs = Ts * 0.5f * (float)control->Params.VoltageLoopDivider;
}

/* 只复位算法历史和外环计数，保留参数；参考值由状态机维护。 */
void Control_Reset(ControlContext *control)
{
    PI_Reset(&control->V_Loop);
    PI_Reset(&control->I_Loop);
    SMC_Reset(&control->I_SMC_Loop);
    SMC_Reset(&control->V_SMC_Loop);
    control->VoltageLoopCounter = 0U;
}

//=================================================================================================
// Control_Loop_Compute
//=================================================================================================
/**
 * @brief     控制环路计算。
 * @details   根据 CtrlMode、OuterLoopMode 和 InnerLoopMode 选择计算路径:
 *            - 开环: 无计算 (u 由 StateMRise 设定)
 *            - 单环: 电流内环 PI 或 SMC (I_Ref 由 StateMRise 设定)
 *            - 双环: 电压外环 PI/SMC → I_Ref → 电流内环 PI/SMC
 *            在 ADC ISR 中采样后调用，与 PWM_Update 配合使用。
 * @note 显式传入模块上下文和必要输入，不访问完整应用对象。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(Control_Loop_Compute, ".TI.ramfunc")
#endif
void Control_Loop_Compute(ControlContext *control, const Measurements *measurement,
                          ControlReferences *refs, float previousDuty)
{
    // 使用应用层传入的物理测量值，算法不再依赖 ADC 通道编号。
    const float IL = measurement->IL;
    const float Vout = measurement->Vout;
    const float Vin = measurement->Vin;
    const float Iout = measurement->Iout;

    switch (control->Params.CtrlMode)
    {
        // 开环输出由状态机更新，不在此处重新计算占空比。
        case CTRL_MODE_OPEN_LOOP:
            control->VoltageLoopCounter = 0U;
            break;

        case CTRL_MODE_SINGLE_LOOP:
            control->VoltageLoopCounter = 0U;
            if (control->Params.InnerLoopMode == INNER_LOOP_PI)
                control->u = PI_ComputeIncremental_AntiWindup(&control->I_Loop, refs->I_Ref, IL);
            else
                control->u = SMC_Compute(&control->I_SMC_Loop, refs->I_Ref, IL, Vin, Vout);
            break;

        case CTRL_MODE_DUAL_LOOP:
        default:
            if (control->Params.OuterLoopMode == OUTER_LOOP_PI)
            {
                control->VoltageLoopCounter = 0U;
                refs->I_Ref = PI_ComputeIncremental_AntiWindup(&control->V_Loop, refs->V_Ref, Vout);
            }
            else
            {
                if (control->Params.VoltageLoopDivider == 0U)
                {
                    control->Params.VoltageLoopDivider = 1U;
                }

                // 仅外环 SMC 分频运行；电流内环仍在每次 ADC 采样后计算。
                control->VoltageLoopCounter++;
                if (control->VoltageLoopCounter >= control->Params.VoltageLoopDivider)
                {
                    control->VoltageLoopCounter = 0U;
                    control->VoltageLoopTs = control->Ts * 0.5f * (float)control->Params.VoltageLoopDivider;
                    refs->I_Ref = VoltageSMC_Compute(&control->V_SMC_Loop,
                                                      refs->V_Ref,
                                                      Vout,
                                                      Iout,
                                                      previousDuty,
                                                      control->Params.Cout,
                                                      control->VoltageLoopTs);
                }
            }

            if (control->Params.InnerLoopMode == INNER_LOOP_PI)
                control->u = PI_ComputeIncremental_AntiWindup(&control->I_Loop, refs->I_Ref, IL);
            else
                control->u = SMC_Compute(&control->I_SMC_Loop, refs->I_Ref, IL, Vin, Vout);
            break;
    }
}


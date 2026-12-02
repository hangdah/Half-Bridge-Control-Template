/**
 * @file pi.c
 * @brief 通用增量式 PI 算法
 * @details 参数保存在 Params，误差与输出历史保存在控制器实例中；Ki_Ts 是计算时直接使用的积分系数。
 */

#include "pi.h"

//=================================================================================================
// PI_Reset
//=================================================================================================
/**
 * @brief     复位 PI 控制器的内部状态（误差历史和积分累加器）。
 * @details   通常在模式切换、软启动或故障恢复前调用，确保控制器从确定的状态开始运行。
 * @param[inout] pi  指向 PI 控制器结构体的指针。
 */
void PI_Reset(PIController *pi)
{
    pi->Error1   = 0.0f;
    pi->Error2   = 0.0f;
    pi->Out      = 0.0f;
    pi->DeltaOut = 0.0f;
}

//=================================================================================================
// PI_ComputeIncremental_AntiWindup
//=================================================================================================
/**
 * @brief     执行增量式 PI 控制器的一个计算步骤，带抗积分饱和。
 * @details   通用 PI 算法，可用于电压环、电流环或任何其他需要 PI 控制的环节。
 *            1. 计算误差 = ref - fbk。
 *            2. 可选：对误差进行限幅（当 ErrMax/ErrMin 非零时生效）。
 *            3. 增量式计算：DeltaOut = Kp*(e(k)-e(k-1)) + Ki*Ts*e(k)。
 *            4. 对输出进行饱和处理（钳位到 [OutMin, OutMax]）。
 *            5. 抗积分饱和：仅当输出未饱和时更新积分累加器 Out。
 *            6. 保存当前误差供下次迭代使用。
 * @param[inout] pi   指向 PI 控制器结构体的指针（状态就地更新）。
 * @param[in]    ref  参考值 / 设定点。
 * @param[in]    fbk  反馈值 / 测量值。
 * @return       float  饱和后的 PI 控制器输出。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(PI_ComputeIncremental_AntiWindup, ".TI.ramfunc")
#endif
float PI_ComputeIncremental_AntiWindup(PIController *pi, float ref, float fbk)
{
    float pi_out_temp;

    // 步骤1: 计算误差
    pi->Error1 = ref - fbk;

    // 步骤2: 误差限幅（当限幅值非零时生效）
    if (pi->Params.ErrMax != 0.0f || pi->Params.ErrMin != 0.0f)
    {
        if (pi->Error1 > pi->Params.ErrMax)       pi->Error1 = pi->Params.ErrMax;
        else if (pi->Error1 < pi->Params.ErrMin)  pi->Error1 = pi->Params.ErrMin;
    }

    // 步骤3: 增量式 PI 计算
    pi->DeltaOut = pi->Params.Kp * (pi->Error1 - pi->Error2) + pi->Params.Ki_Ts * pi->Error1;

    // 步骤4: 计算饱和前输出
    pi_out_temp = pi->Out + pi->DeltaOut;

    // 步骤5: 输出饱和处理
    float result;
    if (pi_out_temp > pi->Params.OutMax)       result = pi->Params.OutMax;
    else if (pi_out_temp < pi->Params.OutMin)  result = pi->Params.OutMin;
    else                                result = pi_out_temp;

    // 步骤6: 抗积分饱和 — 仅当未饱和时更新积分累加器
    if (pi_out_temp > pi->Params.OutMax || pi_out_temp < pi->Params.OutMin)
        pi->Out = result;
    else
        pi->Out = pi_out_temp;

    // 步骤7: 保存当前误差
    pi->Error2 = pi->Error1;

    return result;
}


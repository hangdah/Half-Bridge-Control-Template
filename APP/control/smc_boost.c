/**
 * @file smc_boost.c
 * @brief 继承自 Boost 的滑模控制算法
 * @details 提供电流内环和电压外环计算，保留原公式与时间步长语义，尚未完成半桥硬件验证。
 */

#include "smc_boost.h"

//=================================================================================================
// SMC_sat
//=================================================================================================
/**
 * @brief     SMC饱和函数，用于消除抖振。
 * @details   在边界层内部线性插值，在边界层外部硬切换。
 *            当 |x| < 1 时返回 x (线性区域)，
 *            否则返回 sign(x) (饱和区域)。
 * @param[in] x  归一化后的滑模面 (S / Phi)
 * @return    float  饱和函数输出, 范围 [-1, 1]
 */
static inline float SMC_sat(float x)
{
    if (x > 1.0f)       return 1.0f;
    else if (x < -1.0f) return -1.0f;
    else                return x;
}

static inline float SMC_Clamp(float value, float minValue, float maxValue)
{
    if (value > maxValue)       return maxValue;
    else if (value < minValue)  return minValue;
    else                        return value;
}

//=================================================================================================
// SMC_Reset
//=================================================================================================
/**
 * @brief     复位SMC控制器的内部状态。
 * @details   用于软启动入口或模式切换时，确保控制器从确定状态开始。
 *            等效控制D_eq清零，滑模面S清零，输出复位到最小占空比。
 * @param[inout] smc  指向SMC控制器结构体的指针。
 */
void SMC_Reset(SMController *smc)
{
    smc->Integral = 0.0f;
    smc->D_eq     = 0.0f;
    smc->U_sw     = 0.0f;
    smc->RawOut   = smc->Params.OutMin;
    smc->S        = 0.0f;
    smc->Out      = smc->Params.OutMin;
}

//=================================================================================================
// SMC_Compute
//=================================================================================================
/**
 * @brief     执行SMC电流内环的一个计算步骤。
 * @details   滑模面 S = IL_ref - IL (电流误差)。
 *            等效控制 D_eq = 1 - Vin/Vout (继承的 Boost 模型，半桥使用前需重新审查)。
 *            总控制律 D = D_eq + K * sat(S/Phi)，输出钳位到 [OutMin, OutMax]。
 *
 *            sat(x) = x (|x|<=1), sign(x) (|x|>1)。
 *            边界层Phi使控制器在滑模面附近连续调节，消除抖振。
 *
 * @param[inout] smc    指向SMC控制器结构体的指针 (状态就地更新)。
 * @param[in]    IL_ref 电流参考值 (来自电压外环PI)。
 * @param[in]    IL     电感电流测量值。
 * @param[in]    Vin    输入电压测量值 (用于等效控制计算)。
 * @param[in]    Vout   输出电压测量值 (用于等效控制计算)。
 * @return       float  饱和后的SMC控制器输出 (占空比)。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(SMC_Compute, ".TI.ramfunc")
#endif
float SMC_Compute(SMController *smc, float IL_ref, float IL, float Vin, float Vout)
{
    float phi;
    float result;

    // 步骤1: 计算滑模面 (电流误差)
    smc->S = IL_ref - IL;

    // 步骤2: 计算等效控制 D_eq = 1 - Vin/Vout (继承的 Boost 模型，半桥使用前需重新审查)
    // Vin/Vout无效时令D_eq=0，避免除零或错误的等效占空比
    if ((Vout > 0.5f) && (Vin > 0.0f) && (Vin < Vout))
    {
        smc->D_eq = 1.0f - Vin / Vout;
    }
    else
    {
        smc->D_eq = 0.0f;
    }

    // 步骤3: 合成总控制输出: D = D_eq + K * sat(S/Phi)
    phi = (smc->Params.Phi > 1.0e-6f) ? smc->Params.Phi : 1.0e-6f;
    smc->U_sw = smc->Params.K * SMC_sat(smc->S / phi);
    smc->RawOut = smc->D_eq + smc->U_sw;

    // 步骤4: 输出限幅
    result = SMC_Clamp(smc->RawOut, smc->Params.OutMin, smc->Params.OutMax);

    smc->Out = result;
    return result;
}

//=================================================================================================
// VoltageSMC_Compute (私有)
//=================================================================================================
/**
 * @brief     计算Boost电压外环SMC，输出电感电流参考I_Ref。
 * @details   使用上一拍实际占空比及应用层映射的输出电流 Iout。
 *            默认未选择该算法，参数仅沿用原低功率初调值。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(VoltageSMC_Compute, ".TI.ramfunc")
#endif
float VoltageSMC_Compute(SMController *smc,
                                float Vref,
                                float Vout,
                                float Iout,
                                float Duty,
                                float Cout,
                                float Ts)
{
    float error;
    float oldIntegral;
    float oneMinusDuty;
    float phi;
    float controlGain;

    if ((Cout <= 0.0f) || (Ts <= 0.0f))
    {
        return smc->Out;
    }

    error = Vref - Vout;
    oldIntegral = smc->Integral;
    smc->Integral += error * Ts;
    smc->Integral = SMC_Clamp(smc->Integral,
                              smc->Params.IntegralMin,
                              smc->Params.IntegralMax);

    smc->S = error + smc->Params.Lambda * smc->Integral;

    oneMinusDuty = 1.0f - Duty;
    oneMinusDuty = SMC_Clamp(oneMinusDuty, 0.05f, 1.0f);

    smc->D_eq = (Iout + Cout * smc->Params.Lambda * error) / oneMinusDuty;
    controlGain = Cout / oneMinusDuty;
    phi = (smc->Params.Phi > 1.0e-6f) ? smc->Params.Phi : 1.0e-6f;
    smc->U_sw = controlGain * smc->Params.K * SMC_sat(smc->S / phi);
    smc->RawOut = smc->D_eq + smc->U_sw;
    smc->Out = SMC_Clamp(smc->RawOut, smc->Params.OutMin, smc->Params.OutMax);

    // 输出饱和且误差仍推动积分向饱和方向发展时，撤销本次积分
    if (((smc->RawOut > smc->Params.OutMax) && (error > 0.0f)) ||
        ((smc->RawOut < smc->Params.OutMin) && (error < 0.0f)))
    {
        smc->Integral = oldIntegral;
        smc->S = error + smc->Params.Lambda * smc->Integral;
        smc->U_sw = controlGain * smc->Params.K * SMC_sat(smc->S / phi);
        smc->RawOut = smc->D_eq + smc->U_sw;
        smc->Out = SMC_Clamp(smc->RawOut, smc->Params.OutMin, smc->Params.OutMax);
    }

    return smc->Out;
}


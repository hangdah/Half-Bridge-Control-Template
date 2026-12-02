/**
 * @file smc_boost.h
 * @brief 继承自 Boost 的滑模控制算法
 * @details 提供电流内环和电压外环计算，保留原公式与时间步长语义，尚未完成半桥硬件验证。
 */

#ifndef APP_CONTROL_SMC_BOOST_H_
#define APP_CONTROL_SMC_BOOST_H_

/* 此处是继承的 Boost 模型，不能直接视为已经验证的半桥控制律。 */
typedef struct
{
    float   K;                  // 切换增益
    float   Phi;                // 边界层厚度 (消除抖振)
    float   Lambda;             // 积分滑模面系数 (电压外环使用)
    float   IntegralMax;        // 积分上限
    float   IntegralMin;        // 积分下限
    float   OutMax, OutMin;     // 输出限幅
} SMCParameters;

typedef struct
{
    SMCParameters Params;
    float   Integral;           // 误差积分状态 (电压外环使用)
    float   D_eq;               // 等效控制量 (Duty 或 I_Ref)
    float   U_sw;               // 切换控制量
    float   RawOut;             // 限幅前输出
    float   S;                  // 滑模面
    float   Out;                // 控制器输出
} SMController;

void SMC_Reset(SMController *smc);
float SMC_Compute(SMController *smc, float IL_ref, float IL, float Vin, float Vout);
float VoltageSMC_Compute(SMController *smc, float Vref, float Vout, float Iout,
                         float Duty, float Cout, float Ts);

#endif /* APP_CONTROL_SMC_BOOST_H_ */

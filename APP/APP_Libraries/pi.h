/**
 * @file pi.h
 * @brief 通用增量式 PI 算法
 * @details 参数保存在 Params，误差与输出历史保存在控制器实例中；Ki_Ts 是计算时直接使用的积分系数。
 */

#ifndef APP_CONTROL_PI_H_
#define APP_CONTROL_PI_H_

typedef struct
{
    float   Kp, Ki, Ki_Ts;       // PI 参数 (Kp, Ki, Ki*Ts预乘)
    float   OutMax, OutMin;      // 输出限幅
    float   ErrMax, ErrMin;      // 误差限幅 (ErrMax==0 且 ErrMin==0 时跳过误差钳位)
} PIParameters;

typedef struct
{
    PIParameters Params;
    float   Error1, Error2;      // 当前误差 / 前一拍误差
    float   Out, DeltaOut;       // 积分累加器 / 增量输出
} PIController;

void PI_Reset(PIController *pi);
float PI_ComputeIncremental_AntiWindup(PIController *pi, float ref, float fbk);

#endif /* APP_CONTROL_PI_H_ */

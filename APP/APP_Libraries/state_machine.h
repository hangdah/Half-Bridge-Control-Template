/**
 * @file state_machine.h
 * @brief 运行状态机与软启动
 * @details 维护 Init、Wait、Rise、Run、Err 状态，返回动作请求，由应用层执行 PWM 和指示灯操作。
 */

#ifndef APP_CONTROL_STATE_MACHINE_H_
#define APP_CONTROL_STATE_MACHINE_H_

#include "control_loop.h"
#include "protection.h"

typedef enum
{
    Init,//初始化
    Wait,//空闲等待
    Rise,//软启
    Run,//正常运行
    Err//故障
}STATE_M;

typedef enum
{
    SOFTSTART_ENABLE  = 0,  // 使能软启动
    SOFTSTART_DISABLE = 1   // 禁止软启动
}SOFTSTART_CTRL;

typedef struct
{
    uint16_t SoftStartEn, WaitTicks; // 软启动开关；Wait 计数严格大于该值才转换
    // 电压/电流初值、目标与每次慢速调用的步长；开环使用占空比目标与步长。
    float VStart, VTarget, VStep, IStart, ITarget, IStep, DutyTarget, DutyStep;
} StateParameters;

typedef struct
{
    StateParameters Params;
    uint16_t StateM, RiseInitialized, WaitCounter; // 当前状态、Rise 入口标志、等待计数
} StateMachineContext;

typedef struct
{
    // 前五项请求复位、写 PWM、使能、关断和初始指示；SetDuty 仅更新内部占空比。
    // SetDuty 本身不写寄存器，保持开环斜坡在下一次 ADC 中断更新 PWM 的原行为。
    uint16_t ResetLoops, UpdatePWM, EnablePWM, DisablePWM, InitLED, SetDuty;
} StateActions;

void State_M(StateMachineContext *state, uint16_t mode, float minDuty,
             ControlReferences *refs, FaultStatus *faults, StateActions *actions);

#endif /* APP_CONTROL_STATE_MACHINE_H_ */

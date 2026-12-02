/**
 * @file state_machine.c
 * @brief 运行状态机与软启动
 * @details 维护 Init、Wait、Rise、Run、Err 状态，返回动作请求，由应用层执行 PWM 和指示灯操作。
 */

#include "state_machine.h"
#include <string.h>

/* 本次状态机调用所需的数据视图，仅在本模块内使用，不持有硬件或完整应用对象。 */
typedef struct
{
    StateMachineContext *state;
    ControlReferences *refs;
    FaultStatus *faults;
    StateActions *actions;
    uint16_t mode;
    float minDuty;
} StateStep;

static void StateMInit(StateStep *p);
static void StateMWait(StateStep *p);
static void StateMRise(StateStep *p);
static void StateMControlConfigError(StateStep *p);
static uint16_t StateMRiseRampToTarget(float *value, float target, float step);
static uint16_t StateMRiseEnter(StateStep *p);
static uint16_t StateMRiseUpdate(StateStep *p, uint16_t rampEnabled);
static void StateMRun(StateStep *p);
static void StateMErr(StateStep *p);
static void ValInit(StateStep *p);

//=================================================================================================
// State_M
//=================================================================================================
/**
 * @brief     主状态机调度器。
 * @details   该函数充当一个分发器。根据 `p->state->StateM` 的当前值，
 *            它会调用当前状态（Init, Wait, Rise, Run, Err）对应的处理函数。
 *            它应该从一个慢速定时器中断（例如Timer1）中被周期性地调用。
 * @note 显式传入模块上下文和必要输入，不访问完整应用对象。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(StateMachine_Step, ".TI.ramfunc")
#endif
static void StateMachine_Step(StateStep *p)
{
    if (p->state->StateM != Rise)
    {
        p->state->RiseInitialized = 0U;
    }

    switch(p->state->StateM) {
        case Init: StateMInit(p); break;
        case Wait: StateMWait(p); break;
        case Rise: StateMRise(p); break;
        case Run:  StateMRun(p);  break;
        case Err:  StateMErr(p);  break;

        default:
            p->state->StateM = Init; // 或者转到 Err
            break;
    }
}

/*
 * =================================================================================================
 * 私有函数实现
 * =================================================================================================
 * @简介
 * 状态机内部辅助函数，保持文件私有，不供其他模块直接调用。
 */

//=================================================================================================
// ValInit (私有)
//=================================================================================================
/**
 * @brief     初始化/复位系统值，主要是清除故障标志。
 * @note 显式传入模块上下文和必要输入，不访问完整应用对象。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(ValInit, ".TI.ramfunc")
#endif
static void ValInit(StateStep *p)
{
    p->faults->Error = Error_NOERR;
}

//=================================================================================================
// StateMInit (私有)
//=================================================================================================
/**
 * @brief     `Init` (初始化) 状态的处理函数。
 * @details   这是上电后的初始状态。它会复位故障标志，设置一个初始的LED模式以指示
 *            系统处于初始化阶段，然后立即转换到 `Wait` (等待) 状态。
 * @note 显式传入模块上下文和必要输入，不访问完整应用对象。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(StateMInit, ".TI.ramfunc")
#endif
static void StateMInit(StateStep *p)
{
    ValInit(p);
    p->actions->InitLED = 1U;
//    p->actions->InitLED = 1U; LED2_OFF; LED3_OFF; LED4_OFF; LED5_OFF;
    p->state->StateM = Wait;
}

//=================================================================================================
// StateMWait (私有)
//=================================================================================================
/**
 * @brief     `Wait` (等待) 状态的处理函数。
 * @details   初始化后，系统会在此状态下停留一段预设的时间（约1.5秒）。这允许电源轨和
 *            外部组件稳定下来。如果在此期间没有发生故障，它将转换到 `Rise` (软启动) 状态。
 * @note 显式传入模块上下文和必要输入，不访问完整应用对象。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(StateMWait, ".TI.ramfunc")
#endif
static void StateMWait(StateStep *p)
{
    /* 等待计数保存在当前状态机实例中，满足原转换条件时才清零。 */
//    LED1_OFF; LED2_ON; LED3_OFF; LED4_OFF; LED5_OFF;
    p->state->WaitCounter++;
    // 等待约300次调用 (在5ms的中断周期下，约为1.5秒)
    if((p->state->WaitCounter > p->state->Params.WaitTicks) && (p->faults->Error == Error_NOERR)) {
        p->state->WaitCounter = 0; // 为下次进入此状态复位计数器
        p->state->StateM = Rise; // 转换到软启动状态
    }
}

//=================================================================================================
// StateMRise辅助函数（私有）
//=================================================================================================
/**
 * @brief     处理Rise状态中的控制配置错误。
 * @details   立即关闭PWM、记录配置错误，并将主状态机切换到Err状态。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(StateMControlConfigError, ".TI.ramfunc")
#endif
static void StateMControlConfigError(StateStep *p)
{
    // 先关闭PWM，再记录错误并进入故障状态
    p->actions->DisablePWM = 1U;
    setRegBits(p->faults->Error, Error_CTRL_MODE);
    p->state->RiseInitialized = 0U;
    p->state->StateM = Err;
}

/**
 * @brief     将指定变量按固定步长斜坡调整到目标值。
 * @details   同时支持上升和下降过程；到达或越过目标值时进行钳位并返回完成标志。
 * @return    1U表示已到达目标值，0U表示斜坡尚未完成。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(StateMRiseRampToTarget, ".TI.ramfunc")
#endif
static uint16_t StateMRiseRampToTarget(float *value, float target, float step)
{
    float nextValue;

    // 步长无效时直接设置目标值，避免斜坡无法结束
    if (step <= 0.0f)
    {
        *value = target;
        return 1U;
    }

    // 根据当前值与目标值的关系选择上升或下降
    if (*value < target)
    {
        nextValue = *value + step;
        // 防止最后一步超过目标值
        *value = (nextValue < target) ? nextValue : target;
    }
    else if (*value > target)
    {
        nextValue = *value - step;
        // 防止最后一步低于目标值
        *value = (nextValue > target) ? nextValue : target;
    }

    // 返回本次更新后是否已经到达目标值
    return (*value == target) ? 1U : 0U;
}

/**
 * @brief     执行Rise状态的首次进入初始化。
 * @details   复位全部PI/SMC控制器，设置当前控制模式的安全初值，然后更新并使能PWM。
 * @return    1U表示初始化成功，0U表示控制模式配置错误。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(StateMRiseEnter, ".TI.ramfunc")
#endif
static uint16_t StateMRiseEnter(StateStep *p)
{
    // 清除各控制器的历史状态，保证每次软启动条件一致
    p->actions->ResetLoops = 1U;

    // 先设置所有控制模式共用的安全初值
    p->refs->V_Ref = p->state->Params.VStart;
    p->refs->I_Ref = 0.0f;
    p->refs->Duty = p->minDuty;
    p->actions->SetDuty = 1U;

    // 单环模式需要从非零电流参考开始
    switch (p->mode)
    {
        case CTRL_MODE_DUAL_LOOP:
        case CTRL_MODE_OPEN_LOOP:
            break;

        case CTRL_MODE_SINGLE_LOOP:
            p->refs->I_Ref = p->state->Params.IStart;
            break;

        default:
            StateMControlConfigError(p);
            return 0U;
    }

    // 将安全占空比写入PWM后再使能输出
    p->actions->UpdatePWM = 1U;
    p->actions->EnablePWM = 1U;
    p->state->RiseInitialized = 1U;
    return 1U;
}

/**
 * @brief     更新当前控制模式对应的软启动变量。
 * @details   双环、单环和开环模式分别更新V_Ref、I_Ref和占空比u。
 *            禁用软启动时直接写入目标值。
 * @return    1U表示已到达目标值，0U表示尚未完成或发生配置错误。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(StateMRiseUpdate, ".TI.ramfunc")
#endif
static uint16_t StateMRiseUpdate(StateStep *p, uint16_t rampEnabled)
{
    float *value;
    float target;
    float step;

    // 根据控制模式选择需要调整的变量、目标值和步长
    switch (p->mode)
    {
        case CTRL_MODE_DUAL_LOOP:
            value = &p->refs->V_Ref;
            target = p->state->Params.VTarget;
            step = p->state->Params.VStep;
            break;

        case CTRL_MODE_SINGLE_LOOP:
            value = &p->refs->I_Ref;
            target = p->state->Params.ITarget;
            step = p->state->Params.IStep;
            break;

        case CTRL_MODE_OPEN_LOOP:
            p->actions->SetDuty = 1U;
            value = &p->refs->Duty;
            target = p->state->Params.DutyTarget;
            step = p->state->Params.DutyStep;
            break;

        default:
            StateMControlConfigError(p);
            return 0U;
    }

    // 禁用软启动时直接跳到当前模式的目标值
    if (rampEnabled == 0U)
    {
        *value = target;
        return 1U;
    }

    // 启用软启动时按配置步长逐次逼近目标值
    return StateMRiseRampToTarget(value, target, step);
}

//=================================================================================================
// StateMRise（私有）
//=================================================================================================
/**
 * @brief     `Rise`（软启动）状态处理函数。
 * @details   首次进入时初始化控制器和PWM；之后根据软启动配置更新当前模式的参考值。
 *            到达目标值后清除入口标志，并将主状态机切换到Run状态。
 * @note 显式传入模块上下文和必要输入，不访问完整应用对象。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(StateMRise, ".TI.ramfunc")
#endif
static void StateMRise(StateStep *p)
{
    uint16_t rampDone;

    // 每次重新进入Rise状态时只执行一次安全初始化
    if (p->state->RiseInitialized == 0U)
    {
        StateMRiseEnter(p);
        return;
    }

    // 根据软启动配置选择斜坡更新或直接设置目标值
    if (p->state->Params.SoftStartEn == SOFTSTART_ENABLE)
    {
        rampDone = StateMRiseUpdate(p, 1U);
    }
    else if (p->state->Params.SoftStartEn == SOFTSTART_DISABLE)
    {
        rampDone = StateMRiseUpdate(p, 0U);
    }
    else
    {
        StateMControlConfigError(p);
        return;
    }

    // 配置错误函数可能已经将状态切换到Err，避免继续进入Run
    if (p->state->StateM != Rise)
    {
        return;
    }

    // 当前模式到达目标值后结束软启动
    if (rampDone != 0U)
    {
        p->state->RiseInitialized = 0U;
        p->state->StateM = Run;
    }
}

//=================================================================================================
// StateMRun (私有)
//=================================================================================================
/**
 * @brief     `Run` (运行) 状态的处理函数。
 * @details   这是变换器的正常工作状态。高速控制环路（在ADC中断中）正在主动调节输出。
 *            此函数本身可以用于处理那些只应在正常运行时发生的低频任务，例如状态通信
 *            或根据外部命令调整操作。
 * @note 显式传入模块上下文和必要输入，不访问完整应用对象。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(StateMRun, ".TI.ramfunc")
#endif
static void StateMRun(StateStep *p)
{
//    LED1_OFF; LED2_OFF; LED3_OFF; LED4_ON; LED5_OFF; // 指示正常运行状态
    // 快速控制环仍由 ADC 中断执行，Run 状态本身不额外运行算法。
    // 此函数可用于处理任何特定于运行状态的、以较慢速率检查的逻辑。
}

//=================================================================================================
// StateMErr (私有)
//=================================================================================================
/**
 * @brief     `Err` (错误) 状态的处理函数。
 * @details   当任何保护机制检测到故障时，系统进入此状态。首要动作是立即禁用PWM以保护
 *            硬件。系统将保持在此状态（锁定故障），直到复位或执行特定的恢复操作。
 * @note 显式传入模块上下文和必要输入，不访问完整应用对象。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(StateMErr, ".TI.ramfunc")
#endif
static void StateMErr(StateStep *p)
{
//    LED1_OFF; LED2_OFF; LED3_OFF; LED4_OFF; LED5_ON; // 指示错误状态
    p->actions->DisablePWM = 1U;
    // 在实际应用中，您可能会在此处添加故障处理逻辑，
    // 例如锁定故障、延迟后尝试重启等。
}


#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(State_M, ".TI.ramfunc")
#endif
void State_M(StateMachineContext *state, uint16_t mode, float minDuty,
             ControlReferences *refs, FaultStatus *faults, StateActions *actions)
{
    StateStep step;
    // 每次先清空动作，再根据当前状态填写请求，避免沿用上一拍的使能或关断动作。
    memset(actions, 0, sizeof(*actions));
    step.state = state;
    step.refs = refs;
    step.faults = faults;
    step.actions = actions;
    step.mode = mode;
    step.minDuty = minDuty;
    StateMachine_Step(&step);
}

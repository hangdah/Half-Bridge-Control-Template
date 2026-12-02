/**
 * @file protection.c
 * @brief 软件保护检测
 * @details 维护过流、过压、欠压的连续计数及短路判断，返回关断请求，不直接写 PWM 寄存器。
 */

#include "protection.h"
#include "state_machine.h"

/* 将本次测量、状态和故障记录组合为私有调用视图，避免依赖完整应用对象。 */
typedef struct
{
    ProtectionContext *context;
    const Measurements *measurement;
    uint16_t *state;
    FaultStatus *faults;
    uint16_t TripCount;
} ProtectionStep;

static void SwOCP(ProtectionStep *p);
static void SwOVP(ProtectionStep *p);
static void SwUVP(ProtectionStep *p);

//=================================================================================================
// ShortOff
//=================================================================================================
/**
 * @brief     检测并处理输出短路情况。
 * @details   这是一个软件保护程序。如果输出电流超过一个高阈值，同时输出电压低于一个
 *            低阈值，则判定为短路故障，禁用PWM，并将状态机转换到错误状态。
 * @param[inout] p  指向主半桥控制器结构体的指针。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(Protection_ShortStep, ".TI.ramfunc")
#endif
static void Protection_ShortStep(ProtectionStep *p)
{
    // 使用应用层传入的物理测量值，算法不再依赖 ADC 通道编号。
    const float Iout = p->measurement->Iout;
    const float Vout = p->measurement->Vout;

    if((Iout > p->context->Params.ShortCurrent) && (Vout < p->context->Params.ShortVoltage)) {
        p->TripCount++;
        p->faults->Error = Error_OUT_SHORT;
        *p->state  = Err;
    }
}

//=================================================================================================
// SlowP
//=================================================================================================
/**
 * @brief     慢速软件保护任务的调度器。
 * @details   此函数调用所有基于时间的软件保护检测函数（过流、过压、欠压）。
 *            它被设计为以比主控制环路低的频率运行，通常与状态机一起在慢速定时器中断中调用。
 * @param[inout] p  指向主半桥控制器结构体的指针。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(Protection_SlowStep, ".TI.ramfunc")
#endif
static void Protection_SlowStep(ProtectionStep *p)
{
    SwOCP(p);
    SwOVP(p);
    SwUVP(p);
}


//=================================================================================================
// SwOCP (私有)
//=================================================================================================
/**
 * @brief     实现带延时的软件过流保护。
 * @details   检查电感电流(`IL`)是否超过定义阈值。为了防止由短暂瞬变引起的误触发，
 *            故障条件必须持续一定数量的调用次数（即一个时间延迟）后，才会触发故障。
 * @param[inout] p  指向主半桥控制器结构体的指针。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(SwOCP, ".TI.ramfunc")
#endif
static void SwOCP(ProtectionStep *p)
{
    // 使用应用层传入的物理测量值，算法不再依赖 ADC 通道编号。
    const float IL = p->measurement->IL;

    /* 连续故障计数保存在保护实例中，条件不满足时按原逻辑清零。 */ // 用于故障持续性计数的计数器
    if((IL > p->context->Params.MaxCurrent) && (*p->state == Run)) {
        p->context->OCPCnt++;
        if(p->context->OCPCnt > p->context->Params.OCPDelay) { // 如果条件持续超过100次调用
            p->context->OCPCnt = 0;
            p->TripCount++;
            setRegBits(p->faults->Error, Error_OCP); // 设置OCP故障标志
            *p->state = Err; // 转换到错误状态
        }
    } else {
        p->context->OCPCnt = 0; // 如果条件不满足，则复位计数器
    }
}

//=================================================================================================
// SwOVP (私有)
//=================================================================================================
/**
 * @brief     实现带延时的软件过压保护。
 * @details   检查输出电压(`Vout`)是否超过定义阈值。使用时间延迟以避免在瞬态事件期间
 *            发生错误触发。
 * @param[inout] p  指向主半桥控制器结构体的指针。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(SwOVP, ".TI.ramfunc")
#endif
static void SwOVP(ProtectionStep *p)
{
    // 使用应用层传入的物理测量值，算法不再依赖 ADC 通道编号。
    const float Vout = p->measurement->Vout;

    /* 连续故障计数保存在保护实例中，条件不满足时按原逻辑清零。 */
    if (Vout > p->context->Params.MaxVoltage) {
        p->context->OVPCnt++;
        if(p->context->OVPCnt > p->context->Params.OVPDelay)
        { // OVP可能更危险，所以延迟较短
            p->context->OVPCnt = 0;
            p->TripCount++;
            setRegBits(p->faults->Error, Error_OVP);
            *p->state = Err;
        }
    } else {
        p->context->OVPCnt = 0;
    }
}

//=================================================================================================
// SwUVP (私有)
//=================================================================================================
/**
 * @brief     实现带延时的软件欠压保护。
 * @details   检查在`Run`状态下，输出电压(`Vout`)是否低于定义阈值。这可能表示负载丢失
 *            或其他系统问题。时间延迟可以防止在大的负载阶跃期间发生误触发。
 * @param[inout] p  指向主半桥控制器结构体的指针。
 */
#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(SwUVP, ".TI.ramfunc")
#endif
static void SwUVP(ProtectionStep *p)
{
    // 使用应用层传入的物理测量值，算法不再依赖 ADC 通道编号。
    const float Vout = p->measurement->Vout;

    /* 连续故障计数保存在保护实例中，条件不满足时按原逻辑清零。 */
    if ((Vout < p->context->Params.MinVoltage) && (*p->state == Run)) {
        p->context->UVPCnt++;
        if(p->context->UVPCnt > p->context->Params.UVPDelay) {
            p->context->UVPCnt = 0;
            p->TripCount++;
            setRegBits(p->faults->Error, Error_UVP);
            *p->state = Err;
        }
    } else {
        p->context->UVPCnt = 0;
    }
}


#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(SlowP, ".TI.ramfunc")
#endif
uint16_t SlowP(ProtectionContext *protection, const Measurements *measurement,
                uint16_t *state, FaultStatus *faults)
{
    ProtectionStep step;
    // TripCount 记录本次检测需要执行的关断次数，具体硬件写入由调用方完成。
    step.context = protection;
    step.measurement = measurement;
    step.state = state;
    step.faults = faults;
    step.TripCount = 0U;
    Protection_SlowStep(&step);
    return step.TripCount;
}

#ifdef __TI_COMPILER_VERSION__
#pragma CODE_SECTION(ShortOff, ".TI.ramfunc")
#endif
uint16_t ShortOff(ProtectionContext *protection, const Measurements *measurement,
                uint16_t *state, FaultStatus *faults)
{
    ProtectionStep step;
    step.context = protection;
    step.measurement = measurement;
    step.state = state;
    step.faults = faults;
    step.TripCount = 0U;
    Protection_ShortStep(&step);
    return step.TripCount;
}

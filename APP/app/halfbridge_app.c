/**
 * @file halfbridge_app.c
 * @brief 半桥应用调度
 * @details 持有唯一运行实例，组织启动、采样、控制、状态机和硬件输出。
 */

#include "halfbridge_app.h"
#include "app_internal.h"
#include "app_defaults.h"
#include "board_system.h"
#include "epwm.h"
#include "timer1.h"
#include "led.h"
#include "telemetry.h"
#include <string.h>

/* 完整应用对象仅由本文件持有；其他模块只接收自身需要的数据和上下文。 */
typedef struct
{
    AdcValues adc;                  // 通道数值、标定参数及峰谷滤波历史
    Measurements measurement;       // 由 CH1～CH4 映射得到的 IL、Vout、Vin、Iout
    ControlContext control;          // 环路参数以及 PI/SMC 运行历史
    ControlReferences refs;          // 电压、电流和开环占空比参考
    StateMachineContext state;       // 状态机、软启动参数和等待计数
    ProtectionContext protection;    // 保护阈值和连续故障计数
    FaultStatus faults;              // 故障位标志
    TelemetryContext telemetry;      // 中断采集与后台发送共用的调试快照
    struct
    {
        float TBPRD, Ts, Duty;       // 时基周期计数、控制采样周期(s)、实际占空比
    } pwm;
} HalfBridgeController;

static HalfBridgeController halfbridge_converter;

#pragma CODE_SECTION(App_MapMeasurements, ".TI.ramfunc")
static void App_MapMeasurements(void)
{
    // 在应用层完成通道到物理量的映射；ADC 驱动和滤波模块只识别通道编号。
    halfbridge_converter.measurement.IL = halfbridge_converter.adc.CH1;
    halfbridge_converter.measurement.Vout = halfbridge_converter.adc.CH2;
    halfbridge_converter.measurement.Vin = halfbridge_converter.adc.CH3;
    halfbridge_converter.measurement.Iout = halfbridge_converter.adc.CH4;
}

#pragma CODE_SECTION(App_UpdatePWM, ".TI.ramfunc")
static void App_UpdatePWM(void)
{
    halfbridge_converter.pwm.Duty = halfbridge_converter.control.u;
    // 按现有 PWM 动作关系换算比较值；此处不额外限幅，保持原控制行为。
    PWM_Update((Uint16)(halfbridge_converter.pwm.TBPRD * halfbridge_converter.pwm.Duty));
}

void App_Init(void)
{
    AppDefaults defaults;
    Uint16 deadTime;

    // 1. 初始化系统和中断基础设施；main 中的全局中断仍关闭。
    Board_System_Init();
    /* 先冻结时基，再配置死区与控制对象，保持原有启动顺序。 */
    EPWM_TimeBase_Freeze();
    memset(&halfbridge_converter, 0, sizeof(halfbridge_converter));

    // 2. 计算运行时序并装入默认参数；先初始化采样，再初始化控制。
    halfbridge_converter.pwm.Ts = 0.5f / PWM_FREQ_HZ;
    halfbridge_converter.pwm.TBPRD = CPU_FREQ_HZ / (2.0f * PWM_FREQ_HZ);
    App_Defaults_Init(&defaults, halfbridge_converter.pwm.TBPRD, halfbridge_converter.pwm.Ts);
    ADC_Values_Init(&halfbridge_converter.adc, &defaults.Measurement);
    halfbridge_converter.pwm.Duty = defaults.Control.Params.MIN_Duty;
    deadTime = (Uint16)(PWM_DEADTIME_US * PWM_TICKS_PER_US);
    PWM_ConfigureDeadTime(deadTime, deadTime);
    Control_Init(&halfbridge_converter.control, &defaults.Control, halfbridge_converter.pwm.Ts);
    halfbridge_converter.state.Params = defaults.State;
    halfbridge_converter.protection.Params = defaults.Protection;

    // 依次初始化板级外设，此时 ePWM 时基和 Timer1 仍保持停止。
    LED_Init();
    Timer1_Init(CPU_FREQ_MHZ, SUPERVISORY_PERIOD_US, &Timer1_IRQn);
    EPWM1_Init((Uint16)halfbridge_converter.pwm.TBPRD);
    // 先通过 Trip 关闭两路 PWM，再配置 ADC 及中断源。
    PWM_Disable();
    ADC_Init(&adc_isr);
    Telemetry_Init(&halfbridge_converter.telemetry);
}

/* 初始化全部完成后启动时基；此处仍不清除 PWM 的 Trip 锁定。 */
void App_Start(void)
{
    Board_Start();
}

/* 前台空闲循环：执行可能耗时的格式化和发送，不放入 ADC 中断。 */
void App_Background(void)
{
    Telemetry_Service(&halfbridge_converter.telemetry);
}

#pragma CODE_SECTION(App_FastStep, ".TI.ramfunc")
void App_FastStep(Uint16 phase)
{
    uint16_t raw[4];
    // 快速链路：读取 → 滤波标定 → 物理量映射 → 控制计算 → PWM 更新。
    ADC_ReadSamples(phase, raw);
    if (phase == ADC_PHASE_VALLEY)
        Process_Valley_Samples(&halfbridge_converter.adc, raw);
    else
        Process_Peak_Samples(&halfbridge_converter.adc, raw);
    App_MapMeasurements();
    Control_Loop_Compute(&halfbridge_converter.control, &halfbridge_converter.measurement,
                         &halfbridge_converter.refs, halfbridge_converter.pwm.Duty);
    App_UpdatePWM();
#if DAC_DEBUG_ENABLE
    Telemetry_CaptureDuty(&halfbridge_converter.telemetry, halfbridge_converter.pwm.Duty);
#endif
}

void App_SampleOnly(void)
{
    uint16_t raw[4];
    // 备用 Timer0 路径仅更新采样值，不执行控制计算或 PWM 更新。
    ADC_ReadSamples(ADC_PHASE_VALLEY, raw);
    Process_Valley_Samples(&halfbridge_converter.adc, raw);
    App_MapMeasurements();
}

#pragma CODE_SECTION(App_CaptureSCI, ".TI.ramfunc")
void App_CaptureSCI(void)
{
#if SCI_COMM_ENABLE
    Telemetry_CaptureChannels(&halfbridge_converter.telemetry,
                              halfbridge_converter.adc.CH1, halfbridge_converter.adc.CH2,
                              halfbridge_converter.adc.CH3, halfbridge_converter.adc.CH4);
#endif
}

#pragma CODE_SECTION(App_SlowStep, ".TI.ramfunc")
void App_SlowStep(void)
{
    StateActions actions;
    // 慢速软件保护默认关闭；启用时仍在状态机处理前执行。
#if SOFTWARE_PROTECTION_ENABLE
    uint16_t tripCount = SlowP(&halfbridge_converter.protection, &halfbridge_converter.measurement,
                               &halfbridge_converter.state.StateM, &halfbridge_converter.faults);
    while (tripCount != 0U)
    {
        PWM_Disable();
        tripCount--;
    }
#endif
    // 状态机只计算状态和动作请求，下面由应用层按固定顺序执行硬件操作。
    State_M(&halfbridge_converter.state, halfbridge_converter.control.Params.CtrlMode,
             halfbridge_converter.control.Params.MIN_Duty, &halfbridge_converter.refs,
             &halfbridge_converter.faults, &actions);
    // 先复位控制历史，再处理关断和指示；更新比较值后才能清除 Trip 使能 PWM。
    if (actions.ResetLoops != 0U)
        Control_Reset(&halfbridge_converter.control);
    if (actions.DisablePWM != 0U)
        PWM_Disable();
    if (actions.InitLED != 0U)
        LED_ShowInit();
    if ((actions.UpdatePWM != 0U) || (actions.SetDuty != 0U))
        halfbridge_converter.control.u = halfbridge_converter.refs.Duty;
    if (actions.UpdatePWM != 0U)
        App_UpdatePWM();
    if (actions.EnablePWM != 0U)
        PWM_Enable();
}

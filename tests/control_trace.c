/* Deterministic inputs shared with the pre-refactor reference capture. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>

#ifdef LEGACY_BASELINE
#include "function.h"
static HalfBridgeController p;
extern unsigned int trip_count, enable_count, update_count;
#define ADC p.adc
#define CTL p.ctr
#define MODES p.flag
#define STATE p.flag
#define FAULT p.flag
#define REFS p.ctr
#define PI_PARAM(x) (x)
#define SM_PARAM(x) (x)
#define CONTROL_PARAM p.ctr
#define ADC_PARAM p.adc
static void init(void)
{
    halfbridge_converter_Init(&p);
    ADC_Values_Init(&p.adc);
    Control_Init(&p);
    trip_count = enable_count = update_count = 0U;
}
static float pwm_duty(void) { return p.pwm.Duty; }
static void set_softstart(uint16_t value) { p.flag.SoftStartEn = value; }
static void step_control(void) { Control_Loop_Compute(&p); PWM_Update(&p); }
static void step_state(void) { State_M(&p); }
static void sample(int peak, const uint16_t raw[4])
{
    AdcRegs.ADCRESULT0 = AdcRegs.ADCRESULT4 = (uint16_t)(raw[0] << 4);
    AdcRegs.ADCRESULT1 = AdcRegs.ADCRESULT5 = (uint16_t)(raw[1] << 4);
    AdcRegs.ADCRESULT2 = AdcRegs.ADCRESULT6 = (uint16_t)(raw[2] << 4);
    AdcRegs.ADCRESULT3 = AdcRegs.ADCRESULT7 = (uint16_t)(raw[3] << 4);
    if (peak) Process_Peak_Samples(&ADC); else Process_Valley_Samples(&ADC);
}
static void protect(int short_only)
{
    if (short_only) ShortOff(&p); else SlowP(&p);
}
#else
#include "app_defaults.h"
static struct
{
    AdcValues adc;
    ControlContext control;
    ControlReferences refs;
    StateMachineContext state;
    ProtectionContext protection;
    FaultStatus fault;
    float duty;
} p;
static unsigned int trip_count, enable_count, update_count;
#define ADC p.adc
#define CTL p.control
#define MODES p.control.Params
#define STATE p.state
#define FAULT p.fault
#define REFS p.refs
#define PI_PARAM(x) ((x).Params)
#define SM_PARAM(x) ((x).Params)
#define CONTROL_PARAM p.control.Params
#define ADC_PARAM p.adc.Params
static void init(void)
{
    AppDefaults defaults;
    memset(&p, 0, sizeof(p));
    App_Defaults_Init(&defaults, 3750.0f, 0.5f / 20000.0f);
    ADC_Values_Init(&ADC, &defaults.Measurement);
    Control_Init(&CTL, &defaults.Control, 0.5f / 20000.0f);
    p.state.Params = defaults.State;
    p.protection.Params = defaults.Protection;
    p.duty = CONTROL_PARAM.MIN_Duty;
    trip_count = enable_count = update_count = 0U;
}
static float pwm_duty(void) { return p.duty; }
static void set_softstart(uint16_t value) { p.state.Params.SoftStartEn = value; }
static Measurements measurements(void)
{
    Measurements m = { ADC.CH1, ADC.CH2, ADC.CH3, ADC.CH4 };
    return m;
}
static void step_control(void)
{
    Measurements m = measurements();
    Control_Loop_Compute(&CTL, &m, &REFS, p.duty);
    p.duty = CTL.u;
}
static void step_state(void)
{
    StateActions a;
    State_M(&STATE, MODES.CtrlMode, CONTROL_PARAM.MIN_Duty, &REFS, &FAULT, &a);
    if (a.ResetLoops) Control_Reset(&CTL);
    if (a.DisablePWM) trip_count++;
    if (a.UpdatePWM || a.SetDuty) CTL.u = REFS.Duty;
    if (a.UpdatePWM) { p.duty = CTL.u; update_count++; }
    if (a.EnablePWM) enable_count++;
}
static void sample(int peak, const uint16_t raw[4])
{
    if (peak) Process_Peak_Samples(&ADC, raw); else Process_Valley_Samples(&ADC, raw);
}
static void protect(int short_only)
{
    Measurements m = measurements();
    trip_count += short_only ? ShortOff(&p.protection, &m, &STATE.StateM, &FAULT)
                             : SlowP(&p.protection, &m, &STATE.StateM, &FAULT);
}
#endif

static int checkpoint(int i)
{
    return i == 0 || i == 1 || i == 19 || i == 20 || i == 39 || i == 63;
}

static void control_traces(void)
{
    int mode, inner, outer, i;
    for (mode = 0; mode < 4; mode++)
    for (inner = 0; inner < 2; inner++)
    for (outer = 0; outer < 2; outer++)
    {
        init();
        MODES.CtrlMode = mode == 3 ? 99U : (uint16_t)mode;
        MODES.InnerLoopMode = (uint16_t)inner;
        MODES.OuterLoopMode = (uint16_t)outer;
        REFS.V_Ref = 24.0f;
        REFS.I_Ref = 1.0f;
        CTL.u = 0.35f;
        if (mode == 3) CONTROL_PARAM.VoltageLoopDivider = 0U;
        if (inner && outer) SM_PARAM(CTL.I_SMC_Loop).Phi = 0.0f;
        for (i = 0; i < 64; i++)
        {
            ADC.CH1 = (float)((i % 13) - 4) * 0.33f;
            ADC.CH2 = i % 11 == 0 ? 0.25f : (float)(18 + i % 9);
            ADC.CH3 = i % 17 == 0 ? -1.0f : 12.0f;
            ADC.CH4 = 0.5f + (float)(i % 7) * 0.2f;
            if (mode == 3 && i == 12) CONTROL_PARAM.Cout = 0.0f;
            if (mode == 3 && i == 13) CONTROL_PARAM.Cout = 1.0e-3f;
            step_control();
            if (checkpoint(i))
                printf("C %d %d %d %d %.9g %.9g %u %.9g %.9g %.9g %.9g %.9g %.9g %.9g\n",
                       mode, inner, outer, i, CTL.u, REFS.I_Ref, CTL.VoltageLoopCounter,
                       CTL.VoltageLoopTs, CTL.I_Loop.Error1, CTL.I_Loop.Out,
                       CTL.V_Loop.Out, CTL.I_SMC_Loop.Out,
                       CTL.V_SMC_Loop.Integral, CTL.V_SMC_Loop.Out);
        }
    }
}

static void measurement_traces(void)
{
    int i;
    uint16_t raw[4];
    init();
    ADC_PARAM.CH1_Gain = -2.0f;
    ADC_PARAM.CH2_Gain = 3.0f;
    ADC_PARAM.CH3_Gain = 4.0f;
    ADC_PARAM.CH4_Gain = 5.0f;
    for (i = 0; i < 64; i++)
    {
        raw[0] = (uint16_t)((i * 137) % 4096);
        raw[1] = (uint16_t)(4095 - raw[0]);
        raw[2] = (uint16_t)((i * 73) % 4096);
        raw[3] = (uint16_t)((i * 51) % 4096);
        sample(i % 2, raw);
        if (checkpoint(i))
            printf("M %d %.9g %.9g %.9g %.9g %.9g %.9g\n", i,
                   ADC.CH1, ADC.CH2, ADC.CH3, ADC.CH4,
                   ADC.ValleyFilter.CH4, ADC.PeakFilter.CH4);
    }
}

static void state_traces(void)
{
    int mode, soft, i, last;
    for (mode = 0; mode < 4; mode++)
    for (soft = 0; soft < 3; soft++)
    {
        init();
        MODES.CtrlMode = mode == 3 ? 99U : (uint16_t)mode;
        set_softstart((uint16_t)soft);
        CTL.V_Loop.Out = 2.0f;
        CTL.I_Loop.Out = 0.5f;
        CTL.VoltageLoopCounter = 7U;
        last = -1;
        for (i = 0; i < 450; i++)
        {
            step_state();
            if (i == 305 && mode == 0 && soft == 0) REFS.V_Ref = 30.0f;
            if (i == 0 || i == 300 || i == 301 || i == 302 || i == 303 || i == 304 ||
                i == 306 || i == 449 || last != STATE.StateM)
                printf("S %d %d %d %u %u %u %.9g %.9g %.9g %.9g %u %u %u %.9g %u\n",
                       mode, soft, i, STATE.StateM, FAULT.Error, STATE.RiseInitialized,
                       REFS.V_Ref, REFS.I_Ref, CTL.u, pwm_duty(),
                       enable_count, trip_count, update_count, CTL.I_Loop.Out,
                       CTL.VoltageLoopCounter);
            last = STATE.StateM;
        }
    }
}

static void protection_traces(void)
{
    int kind, i;
    for (kind = 0; kind < 4; kind++)
    {
        init();
        STATE.StateM = Run;
        ADC.CH1 = kind == 0 ? 16.0f : 0.0f;
        ADC.CH2 = kind == 1 ? 151.0f : (kind == 2 ? 24.0f : 30.0f);
        if (kind == 3)
        {
            ADC.CH4 = 16.0f;
            ADC.CH2 = 7.0f;
            FAULT.Error = Error_OVP;
        }
        for (i = 1; i <= 103; i++)
        {
            protect(kind == 3);
            if (i == 1 || i == 20 || i == 21 || i == 100 || i == 101 || i == 103)
                printf("F %d %d %u %u %u\n", kind, i, STATE.StateM, FAULT.Error, trip_count);
        }
        /* A healthy call resets all delayed checks, including legacy static counters. */
        ADC.CH1 = ADC.CH4 = 0.0f;
        ADC.CH2 = 30.0f;
        protect(0);
    }
}

static void pi_traces(void)
{
    int i;
    init();
    PI_PARAM(CTL.I_Loop).ErrMax = 0.25f;
    PI_PARAM(CTL.I_Loop).ErrMin = -0.25f;
    for (i = 0; i < 16; i++)
    {
        float out = PI_ComputeIncremental_AntiWindup(&CTL.I_Loop, i < 8 ? 5.0f : -5.0f, 0.0f);
        printf("P %d %.9g %.9g %.9g %.9g\n", i, out, CTL.I_Loop.Error1, CTL.I_Loop.Error2, CTL.I_Loop.DeltaOut);
    }
}

int main(void)
{
    control_traces();
    measurement_traces();
    state_traces();
    protection_traces();
    pi_traces();
    return 0;
}

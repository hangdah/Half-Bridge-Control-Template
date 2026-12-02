#include "halfbridge_app.h"
#include "app_internal.h"
#include "app_defaults.h"
#include "telemetry.h"
#include "board_system.h"
#include "epwm.h"
#include "timer1.h"
#include "led.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static char events[4096];
static Uint16 pending, last_compare;
static ControlContext *seen_control;
static ControlReferences *seen_refs;
static StateMachineContext *seen_state;
static AdcValues *seen_adc;
#if SCI_COMM_ENABLE
static char uart[80];
static SCIA_Debug *seen_sci;
#endif
static DAC_Status dac_status = DAC_STATUS_OK;
static unsigned int dac_sends;
static unsigned char last_dac;

static void record(const char *event)
{
    assert(strlen(events) + strlen(event) < sizeof(events));
    strcat(events, event);
}
static void expect(const char *expected)
{
    if (strcmp(events, expected) != 0)
        fprintf(stderr, "expected: %s\nactual:   %s\n", expected, events);
    assert(strcmp(events, expected) == 0);
    events[0] = '\0';
}

void Board_System_Init(void) { record("system;"); }
void Board_Start(void) { record("start;"); }
void Board_ProtectedBegin(void) { record("protected_begin;"); }
void Board_ProtectedEnd(void) { record("protected_end;"); }
void Board_AckGroup1(void) { record("ack;"); }
void Board_AckExternalGroup1(void) { record("external_ack;"); }
void EPWM_TimeBase_Freeze(void) { record("freeze;"); }
void PWM_ConfigureDeadTime(Uint16 red, Uint16 fed)
{
    assert(red == 150U && fed == 150U);
    record("deadtime;");
}
void EPWM1_Init(Uint16 period) { assert(period == 3750U); record("pwm_init;"); }
void PWM_Disable(void) { record("disable;"); }
void PWM_Enable(void) { record("enable;"); }
void PWM_Update(Uint16 compare)
{
    assert(compare == (Uint16)(3750.0f * seen_control->u));
    last_compare = compare;
    record("compare;");
}
void EPWM_Acknowledge(void) { record("pwm_ack;"); }
void LED_Init(void) { record("led_init;"); }
void LED_Heartbeat(void) { record("heartbeat;"); }
void LED_ShowInit(void) { record("init_led;"); }
void LED_CommunicationToggle(void) { record("communication_led;"); }
void LED_ExternalToggle(void) { record("external_led;"); }
void Timer1_Init(float frequency, float period, PINT handler)
{
    assert(frequency == 150.0f && period == 5000.0f && handler == Timer1_IRQn);
    record("timer1_init;");
}
void ADC_Init(PINT handler) { assert(handler == adc_isr); record("adc_init;"); }
Uint16 ADC_GetPendingPhase(void)
{
    record("pending;");
    if (pending & 1U) return ADC_PHASE_VALLEY;
    if (pending & 2U) return ADC_PHASE_PEAK;
    return ADC_PHASE_NONE;
}
void ADC_ReadSamples(Uint16 phase, uint16_t raw[4])
{
    raw[0] = phase == ADC_PHASE_VALLEY ? 2000U : 1000U;
    raw[1] = 3000U;
    raw[2] = 4000U;
    raw[3] = 500U;
    record(phase == ADC_PHASE_VALLEY ? "read1;" : "read2;");
}
void ADC_ClearSequence(Uint16 phase)
{
    pending &= (Uint16)~phase;
    record(phase == ADC_PHASE_VALLEY ? "clear1;" : "clear2;");
}
#if SCI_COMM_ENABLE
void SCIA_Init(Uint32 baud) { assert(baud == 115200UL); record("sci_init;"); }
void SCIA_SendString(const char *message)
{
    assert(strlen(message) < sizeof(uart));
    strcpy(uart, message);
    record("uart;");
}
#endif
DAC_Status TLV5620_Init(void) { record("dac_init;"); return DAC_STATUS_OK; }
DAC_Status DAC_SetChannelData(unsigned char channel, unsigned char range, unsigned char data)
{
    assert(channel == 0U && range == 0U);
    last_dac = data;
    dac_sends++;
    record("dac_send;");
    return dac_status;
}

/* Link-time spies observe actual application orchestration, then execute real modules. */
void __real_ADC_Values_Init(AdcValues *, const MeasurementParameters *);
void __wrap_ADC_Values_Init(AdcValues *adc, const MeasurementParameters *params)
{
    seen_adc = adc;
    record("measurement_init;");
    __real_ADC_Values_Init(adc, params);
}
void __real_Control_Init(ControlContext *, const ControlDefaults *, float);
void __wrap_Control_Init(ControlContext *control, const ControlDefaults *defaults, float Ts)
{
    seen_control = control;
    record("control_init;");
    __real_Control_Init(control, defaults, Ts);
}
void __real_Process_Valley_Samples(AdcValues *, const uint16_t *);
void __wrap_Process_Valley_Samples(AdcValues *adc, const uint16_t *raw)
{
    assert(adc == seen_adc);
    record("valley;");
    __real_Process_Valley_Samples(adc, raw);
}
void __real_Process_Peak_Samples(AdcValues *, const uint16_t *);
void __wrap_Process_Peak_Samples(AdcValues *adc, const uint16_t *raw)
{
    assert(adc == seen_adc);
    record("peak;");
    __real_Process_Peak_Samples(adc, raw);
}
void __real_Control_Loop_Compute(ControlContext *, const Measurements *, ControlReferences *, float);
void __wrap_Control_Loop_Compute(ControlContext *control, const Measurements *m,
                                 ControlReferences *refs, float previousDuty)
{
    assert(control == seen_control);
    assert(m->IL == seen_adc->CH1 && m->Vout == seen_adc->CH2);
    assert(m->Vin == seen_adc->CH3 && m->Iout == seen_adc->CH4);
    seen_refs = refs;
    record("control;");
    __real_Control_Loop_Compute(control, m, refs, previousDuty);
}
void __real_State_M(StateMachineContext *, uint16_t, float, ControlReferences *, FaultStatus *, StateActions *);
void __wrap_State_M(StateMachineContext *state, uint16_t mode, float minimum,
                    ControlReferences *refs, FaultStatus *fault, StateActions *actions)
{
    seen_state = state;
    seen_refs = refs;
    record("state;");
    __real_State_M(state, mode, minimum, refs, fault, actions);
}
void __real_Control_Reset(ControlContext *);
void __wrap_Control_Reset(ControlContext *control)
{
    record("reset;");
    __real_Control_Reset(control);
}
#if SCI_COMM_ENABLE
void __real_SCIA_Debug_Capture(SCIA_Debug *, float, float, float, float);
void __wrap_SCIA_Debug_Capture(SCIA_Debug *sci, float a, float b, float c, float d)
{
    seen_sci = sci;
    record("capture;");
    __real_SCIA_Debug_Capture(sci, a, b, c, d);
}
#endif
void __real_DacDebug_DataGet(_DacDebug *, float);
void __wrap_DacDebug_DataGet(_DacDebug *dac, float value)
{
    record("dac_capture;");
    __real_DacDebug_DataGet(dac, value);
}

#if SCI_COMM_ENABLE
#define CAPTURE "capture;"
#else
#define CAPTURE ""
#endif
#if DAC_DEBUG_ENABLE
#define DAC_CAPTURE "dac_capture;"
#else
#define DAC_CAPTURE ""
#endif

static void application_test(void)
{
    int i;
    App_Init();
    expect("system;freeze;measurement_init;deadtime;control_init;led_init;timer1_init;"
           "pwm_init;disable;adc_init;"
#if SCI_COMM_ENABLE
           "sci_init;"
#endif
#if DAC_DEBUG_ENABLE
           "dac_init;"
#endif
    );
    App_Start();
    expect("start;");
    Timer1_IRQn();
    expect("protected_begin;heartbeat;state;init_led;protected_end;");
    assert(seen_state->StateM == Wait);
    seen_control->I_Loop.Out = 0.6f;
    seen_control->VoltageLoopCounter = 7U;
    for (i = 0; i < 301; i++)
    {
        Timer1_IRQn();
        expect("protected_begin;heartbeat;state;protected_end;");
    }
    assert(seen_state->StateM == Rise);
    Timer1_IRQn();
    expect("protected_begin;heartbeat;state;reset;compare;enable;protected_end;");
    assert(seen_control->I_Loop.Out == 0.0f && seen_control->VoltageLoopCounter == 0U);
    assert(last_compare == 375U && seen_refs->V_Ref == 12.0f);
    Timer1_IRQn();
    expect("protected_begin;heartbeat;state;protected_end;");
    assert(fabsf(seen_refs->V_Ref - 12.24f) < 0.00001f);

    pending = 3U;
    adc_isr();
    expect("pending;read1;valley;control;compare;" DAC_CAPTURE "clear1;" CAPTURE "ack;");
    assert(pending == 2U);
    adc_isr();
    expect("pending;read2;peak;control;compare;" DAC_CAPTURE "clear2;" CAPTURE "ack;");
    assert(pending == 0U);
    adc_isr();
    expect("pending;" CAPTURE "ack;");
    Timer0_IRQn();
    expect("read1;valley;ack;");
    epwm1_isr();
    expect("pwm_ack;");
    EXTI1_IRQn();
    expect("external_ack;");
    EXTI2_IRQn();
    expect("external_led;external_ack;");

#if SCI_COMM_ENABLE
    seen_sci->UpdateDiv = 1U;
    seen_sci->Prescaler = 0U;
    seen_sci->Request = 0U;
    App_CaptureSCI();
    expect("capture;");
    assert(seen_sci->data_1 == seen_adc->CH3 && seen_sci->data_2 == seen_adc->CH2);
    assert(seen_sci->data_3 == seen_adc->CH1 && seen_sci->data_4 == seen_adc->CH4);
    App_Background();
    expect("uart;communication_led;");
    assert(strstr(uart, "\r\n") != 0 && seen_sci->Request == 0U);
#endif
    seen_state->StateM = Err;
    Timer1_IRQn();
    expect("protected_begin;heartbeat;state;disable;protected_end;");
}

static void services_test(void)
{
    _DacDebug dac;
    unsigned int sends;
#if SCI_COMM_ENABLE
    SCIA_Debug sci;
    SCIA_Debug_Init(&sci, 1U);
    SCIA_Debug_Capture(&sci, 1.25f, -2.5f, 0.0f, 123.125f);
    expect("capture;");
    assert(sci.Request == 1U);
    SCIA_Debug_Capture(&sci, 9.0f, 9.0f, 9.0f, 9.0f);
    expect("capture;");
    assert(sci.DroppedFrames == 1U && sci.data_1 == 1.25f);
    SCIA_Debug_Service(&sci);
    expect("uart;communication_led;");
    assert(strcmp(uart, "1.250,-2.500,0.000,123.125\r\n") == 0 && sci.Request == 0U);
#endif
    assert(DacDebug_Init(&dac, 0.0f, 1.0f, 1U, 0U, 0U) == DAC_STATUS_OK);
    DacDebug_DataGet(&dac, 0.5f);
    expect("dac_capture;");
    assert(dac.Code == 128U && dac.Request == 1U);
    assert(DacDebug_Service(&dac) == DAC_STATUS_OK);
    expect("dac_send;");
    assert(last_dac == 128U && dac.Request == 0U);
    DacDebug_DataGet(&dac, 1.0f);
    expect("dac_capture;");
    dac_status = DAC_STATUS_SPI_TIMEOUT;
    assert(DacDebug_Service(&dac) == DAC_STATUS_SPI_TIMEOUT);
    expect("dac_send;");
    assert(dac.ErrorCount == 1U && dac.Enabled == 0U);
    sends = dac_sends;
    assert(DacDebug_Service(&dac) == DAC_STATUS_DISABLED && dac_sends == sends);
}

int main(void)
{
    application_test();
    services_test();
    puts("PASS: application startup, ISR ordering, channel mapping, state actions and telemetry.");
    return 0;
}

/**
 * @file    main.c
 * @brief   half-bridge application entry point
 * @author  dah
 */

#include "function.h"
#include "adc.h"
#include "timer1.h"
#include "epwm.h"
#include "led.h"
#include "dac.h"
#include "sci.h"
#include "DSP2833x_Device.h"
#include "DSP2833x_Examples.h"
#include <stdint.h>
#include <string.h>

#define CPU_FREQ_MHZ               150.0f
#define SUPERVISORY_PERIOD_US      5000.0f

extern Uint16 RamfuncsLoadStart;
extern Uint16 RamfuncsLoadSize;
extern Uint16 RamfuncsRunStart;

static HalfBridgeController halfbridge_converter;

HalfBridgeController *GetHalfBridgeHandle(void)
{
    return &halfbridge_converter;
}

void main(void)
{
    Uint16 pwm_tbprd;

    // Initialize the DSP core and copy time-critical functions to RAM.
    DINT;
    InitSysCtrl();

#ifdef _FLASHOK
    memcpy((uint16_t *)&RamfuncsRunStart,
           (uint16_t *)&RamfuncsLoadStart,
           (unsigned long)&RamfuncsLoadSize);
    InitFlash();
#endif

    // Initialize the CPU and PIE interrupt infrastructure.
    InitPieCtrl();
    IER = 0x0000;
    IFR = 0x0000;
    InitPieVectTable();

    EALLOW;
    PieCtrlRegs.PIEACK.all = 0xFFFF;
    EDIS;

    /*
     * Control_Init() currently writes ePWM dead-band registers through
     * PWM_Values_Init(), so freeze the ePWM time base before control setup.
     */
    EPWM_TimeBase_Freeze();
    halfbridge_converter_Init(&halfbridge_converter);
    ADC_Values_Init(&halfbridge_converter.adc);
    Control_Init(&halfbridge_converter);
    pwm_tbprd = (Uint16)Get_TBPRD(&halfbridge_converter);

    // Configure board peripherals while keeping all time bases stopped.
    LED_Init();
    Timer1_Init(CPU_FREQ_MHZ, SUPERVISORY_PERIOD_US);
    EPWM1_Init(pwm_tbprd);

    // Disable both ePWM outputs before enabling any interrupt source.
    PWM_Disable();
    ADC_Init();

#if SCI_COMM_ENABLE
    SCIA_Init(SCIA_DEFAULT_BAUD);
    SCIA_Debug_Init(&SCIA_Debug_1, SCIA_DEBUG_UPDATE_DIV);
#endif

#if DAC_DEBUG_ENABLE
    TLV5620_Init();
    DacDebug_Init(&DAC_Debug_1, 0.0f, 0.7f, 20U, 0U, 0U);
#endif

    // Keep the power stage disabled while starting the scheduler.
    PWM_Disable();
    IFR = 0x0000;

    EALLOW;
    PieCtrlRegs.PIEACK.all = 0xFFFF;
    EDIS;

    EPWM_TimeBase_Start();
    Timer1_Start();

    EINT;
    ERTM;

    for (;;)
    {
#if DAC_DEBUG_ENABLE
        DacDebug_Service(&DAC_Debug_1);
#endif

#if SCI_COMM_ENABLE
        // SCI字符串转换和发送仅在后台执行
        SCIA_Debug_Service(&SCIA_Debug_1);
#endif
    }
}

/**
 * @file board_system.c
 * @brief DSP 系统启动与中断基础操作
 * @details 负责 RAM 函数复制、PIE 初始化和时基启动，全局中断开关仍在 main 中。
 */

#include "board_system.h"
#include "epwm.h"
#include "timer1.h"
#include <stdint.h>
#include <string.h>

extern Uint16 RamfuncsLoadStart;
extern Uint16 RamfuncsLoadSize;
extern Uint16 RamfuncsRunStart;

void Board_System_Init(void)
{
    // 初始化 DSP 核心，并将需要在 RAM 中运行的函数从 Flash 复制到 RAM。
    InitSysCtrl();

#ifdef _FLASHOK
    memcpy((uint16_t *)&RamfuncsRunStart,
           (uint16_t *)&RamfuncsLoadStart,
           (unsigned long)&RamfuncsLoadSize);
    InitFlash();
#endif

    // 初始化 CPU 和 PIE 中断基础配置，此处不打开全局中断。
    InitPieCtrl();
    IER = 0x0000;
    IFR = 0x0000;
    InitPieVectTable();

    EALLOW;
    PieCtrlRegs.PIEACK.all = 0xFFFF;
    EDIS;
}

void Board_Start(void)
{
    // 启动 ePWM 时基和 Timer1 前再次保持功率输出关闭，并清除残留中断标志。
    PWM_Disable();
    IFR = 0x0000;

    EALLOW;
    PieCtrlRegs.PIEACK.all = 0xFFFF;
    EDIS;

    EPWM_TimeBase_Start();
    Timer1_Start();
}


#pragma CODE_SECTION(Board_AckGroup1, ".TI.ramfunc")
void Board_AckGroup1(void) { PieCtrlRegs.PIEACK.all = PIEACK_GROUP1; }
void Board_AckExternalGroup1(void) { PieCtrlRegs.PIEACK.bit.ACK1 = 1; }
#pragma CODE_SECTION(Board_ProtectedBegin, ".TI.ramfunc")
void Board_ProtectedBegin(void) { EALLOW; }
#pragma CODE_SECTION(Board_ProtectedEnd, ".TI.ramfunc")
void Board_ProtectedEnd(void) { EDIS; }

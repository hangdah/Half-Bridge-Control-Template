/**
 * @file timer0.c
 * @brief 备用 CPU Timer0 驱动
 * @details 保留现有时钟、周期及中断配置；当前主启动流程未启用此模块。
 */

/*
 * timer0.c
 *
 *  Created on: 2025年8月5日
 *      Author: da
 */

#include "timer0.h"
#include "led.h"


// Timer0_Init 函数保持不变
void Timer0_Init(float Freq, float Period, PINT handler)
{
    EALLOW;
    SysCtrlRegs.PCLKCR3.bit.CPUTIMER0ENCLK = 1; // CPU Timer 0
    EDIS;

    EALLOW;
    PieVectTable.TINT0 = handler;
    EDIS;

    // CPU Timer 0
    CpuTimer0.RegsAddr = &CpuTimer0Regs;
    CpuTimer0Regs.PRD.all  = 0xFFFFFFFF;
    CpuTimer0Regs.TPR.all  = 0;
    CpuTimer0Regs.TPRH.all = 0;
    CpuTimer0Regs.TCR.bit.TSS = 1;
    CpuTimer0Regs.TCR.bit.TRB = 1;
    CpuTimer0.InterruptCount = 0;

    ConfigCpuTimer(&CpuTimer0, Freq, Period);
    CpuTimer0Regs.TCR.bit.TSS=0;

    IER |= M_INT1;
    PieCtrlRegs.PIEIER1.bit.INTx7 = 1;

    EINT;
    ERTM;
}


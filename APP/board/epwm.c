/**
 * @file epwm.c
 * @brief ePWM 板级驱动
 * @details 负责时基、动作、死区、ADC 触发及 Trip 关断；占空比到比较值的换算在应用层完成。
 */

/*
 * epwm.c
 *
 *  Created on: 2025年8月5日
 *      Author: da
 */

#include "epwm.h"
#include "exit.h"
#include "led.h"
#include "DSP2833x_Device.h"
#include "DSP2833x_Examples.h"

#pragma CODE_SECTION(EPwm1A_SetCompare, ".TI.ramfunc")

void EPwm1A_SetCompare(Uint16 val)
{
    EPwm1Regs.CMPA.half.CMPA = val;  //设置占空比
}
void EPwm1B_SetCompare(Uint16 val)
{
    EPwm1Regs.CMPB = val;  //设置占空比
}
void EPwm2A_SetCompare(Uint16 val)
{
    EPwm2Regs.CMPA.half.CMPA = val;  //设置占空比
}
void EPwm2B_SetCompare(Uint16 val)
{
    EPwm2Regs.CMPB = val;  //设置占空比
}
void EPwm3A_SetCompare(Uint16 val)
{
    EPwm3Regs.CMPA.half.CMPA = val;  //设置占空比
}
void EPwm3B_SetCompare(Uint16 val)
{
    EPwm3Regs.CMPB = val;  //设置占空比
}
void EPwm4A_SetCompare(Uint16 val)
{
    EPwm4Regs.CMPA.half.CMPA = val;  //设置占空比
}
void EPwm4B_SetCompare(Uint16 val)
{
    EPwm4Regs.CMPB = val;  //设置占空比
}
void EPwm5A_SetCompare(Uint16 val)
{
    EPwm5Regs.CMPA.half.CMPA = val;  //设置占空比
}
void EPwm5B_SetCompare(Uint16 val)
{
    EPwm5Regs.CMPB = val;  //设置占空比
}
void EPwm6A_SetCompare(Uint16 val)
{
    EPwm6Regs.CMPA.half.CMPA = val;  //设置占空比
}
void EPwm6B_SetCompare(Uint16 val)
{
    EPwm6Regs.CMPB = val;  //设置占空比
}



/* 配置 ePWM1；tbprd 由应用根据系统时钟和 PWM 频率计算，单位为 TBCLK 计数。 */
void EPWM1_Init(Uint16 tbprd){

    InitEPwm1Gpio();
    //初始化时基模块
    // 禁止向其他模块输出同步信号。
    EPwm1Regs.TBCTL.bit.SYNCOSEL = TB_SYNC_DISABLE;
    // 禁止相位同步装载，ePWM1 使用自身时基运行。
    EPwm1Regs.TBCTL.bit.PHSEN = TB_DISABLE;
    EPwm1Regs.TBPHS.half.TBPHS = 0;
    EPwm1Regs.TBCTR = 0x0000;
    EPwm1Regs.TBPRD = tbprd;
    EPwm1Regs.TBCTL.bit.CTRMODE = TB_COUNT_UPDOWN;
    EPwm1Regs.TBCTL.bit.HSPCLKDIV = TB_DIV1;
    EPwm1Regs.TBCTL.bit.CLKDIV = TB_DIV1;
    EPwm1Regs.TBCTL.bit.PRDLD = TB_SHADOW;

    //初始化比较模块，CC
    // 使用影子寄存器，在零点或周期点装载比较值，装载时刻由下方配置决定。
    EPwm1Regs.CMPCTL.bit.SHDWAMODE = CC_SHADOW;     //影子装载模式
    EPwm1Regs.CMPCTL.bit.SHDWBMODE = CC_SHADOW;     //影子装载
    EPwm1Regs.CMPCTL.bit.LOADAMODE = CC_CTR_ZERO_PRD;   //CTR = 0与CTR = PRD时装载
    EPwm1Regs.CMPCTL.bit.LOADBMODE = CC_CTR_ZERO_PRD;   //CTR = 0与CTR = PRD时装载

    //初始化动作模块，AQ
    // 向上计数匹配时清零，向下计数匹配时置位，形成中心对齐波形。
    EPwm1Regs.AQCTLA.bit.ZRO = AQ_NO_ACTION;
    EPwm1Regs.AQCTLA.bit.CAU = AQ_CLEAR;
    EPwm1Regs.AQCTLA.bit.CAD = AQ_SET;

    EPwm1Regs.AQCTLB.bit.ZRO = AQ_NO_ACTION;
    EPwm1Regs.AQCTLB.bit.CBU = AQ_CLEAR;
    EPwm1Regs.AQCTLB.bit.CBD = AQ_SET;

    // 初始化死区模块：以 A 为输入生成带死区的互补输出，延时值在启动阶段单独写入。
    EPwm1Regs.DBCTL.bit.OUT_MODE = DB_FULL_ENABLE;      // 同时使能上升沿和下降沿死区延时
    EPwm1Regs.DBCTL.bit.POLSEL = DB_ACTV_HIC;           // 高有效互补极性；实际驱动极性仍须结合硬件确认
    EPwm1Regs.DBCTL.bit.IN_MODE = DBA_ALL;      //
    //初始化斩波模块，PC

    //错误联防模块，TZ
    EPwm1Regs.TZSEL.bit.OSHT1 = TZ_ENABLE;          // TZ1 触发单次锁定关断，需显式清除 OST 后才允许恢复输出
    EPwm1Regs.TZCTL.bit.TZA = TZ_FORCE_LO;          // 错误事件发生时，强制ePWM1A低状态
    EPwm1Regs.TZCTL.bit.TZB = TZ_FORCE_LO;          // 错误事件发生时，强制ePWM1B低状态
    EPwm1Regs.TZCLR.all = 0xffff;                   // TZ中断标志位全部清0；
    EPwm1Regs.TZEINT.all = 0;                       // 中断均不使能；

    // ePWM产生SOCA信号 (用于波谷采样)
    EPwm1Regs.ETSEL.bit.SOCAEN = 1;        // 使能 ePWM1 的 SOCA 事件
    EPwm1Regs.ETSEL.bit.SOCASEL = ET_CTR_ZERO; // <--- BUG修复: 在计数器为0时触发 (波谷)
    EPwm1Regs.ETPS.bit.SOCAPRD = ET_1ST;     // 每个事件都触发

    // ePWM产生SOCB信号 (用于波峰采样)
    EPwm1Regs.ETSEL.bit.SOCBEN = 1;        // <--- BUG修复: 使能 ePWM1 的 SOCB 事件 (不是SOCAEN)
    EPwm1Regs.ETSEL.bit.SOCBSEL = ET_CTR_PRD;  // <--- BUG修复: 在计数器等于周期值时触发 (波峰) (不是SOCASEL)
    EPwm1Regs.ETPS.bit.SOCBPRD = ET_1ST;     // <--- BUG修复: 设置SOCB的预分频 (不是SOCAPRD)

    EDIS;

}

void EPWM_TimeBase_Freeze(void)
{
    EALLOW;                                                // 允许访问受保护寄存器
    SysCtrlRegs.PCLKCR0.bit.TBCLKSYNC = 0;                // 冻结所有ePWM模块的时基计数器
    EDIS;                                                  // 禁止访问受保护寄存器
}

void EPWM_TimeBase_Start(void)
{
    EALLOW;                                                // 允许访问受保护寄存器
    SysCtrlRegs.PCLKCR0.bit.TBCLKSYNC = 1;                // 解除冻结，使所有ePWM时基计数器开始工作
    EDIS;                                                  // 禁止访问受保护寄存器
}



//=================================================================================================
// PWM_Disable
//=================================================================================================
/**
 * @brief     使用跳闸区(Trip-Zone)模块快速、可靠地禁用PWM输出。
 * @details   此函数强制一个单次跳闸事件，使ePWM输出进入预设的安全状态（通常是低电平）。
 *            这是在发生故障时关闭功率级最快、最可靠的方法。
 */
#pragma CODE_SECTION(PWM_Disable, ".TI.ramfunc")
void PWM_Disable(void) { EALLOW; EPwm1Regs.TZFRC.bit.OST = 1; EDIS; }

//=================================================================================================
// PWM_Enable
//=================================================================================================
/**
 * @brief     在跳闸事件后重新使能PWM输出。
 * @details   清除跳闸区模块中的单次跳闸标志，允许PWM恢复正常运行。
 */
#pragma CODE_SECTION(PWM_Enable, ".TI.ramfunc")
void PWM_Enable(void) { EALLOW; EPwm1Regs.TZCLR.bit.OST = 1; EDIS; }


/* 应用层负责将占空比换算为比较值；驱动只将该比较值写入 CMPA 影子寄存器。 */
#pragma CODE_SECTION(PWM_Update, ".TI.ramfunc")
void PWM_Update(Uint16 compare)
{
    EALLOW;
    EPwm1Regs.CMPA.half.CMPA = compare;
    EDIS;
}

/* red/fed 为上升沿、下降沿延时计数；时间到计数的换算由应用层完成。 */
void PWM_ConfigureDeadTime(Uint16 red, Uint16 fed)
{
    EALLOW;
    EPwm1Regs.DBRED = red;
    EPwm1Regs.DBFED = fed;
    EDIS;
}

#pragma CODE_SECTION(EPWM_Acknowledge, ".TI.ramfunc")
/* 保留备用 ePWM 中断的处理顺序：清外设 INT 标志，再应答 PIE 第 3 组。 */
void EPWM_Acknowledge(void)
{
    EPwm1Regs.ETCLR.bit.INT = 1;
    PieCtrlRegs.PIEACK.all = PIEACK_GROUP3;
}

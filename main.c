/**
 * @file    main.c
 * @brief   半桥控制模板主入口
 * @author  dah
 */

#include "halfbridge_app.h"
#include "board_system.h"

/*
 * ========================= 参数与模式配置指南 =========================
 * 本段是配置索引，不是第二套配置代码。main() 只负责启动与后台循环，
 * 不要在这里另建控制器或 defaults 对象；请到下面指定的原赋值位置修改。
 * 当前公式、标定和默认值继承自 Boost，尚未完成半桥适配与硬件验证。
 *
 * 一、先找到两个配置入口
 *   APP/config/app_defaults.c -> App_Defaults_Init()
 *     控制模式、PI/SMC、采样标定、软启动目标、软件保护阈值。
 *   APP/APP_Libraries/board_config.h
 *     时钟、PWM 频率、死区、慢速节拍、SCI/DAC 和保护编译开关。
 *   修改源码默认值后，需要重新编译、下载并重新启动，App_Init() 才会装入。
 *   各模块的 .h 均在 APP/APP_Libraries/，相应 .c 按职责放在各子目录。
 *
 * 二、选择主控制模式：修改 defaults->Control.Params.CtrlMode
 *   CTRL_MODE_OPEN_LOOP   = 2：开环，软启动调整占空比，不执行反馈调节。
 *   CTRL_MODE_SINGLE_LOOP = 1：电流单环，软启动调整 I_Ref，内环输出占空比。
 *   CTRL_MODE_DUAL_LOOP   = 0：电压电流双环，软启动调整 V_Ref；这是当前默认值。
 *     双环中，电压外环生成 I_Ref，电流内环再生成占空比。
 *   不要依靠数字记忆模式，配置时优先使用上述枚举名称。
 *
 *   环路算法在同一函数中选择：
 *     defaults->Control.Params.InnerLoopMode = INNER_LOOP_PI 或 INNER_LOOP_SMC；
 *     defaults->Control.Params.OuterLoopMode = OUTER_LOOP_PI 或 OUTER_LOOP_SMC。
 *   当前内外环默认都是 PI。外环选择仅在双环模式生效；开环不使用这两个选择。
 *   双环可组合两种内环与两种外环；SMC 仍是继承的 Boost 模型，需另行适配。
 *
 *   例如，要选择“电流单环 PI”，在 App_Defaults_Init() 的原赋值处改为：
 *     defaults->Control.Params.CtrlMode      = CTRL_MODE_SINGLE_LOOP;
 *     defaults->Control.Params.InnerLoopMode = INNER_LOOP_PI;
 *   然后配置下面的电流软启动初值、目标和步长，不必改 main() 或中断函数。
 *
 * 三、设置软启动及参考目标：app_defaults.c 文件顶部的 RISE_* 宏
 *   双环：RISE_V_REF_START=12.0f、RISE_V_TARGET=24.0f、RISE_V_REF_STEP=0.24f。
 *         单位分别为 V、V、V/次慢速调用，最终目标装入 State.VTarget。
 *   单环：RISE_I_REF_START=0.6f、RISE_I_TARGET=2.0f、RISE_I_REF_STEP=0.02f。
 *         单位分别为 A、A、A/次慢速调用，最终目标装入 State.ITarget。
 *   开环：从 Control.Params.MIN_Duty 起步，RISE_D_TARGET=0.5f，RISE_D_STEP=0.005f。
 *         占空比使用 0～1 的比例值；0.5 表示 50%，不是写 50。
 *   上述宏装入 defaults->State 对应字段；要修改任意目标，优先改其 RISE_* 来源。
 *
 *   defaults->State.SoftStartEn：
 *     SOFTSTART_ENABLE  = 0：启用逐步斜坡，当前默认如此；注意这里 0 表示启用。
 *     SOFTSTART_DISABLE = 1：不执行逐步斜坡，但仍保留 Wait 和 Rise 首次初始化，
 *                            首次初始化之后的下一次慢速调用才直接设置目标。
 *   defaults->State.WaitTicks=300：Wait 中计数严格大于该值才转入 Rise，约等待 1.5 s。
 *   步长和等待时间都依赖 SUPERVISORY_PERIOD_US，当前每 5 ms 调用一次慢速任务。
 *   Rise 期间参考值由状态机更新；进入 Run 后，状态机不再继续爬升这些参考值。
 *
 * 四、配置 PI、SMC 和输出限幅：仍在 App_Defaults_Init() 中修改
 *   defaults->Control.I_PI：电流内环 PI 参数，输出单位为占空比。
 *     Kp=487.0020f/tbprd，Ki=1143478.4318f/tbprd，Ki_Ts=Ki*Ts；
 *     OutMin=0.1f、OutMax=0.7f；ErrMin=ErrMax=0 表示跳过误差限幅。
 *   defaults->Control.V_PI：电压外环 PI 参数，输出单位为电流参考 A。
 *     Kp=0.3583f、Ki=80.5714、Ki_Ts=Ki*Ts；
 *     OutMin=0、OutMax=3.0f；ErrMin=-5.0f、ErrMax=5.0f，误差单位为 V。
 *   Ki_Ts 才是每拍计算直接使用的积分系数；在线改 Ki 不会自动更新 Ki_Ts。
 *
 *   defaults->Control.I_SMC：电流内环 SMC，K=0.05f、Phi=0.5f；
 *     输出上下限在初始化时取 Control.Params.MIN_Duty/MAX_Duty。
 *   defaults->Control.V_SMC：电压外环 SMC，K=100、Phi=1、Lambda=50；
 *     IntegralMin=-0.1f、IntegralMax=0.1f，OutMin=0、OutMax=2.4f A。
 *     K/Phi 控制切换项，Lambda 和 IntegralMin/Max 用于电压外环积分滑模面。
 *   defaults->Control.Params.Cout=1.0e-3f：输出电容，单位 F，应对应实际硬件。
 *   defaults->Control.Params.VoltageLoopDivider=20：仅外环 SMC 每 20 次快速调用执行一次；
 *     PI 外环不使用此分频。当前快速调用约 40 kHz，分频后名义调用频率约 2 kHz。
 *     SMC 使用的时间步长仍按 Ts*0.5*VoltageLoopDivider 计算，保留了原代码额外的 0.5，
 *     因此它不等于上述名义调用间隔；调频/调分频时需单独审查，不能当作已校正公式。
 *
 *   Control.Params.MIN_Duty/MAX_Duty 当前为 0.1f/0.7f，并不是 PWM 写入前的统一限幅器。
 *   修改占空比范围时，需同步核对 I_PI.OutMin/OutMax、I_SMC.OutMin/OutMax，
 *   以及开环的起始/目标占空比；修改外环电流上限时，核对 V_PI 和 V_SMC 的各自限幅。
 *   不要只改一个 MIN/MAX 字段，就认为所有模式的输出都已跟随改变。
 *
 * 五、采样通道与标定：defaults->Measurement
 *   CH1_Gain/Offset、CH2_Gain/Offset、CH3_Gain/Offset、CH4_Gain/Offset 各自独立。
 *   当前 CH1/CH4 的 Gain=-3.6458f、Offset=6.1978f；
 *        CH2/CH3 的 Gain=16.311f、Offset=-0.7392f。
 *   换算：通道值 = Gain × 滤波后的 ADC 电压 + Offset；ADC 电压由原始码值乘 3.0f/4095.0f。
 *   Measurement.Alpha=0.001f 是一阶 IIR 新采样权重；峰、谷两套滤波历史分别保存。
 *   通道物理用途在 APP/app/halfbridge_app.c 的 App_MapMeasurements() 中统一映射：
 *     CH1=IL(A)、CH2=Vout(V)、CH3=Vin(V)、CH4=Iout(A)。
 *   改接线或物理用途时需核对 ADC 驱动映射、标定和此处物理量映射，不能只改字段注释。
 *
 * 六、时钟、PWM 和慢速节拍：修改 board_config.h 中的原宏定义
 *   CPU_FREQ_HZ=150000000.0f、CPU_FREQ_MHZ=150.0f：用于换算和 Timer 配置；
 *     这两个常量不会自行改变 InitSysCtrl() 的 PLL 设置，必须与实际系统时钟一致。
 *   PWM_FREQ_HZ=20000.0f：20 kHz；当前增减计数，TBPRD=CPU_FREQ_HZ/(2*PWM_FREQ_HZ)=3750。
 *   每个 PWM 周期峰、谷各计算一次，control.Ts=0.5/PWM_FREQ_HZ=25 us。
 *   PWM_DEADTIME_US=1.0f、PWM_TICKS_PER_US=150.0f：死区计数为两者之积，当前写入 150。
 *   SUPERVISORY_PERIOD_US=5000.0f：Timer1 周期，单位 us；改变后需同步核对等待和斜坡步长。
 *   ADC_MODCLK=3：ADC 时钟分频配置，不是通道编号；硬件时序参数需按实际板卡确认。
 *   改变系统时钟时，也需核对 PWM_TICKS_PER_US、SCIA_LSPCLK_HZ 等关联时钟常量。
 *   _FLASHOK 当前有定义；启动使用 #ifdef 判断，设成 0 仍会复制 RAM 函数并执行 InitFlash()。
 *
 * 七、调试输出与软件保护开关：board_config.h，以下三个开关均为 1 开、0 关
 *   SCI_COMM_ENABLE=1：启用串口；SCIA_DEFAULT_BAUD=115200，SCIA_LSPCLK_HZ=37500000。
 *     SCIA_DEBUG_UPDATE_DIV=400：每 400 次采集调用尝试保存快照，忙时会丢帧；
 *     CSV 列顺序固定为 CH3、CH2、CH1、CH4，字符串转换和发送都在后台完成。
 *   DAC_DEBUG_ENABLE=0：默认关闭；启用后观察实际 pwm.Duty。
 *     DAC_DEBUG_MIN/MAX=0/0.7、DAC_DEBUG_UPDATE_DIV=20、CHANNEL=0、RANGE=0；
 *     分频单位为快速调用次数，后台实际发送速度还受前台执行时间影响。
 *   SOFTWARE_PROTECTION_ENABLE=0：默认不调用慢速保护；设为 1 只接入 SlowP() 的
 *     过流、过压、欠压检查，不会自动接入 ShortOff() 短路检查。
 *   这三个开关使用 #ifndef，可通过 CCS 工程预定义宏覆盖默认值。
 *
 *   保护阈值在 app_defaults.c 的 defaults->Protection 中：
 *     MaxCurrent=15 A（IL 过流）、MaxVoltage=150 V、MinVoltage=25 V（Vout）；
 *     ShortCurrent=15 A（Iout）、ShortVoltage=7.5 V（Vout）。
 *     OCPDelay=100、OVPDelay=20、UVPDelay=100 为连续调用次数门限，不是毫秒数；
 *     计数严格大于门限才触发。过流/欠压只在 Run 判断，过压不受 Run 状态限制。
 *     注意默认欠压阈值 25 V 高于默认双环目标 24 V，启用软件保护前必须统一实际指标。
 *
 * 八、CCS 查看和在线调参
 *   完整对象是 halfbridge_app.c 文件私有的 halfbridge_converter；
 *   在该文件作用域添加 Watch/Expressions，App_Init() 结束后运行字段才完成装载。
 *   常用字段（以下省略 halfbridge_converter. 前缀）：
 *     control.Params.CtrlMode/InnerLoopMode/OuterLoopMode：当前模式与算法。
 *     control.I_Loop.Params / control.V_Loop.Params：PI 参数；各自 Out/Error1/Error2 为历史。
 *     control.I_SMC_Loop.Params / control.V_SMC_Loop.Params：SMC 参数。
 *     refs.V_Ref / refs.I_Ref：电压/电流参考；双环 I_Ref 会被外环每次计算覆盖。
 *     control.u：最终占空比；开环进入 Run 后如需直接调占空比，观察/修改此字段。
 *       refs.Duty 供软启动使用，Run 中修改它不会自动同步到 control.u。
 *     adc.CH1～CH4、adc.Params：采样结果和标定；state.StateM、state.Params：状态与软启动。
 *     faults.Error、protection.Params、telemetry.SCI/DAC：故障、保护参数和调试服务状态。
 *   调参前先在安全状态暂停；改变 Ki 需核对 Ki_Ts，改变时钟/频率需重新初始化。
 *   模式切换没有自动复位、重新软启动流程；不要将运行时直接改模式当作完整切换操作。
 *   MPPT、备用 Timer0 和外部按键中断尚未接入主流程，不能通过设置 CtrlMode 自动启用。
 * =====================================================================
 */

void main(void)
{
    // 初始化期间保持全局中断关闭，避免外设和运行对象尚未就绪时进入中断。
    DINT;
    App_Init();
    App_Start();
    // 外设与时基就绪后统一打开全局中断；PWM 仍由状态机控制是否使能。
    EINT;
    ERTM;

    for (;;)
    {
        // 主循环仅执行后台调试发送；快速控制在 ADC 中断中完成。
        App_Background();
    }
}

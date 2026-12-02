# dah_halfbridge_control_template

基于 TI C2000 **TMS320F28335** 的半桥数字控制工程模板，由原 Boost 升压变换器控制模板逐步迁移而来。工程使用 Code Composer Studio（CCS）开发，保留 ePWM、ADC、CPU Timer、Trip-Zone、SCI 和外部 DAC 等基础模块，作为后续半桥控制开发的起点。

## 当前迁移状态

当前已按应用调度、控制算法、板级驱动、调试服务和配置分层。`main.c` 只负责全局中断边界和应用入口；采样统一为 `CH1`～`CH4`，硬件读取与滤波标定分离；保留原标定参数，修正峰值 CH4 误用电压标定的问题，控制公式和硬件配置保持原有实现。下文的默认参数、控制模式和运行流程均描述继承的 Boost 源码现状，不代表已验证的半桥配置。

- `.project` 中的工程名为 `dah_halfbridge_control_template`；`APP/app/halfbridge_app.c` 保存唯一的私有控制器实例，通过明确的任务入口连接算法和驱动；不再提供全局句柄 Getter 或汇总头文件。
- 原 Boost 平台的开环和 PI 闭环验证结果仅作历史参考；半桥 PWM、采样、控制算法及保护尚未完成适配与硬件验证。
- 后续需结合实际半桥拓扑和驱动电路确认 PWM 引脚、上下管极性、互补关系、死区、调制方式、采样映射、启动流程和故障关断方式，再调整控制模型与参数。
- 当前不预设半桥的具体应用、调制策略或控制目标；这些内容将在后续代码修改前确认。

> 本项目直接控制功率器件，错误的采样标定、PWM 极性、占空比或保护配置可能损坏硬件。首次运行请断开功率级或禁止 PWM 输出，确认波形和保护逻辑后，再使用限流电源进行低压测试。

代码注释使用中文，重点说明模块职责、数据所有权、启动与中断顺序、参数单位及硬件操作边界。应用源码和头文件保持 UTF-8 编码，保留各文件原有换行格式。

## 继承的工程框架

- 面向 TMS320F28335，系统时钟为 150 MHz，使用硬件 FPU32。
- ePWM1 工作在增减计数模式，默认开关频率为 20 kHz，占空比限制为 0.1～0.7。
- ePWM 在计数器谷值和峰值分别触发 ADC，实现每个 PWM 周期两次同步采样和控制计算。
- 支持开环、电流单环、电压电流双环三种控制结构。
- 电流内环和电压外环均提供 PI/滑模控制（SMC）选择，其中 PI 为默认环路算法。
- 开环、电流单环 PI 和电压电流双环 PI 曾在原 Boost 实验平台完成验证；SMC 尚未进行硬件验证，半桥控制尚未验证。
- 提供上电等待、软启动、运行和故障锁定状态机。
- 使用 ePWM Trip-Zone 实现 PWM 强制关断，并预留软件过流、过压、欠压和短路保护。
- 支持 SCI-A 串口调试输出和 TLV5620 外部 DAC 波形观察。
- 提供扰动观察法（P&O）MPPT 算法模块，便于后续接入光伏控制，但当前未接入主控制流程。

## 当前默认配置（继承自 Boost，待半桥适配）

控制模式、PI/SMC、标定、软启动和保护默认值集中在 `APP/config/app_defaults.c`；硬件时钟、PWM 频率、死区及功能开关位于 `APP/APP_Libraries/board_config.h`。当前默认值如下：

| 项目 | 默认值 |
| --- | --- |
| 主控制模式 | 电压电流双环 `CTRL_MODE_DUAL_LOOP` |
| 电流内环 | PI `INNER_LOOP_PI` |
| 电压外环 | PI `OUTER_LOOP_PI` |
| 软启动 | 启用 |
| 双环电压参考 | 12 V → 24 V，每 5 ms 增加 0.24 V |
| PWM 频率 | 20 kHz |
| 控制计算频率 | 约 40 kHz |
| 占空比范围 | 0.1～0.7 |
| Timer1 周期 | 5 ms |
| 上电等待时间 | 约 1.5 s |
| SCI-A | 启用，115200 baud |
| TLV5620 DAC 调试 | 关闭 |

启动后 PWM 首先由单次 Trip 事件保持关闭。状态机经过 `Init -> Wait -> Rise` 后才清除 Trip 并启用输出；在当前双环 PI 模式下，电压参考从 12 V 按每 5 ms 增加 0.24 V，最终到达 24 V。

## 软件架构

应用层持有私有 `HalfBridgeController`，其中按职责组合采样、控制、状态机、保护、PWM 和调试对象。算法只接收自身上下文和必要的输入；驱动不引用应用对象。应用头文件统一放在 `APP/APP_Libraries/`，源码仍按职责分目录；通过模块头文件了解接口，通过对应源码查看实现。

| 目录 | 职责与边界 |
| --- | --- |
| `APP/app` | 启动编排、中断适配、快慢任务、物理量映射、执行输出请求 |
| `APP/control` | 采样滤波标定、PI、Boost SMC、控制模式调度、状态机、保护、MPPT；可脱离 TI 头文件编译 |
| `APP/board` | F28335 系统启动与外设寄存器操作；不依赖应用、控制或服务层 |
| `APP/services` | SCI 快照、CSV 格式化、DAC 映射与后台发送；调用板级驱动 |
| `APP/config` | 应用默认参数初始化；板级配置宏位于 `APP_Libraries/board_config.h`，运行历史不存放在配置模块 |

```text
main.c
  ├─ DINT：关闭全局中断
  ├─ App_Init()：系统与 RAM 函数复制 → 冻结时基 → 数据/参数初始化 → 外设初始化
  ├─ App_Start()：保持 PWM 关闭，清除中断标志，启动 ePWM 时基和 Timer1
  ├─ EINT / ERTM：开启全局中断和实时调试
  └─ for (;;) -> App_Background()：DAC 服务 → SCI 服务

ADC 中断 -> App_FastStep()
  └─ 原始码值读取 → 峰/谷滤波标定 → CH 到物理量映射 → 控制计算
     → PWM 比较值更新 → DAC 调试采集 → 清除对应 SEQ 标志
     → SCI 调试采集 → PIE 应答

Timer1 中断 -> App_SlowStep()
  └─ LED 心跳 → 状态机 → 复位控制器 / 更新参考值 / 更新和使能 PWM 等请求
```

ADC 保留 SEQ1 优先的 `if/else if` 行为：同时有两个标志时每次仅处理一个；没有有效序列标志时仍执行原有 SCI 采集和 PIE 应答。控制计算仍在每次有效 ADC 采样后执行，不新增 Run 状态门控。

状态机通过 `StateActions` 返回请求，应用按复位、关断、指示、更新 PWM、使能 PWM 的顺序执行。保护返回关断请求次数，应用执行 Trip；保护模块不写硬件。等待、保护计数器属于各自的上下文，保留原累计和复位条件。

实时性要求较高的 ADC 中断、控制算法和状态机函数通过 `.TI.ramfunc` 段放到 RAM 中运行；Flash 构建时由启动代码完成复制。

## 主要功能

### 1. PWM 与同步采样

ePWM1 采用中心对齐 PWM：

- `TBCTR = 0` 时产生 SOCA，触发 ADC SEQ1，处理谷值采样；
- `TBCTR = TBPRD` 时产生 SOCB，触发 ADC SEQ2，处理峰值采样；
- 两次 ADC 中断都会执行采样、控制计算和 PWM 更新，因此快速控制路径的调用频率约为 40 kHz；
- ePWM1A/1B 使用硬件死区模块，当前 `DBRED` 和 `DBFED` 均写入 150 个 TBCLK，约为 1 μs；
- TZ1 配置为单次 Trip 输入，触发后 ePWM1A/1B 均被强制拉低。

### 2. ADC 数据处理

ADC 工作在双序列器、同步采样模式。以下是当前软件使用结果寄存器的关系，不代表对硬件接线的重新定义：

| ADC 结果 | 通用通道 | 原应用默认用途 |
| --- | --- | --- |
| `ADCRESULT0` / `ADCRESULT4` | `CH1` | 电感电流 `IL` |
| `ADCRESULT1` / `ADCRESULT5` | `CH2` | 输出电压 `Vout` |
| `ADCRESULT2` / `ADCRESULT6` | `CH3` | 输入电压 `Vin` |
| `ADCRESULT3` / `ADCRESULT7` | `CH4` | 输出电流 `Iout` |

采样值经过一阶 IIR 滤波和线性标定后转换为物理量。标定关系为：

```text
物理量 = Gain × ADC 输入电压 + Offset
```

`AdcValues` 定义在 `APP/APP_Libraries/measurement.h`，保存四路数值、`Params` 标定参数和独立的峰值、谷值滤波历史。`ADC_Values_Init(adc, params)` 装入默认标定并清零历史；采样处理函数接收 `AdcValues *` 及四路原始 12 位码值，不访问寄存器。峰值 CH4 使用自身标定。

默认标定沿用原平台：CH1、CH4 为 `Gain=-3.6458, Offset=6.1978`，CH2、CH3 为 `Gain=16.311, Offset=-0.7392`；`MeasurementParameters.Alpha` 默认为 `0.001f`。通道编号不绑定电压或电流含义，实际单位由标定决定，移植前应重新校准。应用层 `App_MapMeasurements()` 显式实现上表映射，控制和保护接收 `Measurements` 中的物理量。

### 3. 控制模式

在 `APP/config/app_defaults.c` 中配置 `Control.Params.CtrlMode`、`InnerLoopMode` 和 `OuterLoopMode`，启动时装入运行对象。控制模式调度位于 `APP/control/control_loop.c`，通用 PI 与 Boost SMC 分别位于 `pi.c` 和 `smc_boost.c`。

| 控制模式 | 说明 | 软启动目标 |
| --- | --- | --- |
| `CTRL_MODE_OPEN_LOOP` | 不执行反馈控制，直接给定占空比 | `u: 0.1 -> 0.5` |
| `CTRL_MODE_SINGLE_LOOP` | 电流 PI 或 SMC 单环 | `I_Ref: 0.6 A -> 2.0 A` |
| `CTRL_MODE_DUAL_LOOP` | 电压外环生成电流参考，电流内环生成占空比 | `V_Ref: 12 V -> 24 V` |

PI 控制器采用增量式计算并带输出限幅。开环、电流单环 PI 和电压电流双环 PI 的既有验证仅针对原 Boost 实验平台。SMC 已实现电流内环和电压外环，但尚未完成硬件验证；其中包含 Boost 模型相关的计算，迁移到半桥时需重新审查控制律、输出限幅及参数，不能直接沿用为半桥控制算法。

### 4. 状态机与保护

主状态机实现在 `APP/control/state_machine.c` 中，由 CPU Timer1 每 5 ms 调用；软件保护实现在 `APP/control/protection.c` 中。两者只更新自身状态并返回输出操作请求。

```text
Init -> Wait（约 1.5 s）-> Rise（软启动）-> Run
                                          |
                                          v
                                         Err
```

- `Init`：清除软件故障标志；
- `Wait`：等待外部电源和采样信号稳定；
- `Rise`：复位控制器，从安全初值开始使能 PWM 并执行斜坡；
- `Run`：正常运行；
- `Err`：强制关闭 PWM，并保持故障锁定。

工程包含软件 OCP、OVP、UVP 和输出短路检测函数，但 `SOFTWARE_PROTECTION_ENABLE` 默认为 `0U`，因此慢速任务不调用 `SlowP()`；`ShortOff()` 也未被主流程调用，因此这些软件保护目前不会周期执行。现阶段可直接生效的是 ePWM TZ1 硬件关断；在真实功率级上使用前，必须补全并验证软件保护链路。

### 5. 调试接口

- **SCI-A**：GPIO35 为 TX，GPIO36 为 RX，默认 115200 baud。后台任务按 `CH3,CH2,CH1,CH4` 顺序输出四列 CSV 数据，保持原数值列顺序。
- **TLV5620 DAC**：SPIA 使用 GPIO54（数据）和 GPIO56（时钟），GPIO26 控制 LOAD；当前默认关闭 DAC 调试。
- **上位机**：当前工作区不包含配套 MATLAB 串口监视脚本；可按上述 CSV 字段接收串口数据，半桥调试字段后续再确定。
- **LED**：GPIO64～68 和 GPIO10～11 用作板载状态指示；当前 Timer1 中断翻转 LED1，SCI 数据发送完成后翻转 LED6。

SCI、DAC 和慢速软件保护开关集中在 `APP/APP_Libraries/board_config.h`，分别为 `SCI_COMM_ENABLE`、`DAC_DEBUG_ENABLE`、`SOFTWARE_PROTECTION_ENABLE`。调试对象由应用实例持有，后台任务只消费服务层快照，不读取控制算法的运行历史。

## 目录结构

```text
.
├─ main.c
├─ APP/
│  ├─ APP_Libraries/   全部应用头文件，包括应用接口、驱动接口、算法类型和板级配置
│  ├─ app/             halfbridge_app.c、app_interrupts.c
│  ├─ control/         measurement、pi、smc_boost、control_loop、state_machine、protection、mppt
│  ├─ board/           board_system、adc、epwm、timer0/1、sci、dac、led、exit
│  ├─ services/        telemetry、sci_debug、dac_debug
│  └─ config/          app_defaults.c（默认参数初始化）
├─ tests/              主机回归测试、板级桩、历史参照数据和 TI 构建脚本
├─ DSP2833x_Librsries/  原 TI 支持源码、链接文件和 IQmath 库
├─ targetConfigs/      CCS 目标连接配置
└─ Debug/              构建产物和测试输出（Git 已忽略）
```

## 开发环境

- Code Composer Studio 12.8.0
- TI C2000 Compiler 22.6.1.LTS
- 目标器件：TMS320F28335
- 输出格式：COFF，FPU32
- 调试连接：XDS100 USB JTAG（工程配置为 XDS100v1）

建议优先使用上述版本打开工程。其他 CCS 或编译器版本可能可以工作，但尚未验证，不建议仅为编译本项目而主动升级工具链。

## 使用方法

### 1. 准备依赖

安装 CCS 及 C2000 编译器，并准备 TI F2833x device-support 头文件。当前 `.cproject` 中包含本机绝对路径，例如：

```text
D:\AAAstudy\DSPF28335_Program\DSP2833x_Libraries\DSP2833x_common\include
D:\AAAstudy\DSPF28335_Program\DSP2833x_Libraries\DSP2833x_headers\include
```

在其他电脑上使用时，需要在 **Project Properties > Build > C2000 Compiler > Include Options** 中改为本机实际路径。不要直接修改 `Debug/` 下的自动生成 makefile。

### 2. 导入 CCS 工程

1. 打开 CCS。
2. 选择 **File > Import > CCS Projects**。
3. 选择本仓库根目录。
4. 导入工程 `dah_halfbridge_control_template`。
5. 检查目标器件为 TMS320F28335，编译器为 TI C2000 22.6.1.LTS。

### 3. 检查链接配置

当前工程元数据声明的链接文件是 `28335_RAM_lnk.cmd`，但仓库中没有该文件；已有 Debug 构建记录实际使用的是：

```text
DSP2833x_Librsries/F28335.cmd
DSP2833x_Librsries/DSP2833x_Headers_nonBIOS.cmd
```

同时，`APP/APP_Libraries/board_config.h` 中 `_FLASHOK` 当前为 `1`，程序会复制 `.TI.ramfunc` 并调用 `InitFlash()`，这对应 Flash 部署方式。因此重新生成工程文件或更换电脑后，若链接时报找不到 `28335_RAM_lnk.cmd`，应先在 CCS 中确认部署方案：

- 使用当前 Flash 方案：将链接命令文件设置为仓库内的 `DSP2833x_Librsries/F28335.cmd`，并保留 `DSP2833x_Headers_nonBIOS.cmd`；
- 改为 RAM 调试：需要自行补充匹配的 RAM 链接文件，并移除 `_FLASHOK` 定义（现有启动判断为 `#ifdef`，仅设为 `0` 不会跳过 Flash 初始化）。

不要混用 Flash 启动代码和 RAM 链接布局。

### 4. 编译

推荐在 CCS 中选择 **Project > Build Project**。也可在已配置好 CCS 编译环境的命令行中执行：

```powershell
gmake -C Debug all
```

按当前工程名重新生成构建文件后，Debug 输出应为 `Debug/dah_halfbridge_control_template.out`。现有 `Debug/` 中可能仍保留 `dah_boost_template` 名称的历史产物；这些产物不代表半桥版本。由于 makefile 由 CCS 自动生成且包含本机路径，目录和接口迁移后，应先在 CCS 中重新生成构建文件，避免引用已移除的源文件。

### 5. 下载与调试

1. 连接 XDS100 和目标板，确认 `targetConfigs/TMS320F28335.ccxml` 与实际仿真器一致。
2. 断开或禁止功率级，先下载 `.out` 文件并运行。
3. 检查 ePWM1A/1B 的频率、极性、死区和 Trip-Zone 关断状态。
4. 给 ADC 输入安全的已知信号，核对原始码值、标定结果和串口数据。
5. 确认 PWM 默认保持关闭、TZ1 能可靠关断后，再允许状态机进入 `Rise`。
6. 完成半桥 PWM、采样、启动和保护适配后，再使用低电压、限流电源开展开环验证，随后逐步验证选定的闭环控制；当前 Boost 算法与参数不能直接作为半桥实验配置。

## 回归验证

无需额外 Python 包，主机测试使用 Python 3 和 GCC：

```powershell
python tests/run_tests.py
```

测试使用从重构前源码独立采集的 241 条固定记录，对比控制模式、PI 限幅、SMC 分频/无效输入、峰谷标定、状态机和保护结果；整数精确比较，浮点采用绝对误差 `1e-6`、相对误差 `1e-5`。另检查 23 个硬件初始化/启动函数体、ADC 读寄存器顺序、依赖方向，以及 SCI/DAC 四种组合的应用启动、中断顺序和调试服务。

在本机可使用与现有 Debug 选项一致的 TI 编译器直接编译、链接当前源码，避免旧生成 makefile：

```powershell
python tests/build_target.py --label target
python tests/build_target.py --label target_11 --define SCI_COMM_ENABLE=1 --define DAC_DEBUG_ENABLE=1
```

可用 `--tool-root`、`--device-support-root` 指定其他机器上的工具链和支持库位置。构建输出在 `Debug/checks/<label>/`，包含 `.out`、map、链接 XML 和完整日志。CCS 已排除 `tests`、`Debug`、`Release` 源码，Debug/Release 均包含 `APP/APP_Libraries` 搜索路径。主机测试同步使用该路径；`tests/stubs` 的两个 TI 测试替身头文件仅用于主机测试，不参与固件构建。目录迁移后需刷新工程并重新生成构建文件。

离线回归和编译不能验证实际 PWM 时序与中断执行时间。仍需在目标板检查启动顺序、PWM/ADC/Trip 波形及栈使用；本次尚未上板。

## 调参入口

源码默认值只在 `APP/config/app_defaults.c` 配置；硬件参数和开关位于 `APP/APP_Libraries/board_config.h`。运行对象在 `halfbridge_app.c` 中为文件私有静态对象；在 CCS 中选中该文件的作用域，将 `halfbridge_converter` 加入 Watch/Expressions。

| 旧字段或入口 | 新运行字段（相对 `halfbridge_converter`） | 含义 |
| --- | --- | --- |
| `flag.CtrlMode/InnerLoopMode/OuterLoopMode` | `control.Params.*` | 控制模式；不新增自动复位/热切换流程 |
| `flag.StateM/RiseInitialized` | `state.StateM/RiseInitialized` | 状态机运行状态 |
| `flag.SoftStartEn` | `state.Params.SoftStartEn` | `0` 启用，`1` 禁用软启动 |
| `flag.Error` | `faults.Error` | 原故障位值不变 |
| `ctr.V_Ref/I_Ref` | `refs.V_Ref/I_Ref` | 电压 V / 电流 A 参考值 |
| `ctr.u` | `control.u` | 最终占空比；开环斜坡来源为 `refs.Duty` |
| `ctr.I_Loop/V_Loop.Kp/Ki/Ki_Ts` | `control.I_Loop/V_Loop.Params.*` | PI 参数；`Ki_Ts` 才是每拍使用的积分系数 |
| PI 误差及输出历史 | `control.I_Loop/V_Loop.Error1/Error2/Out/DeltaOut` | 运行历史 |
| `ctr.I_SMC_Loop/V_SMC_Loop` | `control.I_SMC_Loop/V_SMC_Loop` | SMC 参数位于各对象 `Params`，积分、输出等为运行历史 |
| `ctr.MAX_Duty/MIN_Duty/Cout/VoltageLoopDivider` | `control.Params.*` | 占空比、电容 F、外环 SMC 分频 |
| `adc.CHn_Gain/CHn_Offset` | `adc.Params.CHn_Gain/CHn_Offset` | 各通道线性标定 |
| `IIR_ALPHA` | `adc.Params.Alpha` | IIR 系数 |
| `RISE_*` 宏 | `state.Params.VStart/VTarget/VStep/IStart/ITarget/IStep/DutyTarget/DutyStep` | 软启动目标及每 5 ms 步长 |
| 软件保护函数内静态计数器 | `protection.OCPCnt/OVPCnt/UVPCnt` | 各保护实例独立计数 |
| `SCIA_Debug_1/DAC_Debug_1` | `telemetry.SCI/DAC` | 分频、快照、发送请求和错误状态 |

默认值在启动时装入可调运行对象，修改默认配置需要重新编译。通过 CCS 修改运行字段不自动重算关联参数：例如修改 `Ki` 后，需同步确认 `Ki_Ts`；时钟、频率和死区仍在初始化时应用。`pwm.Ts` 保留为 `0.5 / PWM_FREQ_HZ`，外环 SMC 时间步长保留为 `control.Ts * 0.5 * VoltageLoopDivider`，此次未修正继承的时间步长语义。

修改控制参数后应重新编译，并从禁用 PWM、低压限流的条件重新验证。不要直接照搬当前 PI/SMC 参数到不同的电感、电容、采样电路或功率等级。

## 已知限制

- 半桥控制代码尚未适配，当前源码仍包含 Boost 控制模型、软启动目标及参数；已有 ePWM 死区配置不代表半桥功率级已可直接运行。
- SMC 控制尚未经过硬件验证，当前参数不能直接用于功率实验。
- 软件 OCP/OVP/UVP 调度当前未启用，不能替代硬件保护。
- MPPT、Timer0 和外部按键中断模块已提供，但没有接入当前主程序。
- ADC 标定系数、PI/SMC 参数、死区和保护阈值均与具体硬件相关，使用前必须重新确认。
- 工程包含机器相关的 CCS 绝对路径和不一致的链接配置，首次在新环境构建时需要修正。

## 免责声明

本项目主要用于学习、控制算法开发和实验验证，不构成可直接量产的电源固件。使用者应自行完成硬件互锁、故障保护、参数校准、绝缘与电气安全评估，并承担因使用本项目造成的风险。

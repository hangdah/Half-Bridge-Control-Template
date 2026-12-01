# dah_halfbridge_control_template

基于 TI C2000 **TMS320F28335** 的半桥数字控制工程模板，由原 Boost 升压变换器控制模板逐步迁移而来。工程使用 Code Composer Studio（CCS）开发，保留 ePWM、ADC、CPU Timer、Trip-Zone、SCI 和外部 DAC 等基础模块，作为后续半桥控制开发的起点。

## 当前迁移状态

当前已统一半桥模板命名，启动和后台流程直接放入 `main.c`。采样统一为 `CH1`～`CH4` 并集中在 ADC 模块；保留原标定参数，修正峰值 CH4 误用电压标定的问题，控制公式和硬件配置保持原有实现。下文的默认参数、控制模式和运行流程均描述继承的 Boost 源码现状，不代表已验证的半桥配置。

- `.project` 中的工程名为 `dah_halfbridge_control_template`；`main.c` 直接展示启动和后台流程，并保存私有控制器实例，各中断通过 `GetHalfBridgeHandle()` 获取同一个 `HalfBridgeController` 对象。
- 原 Boost 平台的开环和 PI 闭环验证结果仅作历史参考；半桥 PWM、采样、控制算法及保护尚未完成适配与硬件验证。
- 后续需结合实际半桥拓扑和驱动电路确认 PWM 引脚、上下管极性、互补关系、死区、调制方式、采样映射、启动流程和故障关断方式，再调整控制模型与参数。
- 当前不预设半桥的具体应用、调制策略或控制目标；这些内容将在后续代码修改前确认。

> 本项目直接控制功率器件，错误的采样标定、PWM 极性、占空比或保护配置可能损坏硬件。首次运行请断开功率级或禁止 PWM 输出，确认波形和保护逻辑后，再使用限流电源进行低压测试。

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

当前源码在 `APP/function.c` 的 `Control_Init()` 中配置为：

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

工程以 `HalfBridgeController` 结构体集中保存状态、PWM 参数、ADC 数据和控制器变量，各中断模块通过 `GetHalfBridgeHandle()` 获取同一个控制对象。接口命名已统一为半桥名称；具体控制模型和参数仍需按目标硬件确认。

```text
main.c
  ├─ DSP、Flash 函数复制、PIE 和中断初始化
  ├─ 冻结 ePWM 时基，初始化控制器、ADC 通道数据及参数
  ├─ LED、Timer1、ePWM、ADC、SCI、DAC 初始化
  ├─ 保持 PWM 关闭，启动 ePWM 时基和 Timer1，开启全局中断
  └─ for (;;)
       ├─ DAC 数据发送（按 DAC_DEBUG_ENABLE 启用）
       └─ SCI 数据格式化与发送（按 SCI_COMM_ENABLE 启用）

ADC 中断（PWM 同步）
  └─ 采样处理 -> 控制环计算 -> PWM 比较值更新

Timer1 中断（5 ms）
  └─ Init -> Wait -> Rise -> Run / Err 状态机
```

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

`AdcValues` 定义在 `APP/APP_Libraries/adc.h`，保存四路数值、各自的 `CHn_Gain/CHn_Offset` 和独立的峰值、谷值滤波历史。`ADC_Values_Init()` 在启动时初始化数值、标定和历史状态；采样处理函数只接收 `AdcValues *`。峰值 CH4 已统一使用自身标定。

默认标定沿用原平台：CH1、CH4 为 `Gain=-3.6458, Offset=6.1978`，CH2、CH3 为 `Gain=16.311, Offset=-0.7392`；`IIR_ALPHA` 仍为 `0.001f`。通道编号不绑定电压或电流含义，实际单位由标定决定，移植前应重新校准。现有控制算法和保护通过局部物理量变量显式使用上表默认映射。

### 3. 控制模式

在 `APP/function.c` 的 `Control_Init()` 中修改 `CtrlMode`、`InnerLoopMode` 和 `OuterLoopMode` 可切换控制策略。

| 控制模式 | 说明 | 软启动目标 |
| --- | --- | --- |
| `CTRL_MODE_OPEN_LOOP` | 不执行反馈控制，直接给定占空比 | `u: 0.1 -> 0.5` |
| `CTRL_MODE_SINGLE_LOOP` | 电流 PI 或 SMC 单环 | `I_Ref: 0.6 A -> 2.0 A` |
| `CTRL_MODE_DUAL_LOOP` | 电压外环生成电流参考，电流内环生成占空比 | `V_Ref: 12 V -> 24 V` |

PI 控制器采用增量式计算并带输出限幅。开环、电流单环 PI 和电压电流双环 PI 的既有验证仅针对原 Boost 实验平台。SMC 已实现电流内环和电压外环，但尚未完成硬件验证；其中包含 Boost 模型相关的计算，迁移到半桥时需重新审查控制律、输出限幅及参数，不能直接沿用为半桥控制算法。

### 4. 状态机与保护

主状态机由 CPU Timer1 每 5 ms 调用：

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

工程包含软件 OCP、OVP、UVP 和输出短路检测函数，但当前 Timer1 中的 `SlowP(p)` 被注释，`ShortOff()` 也未被主流程调用，因此这些软件保护目前不会周期执行。现阶段可直接生效的是 ePWM TZ1 硬件关断；在真实功率级上使用前，必须补全并验证软件保护链路。

### 5. 调试接口

- **SCI-A**：GPIO35 为 TX，GPIO36 为 RX，默认 115200 baud。后台任务按 `CH3,CH2,CH1,CH4` 顺序输出四列 CSV 数据，保持原数值列顺序。
- **TLV5620 DAC**：SPIA 使用 GPIO54（数据）和 GPIO56（时钟），GPIO26 控制 LOAD；当前默认关闭 DAC 调试。
- **上位机**：当前工作区不包含配套 MATLAB 串口监视脚本；可按上述 CSV 字段接收串口数据，半桥调试字段后续再确定。
- **LED**：GPIO64～68 和 GPIO10～11 用作板载状态指示；当前 Timer1 中断翻转 LED1，SCI 数据发送完成后翻转 LED6。

SCI 和 DAC 功能分别由 `APP/APP_Libraries/sci.h` 中的 `SCI_COMM_ENABLE`、`APP/APP_Libraries/dac.h` 中的 `DAC_DEBUG_ENABLE` 控制。

## 目录结构

```text
.
├─ main.c                         启动流程、控制器实例、Getter 和后台循环
├─ APP/
│  ├─ function.c                  控制算法、状态机和保护
│  ├─ adc.c / epwm.c              ADC 通道初始化、采样处理及 ADC/ePWM 配置、中断
│  ├─ timer0.c / timer1.c         CPU 定时器模块
│  ├─ sci.c / dac.c               串口和外部 DAC 调试
│  ├─ mppt.c                      P&O MPPT 算法（尚未接入主流程）
│  ├─ led.c / exit.c              LED 与外部中断模块
│  └─ APP_Libraries/              应用层头文件
├─ DSP2833x_Librsries/            F28335 支持源码、链接文件和 IQmath 库
├─ targetConfigs/                 CCS 目标连接配置
├─ .project / .cproject           CCS 工程配置
└─ Debug/                         CCS 生成的构建产物（Git 已忽略）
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

同时，`APP/APP_Libraries/function.h` 中 `_FLASHOK` 当前为 `1`，程序会复制 `.TI.ramfunc` 并调用 `InitFlash()`，这对应 Flash 部署方式。因此重新生成工程文件或更换电脑后，若链接时报找不到 `28335_RAM_lnk.cmd`，应先在 CCS 中确认部署方案：

- 使用当前 Flash 方案：将链接命令文件设置为仓库内的 `DSP2833x_Librsries/F28335.cmd`，并保留 `DSP2833x_Headers_nonBIOS.cmd`；
- 改为 RAM 调试：需要自行补充匹配的 RAM 链接文件，并将 `_FLASHOK` 设为 `0`。

不要混用 Flash 启动代码和 RAM 链接布局。

### 4. 编译

推荐在 CCS 中选择 **Project > Build Project**。也可在已配置好 CCS 编译环境的命令行中执行：

```powershell
gmake -C Debug all
```

按当前工程名重新生成构建文件后，Debug 输出应为 `Debug/dah_halfbridge_control_template.out`。现有 `Debug/` 中可能仍保留 `dah_boost_template` 名称的历史产物；这些产物不代表半桥版本。由于 makefile 由 CCS 自动生成且包含本机路径，工程迁移或移除应用包装层后，应先在 CCS 中重新生成构建文件，避免引用已移除的源文件。

### 5. 下载与调试

1. 连接 XDS100 和目标板，确认 `targetConfigs/TMS320F28335.ccxml` 与实际仿真器一致。
2. 断开或禁止功率级，先下载 `.out` 文件并运行。
3. 检查 ePWM1A/1B 的频率、极性、死区和 Trip-Zone 关断状态。
4. 给 ADC 输入安全的已知信号，核对原始码值、标定结果和串口数据。
5. 确认 PWM 默认保持关闭、TZ1 能可靠关断后，再允许状态机进入 `Rise`。
6. 完成半桥 PWM、采样、启动和保护适配后，再使用低电压、限流电源开展开环验证，随后逐步验证选定的闭环控制；当前 Boost 算法与参数不能直接作为半桥实验配置。

## 调参入口

采样标定由 `APP/adc.c` 的 `ADC_Values_Init()` 配置，滤波系数 `IIR_ALPHA` 位于 `APP/APP_Libraries/adc.h`。控制配置仍集中在 `APP/function.c`：

- `Control_Init()`：控制模式、软启动开关和占空比限幅；
- `PI_Init()`：电压环和电流环 PI 参数；
- `SMC_Init()`：内外环 SMC 参数、外环分频系数和输出电容；
- `RISE_*` 宏：软启动初值、目标值和步长；
- `PWM_Values_Init()`：CPU 频率、PWM 频率和死区时间。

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

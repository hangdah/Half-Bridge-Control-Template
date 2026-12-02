/**
 * @file board_config.h
 * @brief 板级配置与功能开关
 * @details 集中定义时钟、PWM、死区、串口和调试开关，数值沿用原平台，不代表已验证的半桥配置。
 */

#ifndef APP_CONFIG_BOARD_CONFIG_H_
#define APP_CONFIG_BOARD_CONFIG_H_

/* 板级参数继承自原平台；修改后需重新初始化并核对实际硬件。 */
/* 启动代码使用 #ifdef 判断；定义为 0 仍然会执行 Flash 初始化。 */
#define _FLASHOK 1
// 系统时钟和任务节拍：Hz 用于 PWM 换算，MHz 用于 CPU Timer 初始化。
#define CPU_FREQ_HZ 150000000.0f
#define CPU_FREQ_MHZ 150.0f
#define PWM_FREQ_HZ 20000.0f
#define SUPERVISORY_PERIOD_US 5000.0f
// 死区时间单位为微秒，乘以每微秒时钟计数后写入 DBRED/DBFED。
#define PWM_DEADTIME_US 1.0f
#define PWM_TICKS_PER_US 150.0f
#define ADC_MODCLK 3
// SCI 波特率和调试采集分频；分频值表示中断调用次数。
#define SCIA_LSPCLK_HZ 37500000UL
#define SCIA_DEFAULT_BAUD 115200UL
#define SCIA_DEBUG_UPDATE_DIV 400U
// DAC 调试变量量程、更新分频以及芯片通道/范围选择。
#define DAC_DEBUG_MIN 0.0f
#define DAC_DEBUG_MAX 0.7f
#define DAC_DEBUG_UPDATE_DIV 20U
#define DAC_DEBUG_CHANNEL 0U
#define DAC_DEBUG_RANGE 0U

// 编译期开关：可由工程预定义宏覆盖，默认开串口、关 DAC 调试。
#ifndef SCI_COMM_ENABLE
#define SCI_COMM_ENABLE 1U
#endif
#ifndef DAC_DEBUG_ENABLE
#define DAC_DEBUG_ENABLE 0U
#endif
/* 软件保护默认不参与周期调度，保持原有启用状态。 */
#ifndef SOFTWARE_PROTECTION_ENABLE
#define SOFTWARE_PROTECTION_ENABLE 0U
#endif

#endif /* APP_CONFIG_BOARD_CONFIG_H_ */

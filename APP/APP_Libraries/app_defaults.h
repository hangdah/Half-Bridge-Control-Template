/**
 * @file app_defaults.h
 * @brief 应用默认参数
 * @details 集中设置标定、控制、软启动和保护默认值，启动时装入运行对象；不保存算法历史。
 */

#ifndef APP_CONFIG_APP_DEFAULTS_H_
#define APP_CONFIG_APP_DEFAULTS_H_

#include "control_loop.h"
#include "state_machine.h"
#include "protection.h"

/* 启动时的参数中转对象；装入各模块后，不作为全局共享运行状态。 */
typedef struct
{
    MeasurementParameters Measurement;
    ControlDefaults Control;
    StateParameters State;
    ProtectionParameters Protection;
} AppDefaults;

void App_Defaults_Init(AppDefaults *defaults, float tbprd, float Ts);

#endif /* APP_CONFIG_APP_DEFAULTS_H_ */

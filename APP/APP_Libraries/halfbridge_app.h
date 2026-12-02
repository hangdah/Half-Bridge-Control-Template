/**
 * @file halfbridge_app.h
 * @brief 半桥应用调度
 * @details 持有唯一运行实例，组织启动、采样、控制、状态机和硬件输出。
 */

#ifndef APP_HALFBRIDGE_APP_H_
#define APP_HALFBRIDGE_APP_H_

/* 全局中断关闭时调用：系统、控制对象、板级外设和调试服务初始化。 */
void App_Init(void);
/* 启动采样与慢速时基，保持 PWM 的 Trip 关断状态。 */
void App_Start(void);
/* 在主循环调用，处理不应占用中断时间的调试发送。 */
void App_Background(void);

#endif /* APP_HALFBRIDGE_APP_H_ */

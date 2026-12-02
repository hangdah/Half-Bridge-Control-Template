/**
 * @file dac.h
 * @brief TLV5620 外部 DAC 驱动
 * @details 负责 SPIA 配置和通道数据发送；物理量到 DAC 码值的映射在调试服务中处理。
 */

#ifndef APP_BOARD_DAC_H_
#define APP_BOARD_DAC_H_

#include "DSP2833x_Device.h"
#include "DSP2833x_Examples.h"
#include "board_config.h"

typedef enum
{
    DAC_STATUS_OK = 0,
    DAC_STATUS_INVALID_POINTER,
    DAC_STATUS_INVALID_CONFIG,
    DAC_STATUS_SPI_TIMEOUT,
    DAC_STATUS_DISABLED
} DAC_Status;

/* =========================================================
 * 底层 TLV5620 驱动函数
 * ========================================================= */

/**
 * @brief  初始化 TLV5620 所需的 SPIA 与 LOAD 引脚
 * @note   该函数原本位于 tlv5620.c，现在已整合到 DAC.c 中
 */
DAC_Status TLV5620_Init(void);

/**
 * @brief  向 TLV5620 指定通道发送 8 位 DAC 数据
 * @param  channel  通道号：0~3
 * @param  rng      量程位：0/1
 * @param  dat      8位数据：0~255
 * @note   该函数原本位于 tlv5620.c，现在已整合到 DAC.c 中
 */
DAC_Status DAC_SetChannelData(unsigned char channel, unsigned char rng, unsigned char dat);

#endif /* APP_BOARD_DAC_H_ */

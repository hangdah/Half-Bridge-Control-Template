/**
 * @file dac.c
 * @brief TLV5620 外部 DAC 驱动
 * @details 负责 SPIA 配置和通道数据发送；物理量到 DAC 码值的映射在调试服务中处理。
 */

#include "dac.h"

/* =========================================================
 * 私有宏定义
 * =========================================================
 * 说明：
 * TLV5620 需要一个 LOAD 锁存脉冲来把刚刚通过 SPI 送进去的数据
 * 真正更新到模拟输出端。
 *
 * 这里用 GPIO26 来控制这个 LOAD 信号：
 * 1. DAC_SET_LOAD()   -> 把 GPIO26 置高
 * 2. DAC_CLEAR_LOAD() -> 把 GPIO26 置低
 *
 * 之所以写成宏，是为了让后面代码更直观。
 * ========================================================= */
#define DAC_SET_LOAD()      (GpioDataRegs.GPASET.bit.GPIO26 = 1)
#define DAC_CLEAR_LOAD()    (GpioDataRegs.GPACLEAR.bit.GPIO26 = 1)
#define DAC_SPI_TIMEOUT_COUNT    0xFFFFU

static void DAC_InitGpio(void);

/* =========================================================
 * @brief  初始化 TLV5620 所需的 SPIA 与 LOAD 引脚
 *
 * @note
 * 1. 该函数由原 tlv5620.c 转移而来
 * 2. 配置 SPIA 为 11 位数据模式，用于匹配 TLV5620 控制字格式
 * 3. 本函数只做底层硬件初始化，不涉及调试结构体初始化
 * ========================================================= */
DAC_Status TLV5620_Init(void)
{
    /* -----------------------------
     * 1. 使能 SPIA 外设时钟
     * -----------------------------
     * F28335 的外设在使用前，需要先打开对应时钟。
     * 这里打开 SPI-A 模块时钟，否则后面配置 SPI 寄存器无效。
     */
    EALLOW;
    SysCtrlRegs.PCLKCR0.bit.SPIAENCLK = 1;
    EDIS;

    /* 2. 初始化本模块实际使用的 SPIA GPIO，避免依赖外部示例函数。 */
    DAC_InitGpio();

    /* -----------------------------
     * 3. 单独配置 GPIO26 作为 TLV5620 的 LOAD 引脚
     * -----------------------------
     * TLV5620 除了 SPI 数据输入外，还需要一个 LOAD 锁存信号。
     * 这里把 GPIO26 当作普通输出脚，用来手动产生锁存脉冲。
     */
    EALLOW;

    /* GPIO26 配置为普通 GPIO，而不是复用外设功能 */
    GpioCtrlRegs.GPAMUX2.bit.GPIO26 = 0;

    /* GPIO26 配置为输出方向，因为我们要主动拉高/拉低它 */
    GpioCtrlRegs.GPADIR.bit.GPIO26  = 1;

    /* 使能 GPIO26 的上拉，增强引脚默认状态稳定性 */
    GpioCtrlRegs.GPAPUD.bit.GPIO26  = 0;

    EDIS;

    /* -----------------------------
     * 4. 配置 SPIA 工作模式
     * -----------------------------
     * TLV5620 的一帧控制字有效位数为 11 位：
     * channel(2位) + rng(1位) + dat(8位)
     *
     * 所以这里把 SPI 配成 11 位数据模式。
     */

    /*
     * SPICCR = 0x000A
     * 含义：
     * 1. 先让 SPI 保持在复位状态，便于安全配置
     * 2. 配置字符长度为 11 位
     */
    SpiaRegs.SPICCR.all = 0x0a;

    /*
     * SPICTL = 0x0006
     * 配置 SPI 工作方式：
     * 1. 主机模式
     * 2. 使能发送
     * 3. 正常时钟/相位配置
     *
     * 这些参数与原普中例程保持一致，确保和 TLV5620 匹配。
     */
    SpiaRegs.SPICTL.all = 0x0006;

    /*
     * 设置 SPI 波特率分频
     * 原例程注释说明该设置下 SPI 时钟大约为 0.75MHz。
     * 这个速度对于 DAC 调试输出已经足够。
     */
    SpiaRegs.SPIBRR = 0x0031;

    /*
     * SPICCR = 0x008A
     * 在前面配置完成后，退出 SPI 复位状态，开始正常工作。
     */
    SpiaRegs.SPICCR.all = 0x8a;

    /*
     * FREE = 1
     * 在仿真暂停时允许 SPI 自由运行，避免调试时外设状态异常。
     */
    SpiaRegs.SPIPRI.bit.FREE = 1;

    /* -----------------------------
     * 5. 初始化 LOAD 引脚为高电平
     * -----------------------------
     * 一般让 LOAD 先保持高电平，等待后面每次发送数据后
     * 再人为拉低-拉高，形成一个锁存脉冲。
     */
    DAC_SET_LOAD();

    return DAC_STATUS_OK;
}


/* =========================================================
 * @brief  配置 TLV5620 使用的 SPIA 引脚
 * @note   仅占用 GPIO54(SPISIMOA) 和 GPIO56(SPICLKA)。
 *         GPIO55/57 未被本模块使用，保持原工程配置。
 * ========================================================= */
static void DAC_InitGpio(void)
{
    EALLOW;

    GpioCtrlRegs.GPBPUD.bit.GPIO54 = 0;
    GpioCtrlRegs.GPBPUD.bit.GPIO56 = 0;
    GpioCtrlRegs.GPBQSEL2.bit.GPIO54 = 3;
    GpioCtrlRegs.GPBQSEL2.bit.GPIO56 = 3;
    GpioCtrlRegs.GPBMUX2.bit.GPIO54 = 1;
    GpioCtrlRegs.GPBMUX2.bit.GPIO56 = 1;

    EDIS;
}


/* =========================================================
 * @brief  向 TLV5620 指定通道发送 8 位 DAC 数据
 * @param  channel  通道号：0~3
 * @param  rng      量程位：0/1
 * @param  dat      8位数据：0~255
 *
 * @note
 * TLV5620 控制字有效位共 11 位：
 * channel(2bit) + rng(1bit) + dat(8bit)
 * 这里左移后写入 SPITXBUF，以适配 F28335 SPI 发送格式
 * ========================================================= */
DAC_Status DAC_SetChannelData(unsigned char channel, unsigned char rng, unsigned char dat)
{
    Uint16 dacValue = 0U;
    Uint16 timeoutCount;
    Uint16 receivedData;

    if ((channel > 3U) || (rng > 1U))
    {
        return DAC_STATUS_INVALID_CONFIG;
    }

    /* -----------------------------
     * 1. 组装 TLV5620 的控制字
     * -----------------------------
     * TLV5620 需要的有效控制字是 11 位：
     * [channel(2bit)] [rng(1bit)] [dat(8bit)]
     *
     * 这里把它们拼成一个 16 位变量 dacValue，
     * 但真正有效的是高 11 位。
     *
     * 为什么左移到高位？
     * 因为 F28335 的 SPI 发送寄存器 SPITXBUF 在这种配置下，
     * 发送的是高位对齐的数据，所以要把控制字左对齐。
     *
     * bit15~14 : channel
     * bit13    : rng
     * bit12~5  : dat
     * bit4~0   : 填 0，无效位
     */
    dacValue = ((Uint16)(channel << 14) |
                (Uint16)(rng     << 13) |
                (Uint16)(dat     << 5));

    /* -----------------------------
     * 2. 等待 SPI 发送缓冲区空出来
     * -----------------------------
     * BUFFULL_FLAG = 1 表示发送缓冲区满，暂时不能写新数据。
     * 所以这里轮询等待，直到可以写为止。
     *
     * 这是阻塞式写法，简单直接，适合调试输出，
     * 但不建议放到高速控制 ISR 里频繁调用。
     */
    timeoutCount = DAC_SPI_TIMEOUT_COUNT;
    while ((SpiaRegs.SPISTS.bit.BUFFULL_FLAG == 1) && (timeoutCount > 0U))
    {
        timeoutCount--;
    }

    if (timeoutCount == 0U)
    {
        return DAC_STATUS_SPI_TIMEOUT;
    }

    /* 读取接收缓冲区，清除上一次传输可能残留的 INT_FLAG。 */
    receivedData = SpiaRegs.SPIRXBUF;
    (void)receivedData;

    /* -----------------------------
     * 3. 把控制字写入 SPI 发送寄存器
     * -----------------------------
     * 一旦写入 SPITXBUF，SPI 硬件就会自动开始串行发送数据。
     */
    SpiaRegs.SPITXBUF = dacValue;

    /* -----------------------------
     * 4. 等待本次 SPI 完整字符发送完成
     * -----------------------------
     * INT_FLAG 在完整字符移出 SPIDAT 后置位。
     * 这样后面再去拉 LOAD，才能保证 TLV5620 锁存到的是新数据。
     */
    timeoutCount = DAC_SPI_TIMEOUT_COUNT;
    while ((SpiaRegs.SPISTS.bit.INT_FLAG == 0) && (timeoutCount > 0U))
    {
        timeoutCount--;
    }

    if (timeoutCount == 0U)
    {
        return DAC_STATUS_SPI_TIMEOUT;
    }

    /* INT_FLAG 表示完整字符已移出；读取 SPIRXBUF 清除该标志。 */
    receivedData = SpiaRegs.SPIRXBUF;
    (void)receivedData;

    /* -----------------------------
     * 5. 产生 LOAD 锁存脉冲
     * -----------------------------
     * SPI 只是把数据送进 TLV5620 的输入寄存器，
     * 真正更新模拟输出，还需要一个 LOAD 脉冲。
     *
     * 这里的顺序是：
     * 1. LOAD 拉低
     * 2. 延时一小段时间，满足器件时序要求
     * 3. LOAD 拉高
     * 4. 再延时一小段时间，保证锁存完成
     */

    /* 把 LOAD 拉低，表示准备锁存新数据 */
    DAC_CLEAR_LOAD();

    /* 保持低电平至少一小段时间，满足时序要求 */
    DELAY_US(2);

    /* 再把 LOAD 拉高，完成一次锁存脉冲 */
    DAC_SET_LOAD();

    /* 给 DAC 一点建立时间，确保输出稳定 */
    DELAY_US(10);

    return DAC_STATUS_OK;
}



/** @brief 淘晶驰 T1 串口屏：115200/8N1、状态/设备/日志、触摸分页。 */
#ifndef BURNING_TURTLE_TJC_HMI_H
#define BURNING_TURTLE_TJC_HMI_H

#include <stdbool.h>
#include <stdint.h>
#include "../../BSP/Uart/bsp_uart.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define TJC_HMI_BAUD 115200U
#define TJC_HMI_MAX_DEVICES 24U
#define TJC_HMI_NAME_BYTES 32U

typedef enum
{
    TJC_HMI_DISABLED = 0, /**< 失能，红色。 */
    TJC_HMI_ENABLED,      /**< 使能，绿色。 */
    TJC_HMI_AUTO,         /**< auto，黄色。 */
    TJC_HMI_ENABLE_UNKNOWN
} TjcHmi_Enable;

typedef enum
{
    TJC_HMI_UNKNOWN = 0,
    TJC_HMI_OFFLINE,
    TJC_HMI_ONLINE
} TjcHmi_DeviceState;

typedef struct
{
    uint32_t tx_commands;
    uint32_t ack_ok;
    uint32_t command_errors;
    uint32_t timeouts;
    uint32_t bad_events;
    uint32_t busy;
    uint32_t rx_dropped; /**< 接收环形缓冲满时丢弃的字节数。 */
    uint8_t last_error;  /**< 屏幕原生错误码；0xFF表示命令构建失败。 */
} TjcHmi_Stats;

/**
 * @brief 注册并启动一个串口屏，绑定现有 UART BSP；重复同配置初始化不清除显示数据。
 * @param index 未绑定其他串口的有效 ModuleIndex，由调用者分配，不修改 Module.h。
 * @param port UART_PORT_*；UART5 在本工程中仅接收，不能用于串口屏。
 * @pre 已完成对应 MX_USARTx_UART_Init/MX_UARTx_Init；DMA端口满足 bsp_uart.h 的要求。
 * @note 使用 burning_turtle_t1_320x240.HMI；本模块独占该串口。
 *       不创建任务、不修改应用初始化，也不注册 Detect；由应用选择何时接入。
 */
UART_Status TjcHmiInit(ModuleIndex index, UART_Port port);

/**
 * @brief 任务中每1～10ms调用，解析接收、分段发送、刷新心跳并处理应答/重试。
 * @return OK表示本次推进正常，BUSY表示UART暂忙、下次继续，其他值为UART错误。
 * @note 发送非阻塞且每片不超过 BSP_UART_MAX_DATA_SIZE。所有公开接口由同一任务调用
 *       或统一互斥；内部接收回调只入队，不在中断里拼包、刷新设备或发送。
 */
UART_Status TjcHmiUpdate(void);

/** @brief 设置车辆显示状态，不改变电机/底盘的实际使能。先成功初始化。 */
void TjcHmiSetEnable(TjcHmi_Enable enable);

/**
 * @brief 新增/更新设备；同id更新原记录，最多24个，离线优先、每屏4行，触摸自动翻页。
 * @param id 非零稳定业务编号，与串口注册用的ModuleIndex无关。
 * @param name_gb2312 GB2312名称（ASCII可直接使用），最长32字节；不能直接传UTF-8中文。
 * @param state UNKNOWN / OFFLINE / ONLINE。
 * @return 成功true；参数、名称编码/长度错误或新增超过容量时false，保留原数据。
 */
bool TjcHmiSetDevice(uint16_t id, const char *name_gb2312, TjcHmi_DeviceState state);
bool TjcHmiRemoveDevice(uint16_t id);
void TjcHmiClearDevices(void);

/** @brief 追加GB2312日志；按当前HMI字库实际字宽换行，保留最近6行，非法字节替换为?。 */
void TjcHmiLog(const char *message_gb2312);
void TjcHmiClearLog(void);
void TjcHmiRefresh(void);
const TjcHmi_Stats *TjcHmiGetStats(void);

/* 接入顺序（在应用中自行调用）：
 * TjcHmiInit(分配的ModuleIndex, UART_PORT_1);
 * TjcHmiSetEnable(TJC_HMI_ENABLED);
 * TjcHmiSetDevice(0x0101U, "IMU", TJC_HMI_ONLINE);
 * TjcHmiLog("monitor ready");
 * 周期任务：TjcHmiUpdate();
 * 包含本头文件：#include "TJC_HMI/tjc_hmi.h"（现有USER/Module包含路径可用）。
 */

#ifdef __cplusplus
}
#endif
#endif /* BURNING_TURTLE_TJC_HMI_H */

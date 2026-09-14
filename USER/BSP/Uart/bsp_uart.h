/** @brief UART 8N1通信（1/7/10循环DMA接收）：注册波特率和回调、初始化、非阻塞发送。 */
#ifndef BSP_UART_H
#define BSP_UART_H
#include <stdint.h>
#include "main.h"
#include "Module.h"
#ifdef __cplusplus
extern "C" {
#endif

#define BSP_UART_MAX_DATA_SIZE 128U

extern UART_HandleTypeDef huart5;
extern DMA_HandleTypeDef hdma_uart5_rx;

typedef enum
{
    UART_PORT_1 = 0, /**< USART1。 */
    UART_PORT_2,     /**< USART2。 */
    UART_PORT_3,     /**< USART3。 */
    UART_PORT_5,     /**< UART5，PD2_RX，DMA1 Stream1循环接收。 */
    UART_PORT_7,     /**< UART7。 */
    UART_PORT_8,     /**< UART8。 */
    UART_PORT_9,     /**< UART9。 */
    UART_PORT_10,    /**< USART10。 */
    UART_PORT_COUNT
} UART_Port;

typedef enum
{
    UART_STATUS_OK = 0,
    UART_STATUS_INVALID_ARGUMENT,
    UART_STATUS_ALREADY_REGISTERED,
    UART_STATUS_DUPLICATE_DEVICE,
    UART_STATUS_NOT_REGISTERED,
    UART_STATUS_NOT_STARTED,
    UART_STATUS_BUSY,
    UART_STATUS_HAL_ERROR
} UART_Status;

typedef enum
{
    UART_FORMAT_8N1 = 0,
    UART_FORMAT_8E1,
    UART_FORMAT_8E2
} UART_Format;

typedef struct
{
    ModuleIndex index; /**< 注册时绑定的设备名称。 */
    UART_Port port;
    uint16_t length;
    uint8_t data[BSP_UART_MAX_DATA_SIZE];
} UART_RxFrame;

/** @brief 中断内按值传入一段字节流。只做简短解析/通知，不阻塞或延时。
 *  DMA接收由半满、满缓冲或空闲事件触发，普通中断接收由空闲或满缓冲触发。
 *  回调只包含新增字节；，一次回调不一定是一份完整协议报文。
 */
typedef void (*UART_RxCallback)(UART_RxFrame frame);

/**
 * @brief 注册串口配置，不启动硬件，每个串口只能注册一次。
 * @param[in] index Module.h中的设备名称，一个设备只能绑定一个串口。
 * @param[in] port 本工程支持的UART_PORT_*串口枚举。
 * @param[in] baudrate 波特率，单位bit/s，例如115200、921600。
 *                    范围1..12500000，实际可用速率由外设时钟和HAL初始化决定。
 * @param[in] callback 接收回调，传NULL表示仅发送，不启动接收。
 * @return OK、INVALID_ARGUMENT、ALREADY_REGISTERED或DUPLICATE_DEVICE。
 * @note 需要掉线检测时，在UARTInit前另行DetectRegister(index, timeout_ms)。
 *       非空接收自动DetectUpdate(index)，表示收到字节，不代表协议校验通过。
 *       仅发送设备不会自动更新检测时间。
 * @pre 初始化阶段串行调用；本版固定8数据位、无校验、1停止位、无流控。
 */
UART_Status UARTRegister(ModuleIndex index, UART_Port port, uint32_t baudrate, UART_RxCallback callback);
UART_Status UARTRegisterWithFormat(ModuleIndex index, UART_Port port, uint32_t baudrate,
                                   UART_Format format, UART_RxCallback callback);

/**
 * @brief 应用注册波特率；1/7/10启动循环DMA接收，其他端口中断接收。
 * @param[in] port 已注册的串口枚举。
 * @return OK表示初始化及所需接收启动成功；其他值说明参数、注册、忙或HAL错误。
 * @pre 已调用对应MX_USARTx_UART_Init/MX_UARTx_Init，且该端口没有其他HAL收发操作。
 * @note 1/7/10要求CubeMX配置RX为DMA_CIRCULAR并启用DMA与UART中断。
 *       同一串口的DMA与UART中断应保持相同抢占优先级，回调必须及时完成。
 *       已初始化时不重置发送；如果接收中断停止，可再次调用尝试恢复接收。
 *       不支持运行中修改波特率，不需要重新生成CubeMX来改注册波特率。
 */
UART_Status UARTInit(UART_Port port);

/**
 * @brief 复制数据到内部缓冲区并启动中断发送，不等待发送完成。
 * @param[in] port 已成功初始化的串口。
 * @param[in] data 发送字节数组，length非零时不得为NULL；返回后原数组可复用。
 * @param[in] length 长度0..BSP_UART_MAX_DATA_SIZE，零长度不发送且返回OK。
 * @return OK表示请求已接受，不表示线路发送完；BUSY表示上次尚未完成，
 *         本次未接受；其他返回值为参数、初始化或HAL错误。
 * @pre 同一端口的发送和初始化由任务串行调用；不要从中断发送或混用HAL发送API。
 * @note 不设软件发送队列；BUSY时由任务之后重试。不同串口可独立发送。
 */
UART_Status UARTTransmit(UART_Port port, const uint8_t data[], uint16_t length);

#ifdef __cplusplus
}
#endif
#endif

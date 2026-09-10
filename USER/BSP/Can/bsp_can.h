/**
 * @file bsp_can.h
 * @brief 经典 CAN 标准帧收发与接收路由接口。
 */
#ifndef BSP_CAN_H
#define BSP_CAN_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 独立于电机实例数；一条路由对应一个(bus, rx_id)，不是一台设备。 */
#ifndef BSP_CAN_MAX_RX_ROUTES
#define BSP_CAN_MAX_RX_ROUTES  64U /**< 整板所有总线合计，可按所需接收ID数量配置。 */
#endif
#define BSP_CAN_TX_QUEUE_SIZE  16U /**< 每条总线的软件发送队列容量。 */
#define BSP_CAN_MAX_DATA_SIZE  8U  /**< 经典 CAN 帧的最大数据字节数。 */

/** @brief CAN 总线编号，上层无需持有 HAL 句柄。 */
typedef enum
{
    CAN_BUS_1 = 0, /**< FDCAN1。 */
    CAN_BUS_2,     /**< FDCAN2。 */
    CAN_BUS_3,     /**< FDCAN3。 */
    CAN_BUS_COUNT  /**< 总线数量，不可用作有效总线编号。 */
} CAN_Bus;

/** @brief CAN 接口操作结果。 */
typedef enum
{
    CAN_STATUS_OK = 0,            /**< 操作成功，不表示帧已完成总线发送。 */
    CAN_STATUS_INVALID_ARGUMENT, /**< 参数无效。 */
    CAN_STATUS_NO_RESOURCE,      /**< 接收路由表已满。 */
    CAN_STATUS_DUPLICATE_ID,     /**< 同一总线的接收 ID 已注册。 */
    CAN_STATUS_QUEUE_FULL,       /**< 软件发送队列已满，本次帧被拒绝。 */
    CAN_STATUS_HAL_ERROR,        /**< HAL 操作失败。 */
    CAN_STATUS_NOT_STARTED      /**< 指定总线尚未启动。 */
} CAN_Status;

/** @brief 传递给上层接收函数的完整帧。 */
typedef struct
{
    CAN_Bus bus;                         /**< 接收总线。 */
    uint32_t id;                         /**< 标准帧 ID，范围 0..0x7FF。 */
    uint8_t length;                      /**< 有效数据长度，范围 0..8。 */
    uint8_t data[BSP_CAN_MAX_DATA_SIZE];  /**< 数据内容，有效长度之外的字节为零。 */
} CAN_RxFrame;

/**
 * @brief 接收处理函数类型。
 * @param[in] frame 按值传入的帧副本，使用 frame.id 和 frame.data 访问内容。
 * @note 在接收中断中执行，只做简短解析或通知，不得延时或阻塞。
 */
typedef void (*CAN_RxCallback) (CAN_RxFrame frame);

/**
 * @brief 配置过滤器、通知并启动指定总线。
 * @param[in] bus 总线编号。
 * @pre 已完成对应的 MX_FDCANx_Init()。
 * @note 建议先注册接收函数，再启动总线。重复调用不会清空发送队列。
 * @retval CAN_STATUS_OK 启动成功，或总线已启动。
 * @retval CAN_STATUS_INVALID_ARGUMENT 总线编号无效。
 * @retval CAN_STATUS_HAL_ERROR 过滤器、通知或启动操作失败。
 */
CAN_Status CANInit(CAN_Bus bus);

/**
 * @brief 注册总线和接收 ID 对应的处理函数，不启动硬件。
 * @param[in] bus 总线编号。
 * @param[in] rx_id 标准接收 ID，范围 0..0x7FF。
 * @param[in] callback 接收处理函数，不得为 NULL。
 * @note 同一总线的同一 ID 只能注册一次；不同总线可使用相同 ID。
 *       同一个处理函数可注册给多个 ID，注册后不提供注销接口。
 * @retval CAN_STATUS_OK 注册成功。
 * @retval CAN_STATUS_INVALID_ARGUMENT 总线、ID 或处理函数无效。
 * @retval CAN_STATUS_DUPLICATE_ID 同一总线的 ID 已注册。
 * @retval CAN_STATUS_NO_RESOURCE 接收路由表已满。
 */
CAN_Status CANRegisterRx(CAN_Bus bus, uint32_t rx_id, CAN_RxCallback callback);

/**
 * @brief 将经典 CAN 标准数据帧加入发送队列，并尝试送入硬件 FIFO。
 * @param[in] bus 总线编号。
 * @param[in] tx_id 标准发送 ID，范围 0..0x7FF。
 * @param[in] data 发送数据，至少包含 length 字节；length 为零时允许 NULL。
 * @param[in] length 数据长度，范围 0..8。
 * @pre 已成功调用对应总线的 CANInit()。
 * @note data 为数组参数，在 C 中实际为指针；数据被复制进内部队列。
 * @warning HAL_ERROR 时帧仍可能留在队列中，不要直接重复提交同一帧。
 * @retval CAN_STATUS_OK 已接收发送请求，不保证已在总线上成功发送。
 * @retval CAN_STATUS_INVALID_ARGUMENT 总线、ID、数据或长度无效。
 * @retval CAN_STATUS_NOT_STARTED 总线尚未启动。
 * @retval CAN_STATUS_QUEUE_FULL 队列已满，本次帧被拒绝并计入丢帧数。
 * @retval CAN_STATUS_HAL_ERROR 向硬件 FIFO 提交队列中的帧失败。
 */
CAN_Status CANTransmit(CAN_Bus bus, uint32_t tx_id, const uint8_t data[], uint8_t length);

/**
 * @brief 获取因软件发送队列满而拒绝的累计帧数。
 * @param[in] bus 总线编号。
 * @return 累计拒绝帧数；总线编号无效时返回零。
 */
uint32_t CANGetTxDropCount(CAN_Bus bus);

#ifdef __cplusplus
}
#endif

#endif

/**
 * @file bsp_can.c
 * @brief CAN 接收路由、发送队列与 HAL 中断适配实现。
 */
#include "bsp_can.h"

#include "fdcan.h"
#include <stddef.h>
#include <string.h>

/** @brief 接收路由，仅保存总线、ID 和上层处理函数。 */
typedef struct
{
    CAN_Bus bus;
    uint32_t rx_id;
    CAN_RxCallback callback;
} CAN_RxRoute;

typedef struct
{
    uint32_t id;
    uint8_t length;
    uint8_t data[BSP_CAN_MAX_DATA_SIZE];
} CAN_TxFrame;

typedef struct
{
    FDCAN_HandleTypeDef *handle;
    uint32_t rx_fifo;
    CAN_TxFrame queue[BSP_CAN_TX_QUEUE_SIZE];
    uint8_t front;
    uint8_t back;
    uint8_t size;
    uint8_t started;
    uint32_t drop_count;
} CAN_BusContext;

static CAN_RxRoute routes[BSP_CAN_MAX_RX_ROUTES];
static uint32_t route_count;

static CAN_BusContext buses[CAN_BUS_COUNT] =
{
    [CAN_BUS_1] = { .handle = &hfdcan1, .rx_fifo = FDCAN_RX_FIFO0 },
    [CAN_BUS_2] = { .handle = &hfdcan2, .rx_fifo = FDCAN_RX_FIFO1 },
    [CAN_BUS_3] = { .handle = &hfdcan3, .rx_fifo = FDCAN_RX_FIFO1 }
};

/**
 * @brief 关闭中断并保存原屏蔽状态。
 * @return 进入临界区前的 PRIMASK。
 */
static uint32_t CANEnterCritical(void)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    __DSB();
    __ISB();
    return primask;
}

/**
 * @brief 恢复进入临界区前的中断屏蔽状态。
 * @param[in] primask CANEnterCritical 返回的原状态。
 */
static void CANExitCritical(uint32_t primask)
{
    __DSB();
    __ISB();
    __set_PRIMASK(primask);
}

/**
 * @brief 按总线编号查询内部上下文。
 * @param[in] bus 总线编号。
 * @return 上下文地址，无效编号返回 NULL。
 */
static CAN_BusContext *CANGetBus(CAN_Bus bus)
{
    return ((uint32_t)bus < (uint32_t)CAN_BUS_COUNT) ? &buses[bus] : NULL;
}

/**
 * @brief 根据 HAL 句柄查询总线上下文。
 * @param[in] handle HAL 句柄。
 * @param[out] bus_id 接收总线编号，允许 NULL。
 * @return 匹配的上下文地址，未匹配时返回 NULL。
 */
static CAN_BusContext *CANFindBusByHandle(FDCAN_HandleTypeDef *handle, CAN_Bus *bus_id)
{
    uint32_t i;
    for (i = 0U; i < (uint32_t)CAN_BUS_COUNT; ++i)
    {
        if (buses[i].handle == handle)
        {
            if (bus_id != NULL)
            {
                *bus_id = (CAN_Bus)i;
            }
            return &buses[i];
        }
    }
    return NULL;
}

/**
 * @brief 将经典 CAN 数据长度转换为 HAL DLC。
 * @param[in] length 数据长度，调用者须保证范围为 0..8。
 * @return 对应的 HAL DLC 常量。
 */
static uint32_t CANLengthToDlc(uint8_t length)
{
    static const uint32_t table[BSP_CAN_MAX_DATA_SIZE + 1U] =
    {
        FDCAN_DLC_BYTES_0, FDCAN_DLC_BYTES_1, FDCAN_DLC_BYTES_2,
        FDCAN_DLC_BYTES_3, FDCAN_DLC_BYTES_4, FDCAN_DLC_BYTES_5,
        FDCAN_DLC_BYTES_6, FDCAN_DLC_BYTES_7, FDCAN_DLC_BYTES_8
    };
    return table[length];
}

/**
 * @brief 将本工程 HAL 的 DLC 转换为经典 CAN 数据长度。
 * @param[in] dlc HAL DLC 值。
 * @return 数据长度，最多返回 8。
 */
static uint8_t CANDlcToLength(uint32_t dlc)
{
    uint8_t length = (uint8_t)(dlc & 0x0FU);
    return (length <= BSP_CAN_MAX_DATA_SIZE) ? length : BSP_CAN_MAX_DATA_SIZE;
}

/**
 * @brief 启动总线，每条总线使用一个范围过滤器，由软件分发具体 ID。
 * @param[in,out] bus 总线上下文。
 * @return 启动结果，已启动时返回 CAN_STATUS_OK。
 * @pre 调用者处于临界区。
 */
static CAN_Status CANStartBus(CAN_BusContext *bus)
{
    FDCAN_FilterTypeDef filter = {0};
    uint32_t notification;

    if (bus->started != 0U)
    {
        return CAN_STATUS_OK;
    }
    if ((bus->handle == NULL) || (bus->handle->Init.StdFiltersNbr == 0U))
    {
        return CAN_STATUS_HAL_ERROR;
    }

    filter.IdType = FDCAN_STANDARD_ID;
    filter.FilterIndex = 0U;
    filter.FilterType = FDCAN_FILTER_RANGE;
    filter.FilterConfig = (bus->rx_fifo == FDCAN_RX_FIFO0) ?
                          FDCAN_FILTER_TO_RXFIFO0 : FDCAN_FILTER_TO_RXFIFO1;
    filter.FilterID1 = 0x000U;
    filter.FilterID2 = 0x7FFU;

    if (HAL_FDCAN_ConfigFilter(bus->handle, &filter) != HAL_OK)
    {
        return CAN_STATUS_HAL_ERROR;
    }
    if (HAL_FDCAN_ConfigGlobalFilter(bus->handle, FDCAN_REJECT, FDCAN_REJECT,
                                     FDCAN_REJECT_REMOTE, FDCAN_REJECT_REMOTE) != HAL_OK)
    {
        return CAN_STATUS_HAL_ERROR;
    }

    notification = (bus->rx_fifo == FDCAN_RX_FIFO0) ?
                   FDCAN_IT_RX_FIFO0_NEW_MESSAGE : FDCAN_IT_RX_FIFO1_NEW_MESSAGE;
    notification |= FDCAN_IT_TX_FIFO_EMPTY;
    if (HAL_FDCAN_ActivateNotification(bus->handle, notification, 0U) != HAL_OK)
    {
        return CAN_STATUS_HAL_ERROR;
    }
    if (HAL_FDCAN_Start(bus->handle) != HAL_OK)
    {
        return CAN_STATUS_HAL_ERROR;
    }

    bus->started = 1U;
    return CAN_STATUS_OK;
}

/**
 * @brief 将软件队列中的帧依次提交至硬件发送 FIFO。
 * @param[in,out] bus 总线上下文。
 * @return 提交成功或暂无 FIFO 空间时返回 CAN_STATUS_OK；HAL 失败时返回 CAN_STATUS_HAL_ERROR。
 * @pre 调用者处于临界区，防止任务与发送中断同时操作队列。
 */
static CAN_Status CANKickTransmit(CAN_BusContext *bus)
{
    FDCAN_TxHeaderTypeDef header = {0};

    header.IdType = FDCAN_STANDARD_ID;
    header.TxFrameType = FDCAN_DATA_FRAME;
    header.ErrorStateIndicator = FDCAN_ESI_ACTIVE;
    header.BitRateSwitch = FDCAN_BRS_OFF;
    header.FDFormat = FDCAN_CLASSIC_CAN;
    header.TxEventFifoControl = FDCAN_NO_TX_EVENTS;

    while ((bus->size > 0U) && (HAL_FDCAN_GetTxFifoFreeLevel(bus->handle) > 0U))
    {
        CAN_TxFrame *frame = &bus->queue[bus->front];
        header.Identifier = frame->id;
        header.DataLength = CANLengthToDlc(frame->length);

        if (HAL_FDCAN_AddMessageToTxFifoQ(bus->handle, &header, frame->data) != HAL_OK)
        {
            return CAN_STATUS_HAL_ERROR;
        }
        bus->front = (uint8_t)((bus->front + 1U) % BSP_CAN_TX_QUEUE_SIZE);
        --bus->size;
    }
    return CAN_STATUS_OK;
}

CAN_Status CANInit(CAN_Bus bus_id)
{
    CAN_BusContext *bus = CANGetBus(bus_id);
    CAN_Status status;
    uint32_t critical_state;
    if (bus == NULL) return CAN_STATUS_INVALID_ARGUMENT;
    critical_state = CANEnterCritical();
    status = CANStartBus(bus);
    CANExitCritical(critical_state);
    return status;
}

CAN_Status CANRegisterRx(CAN_Bus bus_id, uint32_t rx_id, CAN_RxCallback callback)
{
    uint32_t critical_state;
    uint32_t i;
    if ((CANGetBus(bus_id) == NULL) || (rx_id > 0x7FFU) || (callback == NULL))
        return CAN_STATUS_INVALID_ARGUMENT;

    critical_state = CANEnterCritical();
    for (i = 0U; i < route_count; ++i)
    {
        if ((routes[i].bus == bus_id) && (routes[i].rx_id == rx_id))
        {
            CANExitCritical(critical_state);
            return CAN_STATUS_DUPLICATE_ID;
        }
    }
    if (route_count >= BSP_CAN_MAX_RX_ROUTES)
    {
        CANExitCritical(critical_state);
        return CAN_STATUS_NO_RESOURCE;
    }
    routes[route_count].bus = bus_id;
    routes[route_count].rx_id = rx_id;
    routes[route_count].callback = callback;
    ++route_count;
    CANExitCritical(critical_state);
    return CAN_STATUS_OK;
}

CAN_Status CANTransmit(CAN_Bus bus_id, uint32_t tx_id, const uint8_t data[], uint8_t length)
{
    CAN_BusContext *bus;
    CAN_TxFrame *frame;
    CAN_Status status;
    uint32_t critical_state;

    if ((tx_id > 0x7FFU) || ((data == NULL) && (length > 0U)) ||
        (length > BSP_CAN_MAX_DATA_SIZE))
    {
        return CAN_STATUS_INVALID_ARGUMENT;
    }

    bus = CANGetBus(bus_id);
    if (bus == NULL)
    {
        return CAN_STATUS_INVALID_ARGUMENT;
    }

    critical_state = CANEnterCritical();
    if (bus->started == 0U)
    {
        CANExitCritical(critical_state);
        return CAN_STATUS_NOT_STARTED;
    }
    if (bus->size >= BSP_CAN_TX_QUEUE_SIZE)
    {
        ++bus->drop_count;
        CANExitCritical(critical_state);
        return CAN_STATUS_QUEUE_FULL;
    }

    frame = &bus->queue[bus->back];
    frame->id = tx_id;
    frame->length = length;
    if (length > 0U)
    {
        memcpy(frame->data, data, length);
    }
    if (length < BSP_CAN_MAX_DATA_SIZE)
    {
        memset(&frame->data[length], 0, BSP_CAN_MAX_DATA_SIZE - length);
    }
    bus->back = (uint8_t)((bus->back + 1U) % BSP_CAN_TX_QUEUE_SIZE);
    ++bus->size;
    status = CANKickTransmit(bus);

    CANExitCritical(critical_state);
    return status;
}

uint32_t CANGetTxDropCount(CAN_Bus bus)
{
    CAN_BusContext *context = CANGetBus(bus);
    return (context != NULL) ? context->drop_count : 0U;
}

/**
 * @brief 排空接收 FIFO，将支持的帧按总线和 ID 分发给上层。
 * @param[in] handle HAL 句柄。
 * @param[in] fifo 接收 FIFO 编号。
 * @note 在中断上下文调用，忽略未注册或不支持的帧。
 */
static void CANReceive(FDCAN_HandleTypeDef *handle, uint32_t fifo)
{
    CAN_RxFrame frame;
    uint8_t raw_data[64]; /**< HAL 先按 DLC 复制数据，预留 64 字节后再校验帧格式和长度。 */
    FDCAN_RxHeaderTypeDef header;
    CAN_Bus bus_id;
    uint32_t i;

    if (CANFindBusByHandle(handle, &bus_id) == NULL)
    {
        return;
    }

    while (HAL_FDCAN_GetRxFifoFillLevel(handle, fifo) > 0U)
    {
        if (HAL_FDCAN_GetRxMessage(handle, fifo, &header, raw_data) != HAL_OK)
        {
            break;
        }
        if ((header.IdType != FDCAN_STANDARD_ID) ||
            (header.RxFrameType != FDCAN_DATA_FRAME) ||
            (header.FDFormat != FDCAN_CLASSIC_CAN) ||
            (header.DataLength > FDCAN_DLC_BYTES_8))
        {
            continue;
        }

        memset(&frame, 0, sizeof(frame));
        frame.bus = bus_id;
        frame.id = header.Identifier;
        frame.length = CANDlcToLength(header.DataLength);
        memcpy(frame.data, raw_data, frame.length);
        for (i = 0U; i < route_count; ++i)
        {
            if ((routes[i].bus == bus_id) && (routes[i].rx_id == frame.id))
            {
                routes[i].callback(frame);
                break;
            }
        }
    }
}

/**
 * @brief HAL FIFO0 新消息回调。
 * @param[in] hfdcan HAL 句柄。
 * @param[in] interrupt_flags 接收中断标志。
 */
void HAL_FDCAN_RxFifo0Callback(FDCAN_HandleTypeDef *hfdcan, uint32_t interrupt_flags)
{
    if ((interrupt_flags & FDCAN_IT_RX_FIFO0_NEW_MESSAGE) != 0U)
    {
        CANReceive(hfdcan, FDCAN_RX_FIFO0);
    }
}

/**
 * @brief HAL FIFO1 新消息回调。
 * @param[in] hfdcan HAL 句柄。
 * @param[in] interrupt_flags 接收中断标志。
 */
void HAL_FDCAN_RxFifo1Callback(FDCAN_HandleTypeDef *hfdcan, uint32_t interrupt_flags)
{
    if ((interrupt_flags & FDCAN_IT_RX_FIFO1_NEW_MESSAGE) != 0U)
    {
        CANReceive(hfdcan, FDCAN_RX_FIFO1);
    }
}

/**
 * @brief HAL 发送 FIFO 空回调，继续提交软件队列中的帧。
 * @param[in] hfdcan HAL 句柄。
 */
void HAL_FDCAN_TxFifoEmptyCallback(FDCAN_HandleTypeDef *hfdcan)
{
    CAN_BusContext *bus = CANFindBusByHandle(hfdcan, NULL);
    uint32_t critical_state;

    if (bus != NULL)
    {
        critical_state = CANEnterCritical();
        (void)CANKickTransmit(bus);
        CANExitCritical(critical_state);
    }
}

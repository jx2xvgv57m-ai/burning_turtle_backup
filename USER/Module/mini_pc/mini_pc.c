#include "mini_pc.h"
#include "CRC8_CRC16.h"
#include "detect.h"
#include "FreeRTOS.h"
#include "task.h"
#include "usbd_cdc_if.h"
#include "stm32h7xx_hal.h"
#include <stddef.h>
#include <string.h>

enum
{
    MINI_PC_HEADER_SIZE = 5,
    MINI_PC_FRAME_OVERHEAD = 9,   /* 5字节头、2字节命令、2字节CRC16，不含CRLF。 */
    MINI_PC_FRAME_MAX_SIZE = 128,
    MINI_PC_FIFO_SIZE = 512,
    MINI_PC_TX_SIZE = sizeof(MiniPC_SendData) + MINI_PC_FRAME_OVERHEAD + 2
};

/* 包大小和关键偏移是主机协议的一部分，禁止静默改变字段布局。 */
_Static_assert(sizeof(float) == 4, "mini pc float size");
_Static_assert(sizeof(MiniPC_SendData) == 36, "mini pc vision payload size");
_Static_assert(offsetof(MiniPC_SendData, pitch) == 4, "mini pc pitch offset");
_Static_assert(offsetof(MiniPC_SendData, yaw) == 8, "mini pc yaw offset");
_Static_assert(offsetof(MiniPC_SendData, roll) == 12, "mini pc roll offset");
_Static_assert(offsetof(MiniPC_SendData, quaternion) == 16, "mini pc quaternion offset");
_Static_assert(offsetof(MiniPC_SendData, shoot) == 32, "mini pc shoot offset");
_Static_assert(sizeof(MiniPC_ReceiveData) == 22, "mini pc control payload size");
_Static_assert(offsetof(MiniPC_ReceiveData, target_lock) == 20, "mini pc lock offset");
_Static_assert(MINI_PC_TX_SIZE == 47, "mini pc vision frame size");

extern USBD_HandleTypeDef hUsbDeviceHS;
volatile MiniPC_ReceiveData mini_pc_receive;

static ModuleIndex device;
static uint32_t receive_timeout;
static uint32_t receive_time;
static uint8_t initialized;
static uint8_t received;
static uint8_t sequence;
static uint8_t send_data[MINI_PC_TX_SIZE];
static uint8_t receive_data[MINI_PC_FRAME_MAX_SIZE];
static uint16_t receive_length;
static uint8_t receive_fifo[MINI_PC_FIFO_SIZE];
static volatile uint16_t fifo_read;
static volatile uint16_t fifo_write;
static volatile uint8_t fifo_overflow;
static volatile uint8_t reset_receive;

MiniPC_Status MiniPCInit(ModuleIndex index, uint32_t timeout_ms)
{
    if ((uint32_t)index >= MODULE_COUNT || timeout_ms == 0U || timeout_ms >= 0x80000000U)
        return MINI_PC_STATUS_INVALID_ARGUMENT;
    if (initialized) return MINI_PC_STATUS_ALREADY_INITIALIZED;
    if (DetectRegister(index, timeout_ms) != DETECT_STATUS_OK)
        return MINI_PC_STATUS_INVALID_ARGUMENT;

    device = index;
    receive_timeout = timeout_ms;
    fifo_read = fifo_write = 0;
    receive_length = 0;
    fifo_overflow = reset_receive = 0;
    received = sequence = 0;
    memset((void *)&mini_pc_receive, 0, sizeof(mini_pc_receive));
    initialized = 1;
    return MINI_PC_STATUS_OK;
}

MiniPC_Status MiniPCTransmit(const MiniPC_SendData *data)
{
    if (data == NULL) return MINI_PC_STATUS_INVALID_ARGUMENT;
    if (!initialized) return MINI_PC_STATUS_NOT_INITIALIZED;

    /* 同时防止USB断开释放pClassData，以及另一任务抢占后改写发送缓存。 */
    taskENTER_CRITICAL();
    USBD_CDC_HandleTypeDef *cdc = (USBD_CDC_HandleTypeDef *)hUsbDeviceHS.pClassData;
    if (hUsbDeviceHS.dev_state != USBD_STATE_CONFIGURED || cdc == NULL)
    {
        taskEXIT_CRITICAL();
        return MINI_PC_STATUS_NOT_READY;
    }
    if (cdc->TxState != 0U)
    {
        taskEXIT_CRITICAL();
        return MINI_PC_STATUS_BUSY;
    }

    send_data[0] = 0xA5;
    send_data[1] = (uint8_t)sizeof(*data);
    send_data[2] = (uint8_t)(sizeof(*data) >> 8);
    send_data[3] = sequence;
    append_CRC8_check_sum(send_data, MINI_PC_HEADER_SIZE);
    send_data[5] = (uint8_t)MINI_PC_VISION_CMD_ID;
    send_data[6] = (uint8_t)(MINI_PC_VISION_CMD_ID >> 8);
    memcpy(send_data + 7, data, sizeof(*data));
    append_CRC16_check_sum(send_data, MINI_PC_TX_SIZE - 2);
    send_data[MINI_PC_TX_SIZE - 2] = 0x0D;
    send_data[MINI_PC_TX_SIZE - 1] = 0x0A;
    uint8_t result = CDC_Transmit_HS(send_data, sizeof(send_data));
    if (result == USBD_OK) ++sequence;
    taskEXIT_CRITICAL();

    if (result == USBD_BUSY) return MINI_PC_STATUS_BUSY;
    return result == USBD_OK ? MINI_PC_STATUS_OK : MINI_PC_STATUS_USB_ERROR;
}

MiniPC_Status MiniPCRead(MiniPC_ReceiveData *data)
{
    if (data == NULL) return MINI_PC_STATUS_INVALID_ARGUMENT;
    if (!initialized) return MINI_PC_STATUS_NOT_INITIALIZED;
    MiniPC_Status status = MINI_PC_STATUS_OK;
    taskENTER_CRITICAL();
    if (!received || reset_receive || fifo_overflow) status = MINI_PC_STATUS_NO_DATA;
    else if ((uint32_t)(HAL_GetTick() - receive_time) >= receive_timeout)
        status = MINI_PC_STATUS_STALE;
    else memcpy(data, (const void *)&mini_pc_receive, sizeof(*data));
    taskEXIT_CRITICAL();
    return status;
}

/* USB中断只入队，不在中断内做CRC和解包；溢出后丢弃到任务重置为止。 */
void MiniPCReceive(const uint8_t *data, uint32_t length)
{
    if (!initialized || data == NULL || fifo_overflow || reset_receive) return;
    uint16_t used = (uint16_t)(fifo_write - fifo_read);
    if (length > (uint32_t)(MINI_PC_FIFO_SIZE - used))
    {
        fifo_overflow = 1;
        return;
    }
    uint16_t write = fifo_write;
    for (uint32_t i = 0; i < length; ++i)
        receive_fifo[write++ % MINI_PC_FIFO_SIZE] = data[i];
    fifo_write = write;
}

/* 枚举/断连时丢弃残留半帧，避免重连后与旧数据拼接。 */
void MiniPCResetReceive(void)
{
    reset_receive = 1;
}

static void MiniPCDecode(uint8_t byte)
{
    receive_data[receive_length++] = byte;
    while (receive_length)
    {
        uint16_t consumed = 1;
        if (receive_data[0] == 0xA5)
        {
            if (receive_length < MINI_PC_HEADER_SIZE) break;
            if (verify_CRC8_check_sum(receive_data, MINI_PC_HEADER_SIZE))
            {
                uint16_t payload = (uint16_t)(receive_data[1] | ((uint16_t)receive_data[2] << 8));
                if (payload <= MINI_PC_FRAME_MAX_SIZE - MINI_PC_FRAME_OVERHEAD)
                {
                    uint16_t total = payload + MINI_PC_FRAME_OVERHEAD;
                    if (receive_length < total) break;
                    if (verify_CRC16_check_sum(receive_data, total))
                    {
                        uint16_t cmd = (uint16_t)(receive_data[5] | ((uint16_t)receive_data[6] << 8));
                        if (cmd == MINI_PC_CONTROL_CMD_ID && payload == sizeof(MiniPC_ReceiveData))
                        {
                            taskENTER_CRITICAL();
                            /* 若解包期间断连或溢出，本轮不发布数据。 */
                            if (!reset_receive && !fifo_overflow)
                            {
                                memcpy((void *)&mini_pc_receive, receive_data + 7, payload);
                                receive_time = HAL_GetTick();
                                received = 1;
                                DetectUpdate(device);
                            }
                            taskEXIT_CRITICAL();
                        }
                        consumed = total;
                    }
                }
            }
        }
        /* 坏帧滑动一个字节，保留可能已经收到的下一帧头。CRLF作为噪声跳过。 */
        receive_length -= consumed;
        memmove(receive_data, receive_data + consumed, receive_length);
    }
}

void MiniPCProcess(void)
{
    if (!initialized) return;
    /* 每轮最多处理一个FIFO容量，避免持续接收占满默认任务。 */
    for (uint16_t i = 0; i < MINI_PC_FIFO_SIZE; ++i)
    {
        taskENTER_CRITICAL();
        if (reset_receive || fifo_overflow)
        {
            fifo_read = fifo_write;
            receive_length = 0;
            received = 0;
            reset_receive = fifo_overflow = 0;
        }
        if (fifo_read == fifo_write)
        {
            taskEXIT_CRITICAL();
            break;
        }
        uint8_t byte = receive_fifo[fifo_read++ % MINI_PC_FIFO_SIZE];
        taskEXIT_CRITICAL();
        MiniPCDecode(byte);
    }
}

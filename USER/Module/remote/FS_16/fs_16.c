#include "fs_16.h"
#include "remote_type.h"
#include "bsp_uart.h"
#include "detect.h"

#include <stddef.h>

#if defined(REMOTE_CONTROLLER_FS16)

#define REMOTE_FS16_CHANNEL_CENTER 1024

volatile Remote_Fs16 remote_fs16;
static uint8_t receive_buffer[REMOTE_FS16_FRAME_LENGTH];
static uint8_t receive_length;
static UART_Port remote_port;
static uint8_t remote_registered;

static int16_t Decode11(const uint8_t *data, uint8_t shift)
{
    return (int16_t)(((uint16_t)data[0] >> shift | ((uint16_t)data[1] << (8U - shift)) |
                      ((uint16_t)data[2] << (16U - shift))) & 0x07FFU);
}

static int16_t Fs16ToDjiRange(uint16_t value)
{
    int32_t mapped = ((int32_t)value - 240) * 1320 / 1567 + 364;
    if (mapped < 364) mapped = 364;
    if (mapped > 1684) mapped = 1684;
    return (int16_t)mapped - REMOTE_FS16_CHANNEL_CENTER;
}

static Remote_Switch Fs16Switch(uint16_t value)
{
    if (value >= 238U && value <= 242U) return REMOTE_SWITCH_UP;
    if (value >= 1022U && value <= 1026U) return REMOTE_SWITCH_MIDDLE;
    if (value >= 1805U && value <= 1809U) return REMOTE_SWITCH_DOWN;
    return 0;
}

static bool RemoteDecodeFs16(const uint8_t frame[REMOTE_FS16_FRAME_LENGTH], Remote_Fs16 *remote)
{
    Remote_Fs16 decoded;
    uint16_t raw_channel[6];
    uint16_t raw_switch[4];

    if (frame == NULL || remote == NULL || frame[0] != 0x0FU) return false;
    /* SBUS 帧尾为 0x00；兼容 SBUS2 的 0x04/0x14/0x24/0x34。 */
    if (frame[24] != 0x00U && frame[24] != 0x04U && frame[24] != 0x14U &&
        frame[24] != 0x24U && frame[24] != 0x34U) return false;
    decoded.frame_lost = (frame[23] & 0x04U) != 0U;
    decoded.failsafe = (frame[23] & 0x08U) != 0U;
    raw_channel[0] = Decode11(frame + 1, 0);
    raw_channel[1] = Decode11(frame + 2, 3);
    raw_channel[3] = Decode11(frame + 3, 6);
    raw_channel[2] = Decode11(frame + 5, 1);
    raw_channel[4] = Decode11(frame + 6, 4);
    raw_channel[5] = Decode11(frame + 7, 7);
    raw_switch[1] = Decode11(frame + 9, 2);
    raw_switch[0] = Decode11(frame + 10, 5);
    raw_switch[3] = Decode11(frame + 12, 0);
    raw_switch[2] = Decode11(frame + 13, 3);
    for (uint8_t index = 0; index < 6U; ++index)
        decoded.channel[index] = Fs16ToDjiRange(raw_channel[index]);
    decoded.switch_extra_left = Fs16Switch(raw_switch[0]);
    decoded.switch_left = Fs16Switch(raw_switch[1]);
    decoded.switch_right = Fs16Switch(raw_switch[2]);
    decoded.switch_extra_right = Fs16Switch(raw_switch[3]);
    if (decoded.switch_left == 0 || decoded.switch_right == 0 ||
        decoded.switch_extra_left == 0 || decoded.switch_extra_right == 0)
    {
        /* 失控预设值可能不在拨杆档位内，仍需上报故障；有效控制帧才能清除。 */
        remote->frame_lost = remote->frame_lost || decoded.frame_lost;
        remote->failsafe = remote->failsafe || decoded.failsafe;
        return false;
    }
    *remote = decoded;
    return true;
}

static bool RemoteFs16Receive(uint8_t data)
{
    if (receive_length == 0U && data != 0x0FU) return false;
    receive_buffer[receive_length++] = data;
    if (receive_length != REMOTE_FS16_FRAME_LENGTH) return false;
    receive_length = 0;
    return RemoteDecodeFs16(receive_buffer, (Remote_Fs16 *)&remote_fs16);
}

static void RemoteReceive(UART_RxFrame frame)
{
    /* 串口在线与无线链路状态分开：应用层还需检查 frame_lost/failsafe。 */
    for (uint16_t index = 0; index < frame.length; ++index)
        if (RemoteFs16Receive(frame.data[index])) DetectUpdate(frame.index);
}

UART_Status RemoteInit(ModuleIndex index, UART_Port port, uint32_t baudrate)
{
    UART_Status status;
    Detect_Status detect_status;

    if (remote_registered) return UARTInit(remote_port);
    detect_status = DetectRegister(index, 50U);
    if (detect_status != DETECT_STATUS_OK && detect_status != DETECT_STATUS_DUPLICATE_ID)
        return UART_STATUS_INVALID_ARGUMENT;
    status = UARTRegisterWithFormat(index, port, baudrate, UART_FORMAT_8E2, RemoteReceive);
    if (status != UART_STATUS_OK) return status;
    remote_port = port;
    remote_registered = 1;
    return UARTInit(port);
}

#endif

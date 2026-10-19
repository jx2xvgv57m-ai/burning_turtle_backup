#include "dji_dr16.h"
#include "remote_type.h"
#include "bsp_uart.h"
#include "detect.h"

#include <stddef.h>

#if defined(REMOTE_CONTROLLER_DJI_DR16)

volatile Remote_DjiDr16 remote_dji_dr16;
static uint8_t receive_buffer[REMOTE_DJI_DR16_FRAME_LENGTH];
static uint8_t receive_length;
static UART_Port remote_port;
static uint8_t remote_registered;

static int16_t Decode11(const uint8_t *data, uint8_t shift)
{
    return (int16_t)(((uint16_t)data[0] >> shift | ((uint16_t)data[1] << (8U - shift)) |
                      ((uint16_t)data[2] << (16U - shift))) & 0x07FFU);
}

static bool RemoteDecodeDjiDr16(const uint8_t frame[REMOTE_DJI_DR16_FRAME_LENGTH], Remote_DjiDr16 *remote)
{
    Remote_DjiDr16 decoded;
    uint16_t raw_channel[5];

    if (frame == NULL || remote == NULL) return false;
    raw_channel[0] = Decode11(frame, 0);
    raw_channel[1] = Decode11(frame + 1, 3);
    raw_channel[2] = Decode11(frame + 2, 6);
    raw_channel[3] = Decode11(frame + 4, 1);
    raw_channel[4] = (uint16_t)frame[16] | ((uint16_t)frame[17] << 8);
    decoded.switch_right = (Remote_Switch)((frame[5] >> 4) & 0x03U);
    decoded.switch_left = (Remote_Switch)((frame[5] >> 6) & 0x03U);
    if (decoded.switch_left == 0 || decoded.switch_right == 0) return false;
    for (uint8_t index = 0; index < 5U; ++index)
    {
        if (raw_channel[index] < 364U || raw_channel[index] > 1684U) return false;
        decoded.channel[index] = (int16_t)raw_channel[index] - REMOTE_DJI_DR16_CHANNEL_CENTER;
    }
    decoded.mouse_x = (int16_t)((uint16_t)frame[6] | ((uint16_t)frame[7] << 8));
    decoded.mouse_y = (int16_t)((uint16_t)frame[8] | ((uint16_t)frame[9] << 8));
    decoded.mouse_z = (int16_t)((uint16_t)frame[10] | ((uint16_t)frame[11] << 8));
    decoded.mouse_left = frame[12];
    decoded.mouse_right = frame[13];
    decoded.keyboard = (uint16_t)frame[14] | ((uint16_t)frame[15] << 8);
    *remote = decoded;
    return true;
}

static bool RemoteDjiDr16Receive(uint8_t data)
{
    receive_buffer[receive_length++] = data;
    if (receive_length != REMOTE_DJI_DR16_FRAME_LENGTH) return false;
    if (RemoteDecodeDjiDr16(receive_buffer, (Remote_DjiDr16 *)&remote_dji_dr16))
    {
        receive_length = 0;
        return true;
    }
    for (uint8_t index = 1; index < receive_length; ++index)
        receive_buffer[index - 1] = receive_buffer[index];
    --receive_length;
    return false;
}

static void RemoteReceive(UART_RxFrame frame)
{
    for (uint16_t index = 0; index < frame.length; ++index)
        if (RemoteDjiDr16Receive(frame.data[index])) DetectUpdate(frame.index);
}

UART_Status RemoteInit(ModuleIndex index, UART_Port port, uint32_t baudrate)
{
    UART_Status status;
    Detect_Status detect_status;

    if (remote_registered) return UARTInit(remote_port);
    detect_status = DetectRegister(index, 50U);
    if (detect_status != DETECT_STATUS_OK && detect_status != DETECT_STATUS_DUPLICATE_ID)
        return UART_STATUS_INVALID_ARGUMENT;
    status = UARTRegisterWithFormat(index, port, baudrate, UART_FORMAT_8E1, RemoteReceive);
    if (status != UART_STATUS_OK) return status;
    remote_port = port;
    remote_registered = 1;
    return UARTInit(port);
}

#endif

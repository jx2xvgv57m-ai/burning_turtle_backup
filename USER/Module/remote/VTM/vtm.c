#include "vtm.h"
#include "CRC8_CRC16.h"
#include "detect.h"

#include <string.h>

volatile Remote_Vtm remote_vtm;
static uint8_t receive_buffer[REMOTE_VTM_FRAME_LENGTH];
static uint8_t receive_length;
static ModuleIndex remote_index;
static UART_Port remote_port;
static uint32_t remote_baudrate;
static uint32_t remote_timeout_ms;
static uint8_t remote_registered;
static Vtm_KeyTiming key_timing = {100U, 120U, 100U};
static uint32_t last_valid_tick;
static bool received_valid;

static uint16_t Read16(const uint8_t *data)
{
    return (uint16_t)data[0] | ((uint16_t)data[1] << 8);
}

static uint16_t Decode11(const uint8_t *data, uint8_t shift)
{
    return (uint16_t)(((uint32_t)data[0] >> shift |
                      ((uint32_t)data[1] << (8U - shift)) |
                      ((uint32_t)data[2] << (16U - shift))) & 0x07FFU);
}

static bool RemoteDecodeVtm(uint8_t frame[REMOTE_VTM_FRAME_LENGTH], Remote_Vtm *remote)
{
    Remote_Vtm decoded = {0};
    uint16_t raw_channel[5];

    if (frame[0] != REMOTE_VTM_SOF_1 || frame[1] != REMOTE_VTM_SOF_2 ||
        !verify_CRC16_check_sum(frame, REMOTE_VTM_FRAME_LENGTH)) return false;

    /* 按原库packed帧的固定字节偏移解析，不依赖编译器位域布局。 */
    raw_channel[0] = Decode11(frame + 2, 0);
    raw_channel[1] = Decode11(frame + 3, 3);
    raw_channel[2] = Decode11(frame + 4, 6);
    raw_channel[3] = Decode11(frame + 6, 1);
    raw_channel[4] = Decode11(frame + 8, 1);
    decoded.mode_sw = (Remote_VtmMode)((frame[7] >> 4) & 0x03U);
    if (decoded.mode_sw > REMOTE_VTM_MODE_S) return false;
    for (uint8_t index = 0; index < 5U; ++index)
    {
        if (raw_channel[index] < 364U || raw_channel[index] > 1684U) return false;
        decoded.channel[index] = (int16_t)raw_channel[index] - REMOTE_VTM_CHANNEL_CENTER;
    }
    decoded.pause = (frame[7] & 0x40U) != 0U;
    decoded.fn_left = (frame[7] & 0x80U) != 0U;
    decoded.fn_right = (frame[8] & 0x01U) != 0U;
    decoded.trigger = (frame[9] & 0x10U) != 0U;
    decoded.mouse_x = (int16_t)Read16(frame + 10);
    decoded.mouse_y = (int16_t)Read16(frame + 12);
    decoded.mouse_z = (int16_t)Read16(frame + 14);
    decoded.mouse_left = frame[16] & 0x03U;
    decoded.mouse_right = (frame[16] >> 2) & 0x03U;
    decoded.mouse_middle = (frame[16] >> 4) & 0x03U;
    decoded.keyboard = Read16(frame + 17);
    *remote = decoded;
    return true;
}

static bool RemoteVtmReceive(uint8_t data)
{
    Remote_Vtm decoded;
    if (receive_length == 0U && data != REMOTE_VTM_SOF_1) return false;
    receive_buffer[receive_length++] = data;
    if (receive_length != REMOTE_VTM_FRAME_LENGTH) return false;
    if (RemoteDecodeVtm(receive_buffer, &decoded))
    {
        uint32_t now_ms = HAL_GetTick();
        if (received_valid && now_ms - last_valid_tick >= remote_timeout_ms)
            VtmKeysReset();
        uint8_t mouse_buttons = (decoded.mouse_left & 1U) |
                                ((decoded.mouse_right & 1U) << 1) |
                                ((decoded.mouse_middle & 1U) << 2);
        uint8_t buttons = (uint8_t)decoded.pause | ((uint8_t)decoded.fn_left << 1) |
                          ((uint8_t)decoded.fn_right << 2) | ((uint8_t)decoded.trigger << 3);
        VtmKeysUpdate(decoded.keyboard, mouse_buttons, buttons, now_ms, &key_timing);
        remote_vtm = decoded;
        last_valid_tick = now_ms;
        received_valid = true;
        receive_length = 0;
        return true;
    }
    /* CRC错误/丢字节时保留后缀，找下一个帧头，也支持跨回调拆包。 */
    uint8_t start = 1;
    while (start < receive_length && receive_buffer[start] != REMOTE_VTM_SOF_1) ++start;
    receive_length -= start;
    memmove(receive_buffer, receive_buffer + start, receive_length);
    return false;
}

bool VtmSetKeyTiming(uint32_t keyboard_ms, uint32_t mouse_ms, uint32_t button_ms)
{
    if (remote_registered || keyboard_ms == 0U || keyboard_ms > 0x7FFFFFFFU ||
        mouse_ms == 0U || mouse_ms > 0x7FFFFFFFU ||
        button_ms == 0U || button_ms > 0x7FFFFFFFU) return false;
    key_timing = (Vtm_KeyTiming){keyboard_ms, mouse_ms, button_ms};
    return true;
}

static void RemoteReceive(UART_RxFrame frame)
{
    for (uint16_t index = 0; index < frame.length; ++index)
        if (RemoteVtmReceive(frame.data[index])) DetectUpdate(frame.index);
}

UART_Status VtmInit(ModuleIndex index, UART_Port port, uint32_t baudrate, uint32_t timeout_ms)
{
    UART_Status status;
    Detect_Status detect_status;

    if ((uint32_t)index >= MODULE_COUNT || (uint32_t)port >= UART_PORT_COUNT ||
        baudrate == 0U || baudrate > 12500000U ||
        timeout_ms == 0U || timeout_ms > 0x7FFFFFFFU) return UART_STATUS_INVALID_ARGUMENT;
    if (remote_registered)
    {
        if (index != remote_index || port != remote_port || baudrate != remote_baudrate ||
            timeout_ms != remote_timeout_ms) return UART_STATUS_ALREADY_REGISTERED;
        return UARTInit(remote_port);
    }
    detect_status = DetectRegister(index, timeout_ms);
    if (detect_status != DETECT_STATUS_OK && detect_status != DETECT_STATUS_DUPLICATE_ID)
        return UART_STATUS_INVALID_ARGUMENT;
    if (detect_status == DETECT_STATUS_DUPLICATE_ID &&
        detect_list[index].offline_threshold != timeout_ms) return UART_STATUS_INVALID_ARGUMENT;
    status = UARTRegisterWithFormat(index, port, baudrate, UART_FORMAT_8N1, RemoteReceive);
    if (status != UART_STATUS_OK) return status;
    remote_index = index;
    remote_port = port;
    remote_baudrate = baudrate;
    remote_timeout_ms = timeout_ms;
    remote_registered = 1;
    return UARTInit(port);
}

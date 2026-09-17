#include "board_contact.h"

#if defined(DOUBLE_BOARD)
#include <string.h>

static BoardContactPacket *packets[BOARD_CONTACT_MAX_COUNT];
static uint8_t packet_count;

static uint8_t BoardContactIsSender(sender_type sender)
{
#if defined(GIMBAL_BOARD)
    return sender == SENDER_GIMBAL;
#elif defined(CHASSIS_BOARD)
    return sender == SENDER_CHASSIS;
#endif
}

/** @brief 按总线和ID找到配置，长度匹配后直接写入对应数据。 */
static void BoardContactReceive(CAN_RxFrame frame)
{
    for (uint8_t i = 0; i < packet_count; ++i)
    {
        BoardContactPacket *packet = packets[i];

        if (packet->bus != frame.bus || packet->id != frame.id)
        {
            continue;
        }
        if (frame.length != packet->length)
        {
            return;
        }
        memcpy(packet->data, frame.data, frame.length);
        return;
    }
}

CAN_Status BoardContactRegister(BoardContactPacket *packet)
{
    CAN_Status status;

    if (packet == NULL || packet->data == NULL ||
        packet->length == 0 || packet->length > BSP_CAN_MAX_DATA_SIZE ||
        (uint32_t)packet->bus >= CAN_BUS_COUNT || packet->id > 0x7FF ||
        (packet->sender != SENDER_CHASSIS && packet->sender != SENDER_GIMBAL))
    {
        return CAN_STATUS_INVALID_ARGUMENT;
    }
    for (uint8_t i = 0; i < packet_count; ++i)
    {
        if (packets[i] == packet ||
            (packets[i]->bus == packet->bus && packets[i]->id == packet->id))
        {
            return CAN_STATUS_DUPLICATE_ID;
        }
    }
    if (packet_count == BOARD_CONTACT_MAX_COUNT)
    {
        return CAN_STATUS_NO_RESOURCE;
    }
    if (!BoardContactIsSender(packet->sender))
    {
        status = CANRegisterRx(packet->bus, packet->id, BoardContactReceive);
        if (status != CAN_STATUS_OK)
        {
            return status;
        }
    }
    packets[packet_count++] = packet;
    return CAN_STATUS_OK;
}

CAN_Status BoardContactInit(void)
{
    uint8_t used[CAN_BUS_COUNT] = {0};
    CAN_Status result = CAN_STATUS_OK;

    for (uint8_t i = 0; i < packet_count; ++i)
    {
        used[packets[i]->bus] = 1;
    }
    for (uint32_t bus = 0; bus < CAN_BUS_COUNT; ++bus)
    {
        if (used[bus])
        {
            CAN_Status status = CANInit((CAN_Bus)bus);
            if (result == CAN_STATUS_OK)
            {
                result = status;
            }
        }
    }
    return result;
}

CAN_Status BoardContactTransmit(BoardContactPacket *packet)
{
    if (packet == NULL || packet->data == NULL ||
        packet->length == 0 || packet->length > BSP_CAN_MAX_DATA_SIZE ||
        !BoardContactIsSender(packet->sender))
    {
        return CAN_STATUS_INVALID_ARGUMENT;
    }
    for (uint8_t i = 0; i < packet_count; ++i)
    {
        if (packets[i] == packet)
        {
            return CANTransmit(packet->bus, packet->id, packet->data, packet->length);
        }
    }
    return CAN_STATUS_NOT_STARTED;
}
#endif

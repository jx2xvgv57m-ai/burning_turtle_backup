/** @brief 参考 26_infantry/User/App/can_receive.c 的直接解析、分组发送方式。 */
#include "dji_motor.h"
#include "detect.h"

volatile DJI_MotorMeasure dji_motor_measure[DJI_MOTOR_MAX_COUNT];
int16_t dji_motor_output[DJI_MOTOR_MAX_COUNT];

/* 注册表只保存分组信息，上层使用编号，不传对象指针。 */
static struct
{
    CAN_Bus bus;
    uint32_t rx_id;
    uint8_t group;
    uint8_t slot;
    int16_t limit;
    uint8_t registered;
} motors[DJI_MOTOR_MAX_COUNT];
static uint8_t group_used[CAN_BUS_COUNT][3];
static const uint32_t tx_ids[3] = {DJI_MOTOR_TX_200, DJI_MOTOR_TX_1FF, DJI_MOTOR_TX_2FF};

static void DJIMotorDecode(CAN_RxFrame frame)
{
    uint32_t index;
    DJI_MotorMeasure motor;
    uint16_t ecd;
    if ((uint32_t)frame.bus >= CAN_BUS_COUNT || frame.length != 8U ||
        frame.id < DJI_MOTOR_RX_BASE || frame.id >= DJI_MOTOR_RX_BASE + DJI_MOTOR_RX_COUNT)
        return;
    ecd = (uint16_t)((uint16_t)frame.data[0] << 8U) | frame.data[1];
    if (ecd > 8191U) return;

    for (index = 0; index < DJI_MOTOR_MAX_COUNT; ++index)
        if (motors[index].registered && motors[index].bus == frame.bus && motors[index].rx_id == frame.id) break;
    if (index == DJI_MOTOR_MAX_COUNT) return;
    motor = dji_motor_measure[index];
    motor.last_ecd = motor.received ? motor.ecd : ecd;
    motor.ecd = ecd;
    motor.speed_rpm = (int16_t)((uint16_t)frame.data[2] << 8U | frame.data[3]);
    motor.given_current = (int16_t)((uint16_t)frame.data[4] << 8U | frame.data[5]);
    motor.temperate = frame.data[6];
    /* 半圈是4096；首帧 last_ecd = ecd，不误计圈数。 */
    if ((int32_t)motor.ecd - motor.last_ecd > 4096)
        --motor.round_cnt;
    else if ((int32_t)motor.ecd - motor.last_ecd < -4096)
        ++motor.round_cnt;
    motor.total_ecd = (int64_t)motor.round_cnt * 8192 + motor.ecd;
    motor.angle_deg = motor.ecd * (360.0f / 8192.0f);
    motor.total_angle_deg = (float)motor.total_ecd * (360.0f / 8192.0f);
    motor.received = 1U;
    dji_motor_measure[index] = motor;
    DetectUpdate((ModuleIndex)index);
}

CAN_Status DJIMotorInit(void)
{
    CAN_Status result = CAN_STATUS_OK;
    for (uint8_t bus = 0; bus < CAN_BUS_COUNT; ++bus)
    {
        if (group_used[bus][0] || group_used[bus][1] || group_used[bus][2])
        {
            CAN_Status status = CANInit((CAN_Bus)bus);
            if (result == CAN_STATUS_OK) result = status;
        }
    }
    return result;
}

CAN_Status DJIMotorRegister(ModuleIndex index, CAN_Bus bus, DJI_MotorType type, uint8_t motor_id, uint32_t timeout_ms)
{
    uint32_t rx_id;
    uint8_t group, slot;
    CAN_Status status;
    if ((uint32_t)index >= DJI_MOTOR_MAX_COUNT ||
        (uint32_t)bus >= CAN_BUS_COUNT || (uint32_t)type > DJI_GM6020 ||
        motor_id == 0 || motor_id > (type == DJI_GM6020 ? 7 : 8) ||
        timeout_ms == 0U || timeout_ms >= 0x80000000U)
        return CAN_STATUS_INVALID_ARGUMENT;
    if (motors[index].registered || detect_list[index].offline_threshold != 0U)
        return CAN_STATUS_DUPLICATE_ID;
    rx_id = (type == DJI_GM6020 ? 0x204U : 0x200U) + motor_id;
    group = (motor_id <= 4 ? 0 : 1) + (type == DJI_GM6020 ? 1 : 0);
    slot = (motor_id - 1) % 4;
    for (uint32_t i = 0; i < DJI_MOTOR_MAX_COUNT; ++i)
        if (motors[i].registered && motors[i].bus == bus && (motors[i].rx_id == rx_id ||
            (motors[i].group == group && motors[i].slot == slot)))
            return CAN_STATUS_DUPLICATE_ID;
    status = CANRegisterRx(bus, rx_id, DJIMotorDecode);
    if (status != CAN_STATUS_OK) return status;
    /* 启动前串行注册：参数和检测槽已检查，路由成功后再注册检测。 */
    (void)DetectRegister(index, timeout_ms);
    motors[index].bus = bus;
    motors[index].rx_id = rx_id;
    motors[index].group = group;
    motors[index].slot = slot;
    motors[index].limit = type == DJI_M2006 ? 10000 : (type == DJI_M3508 ? 16384 : 30000);
    motors[index].registered = 1;
    group_used[bus][group] = 1;
    return CAN_STATUS_OK;
}

CAN_Status DJIMotorTransmit(void)
{
    uint8_t data[CAN_BUS_COUNT][3][8] = {0};
    CAN_Status result = CAN_STATUS_OK;
    for (uint32_t i = 0; i < DJI_MOTOR_MAX_COUNT; ++i)
    {
        if (!motors[i].registered) continue;
        int16_t output = dji_motor_output[i];
        CAN_Bus bus = motors[i].bus;
        uint8_t group = motors[i].group;
        uint8_t byte = motors[i].slot * 2;
        if (output > motors[i].limit) output = motors[i].limit;
        else if (output < -motors[i].limit) output = -motors[i].limit;
        data[bus][group][byte] = (uint8_t)((uint16_t)output >> 8U);
        data[bus][group][byte + 1] = (uint8_t)output;
    }
    for (uint8_t bus = 0; bus < CAN_BUS_COUNT; ++bus)
        for (uint8_t group = 0; group < 3; ++group)
            if (group_used[bus][group])
            {
                CAN_Status status = CANTransmit((CAN_Bus)bus, tx_ids[group], data[bus][group], 8);
                if (result == CAN_STATUS_OK) result = status;
            }
    return result;
}

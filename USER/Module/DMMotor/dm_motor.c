/** @brief 参考26_infantry/component/Motor/DM_motor.c，收发统一通过CAN BSP。 */
#include "dm_motor.h"
#include "Algo.h"
#include "detect.h"
#include <string.h>

volatile DM_MotorMeasure dm_motor_measure[DM_MOTOR_MAX_COUNT];
DM_MotorOutput dm_motor_output[DM_MOTOR_MAX_COUNT];

/* 将电机原始 rad、rad/s 量程换算为度、度/秒，保持原协议映射。 */
const DM_MotorLimit limit_4340 = {
    .pos_min = -3.14159f * RAD_TO_ANGLE,
    .pos_max = 3.14159f * RAD_TO_ANGLE,
    .vel_min =  -10.0f * RAD_TO_ANGLE,
    .vel_max =  10.0f * RAD_TO_ANGLE,
    .torq_min = -28.0f,
    .torq_max = 28.0f
};
const DM_MotorLimit limit_4310 = {
    .pos_min = -12.5f * RAD_TO_ANGLE,
    .pos_max = 12.5f * RAD_TO_ANGLE,
    .vel_min = -30.0f * RAD_TO_ANGLE,
    .vel_max = 30.0f * RAD_TO_ANGLE,
    .torq_min = -10.0f,
    .torq_max = 10.0f
};


static struct
{
    CAN_Bus bus;
    DM_MotorMode mode;
    uint16_t motor_id, master_id, tx_id;
    DM_MotorLimit limit;
    uint8_t registered;
} motors[DM_MOTOR_MAX_COUNT];

/* 工程Release使用-Ofast；检查IEEE754位模式，避免isfinite被优化掉。 */
_Static_assert(sizeof(float) == sizeof(uint32_t), "DM protocol requires 32-bit float");
static uint8_t DMMotorFinite(float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return (bits & 0x7F800000U) != 0x7F800000U;
}

static uint8_t DMMotorRangeValid(float min, float max)
{
    return DMMotorFinite(min) && DMMotorFinite(max) && min != max && DMMotorFinite(max - min);
}

static float DMMotorClamp(float value, float min, float max)
{
    if (min > max) { float tmp = min; min = max; max = tmp; }
    if (value < min) return min;
    if (value > max) return max;
    return value;
}

static uint16_t DMMotorEncode(float value, float min, float max, uint16_t full)
{
    value = DMMotorClamp(value, min, max);
    float code = (value - min) / (max - min) * full;
    /* 再限制浮点舍入后的结果，避免越过字段边界。 */
    if (code <= 0.0f) return 0;
    if (code >= full) return full;
    return (uint16_t)code;
}

static float DMMotorDecodeValue(uint16_t code, float min, float max, uint16_t full)
{
    return (float)code / full * (max - min) + min;
}

static void DMMotorDecode(CAN_RxFrame frame)
{
    if ((uint32_t)frame.bus >= CAN_BUS_COUNT || frame.length != 8U) return;
    for (uint32_t i = 0; i < DM_MOTOR_MAX_COUNT; ++i)
    {
        if (!motors[i].registered || motors[i].bus != frame.bus || motors[i].master_id != frame.id) continue;
        DM_MotorMeasure motor = {0};
        DM_MotorLimit limit = motors[i].limit;
        motor.motor_id = frame.data[0] & 0x0FU;
        motor.state = frame.data[0] >> 4U;
        motor.p_int = (uint16_t)((uint16_t)frame.data[1] << 8U) | frame.data[2];
        motor.v_int = (uint16_t)((uint16_t)frame.data[3] << 4U) | (frame.data[4] >> 4U);
        motor.t_int = (uint16_t)((uint16_t)(frame.data[4] & 0x0FU) << 8U) | frame.data[5];
        motor.mos_temperature = frame.data[6];
        motor.rotor_temperature = frame.data[7];
        motor.position = DMMotorDecodeValue(motor.p_int, limit.pos_min, limit.pos_max, 65535U);
        motor.velocity = DMMotorDecodeValue(motor.v_int, limit.vel_min, limit.vel_max, 4095U);
        motor.torque = DMMotorDecodeValue(motor.t_int, limit.torq_min, limit.torq_max, 4095U);
        motor.received = 1U;
        dm_motor_measure[i] = motor;
        DetectUpdate((ModuleIndex)i);
        return;
    }
}

CAN_Status DMMotorRegister(ModuleIndex index, CAN_Bus bus, DM_MotorMode mode,
                          uint16_t motor_id, uint16_t master_id, DM_MotorLimit limit)
{
    if ((uint32_t)index >= DM_MOTOR_MAX_COUNT || (uint32_t)bus >= CAN_BUS_COUNT ||
        (uint32_t)mode > DM_SPEED || !motor_id || motor_id > (mode == DM_SPEED ? 0x5FFU : 0x7FFU) ||
        master_id > 0x7FFU || !DMMotorRangeValid(limit.pos_min, limit.pos_max) ||
        !DMMotorRangeValid(limit.vel_min, limit.vel_max) || !DMMotorRangeValid(limit.torq_min, limit.torq_max))
        return CAN_STATUS_INVALID_ARGUMENT;
    if (motors[index].registered) return CAN_STATUS_DUPLICATE_ID;
    uint16_t tx_id = motor_id + (mode == DM_SPEED ? 0x200U : 0U);
    if (master_id == motor_id || master_id == tx_id) return CAN_STATUS_DUPLICATE_ID;
    for (uint32_t i = 0; i < DM_MOTOR_MAX_COUNT; ++i)
        if (motors[i].registered && motors[i].bus == bus &&
            (motors[i].motor_id == motor_id || motors[i].motor_id == tx_id || motors[i].motor_id == master_id ||
             motors[i].tx_id == motor_id || motors[i].tx_id == tx_id || motors[i].tx_id == master_id ||
             motors[i].master_id == motor_id || motors[i].master_id == tx_id || motors[i].master_id == master_id))
            return CAN_STATUS_DUPLICATE_ID;
    CAN_Status status = CANRegisterRx(bus, master_id, DMMotorDecode);
    if (status != CAN_STATUS_OK) return status;
    motors[index].bus = bus;
    motors[index].mode = mode;
    motors[index].motor_id = motor_id;
    motors[index].master_id = master_id;
    motors[index].tx_id = tx_id;
    motors[index].limit = limit;
    motors[index].registered = 1U;
    return CAN_STATUS_OK;
}

CAN_Status DMMotorInit(void)
{
    uint8_t used[CAN_BUS_COUNT] = {0};
    CAN_Status result = CAN_STATUS_OK;
    for (uint32_t i = 0; i < DM_MOTOR_MAX_COUNT; ++i)
        if (motors[i].registered) used[motors[i].bus] = 1U;
    for (uint8_t bus = 0; bus < CAN_BUS_COUNT; ++bus)
        if (used[bus])
        {
            CAN_Status status = CANInit((CAN_Bus)bus);
            if (result == CAN_STATUS_OK) result = status;
        }
    return result;
}

CAN_Status DMMotorSendCommand(ModuleIndex index, DM_MotorCommand command)
{
    if ((uint32_t)index >= DM_MOTOR_MAX_COUNT || !motors[index].registered ||
        (command != DM_ENABLE && command != DM_DISABLE && command != DM_SAVE_ZERO && command != DM_CLEAR_ERROR))
        return CAN_STATUS_INVALID_ARGUMENT;
    uint8_t data[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, (uint8_t)command};
    return CANTransmit(motors[index].bus, motors[index].motor_id, data, 8);
}

CAN_Status DMMotorTransmit(void)
{
    CAN_Status result = CAN_STATUS_OK;
    for (uint32_t i = 0; i < DM_MOTOR_MAX_COUNT; ++i)
    {
        if (!motors[i].registered) continue;
        DM_MotorOutput output = dm_motor_output[i];
        DM_MotorLimit limit = motors[i].limit;
        uint8_t data[8] = {0};
        uint8_t length = 8;
        if (!DMMotorFinite(output.velocity) || (motors[i].mode == DM_MIT &&
            (!DMMotorFinite(output.position) || !DMMotorFinite(output.kp) ||
             !DMMotorFinite(output.kd) || !DMMotorFinite(output.torque))))
        {
            if (result == CAN_STATUS_OK) result = CAN_STATUS_INVALID_ARGUMENT;
            continue;
        }
        if (motors[i].mode == DM_MIT)
        {
            uint16_t p = DMMotorEncode(output.position, limit.pos_min, limit.pos_max, 65535U);
            uint16_t v = DMMotorEncode(output.velocity, limit.vel_min, limit.vel_max, 4095U);
            uint16_t t = DMMotorEncode(output.torque, limit.torq_min, limit.torq_max, 4095U);
            uint16_t kp = DMMotorEncode(output.kp, 0.0f, 500.0f, 4095U);
            uint16_t kd = DMMotorEncode(output.kd, 0.0f, 5.0f, 4095U);
            data[0] = (uint8_t)(p >> 8U);
            data[1] = (uint8_t)p;
            data[2] = (uint8_t)(v >> 4U);
            data[3] = (uint8_t)((v << 4U) | (kp >> 8U));
            data[4] = (uint8_t)kp;
            data[5] = (uint8_t)(kd >> 4U);
            data[6] = (uint8_t)((kd << 4U) | (t >> 8U));
            data[7] = (uint8_t)t;
        }
        else
        {
            uint32_t bits;
            /* 速度模式直接发送float，协议单位仍为rad/s。 */
            float velocity = DMMotorClamp(output.velocity, limit.vel_min, limit.vel_max) * ANGLE_TO_RAD;
            memcpy(&bits, &velocity, sizeof(bits));
            for (uint8_t byte = 0; byte < 4; ++byte) data[byte] = (uint8_t)(bits >> (byte * 8U));
            length = 4;
        }
        CAN_Status status = CANTransmit(motors[i].bus, motors[i].tx_id, data, length);
        if (result == CAN_STATUS_OK) result = status;
    }
    return result;
}

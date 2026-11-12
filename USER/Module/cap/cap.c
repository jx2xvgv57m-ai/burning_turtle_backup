/* 适配26_infantry/application/Chassis/Cap.c，电容固定为单实例。 */
#include "cap.h"
#include "detect.h"
#include <stddef.h>

volatile Supercap_FeedbackFrame_t feedback_frame;
static ModuleIndex cap_index;
static uint8_t registered;

static void Cap_Can_Receive(CAN_RxFrame frame);

CAN_Status Cap_init(ModuleIndex index)
{
    if ((uint32_t)index >= MODULE_COUNT) return CAN_STATUS_INVALID_ARGUMENT;
    if (registered && index != cap_index) return CAN_STATUS_DUPLICATE_ID;
    if (!registered)
    {
        if (detect_list[index].offline_threshold != 0U)
            return CAN_STATUS_DUPLICATE_ID;
        CAN_Status status = CANRegisterRx(CAP_CAN_BUS, CAP_FEEDBACK, Cap_Can_Receive);
        if (status != CAN_STATUS_OK) return status;
        /* 单一电容任务初始化，路由注册成功后再占用Detect。 */
        (void)DetectRegister(index, CAP_OFFLINE_TIME);
        cap_index = index;
        registered = 1U;
    }
    /* BSP允许重复启动；启动失败时重试不会重复注册。 */
    return CANInit(CAP_CAN_BUS);
}

CAN_Status Cap_Can_Control(float power_limit, uint8_t state)
{
    if (!registered) return CAN_STATUS_NOT_STARTED;
    Supercap_ControlFrame_t control_frame = {0};
    /* 功率来自裁判系统uint16，减余量后限幅，避免转换为uint8时越界。 */
    if (power_limit < 0.0f) power_limit = 0.0f;
    else if (power_limit > 255.0f) power_limit = 255.0f;
    control_frame.bits.enable = (state == 1U) ? 0x01 : 0x00;
    control_frame.bits.power_set = (uint8_t)power_limit;

    /* 当前CAN BSP负责排队，无需再等旧HAL的空闲邮箱。 */
    return CANTransmit(CAP_CAN_BUS, CAP_CONTROL, control_frame.data, 8U);
}

static void Cap_Can_Receive(CAN_RxFrame frame)
{
    if (frame.bus == CAP_CAN_BUS && (frame.length == 6U || frame.length == 8U))
    {
        Cap_Data_Get(frame.id, frame.data);
    }
}

void Cap_Data_Get(uint32_t can_id, const uint8_t *rx_data)
{
    if (registered && can_id == CAP_FEEDBACK && rx_data != NULL)
    {
        feedback_frame.power_set = (uint16_t)((uint16_t)rx_data[0] << 8) | rx_data[1];
        feedback_frame.current_power = (uint16_t)((uint16_t)rx_data[2] << 8) | rx_data[3];
        feedback_frame.voltage = (uint16_t)((uint16_t)rx_data[4] << 8) | rx_data[5];
        DetectUpdate(cap_index);
    }
}

float cap_Get_Boosting_Power(float _upper, float _mid, float _lower)
{
    (void)_upper;
    float boost_Power = 0.0f;
    float Volt = (float)feedback_frame.voltage / 100.0f;
    if (Volt >= _mid)
    {
        boost_Power = Volt * 15.0f;
    }
    else if (Volt < _mid && Volt >= _lower)
    {
        boost_Power = 5.0f + 10.0f * (Volt - 5.0f) / 5.0f;
    }
    else
    {
        boost_Power = 0;
    }
    return boost_Power;
}

#ifndef BURNING_TURTLE_CAP_H
#define BURNING_TURTLE_CAP_H

#include "Can/bsp_can.h"
#include "Module.h"

#define CAP_CAN_BUS CAN_BUS_2   /* 沿用源工程CAN2接线。 */
#define CAP_OFFLINE_TIME 100U

typedef enum {
    CAP_CONTROL = 0x301,
    CAP_FEEDBACK = 0x302,
} CAP_SAFETY_ID_e;

/* 控制帧：标准ID 0x301，8字节，前两字节为使能和整数功率W。 */
typedef struct {
    union {
        uint8_t data[8];
        struct {
            uint8_t enable : 8;
            uint8_t power_set : 8;
        } bits;
        uint16_t value;
    };
} Supercap_ControlFrame_t;

/* 反馈帧：标准ID 0x302，三个大端uint16，原始值除以100得到W/W/V。 */
typedef struct {
    uint16_t power_set;
    uint16_t current_power;
    uint16_t voltage;
} Supercap_FeedbackFrame_t;

/* 唯一电容的反馈，由CAN接收中断更新。 */
extern volatile Supercap_FeedbackFrame_t feedback_frame;

/* 初始化唯一电容，设备编号由应用传入；同一编号可重试，不支持改绑。
 * 在单一初始化入口调用，对应MX_FDCANx_Init须先完成。
 */
CAN_Status Cap_init(ModuleIndex index);
/* 发送一帧控制数据，功率单位W，state为1使能、0失能。 */
CAN_Status Cap_Can_Control(float power_limit, uint8_t state);
/* rx_data至少有6字节；正常由内部CAN回调调用。 */
void Cap_Data_Get(uint32_t can_id, const uint8_t *rx_data);
/* 保持源工程参数和公式，_upper在源工程中也未参与计算。 */
float cap_Get_Boosting_Power(float _upper, float _mid, float _lower);

#endif

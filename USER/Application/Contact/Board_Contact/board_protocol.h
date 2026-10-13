/**
 * @file board_protocol.h
 * @author sanyue
 * @warning 一定要静态检查_Static_assert！！！，小心超数据啊
 */

#pragma once
#include <stdint.h>

#include "board_contact.h"
#include "Launcher.h"

typedef enum
{
    GIMBAL_DETEDCT_ID = 0x080,
} BoardContactId;

typedef struct
{
    launcher_chassis_send_t launcher_chassis_send;
} Chassis_info_pack1_t;

extern Chassis_info_pack1_t Chassis_info_pack1;

typedef struct {
    launcher_gimbal_send_t launcher_gimbal_send;
} Gimbal_info_pack1_t;
 extern Gimbal_info_pack1_t Gimbal_info_pack1;

/************************************************
 * @brief Gimbal检测信息
 * @NOTE 由云台向底盘发送
 ************************************************/
 typedef enum { GIMBAL_DETECT_OFFLINE = 0, GIMBAL_DETECT_ONLINE = 1 } gimbal_Detect_State;    //TODO: 2024/6/10 这里可以添加更多的检测状态
 typedef struct{
    uint8_t PITCH_DETECT_STATE;
    uint8_t YAW_DETECT_STATE;
    uint8_t LAUNCHER_DETECT_STATE;
    uint8_t MINIPC_DETECT_STATE;
 }Gimbal_DETECT_info_t;
 extern Gimbal_DETECT_info_t Gimbal_DETECT_info;
 /************************************************/

 
/* 检查实际sizeof，包含对齐填充。新增类型时一起添加断言。 */
 _Static_assert(sizeof(Gimbal_DETECT_info_t) <= 8, "Gimbal_DETECT_info_t exceeds one CAN frame");
 _Static_assert(sizeof(Chassis_info_pack1_t) <= 8, "Chassis_info_pack1_t exceeds one CAN frame");

// _Static_assert(sizeof(BoardChassisFeedback) <= 8, "BoardChassisFeedback exceeds one CAN frame");
// _Static_assert(sizeof(BoardChassisRotationFeedback) <= 8, "BoardChassisRotationFeedback exceeds one CAN frame");



extern BoardContactPacket board_contact_packet;

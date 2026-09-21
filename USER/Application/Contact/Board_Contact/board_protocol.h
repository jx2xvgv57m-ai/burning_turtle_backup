/** @brief 业务层公共单帧协议；通信库不依赖本文件。 */
#pragma once
#include <stdint.h>

#include "board_contact.h"
#include "Launcher.h"

typedef enum
{
    BOARD_CHASSIS_COMMAND = 0x079,           /**< 上板发送vx、vy。 */
    BOARD_CHASSIS_ROTATION = 0x07A,          /**< 上板发送wz、mode。 */
    BOARD_CHASSIS_FEEDBACK = 0x083,          /**< 下板发送实际vx、vy。 */
    BOARD_REFEREE_DATA = 0x084,              /**< 下板发送裁判信息。 */
    BOARD_CHASSIS_ROTATION_FEEDBACK = 0x085  /**< 下板发送实际wz、state。 */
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


/* 检查实际sizeof，包含对齐填充。新增类型时一起添加断言。 */
// _Static_assert(sizeof(BoardChassisCommand) <= 8, "BoardChassisCommand exceeds one CAN frame");
// _Static_assert(sizeof(BoardChassisRotation) <= 8, "BoardChassisRotation exceeds one CAN frame");
// _Static_assert(sizeof(BoardChassisFeedback) <= 8, "BoardChassisFeedback exceeds one CAN frame");
// _Static_assert(sizeof(BoardChassisRotationFeedback) <= 8, "BoardChassisRotationFeedback exceeds one CAN frame");



extern BoardContactPacket board_contact_packet;
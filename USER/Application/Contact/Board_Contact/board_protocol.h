/** @brief 业务层公共单帧协议；通信库不依赖本文件。 */
#pragma once
#include <stdint.h>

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
    float vx; /**< 前进速度，m/s。 */
    float vy; /**< 横移速度，m/s。 */
} BoardChassisCommand;

typedef struct
{
    float wz;      /**< 旋转速度，rad/s。 */
    uint32_t mode; /**< 控制模式。 */
} BoardChassisRotation;

typedef struct
{
    float vx; /**< 实际前进速度，m/s。 */
    float vy; /**< 实际横移速度，m/s。 */
} BoardChassisFeedback;

typedef struct
{
    float wz;       /**< 实际旋转速度，rad/s。 */
    uint32_t state; /**< 运行状态。 */
} BoardChassisRotationFeedback;

typedef struct
{
    uint16_t chassis_power_limit;
    uint16_t buffer_energy;
    uint16_t shooter_barrel_heat_limit;
    uint16_t shooter_17mm_barrel_heat;
    float vx;
    float vy;
} BoardRefereeData;

/* 检查实际sizeof，包含对齐填充。新增类型时一起添加断言。 */
_Static_assert(sizeof(BoardChassisCommand) <= 8, "BoardChassisCommand exceeds one CAN frame");
_Static_assert(sizeof(BoardChassisRotation) <= 8, "BoardChassisRotation exceeds one CAN frame");
_Static_assert(sizeof(BoardChassisFeedback) <= 8, "BoardChassisFeedback exceeds one CAN frame");
_Static_assert(sizeof(BoardChassisRotationFeedback) <= 8, "BoardChassisRotationFeedback exceeds one CAN frame");
//_Static_assert(sizeof(BoardRefereeData) <= 8, "BoardRefereeData exceeds one CAN frame");



extern BoardContactPacket board_contact_packet;
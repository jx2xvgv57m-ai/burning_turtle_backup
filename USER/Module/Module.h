/** @brief 全板设备统一列表：新增设备直接在MODULE_COUNT之前添加名称。 */
#ifndef BURNING_TURTLE_MODULE_H
#define BURNING_TURTLE_MODULE_H

#include <stdint.h>

typedef enum Module_list
{
    MOTOR_CHASSIS_LF = 0,
    MOTOR_CHASSIS_RF,
    MOTOR_YAW,
    MOTOR_PITCH,
    REMOTE_MAIN,
    IMU_MAIN,
    REFREE,

    MODULE_COUNT /**< 列表长度，自动决定模块数组容量，不是有效设备。 */
} ModuleIndex;

#endif

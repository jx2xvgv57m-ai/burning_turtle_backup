/** @brief 全板设备统一列表：新增设备直接在MODULE_COUNT之前添加名称。 */
#ifndef BURNING_TURTLE_MODULE_H
#define BURNING_TURTLE_MODULE_H

#include <stdint.h>

typedef enum Module_list
{
    MODULE_MOTOR_6020_TEST = 0,
    MODULE_MOTOR_4310_TEST,
    MODULE_MOTOR_3508_TEST,
    MODULE_MOTOR_2006_TEST,
    MODULE_REMOTE_MAIN,

    MODULE_COUNT /**< 列表长度，自动决定模块数组容量，不是有效设备。 */
} ModuleIndex;

#endif

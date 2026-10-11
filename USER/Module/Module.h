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
    MODULE_MOTOR_4340_TEST,
    MODULE_REMOTE_MAIN,     //遥控器FS/DJI
#ifdef GIMBAL_BOARD
    MODULE_BOARD_CHASSIS, /**< 下板看门狗：上板检测下板是否在线。 */
    MODULE_TIGGER_MOTOR_2006,
    MODULE_LAUNCHER_MOTOR_6020_L,
    MODULE_LAUNCHER_MOTOR_6020_R,
    MODULE_GIMBAL_DOWN_PITCH,
    MODULE_GIMBAL_UP_PITCH,
    MODULE_GIMBAL_YAW,
#endif

#ifdef CHASSIS_BOARD
    MODULE_CHASSIS_MOTOR_3508_RF,
    MODULE_CHASSIS_MOTOR_3508_LF,
    MODULE_CHASSIS_MOTOR_3508_RB,
    MODULE_CHASSIS_MOTOR_3508_LB,

    MODULE_REFREE,
    MODULE_CAP,

    MODULE_BOARD_GIMBAL,  /**< 上板看门狗：下板检测上板是否在线。 */
#endif

    MODULE_COUNT /**< 列表长度，自动决定模块数组容量，不是有效设备。 */
} ModuleIndex;

/** @brief 设备显示元数据：ModuleIndex -> 界面显示名（UTF-8）。 */
typedef struct
{
    ModuleIndex index;   /**< 设备枚举，便于自检。 */
    uint32_t    reserve; /**< 预留：分组/图标/告警等级等后续扩展。 */
    const char *name;    /**< 界面显示名。 */
} Module_DeviceMeta;

/** @brief 设备显示名表（与 detect_list 同下标），由 USER/Module/Monitor/monitor.c 定义。
 *  新增设备时在其定义处补一行；若显示名含新的汉字，需重跑 tools/gen_font_cn.py 生成字库。
 */
extern const Module_DeviceMeta module_device_meta[MODULE_COUNT];

#endif

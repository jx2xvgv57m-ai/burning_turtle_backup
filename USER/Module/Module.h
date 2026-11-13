/** @brief 全板设备统一列表：云台/底盘设备加在各自 COUNT 前，共用设备加在 MODULE_COUNT 前。 */
#ifndef BURNING_TURTLE_MODULE_H
#define BURNING_TURTLE_MODULE_H

#include <stdint.h>

typedef enum Module_list
{
    MODULE_MOTOR_4340_TEST = 0,

    MODULE_BOARD_CHASSIS, /**< 下板看门狗：上板检测下板是否在线。 */
    MODULE_TIGGER_MOTOR_2006,
    MODULE_LAUNCHER_MOTOR_3508_L,
    MODULE_LAUNCHER_MOTOR_3508_M,
    MODULE_LAUNCHER_MOTOR_3508_R,
    MODULE_GIMBAL_DOWN_PITCH,
    MODULE_GIMBAL_UP_PITCH,
    MODULE_GIMBAL_YAW,
    MODULE_REMOTE_MAIN,     //遥控器FS/DJI
    MODULE_MINIPC,          //小电脑    

    MODULE_GIMBAL_COUNT, /**< 云台段结束位置（不含末尾共用设备），不是有效设备。 */
    
    MODULE_CHASSIS_MOTOR_3508_RF,
    MODULE_CHASSIS_MOTOR_3508_LF,
    MODULE_CHASSIS_MOTOR_3508_RB,
    MODULE_CHASSIS_MOTOR_3508_LB,
    MODULE_LEG_MOTOR_4340_RF,
    MODULE_LEG_MOTOR_4340_LF,
    MODULE_LEG_MOTOR_4340_RB,
    MODULE_LEG_MOTOR_4340_LB,
    MODULE_REFEREE,
    MODULE_CAP,
    MODULE_YAW_4310_ONLYREAD,
    MODULE_BOARD_GIMBAL,  /**< 上板看门狗：下板检测上板是否在线。 */

    MODULE_CHASSIS_COUNT, /**< 底盘段结束位置；减去云台段及计数占位才是底盘段长度。 */
    
    /* 共用设备：两块板都显示，新增项放在 MODULE_COUNT 前。 */
    MODULE_IMU_MAIN,      /**< DM-MC02 板载 BMI088。 */
    MODULE_LOG,           /**< 日志发送串口，仅发送。 */
    MODULE_COUNT /**< 列表长度，自动决定模块数组容量，不是有效设备。 */
} ModuleIndex;

/** @brief 设备显示元数据：ModuleIndex -> 界面显示名（UTF-8）。 */
typedef struct
{
    ModuleIndex index;   /**< 设备枚举，便于自检。 */
    uint32_t    reserve; /**< 预留：分组/图标/告警等级等后续扩展。 */
    const char *name;    /**< 界面显示名。 */
} Module_DeviceMeta;

/** @brief 设备显示名表（与 detect_list 同下标），由 USER/Application/System/Monitor/monitor.c 定义。
 *  新增设备时在对应板型的定义处补一行；显示列表长度由各组 COUNT 自动计算。
 *  若显示名含新的汉字，需重新生成 monitor_font_cn.c 字库。
 */
extern const Module_DeviceMeta module_device_meta[MODULE_COUNT];

#endif

//
// Created by 51791 on 2026/9/20.
//

#include "Chassis.h"

#include <stdbool.h>

#include "cmsis_os.h"
#include "detect.h"
#include "dm_motor.h"

/*********************************************************************************************************
*                                              内部函数声明
*********************************************************************************************************/
void chassis_init(void);
void chassis_ctrl(void);


/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
bool chassis_init_flag = false;

/*********************************************************************************************************
*                                              内部变量
*********************************************************************************************************/


void ChassisTask(void const *argument) {
    (void)argument;
    chassis_init();
    for (;;) {
        chassis_ctrl();
        osDelay(1);
    }
}


void chassis_init(void) {
    // 初始化底盘相关的硬件和参数


    chassis_init_flag = true;
}

void chassis_ctrl(void) {
    //
    // if (remote_fs16.switch_right == REMOTE_SWITCH_DOWN) {
    //     dji_motor_output[MODULE_MOTOR_6020_TEST] =  PIDCalculate(&motor_6020, dji_motor_measure[MODULE_MOTOR_6020_TEST].speed_rpm, rpm_6020);
    //     DMMotorSendCommand(MODULE_MOTOR_4310_TEST, DM_ENABLE);
    // }else {
    //     dji_motor_output[MODULE_MOTOR_6020_TEST] =  0;
    //     DMMotorSendCommand(MODULE_MOTOR_4310_TEST, DM_DISABLE);
    // }
    //
    //
    //
    // dm_motor_output[MODULE_MOTOR_4310_TEST] = (DM_MotorOutput){
    //     .position = 6.0f,  // 目标位置，rad
    //     .velocity = 2.0f,  // 目标速度，rad/s
    //     .kp       = 30.0f,  // 位置刚度，范围 0～500
    //     .kd       = 1.1f,  // 速度阻尼，范围 0～5
    //     .torque   = 0.0f   // 前馈转矩，N·m
    // };
}
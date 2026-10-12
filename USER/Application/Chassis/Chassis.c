#include "Chassis.h"
#include <stdbool.h>
#include "cmsis_os.h"
#include "detect.h"
#include "dm_motor.h"
#include "dji_motor.h"
#include "pid.h"
/*********************************************************************************************************
*                                              内部函数声明
*********************************************************************************************************/
bool chassis_init(void);
void chassis_ctrl(void);


/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
bool chassis_init_flag = false;

/*********************************************************************************************************
*                                              内部变量
*********************************************************************************************************/
PID motor_3508_RF;
PID motor_3508_LF;
PID motor_3508_RB;
PID motor_3508_LB;
/*********************************************************************************************************
*                                              函数实现
*********************************************************************************************************/
void ChassisTask(void const *argument) {
    (void)argument;
    chassis_init_flag = chassis_init();
    for (;;) {
        chassis_ctrl();
        osDelay(1);
    }
}


bool chassis_init(void) {
    
    /*****************电机注册 ****************/
    {
        DJIMotorRegister(MODULE_CHASSIS_MOTOR_3508_RF,CAN_BUS_2,DJI_M3508,2);
        DetectRegister(MODULE_CHASSIS_MOTOR_3508_RF, 100);
        PIDInit(&motor_3508_RF, CHASSIS_3508_KP, CHASSIS_3508_KI, CHASSIS_3508_KD, CHASSIS_3508_MAX_OUT, CHASSIS_3508_MAX_IOUT);
    }//3508_RF电机

    {
        DJIMotorRegister(MODULE_CHASSIS_MOTOR_3508_LF,CAN_BUS_2,DJI_M3508,2);
        DetectRegister(MODULE_CHASSIS_MOTOR_3508_LF, 100);
        PIDInit(&motor_3508_LF, CHASSIS_3508_KP, CHASSIS_3508_KI, CHASSIS_3508_KD, CHASSIS_3508_MAX_OUT, CHASSIS_3508_MAX_IOUT);
    }//3508_LF电机

    {
        DJIMotorRegister(MODULE_CHASSIS_MOTOR_3508_RB,CAN_BUS_2,DJI_M3508,2);
        DetectRegister(MODULE_CHASSIS_MOTOR_3508_RB, 100);
        PIDInit(&motor_3508_RB, CHASSIS_3508_KP, CHASSIS_3508_KI, CHASSIS_3508_KD, CHASSIS_3508_MAX_OUT, CHASSIS_3508_MAX_IOUT);
    }//3508_RB电机

    {
        DJIMotorRegister(MODULE_CHASSIS_MOTOR_3508_LB,CAN_BUS_2,DJI_M3508,2);
        DetectRegister(MODULE_CHASSIS_MOTOR_3508_LB, 100);
        PIDInit(&motor_3508_LB, CHASSIS_3508_KP, CHASSIS_3508_KI, CHASSIS_3508_KD, CHASSIS_3508_MAX_OUT, CHASSIS_3508_MAX_IOUT);
    }//3508_LB电机


    return true;
}

void chassis_ctrl(void) {
    //
    // if (remote_fs16.switch_right == REMOTE_SWITCH_DOWN) {·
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
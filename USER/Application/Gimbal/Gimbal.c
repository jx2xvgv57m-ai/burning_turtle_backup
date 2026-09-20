/*********************************************************************************************************
*                                              包含头文件
*********************************************************************************************************/
#include "Gimbal.h"
#include <stdbool.h>
#include "cmsis_os.h"
#include "detect.h"
#include "dji_motor.h"
#include "dm_motor.h"
#include "pid.h"
/*********************************************************************************************************
*                                              内部函数声明
*********************************************************************************************************/
void gimbal_init(void);
void gimbal_ctrl(void);


/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
bool gimbal_init_flag = false;

/*********************************************************************************************************
*                                              内部变量
*********************************************************************************************************/

int rpm_2006 = 0;
int rpm_6020 = 0;

PID motor_2006;
PID motor_6020;

void GimbalTask(void const *argument)
{
    (void)argument;
    gimbal_init();
    osDelay(100);
    DMMotorSendCommand(MODULE_MOTOR_4310_TEST, DM_ENABLE);
    for (;;)
    {
        gimbal_ctrl();
        osDelay(1);
    }
}


void gimbal_init(void)
{
/***************************初始化电机***************************/
    {
        DJIMotorRegister(MODULE_MOTOR_2006_TEST,CAN_BUS_2,DJI_M2006,1);
        DetectRegister(MODULE_MOTOR_2006_TEST, 100);
        PIDInit(&motor_2006, 5.0f, 0.1f, 0.0f, 10000.0f, -10000.0f);
    }//2006电机

    {
        DJIMotorRegister(MODULE_MOTOR_6020_TEST,CAN_BUS_2,DJI_GM6020,2);
        DetectRegister(MODULE_MOTOR_6020_TEST, 100);
        PIDInit(&motor_6020, 5.0f, 0.1f, 0.0f, 10000.0f, -10000.0f);
    }//6020电机

    {
        DM_MotorLimit limit = {
            .pos_min  = -12.5f,
            .pos_max  =  12.5f,
            .vel_min  = -30.0f,
            .vel_max  =  30.0f,
            .torq_min = -10.0f,
            .torq_max =  10.0f
        };
        DMMotorRegister(MODULE_MOTOR_4310_TEST,CAN_BUS_2,DM_MIT,0x01,0x21,limit);
        DetectRegister(MODULE_MOTOR_4310_TEST, 100);

    }



    gimbal_init_flag = true;
}


void gimbal_ctrl(void)
{
    dji_motor_output[MODULE_MOTOR_2006_TEST] =  PIDCalculate(&motor_2006, dji_motor_measure[MODULE_MOTOR_2006_TEST].speed_rpm, rpm_2006);
    dji_motor_output[MODULE_MOTOR_6020_TEST] =  PIDCalculate(&motor_6020, dji_motor_measure[MODULE_MOTOR_6020_TEST].speed_rpm, rpm_6020);

    dm_motor_output[MODULE_MOTOR_4310_TEST] = (DM_MotorOutput){
        .position = 13.0f,  // 目标位置，rad
        .velocity = 10.0f,  // 目标速度，rad/s
        .kp       = 30.0f,  // 位置刚度，范围 0～500
        .kd       = 0.1f,  // 速度阻尼，范围 0～5
        .torque   = 0.0f   // 前馈转矩，N·m
    };
}






















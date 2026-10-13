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
#include "FS_16/fs_16.h"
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

int rpm_6020 = 1000;

PID motor_6020;
PID motor_3508;


/*********************************************************************************************************
*                                              函数实现
*********************************************************************************************************/
void GimbalTask(void const *argument)
{
    (void)argument;
    gimbal_init();
    osDelay(100);

    for (;;)
    {
        gimbal_ctrl();
        osDelay(GIMIBAL_CONTROL_TIME_MS);
    }
}


void gimbal_init(void)
{
/***************************初始化电机***************************/

    {
        DJIMotorRegister(MODULE_MOTOR_6020_TEST,CAN_BUS_2,DJI_GM6020,2);
        DetectRegister(MODULE_MOTOR_6020_TEST, 100);
        PIDInit(&motor_6020, 5.0f, 0.1f, 0.0f, 10000.0f, 10000.0f);
    }//6020电机

    {
        DJIMotorRegister(MODULE_MOTOR_3508_TEST,CAN_BUS_2,DJI_M3508,4);
        DetectRegister(MODULE_MOTOR_3508_TEST, 100);
        PIDInit(&motor_3508, 5.0f, 0.1f, 0.0f, 10000.0f, 10000.0f);
    }//3508电机

    {
        DM_MotorLimit limit_4310 = {
            .pos_min  = -12.5f,
            .pos_max  =  12.5f,
            .vel_min  = -30.0f,
            .vel_max  =  30.0f,
            .torq_min = -10.0f,
            .torq_max =  10.0f
        };
        DMMotorRegister(MODULE_MOTOR_4310_TEST,CAN_BUS_2,DM_MIT,0x01,0x21,limit_4310);
        DetectRegister(MODULE_MOTOR_4310_TEST, 100);
    }//dm4310

    {
        DM_MotorLimit limit_4340 = {
            .pos_min  = -3.14159f,
            .pos_max  =  3.14159f,
            .vel_min  = -10.0f,
            .vel_max  =  10.0f,
            .torq_min = -28.0f,
            .torq_max =  28.0f
        };

        DMMotorRegister(MODULE_MOTOR_4340_TEST,CAN_BUS_2,DM_MIT,0x02,0x22,limit_4340);
        DetectRegister(MODULE_MOTOR_4340_TEST, 100);
    }//dm4340
 //TODO: 2024/6/10 因为现在只用单板调试，所以实验用腿先挂在云台上
    gimbal_init_flag = true;
}

float target_position;
void gimbal_ctrl(void)
{

    if (remote_fs16.switch_right == REMOTE_SWITCH_DOWN) {
        dji_motor_output[MODULE_MOTOR_6020_TEST] =  PIDCalculate(&motor_6020, dji_motor_measure[MODULE_MOTOR_6020_TEST].speed_rpm, rpm_6020);
        dji_motor_output[MODULE_MOTOR_3508_TEST] =  PIDCalculate(&motor_3508, dji_motor_measure[MODULE_MOTOR_3508_TEST].speed_rpm, remote_fs16.channel[4]);
        //DMMotorSendCommand(MODULE_MOTOR_4310_TEST, DM_ENABLE);
        DMMotorSendCommand(MODULE_MOTOR_4340_TEST, DM_ENABLE);
    }else {
        dji_motor_output[MODULE_MOTOR_6020_TEST] =  0;
        dji_motor_output[MODULE_MOTOR_3508_TEST] =  0;
        //DMMotorSendCommand(MODULE_MOTOR_4310_TEST, DM_DISABLE);
        DMMotorSendCommand(MODULE_MOTOR_4340_TEST, DM_DISABLE);
    }


     target_position =
        (DM_4340_TEST_MID_POSITION) +
         remote_fs16.channel[3] / (float)REMOTE_CHANNEL_MAX *
        (DM_4340_TEST_MAX_POSITION - DM_4340_TEST_MIN_POSITION) * 0.5f;


    dm_motor_output[MODULE_MOTOR_4340_TEST] = (DM_MotorOutput){
        .position = target_position,    // 目标位置，rad
        .velocity = 6.0f,               // 目标速度，rad/s
        .kp       = 60.0f,              // 位置刚度，范围 0～500
        .kd       = 2.1f,               // 速度阻尼，范围 0～5
        .torque   = 0.0f                // 前馈转矩，N·m
         };

}


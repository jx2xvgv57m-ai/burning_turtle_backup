

/*********************************************************************************************************
*                                              包含头文件
*********************************************************************************************************/
#include "Can/bsp_can.h"
#include "Gimbal.h"
#include "Module.h"
#include "Remote.h"
#include "cmsis_os.h"
#include "detect.h"
#include "pid.h"
#include <stdbool.h>
#include "dm_motor.h"
#include "remote_common.h"
#include "leg.h"
/*********************************************************************************************************
*                                              内部函数声明
*********************************************************************************************************/
bool Leg_Init(void);
void Leg_ctrl(void);


/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
bool Leg_init_flag = false;

/*********************************************************************************************************
*                                              内部变量
*********************************************************************************************************/

int rpm_6020 = 1000;

PID motor_6020;
PID motor_3508;

float target_position;
/*********************************************************************************************************
*                                              函数实现
*********************************************************************************************************/
void LegTask(void const *argument) {
    (void)argument;
    Leg_Init();
    for (;;) {
        //todo Leg_Ctrl();
        osDelay(1);
    }
}


bool Leg_Init(void) {
    {
        DMMotorRegister(MODULE_LEG_MOTOR_4340_RF,CAN_BUS_2,DM_MIT,0x02,0x22,limit_4340);
        DetectRegister(MODULE_LEG_MOTOR_4340_RF, 100);
    }//dm4340腿电机RF
    {
        DMMotorRegister(MODULE_LEG_MOTOR_4340_LF,CAN_BUS_2,DM_MIT,0x02,0x22,limit_4340);
        DetectRegister(MODULE_LEG_MOTOR_4340_LF, 100);
    }//dm4340腿电机LF
    {
        DMMotorRegister(MODULE_LEG_MOTOR_4340_RB,CAN_BUS_2,DM_MIT,0x02,0x22,limit_4340);
        DetectRegister(MODULE_LEG_MOTOR_4340_RB, 100);
    }//dm4340腿电机RB
    {
        DMMotorRegister(MODULE_LEG_MOTOR_4340_LB,CAN_BUS_2,DM_MIT,0x02,0x22,limit_4340);
        DetectRegister(MODULE_LEG_MOTOR_4340_LB, 100);
    }//dm4340腿电机LB

    
    return true;
}

void Leg_ctrl(void) {
    
    if (remote_fs16.switch_extra_right != REMOTE_SWITCH_UP && !remote_fs16.failsafe) {
       
        //DMMotorSendCommand(MODULE_MOTOR_4310_TEST, DM_ENABLE);
        DMMotorSendCommand(MODULE_MOTOR_4340_TEST, DM_ENABLE);
    }else {

        //DMMotorSendCommand(MODULE_MOTOR_4310_TEST, DM_DISABLE);
        DMMotorSendCommand(MODULE_MOTOR_4340_TEST, DM_DISABLE);
    }


     target_position =
        (DM_4340_TEST_MID_POSITION) +
         -remote_fs16.channel[SUSPENSION_CHANNEL] / (float)REMOTE_CHANNEL_MAX *
        (DM_4340_TEST_MAX_POSITION - DM_4340_TEST_MIN_POSITION) * 0.5f;


    dm_motor_output[MODULE_MOTOR_4340_TEST] = (DM_MotorOutput){
        .position = target_position,    // 目标位置，rad
        .velocity = 6.0f,               // 目标速度，rad/s
        .kp       = 60.0f,              // 位置刚度，范围 0～500
        .kd       = 2.1f,               // 速度阻尼，范围 0～5
        .torque   = 0.0f                // 前馈转矩，N·m
         };
}
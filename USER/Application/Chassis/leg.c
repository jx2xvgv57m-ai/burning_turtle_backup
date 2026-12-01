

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
void Leg_able_control();
void Leg_target_control(void);
void Leg_send_message_update(void);
/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
bool Leg_init_flag = false;

/*********************************************************************************************************
*                                              内部变量
*********************************************************************************************************/
int leg_last_enable_time = 0;
int leg_last_disable_time = 0;


PID motor_6020;
PID motor_3508;
leg_t leg;
float target_position;
/*********************************************************************************************************
*                                              函数实现
*********************************************************************************************************/
void LegTask(void const *argument) {
    (void)argument;
    Leg_init_flag = Leg_Init();
    for (;;) {
        Leg_ctrl();
        osDelay(10);//这里can通信周期为10ms，对于腿感觉够用了，can通道太紧张了
    }
}


bool Leg_Init(void) {
    {
        DMMotorRegister(MODULE_LEG_MOTOR_4340_RF,CAN_BUS_1,DM_MIT,0x05,0x65,limit_4340);
        DetectRegister(MODULE_LEG_MOTOR_4340_RF, 100);
    }//dm4340腿电机RF
    {
        DMMotorRegister(MODULE_LEG_MOTOR_4340_LF,CAN_BUS_1,DM_MIT,0x06,0x66,limit_4340);
        DetectRegister(MODULE_LEG_MOTOR_4340_LF, 100);
    }//dm4340腿电机LF
    {
        DMMotorRegister(MODULE_LEG_MOTOR_4340_RB,CAN_BUS_2,DM_MIT,0x07,0x67,limit_4340);
        DetectRegister(MODULE_LEG_MOTOR_4340_RB, 100);
    }//dm4340腿电机RB
    {
        DMMotorRegister(MODULE_LEG_MOTOR_4340_LB,CAN_BUS_2,DM_MIT,0x08,0x68,limit_4340);
        DetectRegister(MODULE_LEG_MOTOR_4340_LB, 100);
    }//dm4340腿电机LB

    {
        leg.Leg_RF_current_position = &dm_motor_measure[MODULE_LEG_MOTOR_4340_RF].position;
        leg.Leg_LF_current_position = &dm_motor_measure[MODULE_LEG_MOTOR_4340_LF].position;
        leg.Leg_RB_current_position = &dm_motor_measure[MODULE_LEG_MOTOR_4340_RB].position;
        leg.Leg_LB_current_position = &dm_motor_measure[MODULE_LEG_MOTOR_4340_LB].position;
    }
    return true;
}

void Leg_ctrl(void) {
    Leg_able_control();
    Leg_target_control();
    Leg_send_message_update();

}

void Leg_able_control() {
    if(robot_ctrl.chassis_mode == CHASSIS_MODE_RELAX && (osKernelSysTick() - leg_last_disable_time) > leg_able_commend_time ){
        DMMotorSendCommand(MODULE_LEG_MOTOR_4340_RF, DM_DISABLE);
        DMMotorSendCommand(MODULE_LEG_MOTOR_4340_LF, DM_DISABLE);
        DMMotorSendCommand(MODULE_LEG_MOTOR_4340_RB, DM_DISABLE);
        DMMotorSendCommand(MODULE_LEG_MOTOR_4340_LB, DM_DISABLE);
        leg_last_disable_time = osKernelSysTick();
        return;
    }else if(robot_ctrl.chassis_mode != CHASSIS_MODE_RELAX && (osKernelSysTick() - leg_last_enable_time) > leg_able_commend_time){
        //使能
        DMMotorSendCommand(MODULE_LEG_MOTOR_4340_RF, DM_ENABLE);
        DMMotorSendCommand(MODULE_LEG_MOTOR_4340_LF, DM_ENABLE);
        DMMotorSendCommand(MODULE_LEG_MOTOR_4340_RB, DM_ENABLE);
        DMMotorSendCommand(MODULE_LEG_MOTOR_4340_LB, DM_ENABLE);
        leg_last_enable_time = osKernelSysTick();
        return;
    }
}

void Leg_target_control(void) {
    // 实现腿电机目标控制逻辑
    leg.Leg_RF_target_position = robot_ctrl.leg_angle_set;
    leg.Leg_LF_target_position = robot_ctrl.leg_angle_set;
    leg.Leg_RB_target_position = robot_ctrl.leg_angle_set;
    leg.Leg_LB_target_position = robot_ctrl.leg_angle_set;

    // 限制目标位置在最小和最大范围内
    leg.Leg_RF_target_position = VAL_LIMIT(leg.Leg_RF_target_position, Leg_RF_MAX_POSITION, Leg_RF_MIN_POSITION);
    leg.Leg_LF_target_position = VAL_LIMIT(leg.Leg_LF_target_position, Leg_LF_MAX_POSITION, Leg_LF_MIN_POSITION);
    leg.Leg_RB_target_position = VAL_LIMIT(leg.Leg_RB_target_position, Leg_RB_MAX_POSITION, Leg_RB_MIN_POSITION);
    leg.Leg_LB_target_position = VAL_LIMIT(leg.Leg_LB_target_position, Leg_LB_MAX_POSITION, Leg_LB_MIN_POSITION);


}


void Leg_send_message_update(void) {

    // dm_motor_output[MODULE_LEG_MOTOR_4340_RF] = (DM_MotorOutput){
    //     .position = leg.Leg_RF_target_position ,                    // 目标位置，度
    //     .velocity = Leg_velocity,                                   // 目标速度，度/s
    //     .kp       = Leg_kp,                                         // 位置刚度，范围 0～500
    //     .kd       = Leg_kd,                                         // 速度阻尼，范围 0～5
    //     .torque   = Leg_torque                                      // 前馈转矩，N·m
    //      };
    dm_motor_output[MODULE_LEG_MOTOR_4340_LF] = (DM_MotorOutput){
        .position = leg.Leg_LF_target_position ,                    // 目标位置，度
        .velocity = Leg_velocity,                                    // 目标速度，度/s
        .kp       = Leg_kp,                                         // 位置刚度，范围 0～500
        .kd       = Leg_kd,                                         // 速度阻尼，范围 0～5
        .torque   = Leg_torque                                      // 前馈转矩，N·m
         };
    dm_motor_output[MODULE_LEG_MOTOR_4340_RB] = (DM_MotorOutput){
        .position = leg.Leg_RB_target_position ,                    // 目标位置，度
        .velocity = Leg_velocity,                                   // 目标速度，度/s
        .kp       = Leg_kp,                                         // 位置刚度，范围 0～500
        .kd       = Leg_kd,                                         // 速度阻尼，范围 0～5
        .torque   = Leg_torque                                      // 前馈转矩，N·m
         };
    dm_motor_output[MODULE_LEG_MOTOR_4340_LB] = (DM_MotorOutput){
        .position = leg.Leg_LB_target_position ,                    // 目标位置，度
        .velocity = Leg_velocity,                                   // 目标速度，度/s
        .kp       = Leg_kp,                                         // 位置刚度，范围 0～500
        .kd       = Leg_kd,                                         // 速度阻尼，范围 0～5
        .torque   = Leg_torque                                      // 前馈转矩，N·m
         };
}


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
bool Leg_able_control();
void Leg_target_control(void);
void Leg_send_message_update(void);

void Leg_pid_control(void);
void Leg_relax_handle(void);
/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
bool Leg_init_flag = false;

/*********************************************************************************************************
*                                              内部变量
*********************************************************************************************************/
int leg_last_enable_time = 0;
int leg_last_disable_time = 0;

PID motor_4340_RF_position;
PID motor_4340_RF_torque;
PID motor_4340_LF_position;
PID motor_4340_LF_torque;
PID motor_4340_RB_position;
PID motor_4340_RB_torque;
PID motor_4340_LB_position;
PID motor_4340_LB_torque;

leg_t leg;
float target_position;
/*********************************************************************************************************
*                                              函数实现
*********************************************************************************************************/
void LegTask(void const *argument) {
    (void)argument;
    Leg_init_flag = Leg_Init();

    uint32_t last_wake_time = osKernelSysTick();
    for (;;) {
        Leg_ctrl();
        osDelayUntil(&last_wake_time, 10);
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

        leg.Leg_RF_current_torque = &dm_motor_measure[MODULE_LEG_MOTOR_4340_RF].torque;
        leg.Leg_LF_current_torque = &dm_motor_measure[MODULE_LEG_MOTOR_4340_LF].torque;
        leg.Leg_RB_current_torque = &dm_motor_measure[MODULE_LEG_MOTOR_4340_RB].torque;
        leg.Leg_LB_current_torque = &dm_motor_measure[MODULE_LEG_MOTOR_4340_LB].torque;
    }

    {
        //四条腿分别初始化位置环和力矩环
        PIDInit(&motor_4340_RF_position, LEG_POSITION_PID_KP, LEG_POSITION_PID_KI, LEG_POSITION_PID_KD, LEG_POSITION_PID_MAX_OUT, LEG_POSITION_PID_MAX_IOUT);
        PIDInit(&motor_4340_RF_torque, LEG_TORQUE_PID_KP, LEG_TORQUE_PID_KI, LEG_TORQUE_PID_KD, LEG_TORQUE_PID_MAX_OUT, LEG_TORQUE_PID_MAX_IOUT);
        PIDInit(&motor_4340_LF_position, LEG_POSITION_PID_KP, LEG_POSITION_PID_KI, LEG_POSITION_PID_KD, LEG_POSITION_PID_MAX_OUT, LEG_POSITION_PID_MAX_IOUT);
        PIDInit(&motor_4340_LF_torque, LEG_TORQUE_PID_KP, LEG_TORQUE_PID_KI, LEG_TORQUE_PID_KD, LEG_TORQUE_PID_MAX_OUT, LEG_TORQUE_PID_MAX_IOUT);
        PIDInit(&motor_4340_RB_position, LEG_POSITION_PID_KP, LEG_POSITION_PID_KI, LEG_POSITION_PID_KD, LEG_POSITION_PID_MAX_OUT, LEG_POSITION_PID_MAX_IOUT);
        PIDInit(&motor_4340_RB_torque, LEG_TORQUE_PID_KP, LEG_TORQUE_PID_KI, LEG_TORQUE_PID_KD, LEG_TORQUE_PID_MAX_OUT, LEG_TORQUE_PID_MAX_IOUT);
        PIDInit(&motor_4340_LB_position, LEG_POSITION_PID_KP, LEG_POSITION_PID_KI, LEG_POSITION_PID_KD, LEG_POSITION_PID_MAX_OUT, LEG_POSITION_PID_MAX_IOUT);
        PIDInit(&motor_4340_LB_torque, LEG_TORQUE_PID_KP, LEG_TORQUE_PID_KI, LEG_TORQUE_PID_KD, LEG_TORQUE_PID_MAX_OUT, LEG_TORQUE_PID_MAX_IOUT);

    }
    return true;
}

void Leg_ctrl(void) {
        Leg_able_control();
        Leg_target_control();
        Leg_pid_control();
        Leg_send_message_update();
        if(robot_ctrl.chassis_mode == CHASSIS_MODE_RELAX){
            Leg_relax_handle();
        }

    
}

bool Leg_able_control() {


    if(robot_ctrl.chassis_mode == CHASSIS_MODE_RELAX && (osKernelSysTick() - leg_last_disable_time) > leg_able_commend_time ){
        DMMotorSendCommand(MODULE_LEG_MOTOR_4340_RF, DM_DISABLE);
        DMMotorSendCommand(MODULE_LEG_MOTOR_4340_LF, DM_DISABLE);
        DMMotorSendCommand(MODULE_LEG_MOTOR_4340_RB, DM_DISABLE);
        DMMotorSendCommand(MODULE_LEG_MOTOR_4340_LB, DM_DISABLE);
        leg_last_disable_time = osKernelSysTick();
        return false;
    }else if(robot_ctrl.chassis_mode != CHASSIS_MODE_RELAX && (osKernelSysTick() - leg_last_enable_time) > leg_able_commend_time){
        //使能
        DMMotorSendCommand(MODULE_LEG_MOTOR_4340_RF, DM_ENABLE);
        DMMotorSendCommand(MODULE_LEG_MOTOR_4340_LF, DM_ENABLE);
        DMMotorSendCommand(MODULE_LEG_MOTOR_4340_RB, DM_ENABLE);
        DMMotorSendCommand(MODULE_LEG_MOTOR_4340_LB, DM_ENABLE);
        leg_last_enable_time = osKernelSysTick();
        return true;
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

    //MIT纯力矩控制，位置刚度和速度阻尼置零
    dm_motor_output[MODULE_LEG_MOTOR_4340_RF] = (DM_MotorOutput){
        .position = 0.0f,
        .velocity = 0.0f,
        .kp       = 0.0f,
        .kd       = 0.0f,
        .torque   = leg.Leg_RF_give_torque
    };
    dm_motor_output[MODULE_LEG_MOTOR_4340_LF] = (DM_MotorOutput){
        .position = 0.0f,
        .velocity = 0.0f,
        .kp       = 0.0f,
        .kd       = 0.0f,
        .torque   = leg.Leg_LF_give_torque
    };
    dm_motor_output[MODULE_LEG_MOTOR_4340_RB] = (DM_MotorOutput){
        .position = 0.0f,
        .velocity = 0.0f,
        .kp       = 0.0f,
        .kd       = 0.0f,
        .torque   = leg.Leg_RB_give_torque
    };
    dm_motor_output[MODULE_LEG_MOTOR_4340_LB] = (DM_MotorOutput){
        .position = 0.0f,
        .velocity = 0.0f,
        .kp       = 0.0f,
        .kd       = 0.0f,
        .torque   = leg.Leg_LB_give_torque
    };


////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


    // dm_motor_output[MODULE_LEG_MOTOR_4340_RF] = (DM_MotorOutput){
    //     .position = leg.Leg_RF_target_position ,                    // 目标位置，度
    //     .velocity = Leg_velocity,                                   // 目标速度，度/s
    //     .kp       = Leg_kp,                                         // 位置刚度，范围 0～500
    //     .kd       = Leg_kd,                                         // 速度阻尼，范围 0～5
    //     .torque   = Leg_torque                                      // 前馈转矩，N·m
    //      };
    // dm_motor_output[MODULE_LEG_MOTOR_4340_LF] = (DM_MotorOutput){
    //     .position = leg.Leg_LF_target_position ,                    // 目标位置，度
    //     .velocity = Leg_velocity,                                    // 目标速度，度/s
    //     .kp       = Leg_kp,                                         // 位置刚度，范围 0～500
    //     .kd       = Leg_kd,                                         // 速度阻尼，范围 0～5
    //     .torque   = Leg_torque                                      // 前馈转矩，N·m
    //      };
    // dm_motor_output[MODULE_LEG_MOTOR_4340_RB] = (DM_MotorOutput){
    //     .position = leg.Leg_RB_target_position ,                    // 目标位置，度
    //     .velocity = Leg_velocity,                                   // 目标速度，度/s
    //     .kp       = Leg_kp,                                         // 位置刚度，范围 0～500
    //     .kd       = Leg_kd,                                         // 速度阻尼，范围 0～5
    //     .torque   = Leg_torque                                      // 前馈转矩，N·m
    //      };
    // dm_motor_output[MODULE_LEG_MOTOR_4340_LB] = (DM_MotorOutput){
    //     .position = leg.Leg_LB_target_position ,                    // 目标位置，度
    //     .velocity = Leg_velocity,                                   // 目标速度，度/s
    //     .kp       = Leg_kp,                                         // 位置刚度，范围 0～500
    //     .kd       = Leg_kd,                                         // 速度阻尼，范围 0～5
    //     .torque   = Leg_torque                                      // 前馈转矩，N·m
    //      };








}

void Leg_pid_control(void) {
    //位置环，目标角度和反馈角度单位均为度
    leg.Leg_RF_give_torque = PIDCalculate(&motor_4340_RF_position,
                                                    *leg.Leg_RF_current_position,
                                                    leg.Leg_RF_target_position);
    leg.Leg_LF_give_torque = PIDCalculate (&motor_4340_LF_position,
                                                    *leg.Leg_LF_current_position,
                                                    leg.Leg_LF_target_position);
    leg.Leg_RB_give_torque = PIDCalculate(&motor_4340_RB_position,
                                                    *leg.Leg_RB_current_position,
                                                    leg.Leg_RB_target_position);
    leg.Leg_LB_give_torque = PIDCalculate(&motor_4340_LB_position,
                                                    *leg.Leg_LB_current_position,
                                                    leg.Leg_LB_target_position);

    //力矩环：目标前馈 + 残差修正，kp=0 时等价于直接给指令
    // leg.Leg_RF_give_torque = leg.Leg_RF_target_torque
    //                        + PIDCalculate(&motor_4340_RF_torque,
    //                                               *leg.Leg_RF_current_torque,
    //                                               leg.Leg_RF_target_torque);
    // leg.Leg_LF_give_torque = leg.Leg_LF_target_torque
    //                        + PIDCalculate(&motor_4340_LF_torque,
    //                                               *leg.Leg_LF_current_torque,
    //                                               leg.Leg_LF_target_torque);
    //     leg.Leg_RB_give_torque = leg.Leg_RB_target_torque
    //                            + PIDCalculate(&motor_4340_RB_torque,
    //                                                   *leg.Leg_RB_current_torque,
    //                                                   leg.Leg_RB_target_torque);
    //     leg.Leg_LB_give_torque = leg.Leg_LB_target_torque
    //                            + PIDCalculate(&motor_4340_LB_torque,
    //                                                   *leg.Leg_LB_current_torque,
    //                                                   leg.Leg_LB_target_torque);
}

void Leg_relax_handle(void) {
    PIDClear(&motor_4340_RF_position);
    PIDClear(&motor_4340_RF_torque);
    PIDClear(&motor_4340_LF_position);
    PIDClear(&motor_4340_LF_torque);
    PIDClear(&motor_4340_RB_position);
    PIDClear(&motor_4340_RB_torque);
    PIDClear(&motor_4340_LB_position);
    PIDClear(&motor_4340_LB_torque);

    leg.Leg_RF_target_torque = 0.0f;
    leg.Leg_RF_give_torque = 0.0f;
    leg.Leg_LF_target_torque = 0.0f;
    leg.Leg_LF_give_torque = 0.0f;
    leg.Leg_RB_target_torque = 0.0f;
    leg.Leg_RB_give_torque = 0.0f;
    leg.Leg_LB_target_torque = 0.0f;
    leg.Leg_LB_give_torque = 0.0f;
}



#ifndef BURNING_TURTLE_CHASSIS_H
#define BURNING_TURTLE_CHASSIS_H
/*********************************************************************************************************
*                                              包含头文件
*********************************************************************************************************/
#include <stdbool.h>
/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
extern bool chassis_init_flag ;
/*********************************************************************************************************
*                                              外部函数声明
*********************************************************************************************************/
void ChassisTask(void const *argument);

/*********************************************************************************************************
*                                              底盘参数设置
*********************************************************************************************************/
/* 底盘运行时间设置*/
#define CHASSIS_CONTROL_TIME_MS 2

/*底盘3508参数设置*/
#define CHASSIS_3508_KP 5.0f
#define CHASSIS_3508_KI 0.1f
#define CHASSIS_3508_KD 0.0f
#define CHASSIS_3508_MAX_OUT 10000.0f
#define CHASSIS_3508_MAX_IOUT 10000.0f

/*底盘旋转跟随PID*/
#define CHASSIS_FOLLOW_GIMBAL_PID_KP 0.28f
#define CHASSIS_FOLLOW_GIMBAL_PID_KI 0.0f
#define CHASSIS_FOLLOW_GIMBAL_PID_KD 8.5f
#define CHASSIS_FOLLOW_GIMBAL_PID_MAX_OUT 10.0f
#define CHASSIS_FOLLOW_GIMBAL_PID_MAX_IOUT 0.2f

/*最大速度设置*/
#define MAX_CHASSIS_VX_SPEED 3.4f 
#define MAX_CHASSIS_VY_SPEED 3.4f
#define MAX_CHASSIS_VW_SPEED 15.0f

/*旋转速度设置*/
#define CHASSIS_SWING_SPEED -15.0f








#endif //BURNING_TURTLE_CHASSIS_H
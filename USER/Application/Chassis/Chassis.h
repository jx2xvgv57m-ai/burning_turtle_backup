/**
 * @file Chassis.h
 * @author sanyue on 2026/10/19
 * @brief 底盘控制头文件
 * @note 所有机械信息统一度量衡，使用国际单位制，底盘转速单位默认rpm/s，云台则为rad/s
 */
#ifndef BURNING_TURTLE_CHASSIS_H
#define BURNING_TURTLE_CHASSIS_H
/*********************************************************************************************************
*                                              包含头文件
*********************************************************************************************************/
#include <stdbool.h>
#include "type.h"
/*********************************************************************************************************
*                                              枚举结构体定义
*********************************************************************************************************/
typedef struct chassis_t
{
    //@note 坐标系是车，不是世界系，robot的是世界系
    float vx; //底盘x方向速度
    float vy; //底盘y方向速度
    float vw; //底盘旋转速度
    struct {
        float relative_angle_get; //yaw相对角度  //todo：通过can3订阅yaw电机获取yaw角度
    } yaw;
    
}chassis_t;



/*********************************************************************************************************
*                                              底盘参数设置
*********************************************************************************************************/
/* 底盘运行时间设置*/
#define CHASSIS_CONTROL_TIME_MS 1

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

/*底盘机械信息*/
#define M3508_MAX_RPM       8000        //3508电机最大转速
#define Wheel_axlespacing   0.32f       //轮间距_H
#define Wheel_spacing       0.25f       //轮间距_W
#define PERIMETER           0.47414f    //轮子周长
#define M3508_DECELE_RATIO (1.0f/19.2f) //3508减速比 (1：19.2) 
#define PERIMETER           0.47414f    //轮子周长(m)
#define GIMBAL_OFFSET       0.0f        //云台偏移量
#define rotate_ratio_f ((Wheel_axlespacing + Wheel_spacing) / 2.0f - GIMBAL_OFFSET) //底盘旋转时前轮的旋转系数
#define rotate_ratio_b ((Wheel_axlespacing + Wheel_spacing) / 2.0f + GIMBAL_OFFSET) //底盘旋转时后轮的旋转系数
#define wheel_rpm_ratio (60.0f / (PERIMETER * M3508_DECELE_RATIO))                  //轮子转速与底盘速度的换算系数
/*电机id设置*/
#define MODULE_CHASSIS_MOTOR_3508_RF_ID    1
#define MODULE_CHASSIS_MOTOR_3508_LF_ID    2
#define MODULE_CHASSIS_MOTOR_3508_RB_ID    3
#define MODULE_CHASSIS_MOTOR_3508_LB_ID    4
    

/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
extern bool chassis_init_flag ;
extern robot_ctrl_t robot_ctrl;

/*********************************************************************************************************
*                                              外部函数声明
*********************************************************************************************************/
void ChassisTask(void const *argument);


#endif //BURNING_TURTLE_CHASSIS_H

/**
 * @file Gimbal.h
 * @brief 云台控制头文件
 * @note 所有机械信息容易度量衡，使用国际单位制，底盘转速单位默认rpm/s，云台则为rad/s
 */

#ifndef BURNING_TURTLE_GIMBAL_H
#define BURNING_TURTLE_GIMBAL_H

/*********************************************************************************************************
*                                              包含头文件
*********************************************************************************************************/
#include <stdbool.h>
#include "dm_motor.h"
/*********************************************************************************************************
*                                              枚举结构体定义
*********************************************************************************************************/
/**
 * @brief 云台运动状态机，是实际云台状态的表现
 */
typedef enum {
    GIMBAL_IS_UP,
    GIMBAL_IS_MOVING,
    GIMBAL_IS_DOWN,
} GimbalState_e;

typedef struct gimbal_t
{
    struct {
        volatile float *relative_angle_get; //yaw相对角度,由电机获取  //todo：通过can3订阅yaw电机获取yaw角度
        volatile float relative_angle_set; //yaw相对角度 //todo：通过can3订阅yaw电机获取yaw角度
        volatile float *absolute_angle_get; //yaw绝对角度,由imu获取  //todo：通过can3订阅yaw电机获取yaw角度
        volatile float absolute_angle_set; //yaw绝对角度 //todo：通过can3订阅yaw电机获取yaw角度
        volatile DM_MotorMeasure *motor_measure; //yaw电机测量数据
    } yaw;

    struct {
        struct {
            volatile float *relative_angle_get; //上pitch相对角度,由电机获取  //todo：通过订阅pitch电机获取pitch角度
            volatile float relative_angle_set; //上pitch相对角度 //todo：通过订阅pitch电机获取pitch角度
            volatile DM_MotorMeasure *motor_measure; //上pitch电机测量数据
        } up_pitch;

        struct {
            volatile float *relative_angle_get; //下pitch相对角度,由电机获取  //todo：通过订阅pitch电机获取pitch角度
            volatile float relative_angle_set; //下pitch相对角度 //todo：通过订阅pitch电机获取pitch角度
            volatile DM_MotorMeasure *motor_measure; //下pitch电机测量数据
        } down_pitch;

        volatile float *absolute_angle_get; //pitch绝对角度,由imu获取  //todo：通过can3订阅pitch电机获取pitch角度
        volatile float absolute_angle_set; //pitch绝对角度 //todo：通过can3订阅pitch电机获取pitch角度

        GimbalState_e moving_state; //云台状态

    } pitch;

}gimbal_t;
/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
extern bool gimbal_init_flag;
/*********************************************************************************************************
*                                              外部函数声明
*********************************************************************************************************/
void GimbalTask(void const *argument);

/*********************************************************************************************************
*                                              云台参数设置
*********************************************************************************************************/

/* 云台运行时间设置*/
#define GIMIBAL_CONTROL_TIME_MS 2

//临时区
#define REMOTE_CHANNEL_MAX 660

/*小咪腿关节电机参数设置*/
#define DM_4340_TEST_MAX_POSITION -0.11f
#define DM_4340_TEST_MIN_POSITION  0.37f
#define DM_4340_TEST_MID_POSITION ((DM_4340_TEST_MAX_POSITION + DM_4340_TEST_MIN_POSITION) / 2.0f)

#endif //BURNING_TURTLE_GIMBAL_H

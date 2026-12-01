#ifndef BURNING_TURTLE_LEG_H
#define BURNING_TURTLE_LEG_H
/*********************************************************************************************************
*                                              包含头文件
*********************************************************************************************************/
#include <stdbool.h>
#include "Algo.h"
/*********************************************************************************************************
*                                              枚举结构体定义
*********************************************************************************************************/
typedef struct leg_t
{
    //目标位置
    float Leg_RF_target_position;
    float Leg_LF_target_position;
    float Leg_RB_target_position;
    float Leg_LB_target_position;

    //当前位置
    volatile float *Leg_RF_current_position;
    volatile float *Leg_LF_current_position;
    volatile float *Leg_RB_current_position;
    volatile float *Leg_LB_current_position;

}leg_t;



/*********************************************************************************************************
*                                              参数设置
*********************************************************************************************************/

//腿电机4340参数
#define Leg_RF_MIN_POSITION -2.0f
#define Leg_LF_MIN_POSITION -2.0f
#define Leg_RB_MIN_POSITION -2.0f
#define Leg_LB_MIN_POSITION -2.0f

#define Leg_RF_MAX_POSITION -44.0f
#define Leg_LF_MAX_POSITION -44.0f
#define Leg_RB_MAX_POSITION -44.0f
#define Leg_LB_MAX_POSITION -44.0f

#define Leg_Angle_range  (Leg_RF_MAX_POSITION - Leg_RF_MIN_POSITION) //腿电机角度范围（因为他们四个一样，就按rf的为准了

#define Leg_velocity 6.0f       // 目标速度，度/s
#define Leg_kp 60.0f            // 位置刚度，范围 0～500
#define Leg_kd 2.1f             // 速度阻尼，范围 0～5
#define Leg_torque 0.0f         // 前馈转矩，N·m



#define leg_able_commend_time 1000 //腿电机使能命令时间间隔


/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
extern bool Leg_init_flag;


/*********************************************************************************************************
*                                              外部函数声明
*********************************************************************************************************/
void LegTask(void const *argument);

#endif // BURNING_TURTLE_LEG_H
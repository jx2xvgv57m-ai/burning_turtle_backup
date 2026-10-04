//
// Created by 51791 on 2026/9/15.
//

#ifndef BURNING_TURTLE_TYPE_H
#define BURNING_TURTLE_TYPE_H
#include <stdint.h>

typedef enum {
    GIMBAL_RELAX,
    GIMBAL_INIT,
    GIMBAL_ACTIVE,
    GIMBAL_AUTO,
} gimbal_e;

typedef enum {
    CHASSIS_RELAX,
    CHASSIS_INIT,
    CHASSIS_ACTIVE,
    CHASSIS_AUTO,
} chassis_mode_e;

/* 发射主状态机 */
typedef enum {
    SHOOT_OFF,        //发射机关闭，电机不转电流为0
    SHOOT_IDLE,       //摩擦轮开启但是没有发射，拨盘空闲
    SHOOT_SINGLE,     //单发状态
    SHOOT_CONTINUE,   //连发状态
}Shoot_State_e;


typedef struct {
    //模式
    gimbal_e gimbal_mode;
    chassis_mode_e chassis_mode;

    //运动
    float vx;
    float vy;
    float wz;

    //姿态
    float gimbal_up_pitch_set;
    float gimbal_down_pitch_set;
    float gimbal_yaw_set;

    //发射
    Shoot_State_e shoot_state;

 } robot_ctrl_t;





#endif //BURNING_TURTLE_TYPE_H1

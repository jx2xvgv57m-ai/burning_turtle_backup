//
// Created by 51791 on 2026/9/15.
//

#ifndef BURNING_TURTLE_TYPE_H
#define BURNING_TURTLE_TYPE_H


typedef enum {
    GIMBAL_RELAX,
    GIMBAL_ACTIVE,
    GIMBAL_AUTO,
} gimbalmode_e;

typedef enum {
    CHASSIS_MODE_RELAX = 0,      //底盘失能模式
    CHASSIS_MODE_FOLLOW_GIMBAL,   //底盘跟随云台模式
    CHASSIS_MODE_SWING,           //底盘旋转模式
    CHASSIS_MODE_CHASSIS_ONLY,      //底盘独立模式(只用于调试模式)
} ChassisMode_e;

/* 发射主状态机 */
typedef enum {
    SHOOT_OFF,        //发射机关闭，电机不转电流为0
    SHOOT_IDLE,       //摩擦轮开启但是没有发射，拨盘空闲
    SHOOT_SINGLE,     //单发状态
    SHOOT_CONTINUE,   //连发状态
}Shoot_State_e;

typedef enum{
    GIMBAL_DOWN,
    GIMBAL_UP
}DOWN_GIMBAL_e ;

/** 
 * @brief 机器人控制结构体,所有控制指令都通过该结构体传递
 */
typedef struct robot_ctrl_t {
    //模式
    gimbalmode_e gimbal_mode;
    ChassisMode_e chassis_mode;
    Shoot_State_e shoot_state;
    
    //运动
    float vx;
    float vy;
    float vw;

    float leg_angle_set; //腿电机目标角度//todo: 2024/6/10 这里要注意理想控制是控制底盘高度，这里为了快速控制就先用角度控制了，后续要改成高度控制
    
    //姿态
    float gimbal_up_pitch_set;
    DOWN_GIMBAL_e gimbal_down_pitch_mode;
    float gimbal_yaw_set;
    
 } robot_ctrl_t;

/**
 * @brief 机器人信息结构体,所有公用机器人信息都通过该结构体传递
 */
 typedef struct {
   volatile float *relative_gyro_yaw_get;    //yaw相对角度
   volatile float *relative_gyro_pitch_get;  //pitch相对角度

   volatile float *absolute_gyro_yaw_get;    //yaw绝对角度
   volatile float *absolute_gyro_pitch_get;  //pitch绝对角度
 }robot_info_t;




#endif //BURNING_TURTLE_TYPE_H1

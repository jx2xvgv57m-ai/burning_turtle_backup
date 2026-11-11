

#ifndef BURNING_TURTLE_REMOTE_H
#define BURNING_TURTLE_REMOTE_H

/*********************************************************************************************************
*                                              包含头文件
*********************************************************************************************************/
#include <stdbool.h>
#include <fs_16.h>
/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
extern bool Remote_init_flag;

/*********************************************************************************************************
*                                              外部函数声明
*********************************************************************************************************/
void RemoteTask(void const *argument);


/*********************************************************************************************************
*                                              宏定义
*********************************************************************************************************/
#define SUSPENSION_CHANNEL L_KNOB_NUMBER //悬挂用旋钮调节

#define CHASSIS_VX_CHANNEL  2//底盘前后速度通道
#define CHASSIS_VY_CHANNEL  1//底盘左右速度通道
#define CHASSIS_VW_CHANNEL  4//底盘旋转速度通道

#define MAX_CHASSIS_VX_SPEED 3.0f
#define MAX_CHASSIS_VY_SPEED 3.0f
#define MAX_CHASSIS_VW_SPEED 4.5f

#define RC_TO_VX (MAX_CHASSIS_VX_SPEED/660)
#define RC_TO_VY (MAX_CHASSIS_VY_SPEED/660)
#define RC_TO_VW (MAX_CHASSIS_VW_SPEED/660)
#define RC_TO_PITCH (0.5f/660) //云台俯仰角度调节范围为0.5rad //todo: 需要根据云台宏定义情况修改
    
#define PITCH_CHANNEL   3

#endif //BURNING_TURTLE_REMOTE_H
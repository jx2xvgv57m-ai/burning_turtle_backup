/*********************************************************************************************************
*                                              包含头文件
*********************************************************************************************************/
#include "Gimbal.h"
#include <stdbool.h>
#include "cmsis_os.h"
#include "detect.h"
#include "dm_motor.h"
#include "pid.h"
#include "FS_16/fs_16.h"
#include "Remote.h"

/*********************************************************************************************************
*                                              内部函数声明
*********************************************************************************************************/
bool gimbal_init(void);
//void gimbal_ctrl(void);


//todo delete here
void leg_test(void);
/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
bool gimbal_init_flag = false;
extern robot_info_t robot_info;
/*********************************************************************************************************
*                                              内部变量
*********************************************************************************************************/

gimbal_t gimbal;


/*********************************************************************************************************
*                                              函数实现
*********************************************************************************************************/
void GimbalTask(void const *argument)
{
    (void)argument;
    gimbal_init_flag =  gimbal_init();
    osDelay(100);

    for (;;)
    {
        //gimbal_ctrl();
        leg_test();
        osDelay(GIMIBAL_CONTROL_TIME_MS);
    }
}


bool gimbal_init(void)
{
/***************************初始化电机***************************/


    {
        DMMotorRegister(MODULE_GIMBAL_YAW,CAN_BUS_3,DM_MIT,0x03,0x23,limit_4310);
        DetectRegister(MODULE_GIMBAL_YAW, 100);

        gimbal.yaw.motor_measure = &dm_motor_measure[MODULE_GIMBAL_YAW];  
    }//dm4310云台yaw电机

    {
        DMMotorRegister(MODULE_GIMBAL_DOWN_PITCH,CAN_BUS_2,DM_MIT,0x04,0x24,limit_4340);
        DetectRegister(MODULE_GIMBAL_DOWN_PITCH, 100);

        gimbal.pitch.down_pitch.motor_measure = &dm_motor_measure[MODULE_GIMBAL_DOWN_PITCH];
    }//dm4340云台下pitch电机

    {
        DMMotorRegister(MODULE_GIMBAL_UP_PITCH,CAN_BUS_2,DM_MIT,0x05,0x25,limit_4310);
        DetectRegister(MODULE_GIMBAL_UP_PITCH, 100);

        gimbal.pitch.up_pitch.motor_measure = &dm_motor_measure[MODULE_GIMBAL_UP_PITCH];
    }//dm4310云台上pitch电机

    {
        gimbal.yaw.relative_angle_get = &gimbal.yaw.motor_measure->position; 
        gimbal.pitch.up_pitch.relative_angle_get = &gimbal.pitch.up_pitch.motor_measure->position;
        gimbal.pitch.down_pitch.relative_angle_get = &gimbal.pitch.down_pitch.motor_measure->position;

    }//角度获取

    {
        robot_info.relative_gyro_yaw_get = gimbal.yaw.relative_angle_get;
        robot_info.relative_gyro_pitch_get = gimbal.pitch.up_pitch.relative_angle_get;

    }//公布自己需要公布的info

    {
        gimbal.yaw.absolute_angle_get = robot_info.absolute_gyro_yaw_get;
        gimbal.pitch.absolute_angle_get = robot_info.absolute_gyro_pitch_get;

    }//拉取需要的信息

    {
        gimbal.pitch.moving_state = GIMBAL_INIT;
        gimbal.yaw.relative_angle_set = 0.0f;
        gimbal.yaw.absolute_angle_set = 0.0f;
        gimbal.pitch.up_pitch.relative_angle_set = 0.0f;
        gimbal.pitch.down_pitch.relative_angle_set = 0.0f;
        gimbal.pitch.absolute_angle_set = 0.0f;

    }//清零信息

    //TODO: 2024/6/10 因为现在只用单板调试，所以实验用腿先挂在云台上
    
    return true;
}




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
void gimbal_ctrl(void);


/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
bool gimbal_init_flag = false;

/*********************************************************************************************************
*                                              内部变量
*********************************************************************************************************/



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
        gimbal_ctrl();
        osDelay(GIMIBAL_CONTROL_TIME_MS);
    }
}


bool gimbal_init(void)
{
/***************************初始化电机***************************/


    {
        DMMotorRegister(MODULE_MOTOR_4340_TEST,CAN_BUS_2,DM_MIT,0x02,0x22,limit_4340);
        DetectRegister(MODULE_MOTOR_4340_TEST, 100);
    }//dm4340腿电机

    {
        DMMotorRegister(MODULE_GIMBAL_YAW,CAN_BUS_3,DM_MIT,0x02,0x22,limit_4310);
        DetectRegister(MODULE_GIMBAL_YAW, 100);
    }//dm4310云台yaw电机

    {
        DMMotorRegister(MODULE_GIMBAL_DOWN_PITCH,CAN_BUS_2,DM_MIT,0x02,0x22,limit_4340);
        DetectRegister(MODULE_GIMBAL_DOWN_PITCH, 100);
    }//dm4340云台下pitch电机

    {
        DMMotorRegister(MODULE_GIMBAL_UP_PITCH,CAN_BUS_2,DM_MIT,0x02,0x22,limit_4310);
        DetectRegister(MODULE_GIMBAL_UP_PITCH, 100);
    }//dm4310云台上pitch电机

    {

    }

   
    //TODO: 2024/6/10 因为现在只用单板调试，所以实验用腿先挂在云台上
    
    return true;
}


void gimbal_ctrl(void)
{


}


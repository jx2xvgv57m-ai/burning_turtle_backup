

/*********************************************************************************************************
*                                              包含头文件
*********************************************************************************************************/
#include "Launcher.h"
#include "board_protocol.h"
#include "cmsis_os.h"
#include "detect.h"
#include "dji_motor.h"
#include "Module.h"
#include "pid.h"
#include "FS_16/fs_16.h"
/*********************************************************************************************************
*                                              内部函数声明
*********************************************************************************************************/
bool LauncherInit(void);
void Launcher_ctrl(void);
void Launcher_update(void);

/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
bool launcher_init_flag = false;
launcher_t launcher;
launcher_t launcher;

/*********************************************************************************************************
*                                              内部变量
*********************************************************************************************************/
PID motor_2006;
int16_t rpm_2006 = 1000;


void LauncherTask(void const *argument) {
    (void)argument;
    launcher_init_flag = LauncherInit();
    for (;;) {
        Launcher_update();
        Launcher_ctrl();
        // 这里可以添加发射器处理的逻辑
        osDelay(1);

    }
}


bool LauncherInit(void) {
    /***************************初始化电机***************************/
    {
        DJIMotorRegister(MODULE_MOTOR_2006_TEST,CAN_BUS_2,DJI_M2006,1);
        PIDInit(&motor_2006, 5.0f, 0.1f, 0.0f, 10000.0f, 10000.0f);
    }//2006电机注册

    
    return true;
}

void Launcher_ctrl(void) {

    if (remote_fs16.switch_right == REMOTE_SWITCH_DOWN) {
        dji_motor_output[MODULE_MOTOR_2006_TEST]  = PIDCalculate(&motor_2006,dji_motor_measure[MODULE_MOTOR_2006_TEST].speed_rpm,rpm_2006);
        if (remote_fs16.channel[0] < 30 && remote_fs16.channel[0] > -30){
            rpm_2006 = 0;
        }else{
            rpm_2006 = remote_fs16.channel[0] * 20;
        }

       
    } else { 
        dji_motor_output[MODULE_MOTOR_2006_TEST]  = 0;

    }

}


void Launcher_update(void) {

}

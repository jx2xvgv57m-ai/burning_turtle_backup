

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
void LauncherInit(void);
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
    LauncherInit();
    for (;;) {

        Launcher_update();
        Launcher_ctrl();
        // 这里可以添加发射器处理的逻辑
        osDelay(1);

    }
}


void LauncherInit(void) {
#ifdef CHASSIS_BOARD
    {
        DJIMotorRegister(MODULE_MOTOR_2006_TEST,CAN_BUS_2,DJI_M2006,1);
        DetectRegister(MODULE_MOTOR_2006_TEST, 100);
        PIDInit(&motor_2006, 5.0f, 0.1f, 0.0f, 10000.0f, 10000.0f);
    }//2006电机

#endif
    launcher.chassis_send = &Chassis_info_pack1.launcher_chassis_send;
    launcher.gimbal_send  = &Gimbal_info_pack1 .launcher_gimbal_send;
    launcher_init_flag = true;
}

void Launcher_ctrl(void) {
#ifdef CHASSIS_BOARD
    dji_motor_output[MODULE_MOTOR_2006_TEST]  = PIDCalculate(&motor_2006,dji_motor_measure[MODULE_MOTOR_2006_TEST].speed_rpm,launcher.gimbal_send->trigger_target_speed_rpm);
#endif

#ifdef GIMBAL_BOARD
    if (remote_fs16.switch_right == REMOTE_SWITCH_DOWN) {
        rpm_2006 = remote_fs16.channel[0] * 20;
    } else  {
        rpm_2006 = 0;
    }
#endif
}


void Launcher_update(void) {
#ifdef CHASSIS_BOARD
    //把拨盘2006的转速向云台更新
    launcher.chassis_send->trigger_speed_rpm = dji_motor_measure[MODULE_MOTOR_2006_TEST].speed_rpm;

#endif
#ifdef GIMBAL_BOARD
    //把拨盘2006的目的转速向底盘更新
    launcher.gimbal_send->trigger_target_speed_rpm = rpm_2006;

#endif
}

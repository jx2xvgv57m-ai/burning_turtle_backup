/**
 * @author hjr on 2026/6/9.
 * @author sanyue on 2026/10/19
 * @note 
 */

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
#include "Algo.h"
#include "buzzer.h"
/*********************************************************************************************************
*                                              内部函数声明
*********************************************************************************************************/
bool LauncherInit(void);
static void Launcher_ctrl(void);
static void Launcher_update(void);
static void Shoot_Block_Fsm_Update(void);
static void Trigger_Control(void);
/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
bool launcher_init_flag = false;
launcher_t launcher;
extern robot_ctrl_t robot_ctrl;
/*********************************************************************************************************
*                                              内部变量
*********************************************************************************************************/
uint64_t block_time = 0;
uint64_t reverse_time = 0;
PID tigger_2006_angle;
PID tigger_2006_current;
int16_t rpm_2006 = 1000;
int motor2006_stall_time = 0;


void LauncherTask(void const *argument) {
    (void)argument;
    launcher_init_flag = LauncherInit();
    for (;;) {
        vTaskSuspendAll();//防止其他任务打断，执行控制更新时候不许其他打断

        Launcher_update();
        Launcher_ctrl();

        xTaskResumeAll();
        osDelay(1);

    }
}


bool LauncherInit(void) {
    /***************************初始化电机***************************/
    {
        DJIMotorRegister(MODULE_TIGGER_MOTOR_2006,CAN_BUS_2,DJI_M2006,1,100);
        PIDInit(&tigger_2006_angle, TRIGGER_ANGLE_PID_KP, TRIGGER_ANGLE_PID_KI, TRIGGER_ANGLE_PID_KD, TRIGGER_ANGLE_PID_MAX_OUT, TRIGGER_ANGLE_PID_MAX_IOUT);
        PIDInit(&tigger_2006_current, TRIGGER_CURRENT_PID_KP, TRIGGER_CURRENT_PID_KI, TRIGGER_CURRENT_PID_KD, TRIGGER_CURRENT_PID_MAX_OUT, TRIGGER_CURRENT_PID_MAX_IOUT);

        launcher.tigger.tigger_give_current = &dji_motor_output[MODULE_TIGGER_MOTOR_2006];
        launcher.tigger.tigger_motor_measure = &dji_motor_measure[MODULE_TIGGER_MOTOR_2006];
    }//拨盘2006电机注册


    return true;
}

static void Launcher_ctrl(void) {

    if(robot_ctrl.shoot_state == SHOOT_OFF) {
        *launcher.tigger.tigger_give_current = 0;
        launcher.tigger.tigger_target_speed = 0;
        return;
    }

    //todo Shoot_Heat_Fsm_Update();    //热量检测状态机
    //todo Shoot_Heat_Control();

    //todo Shoot_Main_Fsm_Update();    //发射主状态机

    Shoot_Block_Fsm_Update();   //堵转状态机

    //todo Friction_Wheel_Control();   //摩擦轮速度、电流给定

    Trigger_Control();          //拨盘速度、电流给定
}


static void Launcher_update(void) {

}


static void Shoot_Block_Fsm_Update(void) {
    // if(gimbal.posture_mode == GIMBAL_RELAX || shoot.friction_wheel_mode == Friction_OFF)
    // {
    //     shoot.block_state = BLOCK_NONE;
    //     block_time = 0;
    //     reverse_time = 0;
    //     return;
    // }
    //todo 这里可以添加更多的条件来判断是否需要堵转检
    switch (launcher.block_state) {
        case BLOCK_NONE:
            //电流大于某阈值，进入堵转检查
            if (ABS(dji_motor_measure[MODULE_TIGGER_MOTOR_2006].given_current) > BLOCK_CURRENT) {
                launcher.block_state = BLOCK_CHECKING;
                block_time = xTaskGetTickCount(); //记录堵转开始时间
                BuzzerOff();
            }
            break;

        case BLOCK_CHECKING:
            //如果电流小于阈值，则退回到没有堵转
            if (ABS(dji_motor_measure[MODULE_TIGGER_MOTOR_2006].given_current) < BLOCK_CURRENT) {
                launcher.block_state = BLOCK_NONE;
                block_time = 0;
                return;
            }
            //堵转超过一定时间，进入堵转处理状态，拨盘反转一定时间
            if (xTaskGetTickCount() - block_time > BLOCK_CHECK_TIME && block_time != 0) {
                launcher.block_state = BLOCK_REVERSE;
                block_time = 0;
                reverse_time = xTaskGetTickCount(); //记录反转开始时间
            }
            break;

        case BLOCK_REVERSE:

            if (xTaskGetTickCount() - reverse_time >= BLOCK_REVERSE_TIME) {
                launcher.block_state = BLOCK_NONE;//堵转处理完成，进入空闲状态
                reverse_time = 0;
                BuzzerOn();
            }
            break;

        default:
            launcher.block_state = BLOCK_NONE;
            break;

    }

}

static void Trigger_Control(void){
    if (robot_ctrl.shoot_state != SHOOT_SINGLE) {
        
    }
    if (robot_ctrl.shoot_state == SHOOT_OFF) {
        *launcher.tigger.tigger_give_current = 0;
        launcher.tigger.tigger_target_speed = 0;
        return;
    }

    //堵转检测
     if(launcher.block_state == BLOCK_REVERSE && robot_ctrl.shoot_state != SHOOT_OFF && robot_ctrl.shoot_state != SHOOT_IDLE)
    {
        launcher.tigger.tigger_target_speed =  TRIGGER_REVERSE_SPEED;
        *launcher.tigger.tigger_give_current = PIDCalculate(&tigger_2006_current, 
                                                            launcher.tigger.tigger_motor_measure->speed_rpm, 
                                                            launcher.tigger.tigger_target_speed);

        return;
    }

    //正常控制
    switch (robot_ctrl.shoot_state) {
        case SHOOT_OFF:
            //todo 关闭模式，拨盘不转
            *launcher.tigger.tigger_give_current = 0;
            launcher.tigger.tigger_target_speed = 0;
            break;

        case SHOOT_IDLE:
            *launcher.tigger.tigger_give_current = 0;
            break;

        case SHOOT_SINGLE: {
            //单发模式，拨盘转动一定角度
            break;
        }
        case SHOOT_CONTINUE:
            //连发模式，拨盘持续转动
            launcher.tigger.tigger_target_speed = TRIGGER_SPEED;
            *launcher.tigger.tigger_give_current = PIDCalculate(&tigger_2006_current, 
                                                                launcher.tigger.tigger_motor_measure->speed_rpm, 
                                                                launcher.tigger.tigger_target_speed);
            break;


    }

}

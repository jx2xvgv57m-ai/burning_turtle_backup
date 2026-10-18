#include "Chassis.h"
#include <math.h>
#include <stdbool.h>
#include "cmsis_os.h"
#include "detect.h"
#include "dm_motor.h"
#include "dji_motor.h"
#include "pid.h"
#include "system_task.h"
#include "Algo.h"
/*********************************************************************************************************
*                                              内部函数声明
*********************************************************************************************************/
static bool chassis_init(void);
static void chassis_ctrl(void);
static void chassis_relax_handle(void);
static void chassis_follow_gimbal_handle(void);
static void chassis_spin_handle(void);


/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
bool chassis_init_flag = false;

/*********************************************************************************************************
*                                              内部变量
*********************************************************************************************************/
PID motor_3508_RF;
PID motor_3508_LF;
PID motor_3508_RB;
PID motor_3508_LB;

typedef struct
{
    
}chassis_t;
/*********************************************************************************************************
*                                              函数实现
*********************************************************************************************************/
void ChassisTask(void const *argument) {
    (void)argument;
    chassis_init_flag = chassis_init();
    for (;;) {
        vTaskSuspendAll(); //锁住RTOS内核防止控制过程中断，造成错误

        chassis_ctrl();

        xTaskResumeAll();
        osDelay(CHASSIS_CONTROL_TIME_MS);
    }
}



static bool chassis_init(void) {
    
    /*****************电机注册 ****************/
    {
        DJIMotorRegister(MODULE_CHASSIS_MOTOR_3508_RF,CAN_BUS_2,DJI_M3508,MODULE_CHASSIS_MOTOR_3508_RF_ID);
        DetectRegister(MODULE_CHASSIS_MOTOR_3508_RF, 100);
        PIDInit(&motor_3508_RF, CHASSIS_3508_KP, CHASSIS_3508_KI, CHASSIS_3508_KD, CHASSIS_3508_MAX_OUT, CHASSIS_3508_MAX_IOUT);
    }//3508_RF电机

    {
        DJIMotorRegister(MODULE_CHASSIS_MOTOR_3508_LF,CAN_BUS_2,DJI_M3508,MODULE_CHASSIS_MOTOR_3508_LF_ID);
        DetectRegister(MODULE_CHASSIS_MOTOR_3508_LF, 100);
        PIDInit(&motor_3508_LF, CHASSIS_3508_KP, CHASSIS_3508_KI, CHASSIS_3508_KD, CHASSIS_3508_MAX_OUT, CHASSIS_3508_MAX_IOUT);
    }//3508_LF电机

    {
        DJIMotorRegister(MODULE_CHASSIS_MOTOR_3508_RB,CAN_BUS_2,DJI_M3508,MODULE_CHASSIS_MOTOR_3508_RB_ID);
        DetectRegister(MODULE_CHASSIS_MOTOR_3508_RB, 100);
        PIDInit(&motor_3508_RB, CHASSIS_3508_KP, CHASSIS_3508_KI, CHASSIS_3508_KD, CHASSIS_3508_MAX_OUT, CHASSIS_3508_MAX_IOUT);
    }//3508_RB电机

    {
        DJIMotorRegister(MODULE_CHASSIS_MOTOR_3508_LB,CAN_BUS_2,DJI_M3508,MODULE_CHASSIS_MOTOR_3508_LB_ID);
        DetectRegister(MODULE_CHASSIS_MOTOR_3508_LB, 100);
        PIDInit(&motor_3508_LB, CHASSIS_3508_KP, CHASSIS_3508_KI, CHASSIS_3508_KD, CHASSIS_3508_MAX_OUT, CHASSIS_3508_MAX_IOUT);
    }//3508_LB电机


    return true;
}

static void chassis_ctrl(void) {
    switch (robot_ctrl.chassis_mode) {
        case CHASSIS_MODE_RELAX:
            chassis_relax_handle();
            break;
        case CHASSIS_MODE_FOLLOW_GIMBAL:
            chassis_follow_gimbal_handle();
            break;
        case CHASSIS_MODE_SWING:
            chassis_spin_handle();
            break;
        case CHASSIS_MODE_CHASSIS_ONLY:
            break;
        default:
            break;
    }
}


static void chassis_relax_handle(void) {
    dji_motor_output[MODULE_CHASSIS_MOTOR_3508_RF] = 0;
    dji_motor_output[MODULE_CHASSIS_MOTOR_3508_LF] = 0;
    dji_motor_output[MODULE_CHASSIS_MOTOR_3508_RB] = 0;
    dji_motor_output[MODULE_CHASSIS_MOTOR_3508_LB] = 0;
}

static void chassis_follow_gimbal_handle(void) {
    float motor_rpm[4];
    float max = 0.0f;

    float vx = VAL_LIMIT(robot_ctrl.vx, -MAX_CHASSIS_VX_SPEED, MAX_CHASSIS_VX_SPEED);
    float vy = VAL_LIMIT(robot_ctrl.vy, -MAX_CHASSIS_VY_SPEED, MAX_CHASSIS_VY_SPEED);
    float vw = VAL_LIMIT(robot_ctrl.wz, -MAX_CHASSIS_VW_SPEED, MAX_CHASSIS_VW_SPEED);

    motor_rpm[0] = (-vy + vx - vw * rotate_ratio_f) * wheel_rpm_ratio;
    motor_rpm[1] = (-vy - vx - vw * rotate_ratio_f) * wheel_rpm_ratio;
    motor_rpm[2] = (vy - vx - vw * rotate_ratio_b) * wheel_rpm_ratio;
    motor_rpm[3] = (vy + vx - vw * rotate_ratio_b) * wheel_rpm_ratio;

   /*@param 等比缩放轮速，防止转速太快超限制*/
    for (uint8_t i = 0; i < 4; i++) {
        if (fabsf(motor_rpm[i]) > max) {
            max = fabsf(motor_rpm[i]);
        }
    }
    //等比调低
    if (max > M3508_MAX_RPM) {
        float rate = M3508_MAX_RPM / max;
        for (uint8_t i = 0; i < 4; i++) motor_rpm[i] *= rate;
    }

    dji_motor_output[MODULE_CHASSIS_MOTOR_3508_RF] = PIDCalculate(&motor_3508_RF, 
                                                            dji_motor_measure[MODULE_CHASSIS_MOTOR_3508_RF].speed_rpm, 
                                                                    motor_rpm[0]);
    dji_motor_output[MODULE_CHASSIS_MOTOR_3508_LF] = PIDCalculate(&motor_3508_LF,
                                                            dji_motor_measure[MODULE_CHASSIS_MOTOR_3508_LF].speed_rpm, 
                                                                    motor_rpm[1]);
    dji_motor_output[MODULE_CHASSIS_MOTOR_3508_RB] = PIDCalculate(&motor_3508_RB,
                                                            dji_motor_measure[MODULE_CHASSIS_MOTOR_3508_RB].speed_rpm, 
                                                                    motor_rpm[2]);
    dji_motor_output[MODULE_CHASSIS_MOTOR_3508_LB] = PIDCalculate(&motor_3508_LB,
                                                            dji_motor_measure[MODULE_CHASSIS_MOTOR_3508_LB].speed_rpm, 
                                                                    motor_rpm[3]);


}

static void chassis_spin_handle(void){

}


#include "Chassis.h"
#include <math.h>
#include <stdbool.h>
#include "cmsis_os.h"
#include "dji_motor.h"
#include "pid.h"
#include "system_task.h"
#include "Algo.h"
#include "dm_motor.h"
/*********************************************************************************************************
*                                              内部函数声明
*********************************************************************************************************/
static bool chassis_init(void);
static void chassis_ctrl(void);
static void chassis_relax_handle(void);
static void chassis_follow_gimbal_handle(void);
static void chassis_wheel_calculate(void);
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
PID chassis_follow_gimbal_pid;
chassis_t chassis;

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
        DJIMotorRegister(MODULE_CHASSIS_MOTOR_3508_RF,CAN_BUS_1,DJI_M3508,MODULE_CHASSIS_MOTOR_3508_RF_ID,100U);
        PIDInit(&motor_3508_RF, CHASSIS_3508_KP, CHASSIS_3508_KI, CHASSIS_3508_KD, CHASSIS_3508_MAX_OUT, CHASSIS_3508_MAX_IOUT);
    }//3508_RF电机

    {
        DJIMotorRegister(MODULE_CHASSIS_MOTOR_3508_LF,CAN_BUS_1,DJI_M3508,MODULE_CHASSIS_MOTOR_3508_LF_ID,100U);
        PIDInit(&motor_3508_LF, CHASSIS_3508_KP, CHASSIS_3508_KI, CHASSIS_3508_KD, CHASSIS_3508_MAX_OUT, CHASSIS_3508_MAX_IOUT);
    }//3508_LF电机

    {
        DJIMotorRegister(MODULE_CHASSIS_MOTOR_3508_RB,CAN_BUS_2,DJI_M3508,MODULE_CHASSIS_MOTOR_3508_RB_ID,100U);
        PIDInit(&motor_3508_RB, CHASSIS_3508_KP, CHASSIS_3508_KI, CHASSIS_3508_KD, CHASSIS_3508_MAX_OUT, CHASSIS_3508_MAX_IOUT);
    }//3508_RB电机

    {
        DJIMotorRegister(MODULE_CHASSIS_MOTOR_3508_LB,CAN_BUS_2,DJI_M3508,MODULE_CHASSIS_MOTOR_3508_LB_ID,100U);
        PIDInit(&motor_3508_LB, CHASSIS_3508_KP, CHASSIS_3508_KI, CHASSIS_3508_KD, CHASSIS_3508_MAX_OUT, CHASSIS_3508_MAX_IOUT);
    }//3508_LB电机

    /*****************底盘跟随云台PID注册 ****************/
    PIDInit(&chassis_follow_gimbal_pid, CHASSIS_FOLLOW_GIMBAL_PID_KP, 
                                            CHASSIS_FOLLOW_GIMBAL_PID_KI, 
                                            CHASSIS_FOLLOW_GIMBAL_PID_KD, 
                                            CHASSIS_FOLLOW_GIMBAL_PID_MAX_OUT, 
                                            CHASSIS_FOLLOW_GIMBAL_PID_MAX_IOUT);

    /*****************注册yaw电机，只读取获取底盘相对角 ****************/
    DMMotorRegister(MODULE_YAW_4310_ONLYREAD, CAN_BUS_3, DM_MIT, 0x02, 0x22, limit_4310);
    /*****************返回注册状态 ****************/
    return true;
}

static void chassis_ctrl(void) {    
    switch (robot_ctrl.chassis_mode) {
        case CHASSIS_MODE_RELAX:
            chassis_relax_handle();
            break;
        case CHASSIS_MODE_FOLLOW_GIMBAL:
            chassis_follow_gimbal_handle();
            chassis_wheel_calculate();
            break;
        case CHASSIS_MODE_SWING:
            chassis_spin_handle();
            chassis_wheel_calculate();
            break;
        case CHASSIS_MODE_CHASSIS_ONLY:

            chassis_wheel_calculate();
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
    return;
}

static void chassis_follow_gimbal_handle(void) {

    fp32 yaw_relative_radian = -chassis.yaw.relative_angle_get * ANGLE_TO_RAD;
    fp32 sin_yaw, cos_yaw;
    sin_yaw = (fp32)sin(yaw_relative_radian);
    cos_yaw = (fp32)cos(yaw_relative_radian);

    //在世界坐标系下进行分解，得到在底盘坐标系下的底盘速度
    chassis.vx = ( cos_yaw * robot_ctrl.vx + sin_yaw * robot_ctrl.vy) ;
    chassis.vy = (-sin_yaw * robot_ctrl.vx + cos_yaw * robot_ctrl.vy) ;


    /* 给定vw转速 */
    //chassis.vw = PIDCalculate(&chassis_follow_gimbal_pid, robot_ctrl.vw, 0.0f);
    chassis.vw = robot_ctrl.vw;
}

static void chassis_spin_handle(void){
    fp32 yaw_relative_radian = -chassis.yaw.relative_angle_get * ANGLE_TO_RAD;
    fp32 sin_yaw, cos_yaw;
    sin_yaw = (fp32)sin(yaw_relative_radian);
    cos_yaw = (fp32)cos(yaw_relative_radian);

    //在世界坐标系下进行分解，得到在底盘坐标系下的底盘速度
    chassis.vx = ( cos_yaw * robot_ctrl.vx + sin_yaw * robot_ctrl.vy) ;
    chassis.vy = (-sin_yaw * robot_ctrl.vx + cos_yaw * robot_ctrl.vy) ;

    /* 给定vw转速 */
    chassis.vw = CHASSIS_SWING_SPEED;
    // 确保变量val的值在指定的范围内，即不小于最小值min且不大于最大值max
    chassis.vw = VAL_LIMIT(chassis.vw, -MAX_CHASSIS_VW_SPEED, MAX_CHASSIS_VW_SPEED);
    chassis.vx = VAL_LIMIT(chassis.vx,-MAX_CHASSIS_VX_SPEED*(1-fabs(chassis.vw/4.4)),MAX_CHASSIS_VX_SPEED*(1-fabs(chassis.vw/4.4)));
    chassis.vy = VAL_LIMIT(chassis.vy,-MAX_CHASSIS_VY_SPEED*(1-fabs(chassis.vw/4.4)),MAX_CHASSIS_VY_SPEED*(1-fabs(chassis.vw/4.4)));
}



static void chassis_wheel_calculate(void){

    float motor_rpm[4];
    float max = 0.0f;

    float vx = VAL_LIMIT(chassis.vx, -MAX_CHASSIS_VX_SPEED, MAX_CHASSIS_VX_SPEED);
    float vy = VAL_LIMIT(chassis.vy, -MAX_CHASSIS_VY_SPEED, MAX_CHASSIS_VY_SPEED);
    float vw = VAL_LIMIT(chassis.vw, -MAX_CHASSIS_VW_SPEED, MAX_CHASSIS_VW_SPEED);


    const float k = 0.70710678f;  // 1 / sqrt(2)

    // 前后轮中心距离 L，左右轮中心距离 W
    //todo: 小咪这里要注意量是会变的，所以要重新计算旋转半径，这里先不管了
    const float rotate_arm =
        (Wheel_axlespacing + Wheel_spacing) * 0.5f * k;

    // 注意：下面先按约定的轮子正方向计算，实际电机方向见下文
    motor_rpm[0] = (k * (-vx + vy) + vw * rotate_arm) * wheel_rpm_ratio; // RF
    motor_rpm[1] = (k * ( vx + vy) + vw * rotate_arm) * wheel_rpm_ratio; // LF
    motor_rpm[2] = (k * (-vx - vy) + vw * rotate_arm) * wheel_rpm_ratio; // RB
    motor_rpm[3] = (k * ( vx - vy) + vw * rotate_arm) * wheel_rpm_ratio; // LB  

   /*@param 等比缩放轮速，防止转速太快超限制*/
    for (uint8_t i = 0; i < 4; i++) {
        if (fabsf(motor_rpm[i]) > max) {
            max = fabsf(motor_rpm[i]);
        }
    }

    
    //超电机极限等比降低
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

#ifndef BURNING_TURTLE_LAUNCHER_H
#define BURNING_TURTLE_LAUNCHER_H

/*********************************************************************************************************
*                                              包含头文件
*********************************************************************************************************/
#include <stdbool.h>
#include <stdint.h>
#include "dji_motor.h"
#include "Algo.h"
#include "pid.h"
#include "Feedforward_PID.h"

/*********************************************************************************************************
*                                              枚举结构体定义
*********************************************************************************************************///
/* 发射主状态机 */


typedef enum{
    Friction_OFF=0,             //发射机构关闭
    Friction_ON=1,              //发射机构开启
}Friction_Wheel_Mode_e;

/* 拨盘堵转状态机 */
typedef enum {
    BLOCK_NONE,     //没有堵转
    BLOCK_CHECKING, //正在检测堵转
    BLOCK_REVERSE,  //已经堵转，拨盘反转
}Block_State_e;

/* 热量检测状态机 */
typedef enum {
    HEAT_DETECTION_STOP, //摩擦轮没有转，停止热量检测
    HEAT_DETECTION_READY, //摩擦轮已经转，准备开始热量检测
    HEAT_DETECTION_SUSPECT,//摩擦轮的速度超过阈值，需要检测热量
    HEAT_DETECTION_CONFIRM,//确认发射一颗子弹，热量增加
}Heat_Detection_State_e;



typedef struct {
    Heat_Detection_State_e state;
    float heat;  //手动计算的热量
    uint16_t cooling_rate;
    uint16_t heat_limit;
    uint32_t suspect_start_cycle;
    uint32_t last_update_cycle;
}Heat_Detection_t;

typedef struct tigger_t{
    PID tigger_2006_angle;
    PID tigger_2006_current;
    volatile DJI_MotorMeasure *tigger_motor_measure;//指针指向拨盘电机的测量数据
    int16_t *tigger_give_current;//指针指向拨盘电机的给出电流
    int16_t tigger_target_speed;//拨盘电机的目标速度(转子rpm)
    int16_t tigger_target_ecd;//拨盘电机的目标角度
}tigger_t; 

typedef struct Friction_t{
    VSP_PID_t feedforward;
    volatile DJI_MotorMeasure *motor_measure;
    int16_t target_speed;
    int16_t *Friction_give_current;
}Friction_t ;

/* 发射机构的信息集合 */
typedef struct launcher_t{
    /* 拨盘信息 */
    tigger_t tigger;

    /* 摩擦轮状态 */
    Friction_Wheel_Mode_e friction_wheel_mode;
    Friction_t friction_l;
    Friction_t friction_r;

    /* 堵转检测状态 */
    Block_State_e block_state;

    /* 热量检测 */
    Heat_Detection_t heat_detection;

    /* 滤波器 */
//todo 加入滤波
}launcher_t;




/*********************************************************************************************************
*                                              宏定义
*********************************************************************************************************/

/** PID参数 **/
// 拨盘
#define TRIGGER_ANGLE_PID_KP        2.0f
#define TRIGGER_ANGLE_PID_KI        0.0f
#define TRIGGER_ANGLE_PID_KD        0.0f
#define TRIGGER_ANGLE_PID_MAX_IOUT  0.0f//0.0f
#define TRIGGER_ANGLE_PID_MAX_OUT   2000.0f//3500.0f//5000.0f

#define TRIGGER_CURRENT_PID_KP        10.0f
#define TRIGGER_CURRENT_PID_KI        0.0f
#define TRIGGER_CURRENT_PID_KD        3.0f
#define TRIGGER_CURRENT_PID_MAX_IOUT  0.0f//0.0f
#define TRIGGER_CURRENT_PID_MAX_OUT   16384.0f

//摩擦轮前馈参数
#define SHOOT_FRICTION_L_K0     4.0f//3.0f
#define SHOOT_FRICTION_L_K1     0.6f
#define SHOOT_FRICTION_L_K2     10.0f//8.0f//8
#define SHOOT_FRICTION_L_MINKP  0.0f

#define SHOOT_FRICTION_R_K0     SHOOT_FRICTION_L_K0
#define SHOOT_FRICTION_R_K1     SHOOT_FRICTION_L_K1
#define SHOOT_FRICTION_R_K2     SHOOT_FRICTION_L_K2
#define SHOOT_FRICTION_R_MINKP  SHOOT_FRICTION_L_MINKP 

// 摩擦轮转速
#define FRICTION_WHEEL_SPEED  (-6100) //测试速度：-800

// 拨盘转速
#define TRIGGER_SPEED (7000) //俯视拨盘，拨盘要顺时针转
#define TRIGGER_REVERSE_SPEED (SIGN(-TRIGGER_SPEED)*5000) //反转的转速

//一颗弹丸的编码值
#define DEGREE_45_TO_ENCODER  ((36 * 8192) / 8 )// 2006电机转子转一圈编码值：8192，减速比为1:36

//编码值与目标值的误差，用来判断打完一次单发
#define SINGLE_FINISH_ECD_ERR 4000//2000

//堵转检测触发电流
#define BLOCK_CURRENT 9000

//堵转检测时间，超过该时间则执行反转
#define BLOCK_CHECK_TIME 500   //堵转检测时间大约是0.5秒

//堵转反转时间
#define BLOCK_REVERSE_TIME 200 //堵转反转时间大约是0.2秒

//热量检测时间(单位为秒），超过该时间则判定发出一颗弹丸
#define HEAT_CHECK_TIME_S  0.01

//摩擦轮刚开启时会有启动电流峰，先忽略这段时间，避免误判为发弹
#define HEAT_FRICTION_START_IGNORE_TIME_S  0.5f

//防止裁判系统异常导致无法发弹
#define HEAT_MAX 100




/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
extern launcher_t launcher;
extern bool launcher_init_flag;

/*********************************************************************************************************
*                                              外部函数声明
*********************************************************************************************************/
void LauncherTask(void const *argument);





#endif //BURNING_TURTLE_LAUNCHER_H
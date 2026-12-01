/**
 * @author hjr on 2026/6/9.
 * @author sanyue on 2026/10/19
 * @note 感谢无敌的hjr大佬提供的思路，抄袭了她的代码，使我仅用3天就完成了发射机构的代码
 */

/*********************************************************************************************************
*                                              包含头文件
*********************************************************************************************************/
#include "Launcher.h"
#include "cmsis_os.h"
#include "dji_motor.h"
#include "Module.h"
#include "pid.h"
#include "Algo.h"
#include "Feedforward_PID.h"
#include "Referee.h"
#include "system_task.h"
#include "detect.h"
#include "Remote.h"
/*********************************************************************************************************
*                                              内部函数声明
*********************************************************************************************************/
bool LauncherInit(void);                        //发射机构初始化
static void Launcher_ctrl(void);                //发射机构控制
static void Shoot_Heat_Fsm_Update(void);        //热量检测状态机
static void Shoot_Block_Fsm_Update(void);       //发射机构堵转状态机
static void Trigger_Control(void);              //拨盘控制
static void Shoot_Main_Fsm_Update(void);        //发射主状态机
static void Shoot_Bullet_Speed_Control(void);   //发射速度控制
static void Friction_Wheel_Control(void);       //摩擦轮控制
static void Shoot_Disable(void);                //发射机构关闭
static void Shoot_Heat_Control(void);           //热量控制系统
static bool Shoot_Single_Is_Finish(void);       //判断单发是否完成
/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
bool launcher_init_flag = false;
launcher_t launcher;

extern volatile Remote_Fs16 remote_fs16;


/*********************************************************************************************************
*                                              内部变量
*********************************************************************************************************/
uint64_t block_time = 0;
uint64_t reverse_time = 0;


int16_t rpm_2006 = 1000;
static fp32 friction_speed_compensate = 0.0f;   //摩擦轮转速补偿
static fp32 last_bullet_speed = 0.0f;
static uint8_t overspeed_count = 0; //超射速的次数
static uint8_t lowspeed_count = 0; //低射速的次数

static bool heat_stop = false; //热量控制标志位
static bool shoot_single_add = false; //单发拨盘加ecd完成标志位

void LauncherTask(void const *argument) {
    (void)argument;
    launcher_init_flag = LauncherInit();
    for (;;) {
        vTaskSuspendAll();//防止其他任务打断，执行控制更新时候不许其他打断

        Launcher_ctrl();

        xTaskResumeAll();
        osDelay(1);

    }
}

static void Launcher_ctrl(void) {

    Shoot_Heat_Fsm_Update();    //关闭发射时也更新冷却

    if(robot_ctrl.shoot_state == SHOOT_OFF) {
        Shoot_Disable();
        return;
    }

     Shoot_Heat_Control();

    Shoot_Main_Fsm_Update();    //发射主状态机

    Shoot_Block_Fsm_Update();   //堵转状态机

    Friction_Wheel_Control();   //摩擦轮速度、电流给定

    Trigger_Control();          //拨盘速度、电流给定
}



bool LauncherInit(void) {
    

    /***************************初始化电机***************************/
    {
        DJIMotorRegister(MODULE_TIGGER_MOTOR_2006,CAN_BUS_2,DJI_M2006,1,100);
        PIDInit(&launcher.tigger.tigger_2006_angle, TRIGGER_ANGLE_PID_KP, TRIGGER_ANGLE_PID_KI, TRIGGER_ANGLE_PID_KD, TRIGGER_ANGLE_PID_MAX_OUT, TRIGGER_ANGLE_PID_MAX_IOUT);
        PIDInit(&launcher.tigger.tigger_2006_current, TRIGGER_CURRENT_PID_KP, TRIGGER_CURRENT_PID_KI, TRIGGER_CURRENT_PID_KD, TRIGGER_CURRENT_PID_MAX_OUT, TRIGGER_CURRENT_PID_MAX_IOUT);

        launcher.tigger.tigger_give_current = &dji_motor_output[MODULE_TIGGER_MOTOR_2006];
        launcher.tigger.tigger_motor_measure = &dji_motor_measure[MODULE_TIGGER_MOTOR_2006];
    }//拨盘2006电机注册

    {
        fp32 friction_vsp_pid[PARAMS] ={
            30.0f,//kp
            0.0f,//ki
            0.0f,//kd
            0.0f,//max_integral
            16384.0f//max_output
        };//摩擦轮通用参数

        {
            DJIMotorRegister(MODULE_LAUNCHER_MOTOR_3508_L,CAN_BUS_2,DJI_M3508,5,100);
            VSP_PID_Init(&launcher.friction_l.feedforward,
                    friction_vsp_pid,
                    SHOOT_FRICTION_L_K0,
                    SHOOT_FRICTION_L_K1,
                    SHOOT_FRICTION_L_K2,
                    SHOOT_FRICTION_L_MINKP);
            launcher.friction_l.motor_measure = &dji_motor_measure[MODULE_LAUNCHER_MOTOR_3508_L];
            launcher.friction_l.Friction_give_current = &dji_motor_output[MODULE_LAUNCHER_MOTOR_3508_L];
        }//左摩擦轮注册

        {
            DJIMotorRegister(MODULE_LAUNCHER_MOTOR_3508_R,CAN_BUS_2,DJI_M3508,4,100);
            VSP_PID_Init(&launcher.friction_r.feedforward,
                    friction_vsp_pid,
                    SHOOT_FRICTION_R_K0,
                    SHOOT_FRICTION_R_K1,
                    SHOOT_FRICTION_R_K2,
                    SHOOT_FRICTION_R_MINKP);
            launcher.friction_r.motor_measure = &dji_motor_measure[MODULE_LAUNCHER_MOTOR_3508_R];
            launcher.friction_r.Friction_give_current = &dji_motor_output[MODULE_LAUNCHER_MOTOR_3508_R];
        }//右摩擦轮注册

    }//摩擦轮电机注册

    launcher.heat_detection.state = HEAT_DETECTION_STOP;
    launcher.heat_detection.heat = 0.0f;
    launcher.heat_detection.last_update_cycle = (uint32_t)xTaskGetTickCount();

    Shoot_Disable();
    return true;
}



/**
 * @brief 发射机构关闭
 */
 static void Shoot_Disable(void) {
    *launcher.tigger.tigger_give_current = 0;
    launcher.tigger.tigger_target_speed = 0;

    launcher.friction_l.target_speed = 0;
    launcher.friction_r.target_speed = 0;
    *launcher.friction_l.Friction_give_current = 0;
    *launcher.friction_r.Friction_give_current = 0;
 }


/**
 * @brief 拨盘控制
 */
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
        *launcher.tigger.tigger_give_current = PIDCalculate(&launcher.tigger.tigger_2006_current, 
                                                            launcher.tigger.tigger_motor_measure->speed_rpm, 
                                                            launcher.tigger.tigger_target_speed);

        return;
    }

    //正常控制
    switch (robot_ctrl.shoot_state) {
        case SHOOT_OFF:
            *launcher.tigger.tigger_give_current = 0;
            launcher.tigger.tigger_target_speed = 0;
            launcher.tigger.tigger_target_ecd = launcher.tigger.tigger_motor_measure->total_ecd;
            break;

        case SHOOT_IDLE:
            *launcher.tigger.tigger_give_current = 0;
            launcher.tigger.tigger_target_speed = 0;
            launcher.tigger.tigger_target_ecd = launcher.tigger.tigger_motor_measure->total_ecd;
            break;

        case SHOOT_SINGLE: {
            // 单发模式，拨盘转动一定角度
            launcher.tigger.tigger_target_speed = PIDCalculate(&launcher.tigger.tigger_2006_angle, 
                                                        launcher.tigger.tigger_motor_measure->total_ecd, 
                                                        launcher.tigger.tigger_target_ecd);
            
            *launcher.tigger.tigger_give_current = PIDCalculate(&launcher.tigger.tigger_2006_current, 
                                                                launcher.tigger.tigger_motor_measure->speed_rpm, 
                                                                launcher.tigger.tigger_target_speed);
            break;
        }
        case SHOOT_CONTINUE:
            //连发模式，拨盘持续转动
            launcher.tigger.tigger_target_speed = remote_fs16.channel[CHASSIS_VY_CHANNEL]*200;
            *launcher.tigger.tigger_give_current = PIDCalculate(&launcher.tigger.tigger_2006_current, 
                                                                launcher.tigger.tigger_motor_measure->speed_rpm, 
                                                                launcher.tigger.tigger_target_speed);
            break;
    }
}


static void Shoot_Main_Fsm_Update(void){
    if (robot_ctrl.shoot_state == SHOOT_OFF) {
        launcher.friction_wheel_mode = Friction_OFF;
        return;
    }

    if (heat_stop) {
        //热量锁定
        launcher.friction_wheel_mode = Friction_OFF;
        launcher.tigger.tigger_target_ecd = launcher.tigger.tigger_motor_measure->total_ecd;
        return;
    }

    switch (robot_ctrl.shoot_state) {
        case SHOOT_OFF:
            launcher.friction_wheel_mode = Friction_OFF;
            break;

        case SHOOT_IDLE:
            //空闲模式，摩擦轮开启
            launcher.tigger.tigger_target_ecd = launcher.tigger.tigger_motor_measure->total_ecd;
            launcher.friction_wheel_mode = Friction_ON;
            break;

        case SHOOT_SINGLE:
        //单发模式，摩擦轮开启，拨盘转动一定角度
            if (launcher.friction_wheel_mode == Friction_OFF) {
                launcher.friction_wheel_mode = Friction_ON;
            }
            if (!shoot_single_add) {
                launcher.tigger.tigger_target_ecd = launcher.tigger.tigger_motor_measure->total_ecd + DEGREE_45_TO_ENCODER;
                shoot_single_add = true;
            }

            if (Shoot_Single_Is_Finish()) {
                robot_ctrl.shoot_state = SHOOT_IDLE;
                shoot_single_add = false;
            }
            break;

        case SHOOT_CONTINUE:
            launcher.friction_wheel_mode = Friction_ON;
            break;

        default:
            break;
    }
}


/**
 * @brief 摩擦轮控制
 */
static void Friction_Wheel_Control(void)
{
    if(launcher.friction_wheel_mode == Friction_ON)
    {
        fp32 friction_speed_abs;

        //Shoot_Bullet_Speed_Control();

        friction_speed_abs = -FRICTION_WHEEL_SPEED + friction_speed_compensate;
        friction_speed_abs =VAL_LIMIT(friction_speed_abs, -FRICTION_WHEEL_SPEED - 1200.0f, -FRICTION_WHEEL_SPEED + 1200.0f);

        launcher.friction_l.target_speed =  friction_speed_abs;
        launcher.friction_r.target_speed = -friction_speed_abs;

    }else {
        launcher.friction_l.target_speed = 0;
        launcher.friction_r.target_speed = 0;
    }

    *launcher.friction_l.Friction_give_current = VSP_PID_Calc(&launcher.friction_l.feedforward,
                                                launcher.friction_l.motor_measure->speed_rpm,
                                                launcher.friction_l.target_speed);


    *launcher.friction_r.Friction_give_current = VSP_PID_Calc(&launcher.friction_r.feedforward,
                                                launcher.friction_r.motor_measure->speed_rpm,
                                                launcher.friction_r.target_speed);
}


/**
 * @brief 小弹丸射速控制
 */
static void Shoot_Bullet_Speed_Control(void)
{
    fp32 bullet_speed = Referee.ShootData.bullet_speed;

    if(bullet_speed > 15.0f && bullet_speed < 30.0f&& bullet_speed!= last_bullet_speed) {
        //射速高减转速
        if(bullet_speed > 24.3f)
            overspeed_count++;
        if (overspeed_count >= 3)
        {
            friction_speed_compensate -= 300.0f;
            overspeed_count = 0;
        }
        //射速低加转速
        else if(bullet_speed < 22.0f)
            lowspeed_count++;
        if (lowspeed_count >= 3)
        {
            friction_speed_compensate += 300.0f;
            lowspeed_count = 0;
        }

        friction_speed_compensate = VAL_LIMIT(friction_speed_compensate, -1200.0f,1200.0f);
        last_bullet_speed = bullet_speed;
    }
}


/**
 * @brief 堵转状态机更新
 */
static void Shoot_Block_Fsm_Update(void) {
    if(launcher.friction_wheel_mode == Friction_OFF)
    {
        launcher.block_state = BLOCK_NONE;
        block_time = 0;
        reverse_time = 0;
        return;
    }

    switch (launcher.block_state) {
        case BLOCK_NONE:
            //电流大于某阈值，进入堵转检查

            if (ABS(dji_motor_measure[MODULE_TIGGER_MOTOR_2006].given_current) > BLOCK_CURRENT) {
                launcher.block_state = BLOCK_CHECKING;
                block_time = xTaskGetTickCount(); //记录堵转开始时间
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
            }
            break;

        default:
            launcher.block_state = BLOCK_NONE;
            break;
    }
}

/**
 * @brief 热量检测状态机，
 */
static void Shoot_Heat_Fsm_Update(void) {
    static uint32_t friction_start_tick = 0U;
    static Friction_Wheel_Mode_e last_friction_wheel_mode = Friction_OFF;

    uint32_t now_tick = (uint32_t)xTaskGetTickCount();
    fp32 dt = (fp32)(now_tick - launcher.heat_detection.last_update_cycle) /
              (fp32)configTICK_RATE_HZ;
    launcher.heat_detection.last_update_cycle = now_tick;

    if (launcher.heat_detection.heat > 0.0f)
    {
        launcher.heat_detection.heat -=
            (fp32)Referee.GameRobotStat.shooter_barrel_cooling_value * dt;
        if (launcher.heat_detection.heat < 0.0f)
        {
            launcher.heat_detection.heat = 0.0f;
        }
        if (launcher.heat_detection.heat < Referee.PowerHeatData.shooter_17mm_barrel_heat)
        {
            launcher.heat_detection.heat = Referee.PowerHeatData.shooter_17mm_barrel_heat;
        }
    }

    if (launcher.friction_wheel_mode == Friction_ON &&
        last_friction_wheel_mode == Friction_OFF)
    {
        friction_start_tick = now_tick;
        launcher.heat_detection.state = HEAT_DETECTION_STOP;
    }

    if (launcher.friction_wheel_mode == Friction_OFF)
    {
        last_friction_wheel_mode = Friction_OFF;
        launcher.heat_detection.state = HEAT_DETECTION_STOP;
        return;
    }
    last_friction_wheel_mode = Friction_ON;

    if ((fp32)(now_tick - friction_start_tick) / (fp32)configTICK_RATE_HZ <
        HEAT_FRICTION_START_IGNORE_TIME_S)
    {
        launcher.heat_detection.state = HEAT_DETECTION_STOP;
        return;
    }

    switch (launcher.heat_detection.state) {
        case HEAT_DETECTION_STOP:
            if (ABS(launcher.friction_l.motor_measure->speed_rpm) > 5000 &&
                ABS(launcher.friction_r.motor_measure->speed_rpm) > 5000 &&
                ABS(launcher.friction_l.motor_measure->given_current) <= 2500 &&
                ABS(launcher.friction_r.motor_measure->given_current) <= 2500)
            {
                launcher.heat_detection.state = HEAT_DETECTION_READY;
            }
            break;

        case HEAT_DETECTION_READY:
            if (ABS(launcher.friction_l.motor_measure->speed_rpm) <= 5000 &&
                ABS(launcher.friction_r.motor_measure->speed_rpm) <= 5000)
            {
                launcher.heat_detection.state = HEAT_DETECTION_STOP;
            }
            else if (ABS(launcher.friction_l.motor_measure->given_current) > 2500 &&
                     ABS(launcher.friction_r.motor_measure->given_current) > 2500)
            {
                launcher.heat_detection.state = HEAT_DETECTION_SUSPECT;
                launcher.heat_detection.suspect_start_cycle = now_tick;
            }
            break;

        case HEAT_DETECTION_SUSPECT:
            if (ABS(launcher.friction_l.motor_measure->given_current) <= 2500 &&
                ABS(launcher.friction_r.motor_measure->given_current) <= 2500)
            {
                launcher.heat_detection.state = HEAT_DETECTION_READY;
            }
            else if ((fp32)(now_tick - launcher.heat_detection.suspect_start_cycle) /
                     (fp32)configTICK_RATE_HZ > HEAT_CHECK_TIME_S)
            {
                launcher.heat_detection.state = HEAT_DETECTION_CONFIRM;
            }
            break;

        case HEAT_DETECTION_CONFIRM:
            launcher.heat_detection.heat += 10.0f;
            launcher.heat_detection.state = HEAT_DETECTION_READY;
            break;

        default:
            launcher.heat_detection.state = HEAT_DETECTION_STOP;
            break;
    }
}

/** 热量控制 **/
//todo 这样的控制手段并不是很好，我们可以通过摩擦轮和拨盘的信息去合理推测热量，我在之前有做过模拟，但是需要车来验证,先按旧的方式来，之后有时间可以做一下，这种也挺好的
static void Shoot_Heat_Control(void) {

    // /* 只在比赛进行开启火控 */
    // if (Referee.GameState.game_progress != 4) {
    //     return;
    // }

    //裁判系统不在线，不进行热量控制
    if(detect_list[MODULE_REFEREE].status != DETECT_ONLINE) {
        return;
    }
   
    uint16_t heat_limit = Referee.GameRobotStat.shooter_barrel_heat_limit;
    /* 裁判系统异常时使用默认上限 */
    if (heat_limit == 0) {
        heat_limit = HEAT_MAX;
    }

    fp32 heat_remain = heat_limit - launcher.heat_detection.heat;
    if (heat_remain <= 30.0f) {
        heat_stop = true;
    //热量恢复一段时间再发弹，这个值应该根据操作手习惯而定
    }else if (heat_stop ==1 && heat_remain>=70) {
        heat_stop = false;
    }
}

/** 判断单发是否完成 **/
static bool Shoot_Single_Is_Finish(void)
{
    return ABS(launcher.tigger.tigger_motor_measure->total_ecd -
               launcher.tigger.tigger_target_ecd) < SINGLE_FINISH_ECD_ERR;
}

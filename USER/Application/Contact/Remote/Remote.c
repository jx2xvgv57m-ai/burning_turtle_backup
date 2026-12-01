/*********************************************************************************************************
*                                              包含头文件
*********************************************************************************************************/

#include "Remote.h"
#include <stdbool.h>
#include "bsp_uart.h"
#include "cmsis_os.h"
#include "detect.h"
#include "Module.h"
#include "remote_type.h"
#include "system_task.h"
#include "Algo.h"
#include <leg.h>


/*********************************************************************************************************
*                                              内部函数声明
*****************************************************************************************************/
static bool Remote_Init(void);
static void Remote_choose(void);
static void Remote_update(void);
static void FS_16_Update(void);
/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
bool Remote_init_flag = false;
extern robot_ctrl_t robot_ctrl;
/*********************************************************************************************************
*                                              内部变量
*********************************************************************************************************/
void RemoteTask(void const *argument) {
    (void)argument;
    Remote_init_flag = Remote_Init();
    for (;;) {
        // 这里可以添加遥控处理的逻辑
        Remote_choose();
        Remote_update();
        osDelay(1);
    }
}


static bool Remote_Init() {
    // 初始化遥控器相关的设置
    RemoteInit(MODULE_REMOTE_MAIN, UART_PORT_5, 100000);


    return true;
}


static void Remote_choose() {   
     
}

static void Remote_update() {
    FS_16_Update();
}

/**
 * @brief 更新 FS16 遥控器的状态
 * @note 
 *                    FS-i6 遥控器
 *
 *                         ||
 *                         ||  天线
 *                         ||
 *          SWB                          SWC
 *           /                            /
 *    SWA   /                            /   SWD
 *     /   /                              \   /
 *    /___/________________________________\_/\
 *   /                                         \
 *  /          (VrA)          (VrB)              \
 * |                                             |
 * |        .-----------.   .-----------.         |
 * |        |     ^     |   |     ^     |         |
 * |        |     |     |   |     |     |         |
 * |        | <---O---> |   | <---O---> |         |
 * |        |     |     |   |     |     |         |
 * |        |     v     |   |     v     |         |
 * |        '-----------'   '-----------'         |
 * |           左摇杆          右摇杆             |
 * |                                             |
 * |              .----------------.             |
 * |              |     FLYSKY     |             |
 * |              |      LCD       |             |
 * |              '----------------'             |
 * |                    [POWER]                  |
 *  \___________________________________________/
 *
 * @note 
 * 功能分配：
 *   VrA：调节悬挂高低（暂用）。
 *   VrB：云台下趴开关。
 *   SWA（左外侧）：上 = 失能摩擦轮；下 = 使能摩擦轮。
 *   SWB（左内侧）：上 = 失能拨盘；下 = 使能拨盘。
 *   SWC（右内侧）：上 = 整车失能；中 = 整车使能（底盘跟随云台）下 = 小陀螺。
 *   SWD（右外侧）：上 = 自瞄关闭；下 = 自瞄开启。
 *   左摇杆：上下 = 云台俯仰；左右 =  整车旋转。
 *   右摇杆：上下 = 前进后退；左右 =  左右移动。
 *
 *
 *   键位对应
 *   SWA: switch_left
 *   SWB: switch_extra_left
 *   SWC: switch_extra_right
 *   SWD: switch_right
 *   VRA: L_KNOB_NUMBER 4
 *   VRB: R_KNOB_NUMBER 5
 *   左摇杆：上下 = 3；左右 = 4。
 *   右摇杆：上下 = 2；左右 = 1。
 */
static void FS_16_Update(void) {

    bool remote_offline;

    remote_offline = detect_list[MODULE_REMOTE_MAIN].status != DETECT_ONLINE ||
                     remote_fs16.frame_lost || remote_fs16.failsafe;
    if (remote_offline) {
        /* 未指定的通道和状态位全部清零；拨杆上位枚举值为 1，不是 0。 */
        remote_fs16 = (Remote_Fs16){
            .switch_left = REMOTE_SWITCH_UP,
            .switch_right = REMOTE_SWITCH_UP,
            .switch_extra_left = REMOTE_SWITCH_UP,
            .switch_extra_right = REMOTE_SWITCH_UP
        };
    }

    if (remote_offline) {
        robot_ctrl.shoot_state = SHOOT_OFF;
        robot_ctrl.gimbal_mode = GIMBAL_RELAX;
        robot_ctrl.chassis_mode = CHASSIS_MODE_RELAX;
        robot_ctrl.vx = 0;
        robot_ctrl.vy = 0;
        robot_ctrl.vw = 0;

        return;
    }

    //底盘和云台的部分控制模式
    switch (remote_fs16.switch_extra_right)
    {
    case REMOTE_SWITCH_UP:
        robot_ctrl.shoot_state = SHOOT_OFF;
        robot_ctrl.gimbal_mode = GIMBAL_RELAX;
        robot_ctrl.chassis_mode = CHASSIS_MODE_RELAX;
        robot_ctrl.vx = 0;
        robot_ctrl.vy = 0;
        robot_ctrl.vw = 0;
        return;

    case REMOTE_SWITCH_MIDDLE:
        robot_ctrl.gimbal_mode = GIMBAL_ACTIVE;
        robot_ctrl.chassis_mode = CHASSIS_MODE_FOLLOW_GIMBAL;
        break;

    case REMOTE_SWITCH_DOWN:
        robot_ctrl.gimbal_mode = GIMBAL_ACTIVE;
        robot_ctrl.chassis_mode = CHASSIS_MODE_SWING;
        break;

    default:
        break;
    }

    /**
    * @brief 视觉云台切换
    * @note 由右边拨杆确定视觉开关，下拨进入视觉模式
    */
    if (robot_ctrl.gimbal_mode == GIMBAL_ACTIVE){
        switch (remote_fs16.switch_right)
        {
            case REMOTE_SWITCH_UP:
                robot_ctrl.gimbal_mode = GIMBAL_ACTIVE;
                break;

            case REMOTE_SWITCH_DOWN:
                robot_ctrl.gimbal_mode = GIMBAL_AUTO;
                break;

            default:
                break;
        }
    }

    /**
    * @brief 发射机构的控制部分
    */
        switch (remote_fs16.switch_left){
            case REMOTE_SWITCH_UP:
                robot_ctrl.shoot_state = SHOOT_OFF;
                break;

            case REMOTE_SWITCH_DOWN:
                switch (remote_fs16.switch_extra_left) {
                    case REMOTE_SWITCH_UP:
                        robot_ctrl.shoot_state = SHOOT_IDLE;
                        break;
                    case REMOTE_SWITCH_DOWN:
                        robot_ctrl.shoot_state = SHOOT_CONTINUE;
                        break;
                    default:
                        break;
                }
                break;

            default:
                break;
        }

    /**
    * @brief 底盘速度的控制部分  
    */
        DEAD_ZONE_ZERO(remote_fs16.channel[CHASSIS_VX_CHANNEL], 10);
        DEAD_ZONE_ZERO(remote_fs16.channel[CHASSIS_VY_CHANNEL], 10);
        DEAD_ZONE_ZERO(remote_fs16.channel[CHASSIS_VW_CHANNEL], 10);

        robot_ctrl.vx = remote_fs16.channel[CHASSIS_VX_CHANNEL] * RC_TO_VX;
        robot_ctrl.vy = remote_fs16.channel[CHASSIS_VY_CHANNEL] * RC_TO_VY;
        robot_ctrl.vw = remote_fs16.channel[CHASSIS_VW_CHANNEL] * RC_TO_VW;
    /**
    * @brief 云台的控制部分  
    */
        robot_ctrl.gimbal_up_pitch_set = remote_fs16.channel[PITCH_CHANNEL] * RC_TO_PITCH;

    /**
    * @brief 腿的控制部分  
    */
        robot_ctrl.leg_angle_set = Leg_RF_MIN_POSITION + (remote_fs16.channel[LEG_CHANNEL] + 660) * RC_TO_LEG;

}

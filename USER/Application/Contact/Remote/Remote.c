/*********************************************************************************************************
*                                              包含头文件
*********************************************************************************************************/

#include "Remote.h"
#include <stdbool.h>
#include "bsp_uart.h"
#include "cmsis_os.h"
#include "Module.h"
#include "remote_type.h"
#include "system_task.h"


/*********************************************************************************************************
*                                              内部函数声明
*****************************************************************************************************/
bool Remote_Init(void);
void Remote_choose(void);
void Remote_update(void);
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


bool Remote_Init() {
    // 初始化遥控器相关的设置
    RemoteInit(MODULE_REMOTE_MAIN, UART_PORT_5, 100000);
    

    return true;
}


void Remote_choose() {

}

void Remote_update() {

}

/**
 * @brief 更新 FS16 遥控器的状态
 * @note 
 */
void FS_16_Update(void) {
    //地盘和云台的部分控制模式
    switch (remote_fs16.switch_extra_right)
    {
    case REMOTE_SWITCH_UP:
        robot_ctrl.shoot_state = SHOOT_OFF;
        robot_ctrl.gimbal_mode = GIMBAL_RELAX;
        robot_ctrl.chassis_mode = CHASSIS_MODE_RELAX;
        robot_ctrl.vx = 0;
        robot_ctrl.vy = 0;
        robot_ctrl.wz = 0;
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

    //todo ；补充摇杆
}

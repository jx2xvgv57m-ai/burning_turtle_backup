/*********************************************************************************************************
*                                              包含头文件
*********************************************************************************************************/
#include "system_task.h"
#include "cmsis_os.h"
#include "monitor.h"
#include "Gimbal.h"
#include "Chassis.h"
#include "board_can_contact.h"
#include "board_contact.h"
#include "detect.h"
#include "dji_motor.h"
#include "dm_motor.h"
#include "Launcher.h"
#include "led.h"
#include "LED_Ctrl.h"
#include "Referee.h"
#include "Remote.h"
#include "remote_type.h"
#include "imu_task.h"
#include "imu.h"
#include "mini_pc.h"
/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
robot_ctrl_t robot_ctrl;
MiniPC_SendData mini_pc_send;
/* 调试观察：IMU是否就绪、最近一次USB发送结果、USB已接受的发送次数。 */
volatile IMU_Status mini_pc_imu_status = IMU_STATUS_NOT_READY;
volatile MiniPC_Status mini_pc_tx_status = MINI_PC_STATUS_NOT_READY;
volatile uint32_t mini_pc_tx_count;
/*********************************************************************************************************
*                                              内部变量
*********************************************************************************************************/
osThreadId monitorTaskHandle;
osThreadId GimbalTaskHandle;
osThreadId ChassisTaskHandle;
/*********************************************************************************************************
*                                              内部函数声明
*********************************************************************************************************/
void system_init(void);



void SystemTask(void const *argument) {
    (void)argument;
    //等待控制任务完成初始化
    system_init();
    for (;;) {
        DJIMotorTransmit();  // dji所有电机计算完后，每周期调用一次
        DMMotorTransmit();   // DM所有电机计算完后，每周期调用一次
        DetectCheck();       //设备在线检测

        IMU_Data sample;
        mini_pc_imu_status = IMURead(&sample);
        if (mini_pc_imu_status == IMU_STATUS_OK)
        {
            /* 先取得完整姿态快照，再填充所有姿态字段，最后发送。 */
            mini_pc_send.pitch = sample.pitch;
            mini_pc_send.yaw = sample.yaw;
            mini_pc_send.roll = sample.roll;
            for (unsigned i = 0; i < 4; ++i)
            {
                mini_pc_send.quaternion[i] = sample.quaternion[i];
            }
            mini_pc_tx_status = MiniPCTransmit(&mini_pc_send);
            if (mini_pc_tx_status == MINI_PC_STATUS_OK)
            {
                ++mini_pc_tx_count;
            }
        }
        osDelay(1);
    }
}




void RTOS_Register(void) {

    // 创建IMU任务，如有外置陀螺仪可关闭
    osThreadDef(imuTask, IMUTask, osPriorityAboveNormal, 0, 512);
    osThreadCreate(osThread(imuTask), NULL);

    // 创建系统任务
    osThreadDef(systemTask, SystemTask, osPriorityRealtime, 0, 256);
    osThreadCreate(osThread(systemTask), NULL);

    // 创建板通信任务
    osThreadDef(board_contactTask, BoardContactTask, osPriorityHigh, 0, 256);
    osThreadCreate(osThread(board_contactTask), NULL);

    //创建LED控制任务
    osThreadDef(ledTask, LEDTask, osPriorityLow, 0, 128);
    osThreadCreate(osThread(ledTask), NULL);

     //监测器任务创建
    osThreadDef(monitorTask, MonitorTask, osPriorityBelowNormal, 0, 2048);
    monitorTaskHandle = osThreadCreate(osThread(monitorTask), NULL);

    //云台板任务创建
#ifdef GIMBAL_BOARD
    //云台任务创建
    osThreadDef(gimbalTask, GimbalTask, osPriorityHigh, 0, 512);
    GimbalTaskHandle = osThreadCreate(osThread(gimbalTask), NULL);

    //遥控任务创建
    osThreadDef(remoteTask, RemoteTask, osPriorityBelowNormal, 0, 256);
    osThreadCreate(osThread(remoteTask), NULL);

   //发射机构任务创建
    osThreadDef(launcherTask, LauncherTask, osPriorityBelowNormal, 0, 256);
    osThreadCreate(osThread(launcherTask), NULL);
#endif



#ifdef CHASSIS_BOARD
    //底盘任务创建
    osThreadDef(chassisTask, ChassisTask, osPriorityHigh, 0, 1024);
    ChassisTaskHandle = osThreadCreate(osThread(chassisTask), NULL);
#endif


}


void system_init(void) {

#ifdef GIMBAL_BOARD
    MiniPCInit(MODULE_MINIPC, 100);
    while (!gimbal_init_flag || !BoardContact_init_flag || !launcher_init_flag)
#endif
#ifdef CHASSIS_BOARD
    RefereeRegister(MODULE_REFEREE, UART_PORT_1, 115200);
    while (!chassis_init_flag || !BoardContact_init_flag || !launcher_init_flag)
#endif
    {
        osDelay(5);
    }

    RefereeInit();
    DJIMotorInit();
    DMMotorInit();
    BoardContactInit(100);
    robot_ctrl.gimbal_mode = GIMBAL_RELAX;
    robot_ctrl.chassis_mode = CHASSIS_MODE_RELAX;
    robot_ctrl.vx = 0.0f;
    robot_ctrl.vy = 0.0f;
    robot_ctrl.wz = 0.0f;
}

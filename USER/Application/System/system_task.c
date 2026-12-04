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
#include "LED_Ctrl.h"
#include "Referee.h"
#include "Remote.h"
#include "imu_task.h"
#include "imu.h"
#include "mini_pc.h"
// #include "log_sdk.h"
#include "log_raw_send.h"
#include "leg.h"
/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
robot_ctrl_t robot_ctrl;
robot_info_t robot_info;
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

    osDelay(1000);//等待系统稳定
    for (;;) {
        DJIMotorTransmit();  // dji所有电机计算完后，每周期调用一次
        DMMotorTransmit();   // DM所有电机计算完后，每周期调用一次
        DetectCheck();       //设备在线检测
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

    //腿式机构任务创建
    osThreadDef(legTask, LegTask, osPriorityHigh, 0,1024 );
    osThreadCreate(osThread(legTask), NULL);

    //遥控任务创建
    //todo: 2024/6/10 因为现在只用单板调试，所以先给遥控让底盘也可以接受，方便调试
    osThreadDef(remoteTask, RemoteTask, osPriorityBelowNormal, 0, 256);
    osThreadCreate(osThread(remoteTask), NULL);
#endif

#ifdef CHASSIS_BOARD
    //日志原始数据发送任务
    osThreadDef(logRawTask, LogRawTask, osPriorityLow, 0, 512);
    osThreadCreate(osThread(logRawTask), NULL);
#endif


}


void system_init(void) {

#ifdef GIMBAL_BOARD
    MiniPCInit(MODULE_MINIPC, 100);
    while (!gimbal_init_flag || !BoardContact_init_flag || !launcher_init_flag)
#endif
#ifdef CHASSIS_BOARD
    RefereeRegister(MODULE_REFEREE, UART_PORT_1, 115200);
    while (!chassis_init_flag || !BoardContact_init_flag || !Leg_init_flag)
#endif
    {
        osDelay(5);
    }

    RefereeInit();
    // Log_Init();
    DJIMotorInit();
    DMMotorInit();
    BoardContactInit(100);
    robot_ctrl.gimbal_mode = GIMBAL_RELAX;
    robot_ctrl.chassis_mode = CHASSIS_MODE_RELAX;
    robot_ctrl.vx = 0.0f;
    robot_ctrl.vy = 0.0f;
    robot_ctrl.vw = 0.0f;
}

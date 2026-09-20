//
// Created by 51791 on 2026/9/20.
//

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
#include "led.h"
#include "LED_Ctrl.h"
#include "Remote.h"
#include "remote_ type.h"

osThreadId monitorTaskHandle;
osThreadId GimbalTaskHandle;
osThreadId ChassisTaskHandle;
void RTOS_Register(void) {

    // 创建系统任务
    osThreadDef(systemTask, SystemTask, osPriorityRealtime, 0, 256);
    osThreadCreate(osThread(systemTask), NULL);

    // 创建板通信任务
    osThreadDef(board_contactTask, BoardContactTask, osPriorityHigh, 0, 256);
    osThreadCreate(osThread(board_contactTask), NULL);

    //创建LED控制任务
    osThreadDef(ledTask, LEDTask, osPriorityLow, 0, 128);
    osThreadCreate(osThread(ledTask), NULL);

    //云台板任务创建
#ifdef GIMBAL_BOARD
    //云台任务创建
    osThreadDef(gimbalTask, GimbalTask, osPriorityHigh, 0, 512);
    GimbalTaskHandle = osThreadCreate(osThread(gimbalTask), NULL);

    //监测器任务创建
    osThreadDef(monitorTask, MonitorTask, osPriorityBelowNormal, 0, 2048);
    monitorTaskHandle = osThreadCreate(osThread(monitorTask), NULL);

    //遥控任务创建
    osThreadDef(remoteTask, RemoteTask, osPriorityBelowNormal, 0, 256);
    osThreadCreate(osThread(remoteTask), NULL);
#endif



#ifdef CHASSIS_BOARD
    //底盘任务创建
    osThreadDef(chassisTask, ChassisTask, osPriorityHigh, 0, 1024);
    ChassisTaskHandle = osThreadCreate(osThread(chassisTask), NULL);
#endif


}
void system_init(void) {

#ifdef GIMBAL_BOARD
    while (!gimbal_init_flag && !BoardContact_init_flag)
#endif

#ifdef CHASSIS_BOARD
    while (chassis_init_flag && BoardContact_init_flag)
#endif
    {

        osDelay(5);
    }
    DJIMotorInit();
    DMMotorInit();
    BoardContactInit(100);

}

void SystemTask(void const *argument) {
    (void)argument;
    //等待控制任务完成初始化
    system_init();

    RemoteInit(MODULE_REMOTE_MAIN, UART_PORT_5, 100000);

    for (;;) {
        DJIMotorTransmit();  // 所有电机计算完后，每周期调用一次
        DMMotorTransmit();
        DetectCheck();

        osDelay(1);
    }
}

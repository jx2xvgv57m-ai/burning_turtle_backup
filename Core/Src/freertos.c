/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"
#include "detect.h"
#include "dji_motor.h"
#include "lcd.h"
#include "led.h"
#include "pid.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "board_contact.h"
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"
#include "detect.h"
#include "dji_motor.h"
#include "dm_motor.h"
#include "lcd.h"
#include "lcd_joystick.h"
#include "led.h"
#include "pid.h"
#include "Referee.h"
#include "lv_port.h"
#include "monitor.h"
#include "remote_ type.h"
#include "board_protocol.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
extern BoardContactPacket board_contact_packet;;
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */

/* USER CODE END Variables */
osThreadId defaultTaskHandle;
osThreadId monitorTaskHandle;

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void const * argument);

extern void MX_USB_DEVICE_Init(void);
void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/* GetIdleTaskMemory prototype (linked to static allocation support) */
void vApplicationGetIdleTaskMemory( StaticTask_t **ppxIdleTaskTCBBuffer, StackType_t **ppxIdleTaskStackBuffer, uint32_t *pulIdleTaskStackSize );

/* USER CODE BEGIN GET_IDLE_TASK_MEMORY */
static StaticTask_t xIdleTaskTCBBuffer;
static StackType_t xIdleStack[configMINIMAL_STACK_SIZE];

void vApplicationGetIdleTaskMemory( StaticTask_t **ppxIdleTaskTCBBuffer, StackType_t **ppxIdleTaskStackBuffer, uint32_t *pulIdleTaskStackSize )
{
  *ppxIdleTaskTCBBuffer = &xIdleTaskTCBBuffer;
  *ppxIdleTaskStackBuffer = &xIdleStack[0];
  *pulIdleTaskStackSize = configMINIMAL_STACK_SIZE;
  /* place for user code */
}
/* USER CODE END GET_IDLE_TASK_MEMORY */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* definition and creation of defaultTask */
  osThreadDef(defaultTask, StartDefaultTask, osPriorityNormal, 0, 1024);
  defaultTaskHandle = osThreadCreate(osThread(defaultTask), NULL);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
#ifdef CHASSIS_BOARD
  /* 监测器任务：LCD + 摇杆 + LVGL 全部收拢到此任务，不占用电控循环（优先级低于 defaultTask）。 */
  osThreadDef(monitorTask, MonitorTask, osPriorityBelowNormal, 0, 2048);
  monitorTaskHandle = osThreadCreate(osThread(monitorTask), NULL);
#endif

  /* USER CODE END RTOS_THREADS */

}

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used·
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void const * argument)
{
  /* init code for USB_DEVICE */
  MX_USB_DEVICE_Init();
  osDelay(1000);
  DJIMotorRegister(MODULE_MOTOR_6020_TEST,CAN_BUS_2,DJI_GM6020,2);
  DJIMotorRegister(MODULE_MOTOR_2006_TEST,CAN_BUS_2,DJI_M2006,1);

  DM_MotorLimit limit = {
    .pos_min  = -12.5f,
    .pos_max  =  12.5f,
    .vel_min  = -30.0f,
    .vel_max  =  30.0f,
    .torq_min = -10.0f,
    .torq_max =  10.0f
};
  DMMotorRegister(MODULE_MOTOR_4310_TEST,CAN_BUS_2,DM_MIT,0x01,0x21,limit);
  RemoteInit(MODULE_REMOTE_MAIN, UART_PORT_5, 100000);
  PID motor;
  PID motor2;
  DJIMotorInit();
  DMMotorInit();
  PIDInit(&motor, 5.0f, 0.1f, 0.0f, 10000.0f, -10000.0f);
  PIDInit(&motor2, 5.0f, 0.1f, 0.0f, 10000.0f, -10000.0f);

  DetectRegister(MODULE_MOTOR_6020_TEST, 100);
  DetectRegister(MODULE_MOTOR_4310_TEST, 100);
  DetectRegister(MODULE_MOTOR_2006_TEST, 100);



  board_contact_packet = (BoardContactPacket){
    .bus = CAN_BUS_3,
    .id = 0x100,
    .sender = SENDER_CHASSIS,
    .data =  &remote_fs16.channel[0],
    .length = sizeof(remote_fs16.channel[0])
  };

  BoardContactRegister(&board_contact_packet);

  BoardContactInit(100);
  float rpm_set = 100;
  float rpm_set2 = 6000;

  DMMotorSendCommand(MODULE_MOTOR_4310_TEST, DM_ENABLE);
  /* USER CODE BEGIN StartDefaultTask */
  /* Infinite loop */
  for(;;)
  {
    BoardContactTransmit(&board_contact_packet);
    dji_motor_output[MODULE_MOTOR_6020_TEST] =  PIDCalculate(&motor, dji_motor_measure[MODULE_MOTOR_6020_TEST].speed_rpm, rpm_set);
    dji_motor_output[MODULE_MOTOR_2006_TEST] =  PIDCalculate(&motor2, dji_motor_measure[MODULE_MOTOR_2006_TEST].speed_rpm, rpm_set2);
#ifdef CHASSIS_BOARD
    LEDSetBlink(0, 0, 255, 1,2000); // 每 2 秒闪 1 次
#elif defined(GIMBAL_BOARD)
    LEDSetBlink(0, 255, 0, 1,2000);
#endif

    dm_motor_output[MODULE_MOTOR_4310_TEST] = (DM_MotorOutput){
      .position = 13.0f,  // 目标位置，rad
      .velocity = 10.0f,  // 目标速度，rad/s
      .kp       = 30.0f,  // 位置刚度，范围 0～500
      .kd       = 0.1f,  // 速度阻尼，范围 0～5
      .torque   = 0.0f   // 前馈转矩，N·m
  };

    DJIMotorTransmit();  // 所有电机计算完后，每周期调用一次
    DMMotorTransmit();
    DetectCheck();
    /* 设备在线状态接入监测器界面（与 module_device_meta 同下标） */
    for (uint32_t i = 0U; i < (uint32_t)MODULE_COUNT; ++i)
    {
        Monitor_SetDeviceOnline((ModuleIndex)i, (uint8_t)detect_list[i].status);
    }
    LEDUpdate();

    osDelay(1);
  }
  /* USER CODE END StartDefaultTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */

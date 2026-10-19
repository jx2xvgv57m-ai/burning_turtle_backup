/**
 * @file monitor.c
 * @brief 监测器生命周期：独立 FreeRTOS 任务、初始化与数据接口。
 *
 * 设计约定：
 *  - LCD/摇杆/LVGL 全部收拢到 monitor 任务，避免与电控循环抢用；
 *  - UI 只通过 Monitor_Get* 读取状态，状态由 Monitor_Set*（可跨任务）写入；
 *  - 设备显示名表 module_device_meta 定义于此（与 Module.h/detect_list 同下标）。
 */
#include "monitor.h"
#include "monitor_ui.h"
#include "lvgl.h"
#include "lv_port.h"
#include "lcd.h"
#include "lcd_joystick.h"
#include "cmsis_os.h"
#include "detect.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/** @brief monitor 任务周期（ms）。摇杆去抖 20ms，10ms 采样键值、按需重绘足够。 */
#define MONITOR_TASK_PERIOD_MS 10U

/* —— 内部状态（setter 可能来自其他任务，用 volatile）—— */
static volatile Monitor_EnableState s_enable_state = MONITOR_ENABLE_DISABLED;
static volatile uint8_t s_device_online[MODULE_COUNT];

/* —— 信息栏日志环形缓冲（生产者 = 任意任务，消费者 = monitor 任务）——
 * 容量 12 条、每条最长 63 字节；写满后覆盖最旧。  */
#define MONITOR_LOG_RING 12U
#define MONITOR_LOG_LEN  64U
static volatile char   s_log_ring[MONITOR_LOG_RING][MONITOR_LOG_LEN];
static volatile uint32_t s_log_head = 0U;   /* 下一个写入槽（由生产者递增） */
static uint32_t        s_log_rendered = 0U; /* 已刷到 UI 的槽（仅 monitor 任务访问） */

/* —— Module.h 的设备显示名表（UTF-8，与 detect_list 同下标）—— */
const Module_DeviceMeta module_device_meta[MODULE_COUNT] =
{
    [MODULE_MOTOR_6020_TEST] = { MODULE_MOTOR_6020_TEST, 0U, "电机6020" },
    [MODULE_MOTOR_4310_TEST] = { MODULE_MOTOR_4310_TEST, 0U, "电机4310" },
    [MODULE_MOTOR_3508_TEST] = { MODULE_MOTOR_3508_TEST, 0U, "电机3508" },
    [MODULE_MOTOR_2006_TEST] = { MODULE_MOTOR_2006_TEST, 0U, "电机2006" },
    [MODULE_TIGGER_MOTOR_2006] = { MODULE_TIGGER_MOTOR_2006, 0U, "Trigger 2006" },
    [MODULE_MOTOR_4340_TEST] = { MODULE_MOTOR_4340_TEST, 0U, "leg_4340" },
    [MODULE_REMOTE_MAIN]     = { MODULE_REMOTE_MAIN,     0U, "遥控器"   },
    [MODULE_IMU_MAIN]        = { MODULE_IMU_MAIN,        0U, "IMU"      },
#ifdef GIMBAL_BOARD
    [MODULE_BOARD_CHASSIS]   = { MODULE_BOARD_CHASSIS,   0U, "下板"     },
#endif
#ifdef CHASSIS_BOARD
    [MODULE_BOARD_GIMBAL]    = { MODULE_BOARD_GIMBAL,    0U, "上板"     },
    [MODULE_MOTOR_4340_TEST]   = { MODULE_MOTOR_4340_TEST,   0U, "DM4340"     },
#endif
};


void MonitorInit(void)
{
    LCD_Init();
    LCDJoystickInit();
    LvglInit();          /* lv_init + tick + 显示 + 输入 */
    MonitorUiBuild();    /* 构建桌面 + 监测页 */
    LvglHandler();       /* 立即刷出首屏，避免把整屏刷新拖进首次循环 */
}

/** @brief 把环形缓冲里的新日志刷到信息栏（必须在 monitor 任务/LVGL 上下文调用）。 */
static void Monitor_FlushLogUi(void)
{
    while (s_log_rendered != (uint32_t)s_log_head)
    {
        MonitorUi_AddLog((const char *)s_log_ring[s_log_rendered]);
        s_log_rendered = (s_log_rendered + 1U) % MONITOR_LOG_RING;
    }
}

void MonitorTask(void const *argument)
{
    (void)argument;
    MonitorInit();
    for (;;)
    {
        LCDJoystickUpdate();
        Monitor_FlushLogUi();
        MonitorUiTick();
        LvglHandler();

        for (uint32_t i = 0U; i < (uint32_t)MODULE_COUNT; ++i)
        {
            Monitor_SetDeviceOnline((ModuleIndex)i, (uint8_t)detect_list[i].status);
        }

        osDelay(MONITOR_TASK_PERIOD_MS);

    }
}

void Monitor_SetEnableState(Monitor_EnableState state)
{
    s_enable_state = state;
}

Monitor_EnableState Monitor_GetEnableState(void)
{
    return (Monitor_EnableState)s_enable_state;
}

void Monitor_SetDeviceOnline(ModuleIndex index, uint8_t online)
{
    if ((uint32_t)index >= MODULE_COUNT) return;
    s_device_online[index] = online ? 1U : 0U;
}

uint8_t Monitor_GetDeviceOnline(ModuleIndex index)
{
    if ((uint32_t)index >= MODULE_COUNT) return 0U;
    return s_device_online[index];
}

void Monitor_Log(const char *fmt, ...)
{
    va_list ap;
    uint32_t slot = s_log_head;

    va_start(ap, fmt);
    vsnprintf((char *)s_log_ring[slot], MONITOR_LOG_LEN, fmt, ap);
    va_end(ap);
    s_log_ring[slot][MONITOR_LOG_LEN - 1U] = '\0';   /* 保证截断 */

    s_log_head = (slot + 1U) % MONITOR_LOG_RING;
}

/**
 * @file monitor.c
 * @brief 监测器生命周期：独立 FreeRTOS 任务、初始化、数据接口与演示。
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

/** @brief monitor 任务周期（ms）。摇杆去抖 20ms，10ms 采样键值、按需重绘足够。 */
#define MONITOR_TASK_PERIOD_MS 10U

/** @brief 上电自检演示：置 1 时任务自动翻转状态以便观察 UI；接入真实数据后置 0。 */
#define MONITOR_DEMO 0U

/* —— 内部状态（setter 可能来自其他任务，用 volatile）—— */
static volatile Monitor_EnableState s_enable_state = MONITOR_ENABLE_DISABLED;
static volatile uint8_t s_device_online[MODULE_COUNT];

/* —— Module.h 的设备显示名表（UTF-8，与 detect_list 同下标）—— */
const Module_DeviceMeta module_device_meta[MODULE_COUNT] =
{
    [MODULE_MOTOR_6020_TEST] = { MODULE_MOTOR_6020_TEST, 0U, "电机6020" },
    [MODULE_MOTOR_4310_TEST] = { MODULE_MOTOR_4310_TEST, 0U, "电机4310" },
    [MODULE_MOTOR_3508_TEST] = { MODULE_MOTOR_3508_TEST, 0U, "电机3508" },
    [MODULE_MOTOR_2006_TEST] = { MODULE_MOTOR_2006_TEST, 0U, "电机2006" },
    [MODULE_REMOTE_MAIN]     = { MODULE_REMOTE_MAIN,     0U, "遥控器"   },
};

void MonitorInit(void)
{
    LCD_Init();
    LCDJoystickInit();
    LvglInit();          /* lv_init + tick + 显示 + 输入 */
    MonitorUiBuild();    /* 构建桌面 + 监测页 */
    LvglHandler();       /* 立即刷出首屏，避免把整屏刷新拖进首次循环 */
}

#if MONITOR_DEMO
/** @brief 演示：每 1s 翻转一次使能与设备在线状态，供上电观察 UI。 */
static void MonitorDemoTick(void)
{
    static uint32_t last = 0U;
    uint32_t now = HAL_GetTick();
    if ((uint32_t)(now - last) < 1000U) return;
    last = now;

    static uint8_t phase = 0U;
    phase = (uint8_t)(phase + 1U);

    s_enable_state = (phase & 1U) ? MONITOR_ENABLE_ENABLED : MONITOR_ENABLE_DISABLED;
    for (uint32_t i = 0U; i < MODULE_COUNT; ++i)
    {
        s_device_online[i] = (((uint8_t)i + phase) % 3U == 0U) ? 1U : 0U;
    }
}
#endif

void MonitorTask(void const *argument)
{
    (void)argument;
    MonitorInit();
    for (;;)
    {
#if MONITOR_DEMO
        MonitorDemoTick();
#endif
        LCDJoystickUpdate();
        MonitorUiTick();
        LvglHandler();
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
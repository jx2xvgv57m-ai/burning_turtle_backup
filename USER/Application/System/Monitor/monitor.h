/**
 * @file monitor.h
 * @brief RoboMaster 步兵监测器（LVGL）公共接口。
 *
 * v1.0：独立 FreeRTOS monitor 任务 + 中文界面 + 桌面(使能占位) + 设备在线监测页。
 * 数据接口与 Detect/使能逻辑解耦：由上层任务通过 setter 写入，UI 周期读取刷新。
 * 已接入 Detect：默认任务在 DetectCheck() 之后循环调用
 *     Monitor_SetDeviceOnline(i, detect_list[i].status);
 */
#ifndef MONITOR_H
#define MONITOR_H

#include "Module.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 车辆/电控使能状态（桌面占位字段）。 */
typedef enum
{
    MONITOR_ENABLE_DISABLED = 0, /**< 失能 */
    MONITOR_ENABLE_ENABLED  = 1, /**< 使能 */
    MONITOR_ENABLE_AUTO     = 2  /**< auto（占位） */
} Monitor_EnableState;

/** @brief 在 monitor 任务内调用一次：初始化 LCD、摇杆、LVGL 并构建界面。 */
void MonitorInit(void);

/** @brief monitor FreeRTOS 任务体（在 MX_FREERTOS_Init 中创建，别在默认任务里跑）。 */
void MonitorTask(void const *argument);

/** @brief 当前板型的设备列表长度，由 Module.h 的分组计数决定，包含共用设备。 */
extern const uint32_t module_count;

/** @brief 列表序号转为全局设备编号；越界返回 MODULE_COUNT。 */
ModuleIndex Monitor_GetDeviceIndex(uint32_t list_index);

/* —— 供上层写入的接口 —— */

/** @brief 设置桌面显示的车辆使能状态。 */
void Monitor_SetEnableState(Monitor_EnableState state);

/** @brief 获取当前使能状态。 */
Monitor_EnableState Monitor_GetEnableState(void);

/** @brief 设置设备在线状态；越界忽略。
 *  @param online 1 = 在线，0 = 离线。
 */
void Monitor_SetDeviceOnline(ModuleIndex index, uint8_t online);

/** @brief 获取设备当前在线状态；越界返回 0（离线）。 */
uint8_t Monitor_GetDeviceOnline(ModuleIndex index);

/** @brief 写一条日志到桌面“信息栏”（printf 风格，可在任意任务调用）。
 *  @note 消息先进环形缓冲，由 monitor 任务统一刷到 UI（LVGL 上下文安全）。
 *        超长自动截断；缓冲满时丢弃最旧消息。
 */
void Monitor_Log(const char *fmt, ...);

#ifdef __cplusplus
}
#endif
#endif /* MONITOR_H */

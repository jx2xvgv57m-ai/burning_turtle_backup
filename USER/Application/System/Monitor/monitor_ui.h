/**
 * @file monitor_ui.h
 * @brief 监测器界面构建与周期刷新（内部接口，仅 monitor.c 调用）。
 */
#ifndef MONITOR_UI_H
#define MONITOR_UI_H

/** @brief 构建桌面与设备监测页（在 LVGL 初始化后调用一次）。 */
void MonitorUiBuild(void);

/** @brief 周期调用：对比缓存，仅在有变化时刷新对应控件。 */
void MonitorUiTick(void);

/** @brief 向桌面信息栏追加一行日志（仅 monitor 任务/LVGL 上下文调用）。
 *  @param text 单行文本（UTF-8）；内部拷贝，可传栈上临时串。
 */

void MonitorUi_AddLog(const char *text);

#endif /* MONITOR_UI_H */
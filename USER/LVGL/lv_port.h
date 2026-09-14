/** @brief LVGL 顶层入口：初始化与周期处理。 */
#ifndef LV_PORT_H
#define LV_PORT_H

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 初始化 LVGL（lv_init/tick/显示/输入），实际界面由 Monitor 构建。
 *  @note 必须在 MX_GPIO_Init/MX_SPI1_Init、LCD_Init()、LCDJoystickInit() 之后调用。
 */
void LvglInit(void);

/** @brief 周期调用 lv_timer_handler()，建议在显示任务循环中每 1~5ms 调一次。 */
void LvglHandler(void);

#ifdef __cplusplus
}
#endif

#endif /* LV_PORT_H */

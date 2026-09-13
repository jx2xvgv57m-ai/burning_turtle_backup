/** @file lv_port.c
 * @brief LVGL v9 顶层：初始化（仅 lv_init/tick/显示/输入）与周期处理。
 * 实际界面由 USER/Module/Monitor 负责构建。
 */
#include "lv_port.h"
#include "lvgl.h"
#include "lv_port_disp.h"
#include "lv_port_indev.h"
#include "main.h"

/* LVGL 时间基准：直接复用 HAL 1ms tick。 */
static uint32_t lvgl_tick_get(void)
{
    return HAL_GetTick();
}

void LvglInit(void)
{
    lv_init();
    lv_tick_set_cb(lvgl_tick_get);

    lv_port_disp_init();
    lv_port_indev_init();
}

void LvglHandler(void)
{
    lv_timer_handler();
}
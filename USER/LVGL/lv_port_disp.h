/** @brief LVGL 显示驱动：复用厂家 lcd.c 的 ST7789(280x240 SPI1)。 */
#ifndef LV_PORT_DISP_H
#define LV_PORT_DISP_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 创建 LVGL 显示对象并注册 flush 回调。调用前须已完成 LCD_Init()。 */
void lv_port_disp_init(void);

#ifdef __cplusplus
}
#endif

#endif /* LV_PORT_DISP_H */

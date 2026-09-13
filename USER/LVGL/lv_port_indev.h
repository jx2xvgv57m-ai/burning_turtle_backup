/** @brief LVGL 输入驱动：五向摇杆（lcd_joystick）映射为按键导航。 */
#ifndef LV_PORT_INDEV_H
#define LV_PORT_INDEV_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 创建按键输入设备与焦点组。调用前须已 LCDJoystickInit()。 */
void lv_port_indev_init(void);

/** @brief 返回 UI 焦点组，供后续把菜单对象加入组内导航。 */
lv_group_t *lv_port_indev_get_group(void);

#ifdef __cplusplus
}
#endif

#endif /* LV_PORT_INDEV_H */

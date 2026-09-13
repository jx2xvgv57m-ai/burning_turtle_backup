/** @file lv_port_indev.c
 * @brief LVGL v9 输入移植：把五向摇杆映射为 LVGL 按键（上下左右/确认）。
 *
 * 摇杆的 LCDJoystickUpdate() 已在电机任务循环里周期性调用，
 * 这里只读取其去抖后的持续状态，不重复采样 ADC。
 */
#include "lv_port_indev.h"
#include "lcd_joystick.h"

static lv_group_t *ui_group = NULL;

static void keypad_read(lv_indev_t *indev, lv_indev_data_t *data);

void lv_port_indev_init(void)
{
    ui_group = lv_group_create();

    lv_indev_t *indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(indev, keypad_read);
    lv_indev_set_group(indev, ui_group);
}

lv_group_t *lv_port_indev_get_group(void)
{
    return ui_group;
}

static void keypad_read(lv_indev_t *indev, lv_indev_data_t *data)
{
    static uint32_t last_key = 0;
    uint32_t act_key = 0;

    LCD_JoystickState js = LCDJoystickGetState();
    if (js.valid != 0U)
    {
        switch (js.key)
        {
            case LCD_JOYSTICK_UP:     act_key = LV_KEY_UP;     break;
            case LCD_JOYSTICK_DOWN:   act_key = LV_KEY_DOWN;   break;
            case LCD_JOYSTICK_LEFT:   act_key = LV_KEY_LEFT;   break;
            case LCD_JOYSTICK_RIGHT:  act_key = LV_KEY_RIGHT;  break;
            case LCD_JOYSTICK_CENTER: act_key = LV_KEY_ENTER;  break;
            default:                  act_key = 0;             break;
        }
    }

    if (act_key != 0U)
    {
        data->state = LV_INDEV_STATE_PRESSED;
        last_key = act_key;
    }
    else
    {
        data->state = LV_INDEV_STATE_RELEASED;
    }
    data->key = last_key;

    (void)indev;
}

/** @brief DM LCD 电阻分压摇杆识别，保持厂家显示驱动独立。 */
#include "lcd_joystick.h"
#include "main.h"

static LCD_JoystickState Joystick_state = { .status = ADC_STATUS_NOT_STARTED };
static LCD_JoystickKey candidate;
static uint32_t candidate_since;
static uint32_t last_update;
static uint8_t tracking;

/* 标称 0/0.66/1.32/1.98/2.64/3.3V，使用相邻档位中点。
 * ADC 为 16 位；不支持同时拨动多个方向，阈值可按实际模块测量调整。
 */
static LCD_JoystickKey LCDJoystickDecode(uint16_t raw)
{
    if (raw < 6554U) return LCD_JOYSTICK_CENTER;
    if (raw < 19661U) return LCD_JOYSTICK_LEFT;
    if (raw < 32768U) return LCD_JOYSTICK_RIGHT;
    if (raw < 45875U) return LCD_JOYSTICK_UP;
    if (raw < 58982U) return LCD_JOYSTICK_DOWN;
    return LCD_JOYSTICK_NONE;
}

ADC_Status LCDJoystickInit(void)
{
    ADC_Status status = ADCInit();
    Joystick_state = (LCD_JoystickState){ .status = status };
    tracking = 0U;
    return status;
}

ADC_Status LCDJoystickUpdate(void)
{
    ADC_Sample sample;
    uint32_t now = HAL_GetTick();
    LCD_JoystickKey decoded;
    Joystick_state.pressed = LCD_JOYSTICK_NONE;
    Joystick_state.released = LCD_JOYSTICK_NONE;
    Joystick_state.status = ADCRead(ADC_INPUT_LCD_KEY, &sample);
    if (Joystick_state.status != ADC_STATUS_OK)
    {
        Joystick_state.valid = 0U;
        Joystick_state.key = LCD_JOYSTICK_NONE;
        tracking = 0U;
        return Joystick_state.status;
    }
    Joystick_state.raw = sample.raw;
    decoded = LCDJoystickDecode(sample.raw);
    if (!tracking || (uint32_t)(now - last_update) > 50U || decoded != candidate)
    {
        candidate = decoded;
        candidate_since = now;
        tracking = 1U;
    }
    last_update = now;
    if ((uint32_t)(now - candidate_since) >= 20U)
    {
        if (candidate != Joystick_state.key)
        {
            Joystick_state.released = Joystick_state.key;
            Joystick_state.key = candidate;
            Joystick_state.pressed = candidate;
        }
        Joystick_state.valid = 1U;
    }
    return Joystick_state.status;
}

LCD_JoystickState LCDJoystickGetState(void)
{
    return Joystick_state;
}

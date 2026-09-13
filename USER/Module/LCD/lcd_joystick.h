/** @brief LCD 五向摇杆：ADC 分压识别与 20ms 去抖。 */
#ifndef LCD_JOYSTICK_H
#define LCD_JOYSTICK_H
#include "bsp_adc.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    LCD_JOYSTICK_NONE = 0,
    LCD_JOYSTICK_CENTER,
    LCD_JOYSTICK_LEFT,
    LCD_JOYSTICK_RIGHT,
    LCD_JOYSTICK_UP,
    LCD_JOYSTICK_DOWN
} LCD_JoystickKey;

typedef struct
{
    uint16_t raw;
    uint8_t valid;                /**< 0 时不要使用 key，检查 status。 */
    ADC_Status status;
    LCD_JoystickKey key;          /**< 去抖后的持续状态。 */
    LCD_JoystickKey pressed;      /**< 本次 Update 新按下的键，无事件为 NONE。 */
    LCD_JoystickKey released;     /**< 本次 Update 释放的键，无事件为 NONE。 */
} LCD_JoystickState;

/** @brief 启动 ADC 并重置摇杆状态，不初始化屏幕。 */
ADC_Status LCDJoystickInit(void);
/** @brief 非阻塞更新，建议每 1~5ms 调用一次，不要与整屏阻塞刷新共用控制循环。
 * @note 事件仅保留到下一次 Update；失败使状态无效并重置去抖，不产生释放事件。
 *       调用间隔超过 50ms 重新开始去抖。与 GetState 在同一任务使用。
 */
ADC_Status LCDJoystickUpdate(void);
/** @brief 返回最近一次 Update 的状态副本；读取不消费事件。 */
LCD_JoystickState LCDJoystickGetState(void);
#ifdef __cplusplus
}
#endif
#endif

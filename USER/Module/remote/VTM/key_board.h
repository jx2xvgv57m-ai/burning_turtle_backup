#ifndef BURNING_TURTLE_VTM_KEY_BOARD_H
#define BURNING_TURTLE_VTM_KEY_BOARD_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    KEY_RELAX = 0,
    KEY_DOWN,  /**< 按下且尚未达到长按阈值。 */
    KEY_CLICK, /**< 短按松开，本次有效帧产生单击。 */
    KEY_PRESS  /**< 持续长按，直到松开。 */
} Key_Status;

typedef struct
{
    Key_Status status;
    Key_Status last_status;
    uint32_t press_cnt; /**< 连续按下的有效帧数，松开清零，达到UINT32_MAX后保持。 */
    uint8_t click_flag; /**< 短按松开置1，使用后由任务清零；连续未处理的单击合并为一次。 */
    uint32_t click_cnt; /**< 最近一次短按松开的毫秒时间戳。 */
} Key;

typedef struct
{
    Key W, S, A, D, SHIFT, CTRL, Q, E, R, F, G, Z, X, C, V, B;
    Key Mouse_l, Mouse_r, Mouse_m;
    Key Pause, Fn_left, Fn_right, Trigger;
} Vtm_KeyBoard;

typedef struct
{
    uint32_t keyboard_ms;
    uint32_t mouse_ms;
    uint32_t button_ms;
} Vtm_KeyTiming;

extern volatile Vtm_KeyBoard remote_vtm_keys;

/* mouse_buttons: bit0左/bit1右/bit2中；buttons: bit0暂停/bit1左功能/bit2右功能/bit3扳机。 */
void VtmKeysUpdate(uint16_t keyboard, uint8_t mouse_buttons,
                   uint8_t buttons, uint32_t now_ms, const Vtm_KeyTiming *timing);
/* 取消当前按压和待处理单击，不制造单击事件。操作与UART接收串行，任务调用需短临界区。 */
void VtmKeysReset(void);

#endif

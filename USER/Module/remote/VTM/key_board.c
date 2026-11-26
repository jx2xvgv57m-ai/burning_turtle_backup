#include "key_board.h"

#include <stddef.h>

volatile Vtm_KeyBoard remote_vtm_keys;
static uint32_t press_tick[23];

static void KeyUpdate(volatile Key *key, uint32_t *start_ms, bool held,
                      uint32_t now_ms, uint32_t long_press_ms)
{
    bool was_held = key->status == KEY_DOWN || key->status == KEY_PRESS;
    key->last_status = key->status;
    if (held)
    {
        if (!was_held) *start_ms = now_ms;
        if (key->press_cnt != UINT32_MAX) ++key->press_cnt;
        key->status = now_ms - *start_ms >= long_press_ms ? KEY_PRESS : KEY_DOWN;
    }
    else if (was_held && now_ms - *start_ms < long_press_ms)
    {
        key->status = KEY_CLICK;
        key->click_flag = 1;
        key->click_cnt = now_ms;
    }
    else key->status = KEY_RELAX;
    if (!held) key->press_cnt = 0;
}

/* 显式列出指针，不把结构体成员当成数组遍历。 */
#define VTM_KEY_POINTERS(keys) \
    &(keys)->W, &(keys)->S, &(keys)->A, &(keys)->D, &(keys)->SHIFT, &(keys)->CTRL, \
    &(keys)->Q, &(keys)->E, &(keys)->R, &(keys)->F, &(keys)->G, &(keys)->Z, \
    &(keys)->X, &(keys)->C, &(keys)->V, &(keys)->B, \
    &(keys)->Mouse_l, &(keys)->Mouse_r, &(keys)->Mouse_m, \
    &(keys)->Pause, &(keys)->Fn_left, &(keys)->Fn_right, &(keys)->Trigger

void VtmKeysUpdate(uint16_t keyboard, uint8_t mouse_buttons,
                   uint8_t buttons, uint32_t now_ms, const Vtm_KeyTiming *timing)
{
    if (timing == NULL) return;
    volatile Key *list[] = {VTM_KEY_POINTERS(&remote_vtm_keys)};
    for (uint8_t index = 0; index < 16U; ++index)
        KeyUpdate(list[index], &press_tick[index], (keyboard & (1U << index)) != 0U, now_ms, timing->keyboard_ms);
    for (uint8_t index = 0; index < 3U; ++index)
        KeyUpdate(list[16U + index], &press_tick[16U + index], (mouse_buttons & (1U << index)) != 0U, now_ms, timing->mouse_ms);
    for (uint8_t index = 0; index < 4U; ++index)
        KeyUpdate(list[19U + index], &press_tick[19U + index], (buttons & (1U << index)) != 0U, now_ms, timing->button_ms);
}

void VtmKeysReset(void)
{
    volatile Key *list[] = {VTM_KEY_POINTERS(&remote_vtm_keys)};
    for (uint8_t index = 0; index < sizeof(list) / sizeof(list[0]); ++index)
    {
        list[index]->status = KEY_RELAX;
        list[index]->last_status = KEY_RELAX;
        list[index]->press_cnt = 0;
        list[index]->click_flag = 0;
        list[index]->click_cnt = 0;
        press_tick[index] = 0;
    }
}

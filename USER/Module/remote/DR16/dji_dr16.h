#ifndef BURNING_TURTLE_DJI_DR16_H
#define BURNING_TURTLE_DJI_DR16_H

#include <stdbool.h>
#include <stdint.h>
#include "../remote_common.h"
#include "../remote_config.h"

#define REMOTE_DJI_DR16_FRAME_LENGTH 18U
#define REMOTE_DJI_DR16_CHANNEL_CENTER 1024

typedef struct
{
    int16_t channel[5];
    Remote_Switch switch_left;
    Remote_Switch switch_right;
    int16_t mouse_x;
    int16_t mouse_y;
    int16_t mouse_z;
    uint8_t mouse_left;
    uint8_t mouse_right;
    uint16_t keyboard;
} Remote_DjiDr16;

extern volatile Remote_DjiDr16 remote_dji_dr16;

#endif

#ifndef BURNING_TURTLE_FS_16_H
#define BURNING_TURTLE_FS_16_H

#include <stdbool.h>
#include <stdint.h>
#include "../remote_common.h"
#include "../remote_config.h"

#define REMOTE_FS16_FRAME_LENGTH 25U

typedef struct
{
    int16_t channel[6];
    Remote_Switch switch_left;
    Remote_Switch switch_right;
    Remote_Switch switch_extra_left;
    Remote_Switch switch_extra_right;
} Remote_Fs16;

extern volatile Remote_Fs16 remote_fs16;

#endif

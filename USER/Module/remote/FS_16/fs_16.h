#ifndef BURNING_TURTLE_FS_16_H
#define BURNING_TURTLE_FS_16_H

#include <stdbool.h>
#include <stdint.h>
#include "../remote_common.h"
 

#define REMOTE_FS16_FRAME_LENGTH 25U

typedef struct Remote_Fs16
{
    int16_t channel[6];
    Remote_Switch switch_left;
    Remote_Switch switch_right;
    Remote_Switch switch_extra_left;
    Remote_Switch switch_extra_right;
    bool frame_lost; /**< SBUS bit2：无线链路丢帧；有效控制帧恢复后清除。 */
    bool failsafe;   /**< SBUS bit3：接收机进入失控保护；有效控制帧恢复后清除。 */
} Remote_Fs16;


extern volatile Remote_Fs16 remote_fs16;

#define L_KNOB_NUMBER 4 //����ť��ͨ����
#define R_KNOB_NUMBER 5 //����ť��ͨ����
#endif

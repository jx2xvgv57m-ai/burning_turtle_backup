//
// Created by 51791 on 2026/9/20.
//

#ifndef BURNING_TURTLE_GIMBAL_H
#define BURNING_TURTLE_GIMBAL_H
#include <stdbool.h>
#define REMOTE_CHANNEL_MAX 660

#define DM_4340_TEST_MAX_POSITION -0.11f
#define DM_4340_TEST_MIN_POSITION  0.37f
#define DM_4340_TEST_MID_POSITION ((DM_4340_TEST_MAX_POSITION + DM_4340_TEST_MIN_POSITION) / 2.0f)


extern bool gimbal_init_flag;

void GimbalTask(void const *argument);





#endif //BURNING_TURTLE_GIMBAL_H

#ifndef BURNING_TURTLE_IMU_TASK_H
#define BURNING_TURTLE_IMU_TASK_H

#include <stdbool.h>
#include "imu.h"

extern volatile bool IMU_init_flag;
extern volatile IMU_Status imu_init_status;
extern volatile IMU_Status imu_update_status;
void IMUTask(void const *argument);

#endif

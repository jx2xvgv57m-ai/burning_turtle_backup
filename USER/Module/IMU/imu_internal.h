/** @brief IMU 模块内部接口，业务任务只包含 imu.h。 */
#ifndef BURNING_TURTLE_IMU_INTERNAL_H
#define BURNING_TURTLE_IMU_INTERNAL_H

#include "imu.h"

IMU_Status BMI088Init(ModuleIndex index, SPI_Bus bus);
/** @brief 填充本次采样；gyro 尚未扣零偏，失败时不修改输出。 */
IMU_Status BMI088Read(IMU_Data *sample);

IMU_Status IMUCalibrationLoad(float gyro_bias[3], float *temperature);
IMU_Status IMUCalibrationSave(const float gyro_bias[3], float temperature);

#endif

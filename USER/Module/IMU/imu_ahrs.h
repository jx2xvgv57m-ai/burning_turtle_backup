/** @brief IMU 模块内部的六轴 Mahony 姿态融合。 */
#ifndef BURNING_TURTLE_IMU_AHRS_H
#define BURNING_TURTLE_IMU_AHRS_H

#define AHRS_GRAVITY 9.80665f

typedef struct
{
    float quaternion[4]; /**< w/x/y/z，机体坐标到参考坐标的旋转。 */
    float integral[3];   /**< 角速度反馈积分，rad/s。 */
    float kp, ki;
} AHRS;

/** @brief 用非零静止加速度初始化倾角，yaw=0，并清除积分。 */
void AHRSInit(AHRS *ahrs, const float accel[3], float kp, float ki);

/** @brief 用去零偏角速度 rad/s、含重力加速度 m/s^2 和实际秒间隔更新四元数。
 * @pre 输入数组和对象有效，数值有限，0 < dt <= 0.05，kp/ki 非负。
 * @note 加速度模长偏离重力超过 15% 时暂停本次重力反馈。
 */
void AHRSUpdate(AHRS *ahrs, const float gyro[3], const float accel[3], float dt);

/** @brief 输出 ZYX 欧拉角，angle[0/1/2]=roll/pitch/yaw，单位 rad。 */
void AHRSGetAngle(const AHRS *ahrs, float angle[3]);

/** @brief 输出机体 X/Y/Z 轴上的单位重力投影。 */
void AHRSGetGravity(const AHRS *ahrs, float gravity[3]);

#endif

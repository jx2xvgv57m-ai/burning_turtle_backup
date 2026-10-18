#include "imu_ahrs.h"
#include <math.h>

void AHRSInit(AHRS *ahrs, const float accel[3], float kp, float ki)
{
    float roll = atan2f(accel[1], accel[2]);
    float pitch = atan2f(-accel[0], sqrtf(accel[1] * accel[1] + accel[2] * accel[2]));
    float cr = cosf(roll * 0.5f), sr = sinf(roll * 0.5f);
    float cp = cosf(pitch * 0.5f), sp = sinf(pitch * 0.5f);

    *ahrs = (AHRS){.quaternion = {cr * cp, sr * cp, cr * sp, -sr * sp}, .kp = kp, .ki = ki};
}

void AHRSGetGravity(const AHRS *ahrs, float gravity[3])
{
    const float *q = ahrs->quaternion;
    gravity[0] = 2.0f * (q[1] * q[3] - q[0] * q[2]);
    gravity[1] = 2.0f * (q[0] * q[1] + q[2] * q[3]);
    gravity[2] = 1.0f - 2.0f * (q[1] * q[1] + q[2] * q[2]);
}

void AHRSUpdate(AHRS *ahrs, const float gyro[3], const float accel[3], float dt)
{
    float gravity[3], rate[3], error[3] = {0};
    float norm = sqrtf(accel[0] * accel[0] + accel[1] * accel[1] + accel[2] * accel[2]);
    float *q = ahrs->quaternion;
    float qw = q[0], qx = q[1], qy = q[2], qz = q[3];

    if (norm >= 0.85f * AHRS_GRAVITY && norm <= 1.15f * AHRS_GRAVITY)
    {
        float ax = accel[0] / norm, ay = accel[1] / norm, az = accel[2] / norm;
        AHRSGetGravity(ahrs, gravity);
        /* 实测重力方向叉乘预测方向，反馈到机体角速度。 */
        error[0] = ay * gravity[2] - az * gravity[1];
        error[1] = az * gravity[0] - ax * gravity[2];
        error[2] = ax * gravity[1] - ay * gravity[0];
        for (unsigned axis = 0U; axis < 3U; ++axis)
        {
            ahrs->integral[axis] += ahrs->ki * error[axis] * dt;
            if (ahrs->integral[axis] > 0.1f)
            {
                ahrs->integral[axis] = 0.1f;
            }
            else if (ahrs->integral[axis] < -0.1f)
            {
                ahrs->integral[axis] = -0.1f;
            }
        }
    }
    for (unsigned axis = 0U; axis < 3U; ++axis)
    {
        rate[axis] = gyro[axis] + ahrs->kp * error[axis] + ahrs->integral[axis];
    }

    /* 角速度构造轴角增量；所有分量使用同一旧四元数。 */
    float half_dt = 0.5f * dt;
    norm = sqrtf(rate[0] * rate[0] + rate[1] * rate[1] + rate[2] * rate[2]);
    float scale = norm > 0.000001f ? sinf(norm * half_dt) / norm : half_dt;
    float dw = cosf(norm * half_dt);
    float dx = rate[0] * scale, dy = rate[1] * scale, dz = rate[2] * scale;
    q[0] = qw * dw - qx * dx - qy * dy - qz * dz;
    q[1] = qw * dx + qx * dw + qy * dz - qz * dy;
    q[2] = qw * dy - qx * dz + qy * dw + qz * dx;
    q[3] = qw * dz + qx * dy - qy * dx + qz * dw;
    norm = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    for (unsigned i = 0U; i < 4U; ++i)
    {
        q[i] /= norm;
    }
}

void AHRSGetAngle(const AHRS *ahrs, float angle[3])
{
    const float *q = ahrs->quaternion;
    float sine_pitch = 2.0f * (q[0] * q[2] - q[1] * q[3]);
    if (sine_pitch > 1.0f)
    {
        sine_pitch = 1.0f;
    }
    else if (sine_pitch < -1.0f)
    {
        sine_pitch = -1.0f;
    }
    angle[0] =
        atan2f(2.0f * (q[0] * q[1] + q[2] * q[3]), 1.0f - 2.0f * (q[1] * q[1] + q[2] * q[2]));
    angle[1] = asinf(sine_pitch);
    angle[2] =
        atan2f(2.0f * (q[0] * q[3] + q[1] * q[2]), 1.0f - 2.0f * (q[2] * q[2] + q[3] * q[3]));
}

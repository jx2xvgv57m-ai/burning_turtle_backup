#include "imu.h"
#include "imu_internal.h"
#include "imu_ahrs.h"
#include "main.h"
#include <stddef.h>
#include <string.h>

#define IMU_RAD_TO_DEG 57.29577951308232f
#define IMU_CALIBRATION_MS 1000U
#define IMU_CALIBRATION_SAMPLES 200U
#define IMU_STILL_GYRO_MAX 0.08f
#define IMU_STILL_GYRO_VARIANCE 0.000225f /* 标准差0.015 rad/s；本板静止实测约0.008~0.011。 */
#define IMU_STILL_ACCEL_VARIANCE 0.01f    /* 标准差 0.1 m/s^2。 */

volatile IMU_Data imu_bmi088;
static AHRS attitude;
static uint8_t started, calibrated, have_sample, attitude_ready, calibrating, calibration_saved;
static volatile uint8_t calibration_requested;
static IMU_Status calibration_status = IMU_STATUS_NOT_CALIBRATED;
static uint32_t last_cycles, last_tick, calibration_tick, calibration_count;
static float gyro_mean[3], accel_mean[3], gyro_m2[3], accel_m2[3];
static float gyro_bias[3], last_yaw, yaw_total;
static float calibration_temperature, temperature_mean;

static void ClearCalibration(void)
{
    calibration_count = 0U;
    temperature_mean = 0.0f;
    memset(gyro_mean, 0, sizeof(gyro_mean));
    memset(accel_mean, 0, sizeof(accel_mean));
    memset(gyro_m2, 0, sizeof(gyro_m2));
    memset(accel_m2, 0, sizeof(accel_m2));
}

void IMUCalibrate(void)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    calibration_requested = 1U;
    __set_PRIMASK(primask);
}

IMU_Status IMUInit(ModuleIndex index, SPI_Bus bus)
{
    IMU_Data sample = {0};
    uint32_t primask;
    started = 0U;
    calibrated = have_sample = attitude_ready = calibrating = calibration_saved = 0U;
    calibration_requested = 0U;
    last_yaw = yaw_total = calibration_temperature = 0.0f;
    memset(gyro_bias, 0, sizeof(gyro_bias));
    ClearCalibration();
    primask = __get_PRIMASK();
    __disable_irq();
    imu_bmi088 = sample;
    __set_PRIMASK(primask);
    IMU_Status status = BMI088Init(index, bus);
    if (status != IMU_STATUS_OK)
    {
        return status;
    }
    calibration_status = IMUCalibrationLoad(gyro_bias, &calibration_temperature);
    if (calibration_status == IMU_STATUS_OK)
    {
        calibrated = calibration_saved = 1U;
    }
    memcpy(sample.gyro_bias, gyro_bias, sizeof(sample.gyro_bias));
    sample.calibrated = calibrated;
    sample.calibration_saved = calibration_saved;
    sample.calibration_temperature = calibration_temperature;
    sample.calibration_status = calibration_status;
    primask = __get_PRIMASK();
    __disable_irq();
    imu_bmi088 = sample;
    __set_PRIMASK(primask);
    /* 不清零共享的 CYCCNT；相邻采样无符号相减可跨越一次计数回绕。 */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->LAR = 0xC5ACCE55U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    started = 1U;
    return IMU_STATUS_OK;
}

static void Calibrate(const IMU_Data *raw)
{
    float accel_norm = 0.0f, gyro_norm = 0.0f;
    for (unsigned axis = 0U; axis < 3U; ++axis)
    {
        accel_norm += raw->accel[axis] * raw->accel[axis];
        gyro_norm += raw->gyro[axis] * raw->gyro[axis];
    }
    if (!(accel_norm >= 0.95f * 0.95f * AHRS_GRAVITY * AHRS_GRAVITY &&
            accel_norm <= 1.05f * 1.05f * AHRS_GRAVITY * AHRS_GRAVITY))
    {
        calibration_status = IMU_STATUS_CALIBRATION_ACCEL;
        ClearCalibration();
        return;
    }
    if (!(gyro_norm <= IMU_STILL_GYRO_MAX * IMU_STILL_GYRO_MAX))
    {
        calibration_status = IMU_STATUS_CALIBRATION_GYRO;
        ClearCalibration();
        return;
    }
    if (calibration_count == 0U)
    {
        calibration_tick = raw->timestamp_ms;
    }
    ++calibration_count;
    temperature_mean += (raw->temperature - temperature_mean) / calibration_count;
    for (unsigned axis = 0U; axis < 3U; ++axis)
    {
        /* Welford 统计均值和方差，不保存整段采样。 */
        float delta = raw->gyro[axis] - gyro_mean[axis];
        gyro_mean[axis] += delta / calibration_count;
        gyro_m2[axis] += delta * (raw->gyro[axis] - gyro_mean[axis]);
        delta = raw->accel[axis] - accel_mean[axis];
        accel_mean[axis] += delta / calibration_count;
        accel_m2[axis] += delta * (raw->accel[axis] - accel_mean[axis]);
    }
    if ((uint32_t)(raw->timestamp_ms - calibration_tick) < IMU_CALIBRATION_MS ||
        calibration_count < IMU_CALIBRATION_SAMPLES)
    {
        return;
    }
    for (unsigned axis = 0U; axis < 3U; ++axis)
    {
        if (gyro_m2[axis] > IMU_STILL_GYRO_VARIANCE * (calibration_count - 1U) ||
            accel_m2[axis] > IMU_STILL_ACCEL_VARIANCE * (calibration_count - 1U))
        {
            calibration_status = IMU_STATUS_CALIBRATION_UNSTABLE;
            ClearCalibration();
            return;
        }
    }
    memcpy(gyro_bias, gyro_mean, sizeof(gyro_bias));
    calibration_temperature = temperature_mean;
    AHRSInit(&attitude, accel_mean, 2.0f, 0.05f);
    calibrated = attitude_ready = 1U;
    calibrating = 0U;
    calibration_status = IMUCalibrationSave(gyro_bias, calibration_temperature);
    calibration_saved = calibration_status == IMU_STATUS_OK;
}

static IMU_Status Invalidate(IMU_Status status)
{
    /* 丢帧会打断连续静止窗口，同时公开原因和已清零的进度。 */
    if (calibrating)
    {
        calibration_status = status;
    }
    ClearCalibration();
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    imu_bmi088.valid = 0U;
    imu_bmi088.calibration_samples = 0U;
    imu_bmi088.calibration_status = calibration_status;
    __set_PRIMASK(primask);
    /* 丢帧后重建姿态，保留已有零偏，不触发自动标定。 */
    attitude_ready = have_sample = 0U;
    last_yaw = yaw_total = 0.0f;
    return status;
}

IMU_Status IMUUpdate(void)
{
    IMU_Data sample = {0};
    IMU_Status status;
    uint32_t cycles, elapsed_cycles, elapsed_ms, primask;
    float dt = 0.0f;
    uint8_t request, was_ready;

    if (!started)
    {
        return IMU_STATUS_NOT_STARTED;
    }
    primask = __get_PRIMASK();
    __disable_irq();
    request = calibration_requested;
    calibration_requested = 0U;
    if (request)
    {
        imu_bmi088.valid = 0U;
    }
    __set_PRIMASK(primask);
    if (request)
    {
        calibrating = 1U;
        attitude_ready = have_sample = 0U;
        last_yaw = yaw_total = 0.0f;
        calibration_status = IMU_STATUS_NOT_READY;
        ClearCalibration();
        primask = __get_PRIMASK();
        __disable_irq();
        imu_bmi088.calibrating = 1U;
        imu_bmi088.calibration_samples = 0U;
        imu_bmi088.calibration_status = calibration_status;
        __set_PRIMASK(primask);
    }
    was_ready = attitude_ready;
    status = BMI088Read(&sample);
    if (status == IMU_STATUS_NO_DATA)
    {
        if (have_sample && (uint32_t)(HAL_GetTick() - last_tick) >= IMU_OFFLINE_TIMEOUT_MS)
        {
            return Invalidate(IMU_STATUS_STALE);
        }
        return status;
    }
    if (status != IMU_STATUS_OK)
    {
        return Invalidate(status);
    }
    cycles = DWT->CYCCNT;
    if (have_sample)
    {
        elapsed_ms = sample.timestamp_ms - last_tick;
        elapsed_cycles = cycles - last_cycles;
        if (elapsed_ms >= IMU_OFFLINE_TIMEOUT_MS)
        {
            return Invalidate(IMU_STATUS_STALE);
        }
        dt = (float)elapsed_cycles / (float)SystemCoreClock;
        /* DWT 被暂停/关闭时使用毫秒时基，不按任务标称周期假设 dt。 */
        if (dt <= 0.0f || dt > 0.05f)
        {
            dt = elapsed_ms * 0.001f;
        }
        if (dt <= 0.0f)
        {
            return Invalidate(IMU_STATUS_NOT_READY);
        }
    }
    last_cycles = cycles;
    last_tick = sample.timestamp_ms;
    have_sample = 1U;
    if (calibrating)
    {
        Calibrate(&sample);
    }

    memcpy(sample.gyro_bias, gyro_bias, sizeof(sample.gyro_bias));
    for (unsigned axis = 0U; axis < 3U; ++axis)
    {
        sample.gyro[axis] -= gyro_bias[axis];
    }
    if (!calibrating && !attitude_ready)
    {
        float norm = sample.accel[0] * sample.accel[0] + sample.accel[1] * sample.accel[1] +
            sample.accel[2] * sample.accel[2];
        /* 无已保存零偏时使用 0 继续解算，不把“未标定”当作停止解算条件。 */
        if (norm >= 0.85f * 0.85f * AHRS_GRAVITY * AHRS_GRAVITY &&
            norm <= 1.15f * 1.15f * AHRS_GRAVITY * AHRS_GRAVITY)
        {
            AHRSInit(&attitude, sample.accel, 2.0f, 0.05f);
            attitude_ready = 1U;
        }
    }
    if (attitude_ready && !calibrating)
    {
        float angle[3], gravity[3], delta_yaw;
        /* 标定结束的这一帧只初始化；从下一帧开始积分。 */
        if (was_ready)
        {
            AHRSUpdate(&attitude, sample.gyro, sample.accel, dt);
        }
        AHRSGetAngle(&attitude, angle);
        AHRSGetGravity(&attitude, gravity);
        sample.roll = angle[0] * IMU_RAD_TO_DEG;
        sample.pitch = angle[1] * IMU_RAD_TO_DEG *PITCH_DTRTION_SET ;
        sample.yaw = angle[2] * IMU_RAD_TO_DEG *YAW_DTRTION_SET;
        delta_yaw = sample.yaw - last_yaw;
        if (delta_yaw > 180.0f)
        {
            delta_yaw -= 360.0f;
        }
        else if (delta_yaw < -180.0f)
        {
            delta_yaw += 360.0f;
        }
        yaw_total += delta_yaw;
        last_yaw = sample.yaw;
        sample.yaw_total = yaw_total;
        memcpy(sample.quaternion, attitude.quaternion, sizeof(sample.quaternion));
        for (unsigned axis = 0U; axis < 3U; ++axis)
        {
            sample.linear_accel[axis] = sample.accel[axis] - gravity[axis] * AHRS_GRAVITY;
        }
        sample.valid = 1U;
    }
    sample.calibrated = calibrated;
    sample.calibration_samples = calibration_count;
    sample.calibrating = calibrating;
    sample.calibration_saved = calibration_saved;
    sample.calibration_temperature = calibration_temperature;
    sample.calibration_status = calibration_status;
    primask = __get_PRIMASK();
    __disable_irq();
    /* 温控可被其他任务关闭，保留同一临界区内最新的实际占空比。 */
    sample.heater_duty = imu_bmi088.heater_duty;
    imu_bmi088 = sample;
    __set_PRIMASK(primask);
    return IMU_STATUS_OK;
}

IMU_Status IMURead(IMU_Data *sample)
{
    IMU_Status status = IMU_STATUS_OK;
    IMU_Data value;
    uint32_t primask;
    if (sample == NULL)
    {
        return IMU_STATUS_INVALID_ARGUMENT;
    }
    primask = __get_PRIMASK();
    __disable_irq();
    if (!started)
    {
        status = IMU_STATUS_NOT_STARTED;
    }
    else if (imu_bmi088.calibrating)
    {
        status = IMU_STATUS_NOT_READY;
    }
    else if (!imu_bmi088.valid)
    {
        status = IMU_STATUS_NOT_READY;
    }
    else
    {
        value = imu_bmi088;
        if ((uint32_t)(HAL_GetTick() - value.timestamp_ms) >= IMU_OFFLINE_TIMEOUT_MS)
        {
            status = IMU_STATUS_STALE;
        }
    }
    __set_PRIMASK(primask);
    if (status == IMU_STATUS_OK)
    {
        *sample = value;
    }
    return status;
}

#include "imu_internal.h"
#include "detect.h"
#include "main.h"
#include "tim.h"
#include "cmsis_os.h"
#include "pid.h"
#include <stddef.h>
#include <string.h>

#define IMU_SPI_TIMEOUT_MS 5U
#define IMU_HEATER_PERIOD_MS 10U
#define IMU_HEATER_MAX_DUTY 0.05f
#define IMU_HEATER_CUTOFF_C 55.0f
#define IMU_ACCEL_SCALE (9.80665f / 10920.0f)            /* +/-3g */
#define IMU_GYRO_SCALE (0.017453292519943295f / 16.384f) /* +/-2000deg/s */

/* BMI088 的加速度计和陀螺仪是两个独立 SPI 从设备。 */
enum
{
    ACC_CHIP_ID = 0x00,
    ACC_DATA = 0x12,
    ACC_TEMP = 0x22,
    ACC_CONF = 0x40,
    ACC_RANGE = 0x41,
    ACC_PWR_CONF = 0x7C,
    ACC_PWR_CTRL = 0x7D,
    ACC_RESET = 0x7E,
    GYRO_CHIP_ID = 0x00,
    GYRO_RANGE = 0x0F,
    GYRO_BANDWIDTH = 0x10,
    GYRO_LPM1 = 0x11,
    GYRO_RESET = 0x14
};

static uint8_t sample_valid;
static uint32_t sample_tick, sample_sequence;
static float sample_temperature;
static ModuleIndex imu_index;
static SPI_Bus imu_bus;
static uint8_t registered, initialized, heater_started;
static uint8_t heater_enabled, heater_reset;
static float heater_target;
static uint32_t heater_tick;
static PID heater_pid;

static void IMUDelay(uint32_t ms)
{
    /* 多等一个 tick，保证即使恰好跨 tick 也满足传感器的最小等待时间。 */
    if (osKernelRunning())
    {
        osDelay(ms + 1U);
    }
    else
    {
        HAL_Delay(ms);
    }
}

static IMU_Status SPIToIMU(SPI_Status status)
{
    switch (status)
    {
        case SPI_STATUS_OK:
            return IMU_STATUS_OK;
        case SPI_STATUS_NOT_STARTED:
            return IMU_STATUS_NOT_STARTED;
        case SPI_STATUS_INVALID_ARGUMENT:
            return IMU_STATUS_INVALID_ARGUMENT;
        case SPI_STATUS_BUSY:
            return IMU_STATUS_SPI_BUSY;
        case SPI_STATUS_TIMEOUT:
            return IMU_STATUS_SPI_TIMEOUT;
        default:
            return IMU_STATUS_SPI_ERROR;
    }
}

static IMU_Status ReadRegisters(uint8_t accel, uint8_t reg, uint8_t *data, uint8_t length)
{
    uint8_t tx[10] = {0};
    uint8_t rx[10];
    uint8_t offset = accel ? 2U : 1U;
    GPIO_TypeDef *port = accel ? ACC_CS_GPIO_Port : GYRO_CS_GPIO_Port;
    uint16_t pin = accel ? ACC_CS_Pin : GYRO_CS_Pin;
    SPI_Status status;

    if (data == NULL || length == 0U || length + offset > sizeof(tx))
    {
        return IMU_STATUS_INVALID_ARGUMENT;
    }
    tx[0] = reg | 0x80U;
    HAL_GPIO_WritePin(port, pin, GPIO_PIN_RESET);
    status = SPITransmitReceive(imu_bus, tx, rx, length + offset, IMU_SPI_TIMEOUT_MS);
    /* 无论成功或超时，都释放片选。加速度计额外丢弃一个 dummy byte。 */
    HAL_GPIO_WritePin(port, pin, GPIO_PIN_SET);
    if (status == SPI_STATUS_OK)
    {
        memcpy(data, rx + offset, length);
    }
    return SPIToIMU(status);
}

static IMU_Status WriteRegister(uint8_t accel, uint8_t reg, uint8_t value)
{
    uint8_t tx[2] = {reg & 0x7FU, value};
    uint8_t rx[2];
    GPIO_TypeDef *port = accel ? ACC_CS_GPIO_Port : GYRO_CS_GPIO_Port;
    uint16_t pin = accel ? ACC_CS_Pin : GYRO_CS_Pin;
    SPI_Status status;

    HAL_GPIO_WritePin(port, pin, GPIO_PIN_RESET);
    status = SPITransmitReceive(imu_bus, tx, rx, sizeof(tx), IMU_SPI_TIMEOUT_MS);
    HAL_GPIO_WritePin(port, pin, GPIO_PIN_SET);
    return SPIToIMU(status);
}

static IMU_Status ConfigureRegister(uint8_t accel, uint8_t reg, uint8_t value, uint32_t wait_ms)
{
    uint8_t readback;
    IMU_Status status = WriteRegister(accel, reg, value);
    if (status != IMU_STATUS_OK)
    {
        return status;
    }
    IMUDelay(wait_ms);
    status = ReadRegisters(accel, reg, &readback, 1U);
    if (status != IMU_STATUS_OK)
    {
        return status;
    }
    return readback == value ? IMU_STATUS_OK : IMU_STATUS_CONFIG_ERROR;
}

/* 调用方持有短临界区。占空比按当前 ARR 换算，避免绑定 10000 个计数。 */
static void HeaterDuty(float duty)
{
    if (htim3.Instance == TIM3 && htim3.State != HAL_TIM_STATE_RESET)
    {
        __HAL_TIM_SET_COMPARE(
            &htim3, TIM_CHANNEL_4, (uint32_t)((__HAL_TIM_GET_AUTORELOAD(&htim3) + 1U) * duty));
    }
    imu_bmi088.heater_duty = duty;
}

void IMUDisableHeating(void)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    heater_enabled = 0U;
    heater_reset = 1U;
    HeaterDuty(0.0f);
    __set_PRIMASK(primask);
}

static IMU_Status SampleFailure(IMU_Status status)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    sample_valid = 0U;
    imu_bmi088.valid = 0U;
    heater_enabled = 0U;
    heater_reset = 1U;
    HeaterDuty(0.0f);
    __set_PRIMASK(primask);
    return status;
}

IMU_Status BMI088Init(ModuleIndex index, SPI_Bus bus)
{
    Detect_Status detect_status;
    IMU_Status status;
    uint8_t id;
    uint32_t primask;
    const uint8_t accel_config[][2] = {
        {ACC_CONF, 0xABU}, /* normal filtering, 800Hz */
        {ACC_RANGE, 0x00U} /* +/-3g */
    };
    const uint8_t gyro_config[][2] = {
        {GYRO_RANGE, 0x00U},     /* +/-2000deg/s */
        {GYRO_BANDWIDTH, 0x81U}, /* 2000Hz ODR, 230Hz BW, bit7 always 1 */
        {GYRO_LPM1, 0x00U}       /* normal mode, no external interrupt mapping */
    };

    if ((uint32_t)index >= MODULE_COUNT || bus != SPI_BUS_2 ||
        (registered && (index != imu_index || bus != imu_bus)))
    {
        return IMU_STATUS_INVALID_ARGUMENT;
    }
    if (!registered)
    {
        detect_status = DetectRegister(index, IMU_OFFLINE_TIMEOUT_MS);
        if (detect_status != DETECT_STATUS_OK && detect_status != DETECT_STATUS_DUPLICATE_ID)
        {
            return IMU_STATUS_INVALID_ARGUMENT;
        }
        imu_index = index;
        imu_bus = bus;
        registered = 1U;
    }

    primask = __get_PRIMASK();
    __disable_irq();
    initialized = 0U;
    sample_valid = 0U;
    sample_sequence = 0U;
    __set_PRIMASK(primask);
    IMUDisableHeating();
    if (htim3.Instance != TIM3 || htim3.State == HAL_TIM_STATE_RESET)
    {
        return IMU_STATUS_PWM_ERROR;
    }
    if (!heater_started)
    {
        if (HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_4) != HAL_OK)
        {
            return IMU_STATUS_PWM_ERROR;
        }
        heater_started = 1U;
    }

    HAL_GPIO_WritePin(ACC_CS_GPIO_Port, ACC_CS_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GYRO_CS_GPIO_Port, GYRO_CS_Pin, GPIO_PIN_SET);
    IMUDelay(2U);
    /* 第一次 ACC 读事务只负责切换至 SPI，返回值不能当作 chip ID。 */
    status = ReadRegisters(1U, ACC_CHIP_ID, &id, 1U);
    if (status != IMU_STATUS_OK)
    {
        return status;
    }
    IMUDelay(1U);
    status = ReadRegisters(1U, ACC_CHIP_ID, &id, 1U);
    if (status != IMU_STATUS_OK)
    {
        return status;
    }
    if (id != 0x1EU)
    {
        return IMU_STATUS_NO_SENSOR;
    }
    status = ReadRegisters(0U, GYRO_CHIP_ID, &id, 1U);
    if (status != IMU_STATUS_OK)
    {
        return status;
    }
    if (id != 0x0FU)
    {
        return IMU_STATUS_NO_SENSOR;
    }

    status = WriteRegister(1U, ACC_RESET, 0xB6U);
    if (status != IMU_STATUS_OK)
    {
        return status;
    }
    IMUDelay(80U);
    status = WriteRegister(0U, GYRO_RESET, 0xB6U);
    if (status != IMU_STATUS_OK)
    {
        return status;
    }
    IMUDelay(80U);
    status = ReadRegisters(1U, ACC_CHIP_ID, &id, 1U);
    if (status != IMU_STATUS_OK)
    {
        return status;
    }
    IMUDelay(1U);
    status = ReadRegisters(1U, ACC_CHIP_ID, &id, 1U);
    if (status != IMU_STATUS_OK)
    {
        return status;
    }
    if (id != 0x1EU)
    {
        return IMU_STATUS_NO_SENSOR;
    }
    status = ReadRegisters(0U, GYRO_CHIP_ID, &id, 1U);
    if (status != IMU_STATUS_OK)
    {
        return status;
    }
    if (id != 0x0FU)
    {
        return IMU_STATUS_NO_SENSOR;
    }

    status = ConfigureRegister(1U, ACC_PWR_CTRL, 0x04U, 50U);
    if (status != IMU_STATUS_OK)
    {
        return status;
    }
    status = ConfigureRegister(1U, ACC_PWR_CONF, 0x00U, 5U);
    if (status != IMU_STATUS_OK)
    {
        return status;
    }
    for (uint32_t i = 0; i < sizeof(accel_config) / sizeof(accel_config[0]); ++i)
    {
        status = ConfigureRegister(1U, accel_config[i][0], accel_config[i][1], 1U);
        if (status != IMU_STATUS_OK)
        {
            return status;
        }
    }
    for (uint32_t i = 0; i < sizeof(gyro_config) / sizeof(gyro_config[0]); ++i)
    {
        status = ConfigureRegister(0U, gyro_config[i][0], gyro_config[i][1], 1U);
        if (status != IMU_STATUS_OK)
        {
            return status;
        }
    }
    IMUDelay(30U);
    PIDInit(&heater_pid, 0.01f, 0.0001f, 0.0f, IMU_HEATER_MAX_DUTY, 0.03f);
    heater_tick = HAL_GetTick();
    primask = __get_PRIMASK();
    __disable_irq();
    initialized = 1U;
    __set_PRIMASK(primask);
    return IMU_STATUS_OK;
}

static int16_t DecodeInt16(const uint8_t data[2])
{
    /* 显式符号扩展，避免依赖超出 int16_t 范围的无符号转有符号行为。 */
    uint16_t raw = (uint16_t)data[0] | ((uint16_t)data[1] << 8);
    return (int16_t)((raw & 0x8000U) ? (int32_t)raw - 65536 : (int32_t)raw);
}

/* 在发布数据的同一短临界区内执行，跨任务关闭加热不会被旧输出覆盖。 */
static void HeaterUpdate(float temperature, uint32_t now)
{
    if (!heater_enabled || temperature >= IMU_HEATER_CUTOFF_C)
    {
        heater_enabled = 0U;
        heater_reset = 1U;
        HeaterDuty(0.0f);
        return;
    }
    if (heater_reset)
    {
        PIDClear(&heater_pid);
        heater_reset = 0U;
        heater_tick = now - IMU_HEATER_PERIOD_MS;
    }
    if ((uint32_t)(now - heater_tick) < IMU_HEATER_PERIOD_MS)
    {
        return;
    }
    heater_tick = now;
    /* 加热器不能制冷；达到目标立即停止并清除积分，避免超调后继续加热。 */
    if (temperature >= heater_target)
    {
        PIDClear(&heater_pid);
        HeaterDuty(0.0f);
    }
    else
    {
        float duty = PIDCalculate(&heater_pid, temperature, heater_target);
        HeaterDuty(duty > 0.0f ? duty : 0.0f);
    }
}

IMU_Status BMI088Read(IMU_Data *output)
{
    uint8_t acc_info[4], acc_data[6], gyro_data[8], temp_data[2];
    int16_t raw_temperature;
    IMU_Status status;
    IMU_Data sample = {0};
    uint32_t primask;

    if (output == NULL)
    {
        return IMU_STATUS_INVALID_ARGUMENT;
    }
    if (!initialized)
    {
        return IMU_STATUS_NOT_STARTED;
    }
    status = ReadRegisters(1U, ACC_CHIP_ID, acc_info, sizeof(acc_info));
    if (status != IMU_STATUS_OK)
    {
        return SampleFailure(status);
    }
    if (acc_info[0] != 0x1EU)
    {
        return SampleFailure(IMU_STATUS_NO_SENSOR);
    }
    if ((acc_info[2] & 0x1DU) != 0U)
    {
        return SampleFailure(IMU_STATUS_CONFIG_ERROR);
    }
    if ((acc_info[3] & 0x80U) == 0U)
    {
        if (sample_sequence != 0U &&
            (uint32_t)(HAL_GetTick() - sample_tick) >= IMU_OFFLINE_TIMEOUT_MS)
        {
            return SampleFailure(IMU_STATUS_STALE);
        }
        return IMU_STATUS_NO_DATA;
    }
    status = ReadRegisters(1U, ACC_DATA, acc_data, sizeof(acc_data));
    if (status != IMU_STATUS_OK)
    {
        return SampleFailure(status);
    }
    status = ReadRegisters(0U, GYRO_CHIP_ID, gyro_data, sizeof(gyro_data));
    if (status != IMU_STATUS_OK)
    {
        return SampleFailure(status);
    }
    if (gyro_data[0] != 0x0FU)
    {
        return SampleFailure(IMU_STATUS_NO_SENSOR);
    }
    status = ReadRegisters(1U, ACC_TEMP, temp_data, sizeof(temp_data));
    if (status != IMU_STATUS_OK)
    {
        return SampleFailure(status);
    }
    /* TEMP_MSB=0x80 表示尚无温度读数，不能将其解码成 -105 摄氏度去加热。 */
    if (temp_data[0] == 0x80U)
    {
        return SampleFailure(IMU_STATUS_NOT_READY);
    }
    raw_temperature = ((uint16_t)temp_data[0] << 3) | (temp_data[1] >> 5);
    if (raw_temperature > 1023)
    {
        raw_temperature -= 2048;
    }
    sample.temperature = raw_temperature * 0.125f + 23.0f;
    if (sample.temperature < -40.0f || sample.temperature > 85.0f)
    {
        return SampleFailure(IMU_STATUS_CONFIG_ERROR);
    }
    for (uint32_t axis = 0U; axis < 3U; ++axis)
    {
        sample.accel[axis] = DecodeInt16(acc_data + axis * 2U) * IMU_ACCEL_SCALE;
        sample.gyro[axis] = DecodeInt16(gyro_data + 2U + axis * 2U) * IMU_GYRO_SCALE;
    }
    sample.timestamp_ms = HAL_GetTick();
    sample.sequence = ++sample_sequence;
    primask = __get_PRIMASK();
    __disable_irq();
    sample_valid = 1U;
    sample_tick = sample.timestamp_ms;
    sample_temperature = sample.temperature;
    HeaterUpdate(sample.temperature, sample.timestamp_ms);
    sample.heater_duty = imu_bmi088.heater_duty;
    __set_PRIMASK(primask);
    *output = sample;
    DetectUpdate(imu_index);
    return IMU_STATUS_OK;
}

IMU_Status IMUSetTemperature(float target_celsius)
{
    IMU_Status status = IMU_STATUS_OK;
    uint32_t primask;
    /* 合并上下界校验，同时拒绝 NaN 和 Inf。 */
    if (!(target_celsius >= 25.0f && target_celsius <= 50.0f))
    {
        return IMU_STATUS_INVALID_ARGUMENT;
    }
    primask = __get_PRIMASK();
    __disable_irq();
    if (!initialized || !heater_started)
    {
        status = IMU_STATUS_NOT_STARTED;
    }
    else if (!sample_valid)
    {
        status = IMU_STATUS_NOT_READY;
    }
    else if ((uint32_t)(HAL_GetTick() - sample_tick) >= IMU_OFFLINE_TIMEOUT_MS)
    {
        status = IMU_STATUS_STALE;
    }
    else if (sample_temperature >= IMU_HEATER_CUTOFF_C)
    {
        status = IMU_STATUS_OVER_TEMPERATURE;
    }
    else
    {
        heater_target = target_celsius;
        heater_enabled = 1U;
        heater_reset = 1U;
        HeaterDuty(0.0f);
    }
    __set_PRIMASK(primask);
    return status;
}

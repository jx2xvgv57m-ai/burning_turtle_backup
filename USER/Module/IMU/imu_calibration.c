#include "imu_internal.h"
#include "bsp_flash.h"
#include <stddef.h>
#include <string.h>

#define IMU_CALIBRATION_MAGIC 0x494D5531U
#define IMU_CALIBRATION_VERSION 1U

typedef struct
{
    uint32_t magic, version;
    float gyro_bias[3];
    float temperature;
    uint32_t crc, reserved;
} CalibrationRecord;

_Static_assert(sizeof(CalibrationRecord) == 32U, "IMU record must occupy one Flash word");

static uint32_t RecordCRC(const CalibrationRecord *record)
{
    const uint8_t *data = (const uint8_t *)record;
    uint32_t crc = 0xFFFFFFFFU;
    for (unsigned i = 0U; i < offsetof(CalibrationRecord, crc); ++i)
    {
        crc ^= data[i];
        for (unsigned bit = 0U; bit < 8U; ++bit)
        {
            crc = (crc >> 1) ^ ((crc & 1U) ? 0xEDB88320U : 0U);
        }
    }
    return ~crc;
}

static uint8_t CalibrationValid(const float gyro_bias[3], float temperature)
{
    float norm = 0.0f;
    for (unsigned axis = 0U; axis < 3U; ++axis)
    {
        uint32_t bits;
        memcpy(&bits, &gyro_bias[axis], sizeof(bits));
        /* 按位拒绝 NaN/Inf，避免依赖 -Ofast 下的 isfinite 行为。 */
        if ((bits & 0x7F800000U) == 0x7F800000U)
        {
            return 0U;
        }
        norm += gyro_bias[axis] * gyro_bias[axis];
    }
    uint32_t bits;
    memcpy(&bits, &temperature, sizeof(bits));
    if ((bits & 0x7F800000U) == 0x7F800000U)
    {
        return 0U;
    }
    return norm <= 0.0801f * 0.0801f && temperature >= -40.0f && temperature <= 85.0f;
}

static uint8_t RecordValid(const CalibrationRecord *record)
{
    return record->magic == IMU_CALIBRATION_MAGIC && record->version == IMU_CALIBRATION_VERSION &&
        record->reserved == 0xFFFFFFFFU && record->crc == RecordCRC(record) &&
        CalibrationValid(record->gyro_bias, record->temperature);
}

IMU_Status IMUCalibrationLoad(float gyro_bias[3], float *temperature)
{
    const uint32_t *flash;
    CalibrationRecord record;
    uint8_t found = 0U;
    if (gyro_bias == NULL || temperature == NULL)
    {
        return IMU_STATUS_INVALID_ARGUMENT;
    }
    flash = FlashStorageData();
    if (flash == NULL)
    {
        return IMU_STATUS_FLASH_ERROR;
    }
    for (uint32_t offset = 0U; offset < FLASH_STORAGE_BYTES / 4U; offset += FLASH_STORAGE_WORDS)
    {
        memcpy(&record, flash + offset, sizeof(record));
        if (RecordValid(&record))
        {
            memcpy(gyro_bias, record.gyro_bias, sizeof(record.gyro_bias));
            *temperature = record.temperature;
            found = 1U;
        }
    }
    return found ? IMU_STATUS_OK : IMU_STATUS_NOT_CALIBRATED;
}

IMU_Status IMUCalibrationSave(const float gyro_bias[3], float temperature)
{
    const uint32_t *flash;
    float previous_bias[3], previous_temperature;
    uint32_t next = 0U;
    uint32_t words[FLASH_STORAGE_WORDS];
    CalibrationRecord record;
    IMU_Status status;
    if (gyro_bias == NULL || !CalibrationValid(gyro_bias, temperature))
    {
        return IMU_STATUS_INVALID_ARGUMENT;
    }
    status = IMUCalibrationLoad(previous_bias, &previous_temperature);
    if (status == IMU_STATUS_OK && memcmp(gyro_bias, previous_bias, sizeof(previous_bias)) == 0 &&
        memcmp(&temperature, &previous_temperature, sizeof(temperature)) == 0)
    {
        return IMU_STATUS_OK;
    }
    if (status == IMU_STATUS_FLASH_ERROR)
    {
        return status;
    }
    flash = FlashStorageData();
    if (flash == NULL)
    {
        return IMU_STATUS_FLASH_ERROR;
    }
    /* 只在最后一个使用过的位置之后追加，跳过损坏/未写完的记录。 */
    for (uint32_t offset = 0U; offset < FLASH_STORAGE_BYTES / 4U; ++offset)
    {
        if (flash[offset] != 0xFFFFFFFFU)
        {
            next = (offset / FLASH_STORAGE_WORDS + 1U) * sizeof(CalibrationRecord);
        }
    }
    if (next >= FLASH_STORAGE_BYTES)
    {
        return IMU_STATUS_FLASH_FULL;
    }
    record = (CalibrationRecord){.magic = IMU_CALIBRATION_MAGIC,
        .version = IMU_CALIBRATION_VERSION,
        .temperature = temperature,
        .reserved = 0xFFFFFFFFU};
    memcpy(record.gyro_bias, gyro_bias, sizeof(record.gyro_bias));
    record.crc = RecordCRC(&record);
    memcpy(words, &record, sizeof(words));
    if (FlashStorageWrite(next, words) != FLASH_STATUS_OK)
    {
        return IMU_STATUS_FLASH_ERROR;
    }
    flash = FlashStorageData();
    if (flash == NULL || memcmp(flash + next / 4U, words, sizeof(words)) != 0)
    {
        return IMU_STATUS_FLASH_ERROR;
    }
    return IMU_STATUS_OK;
}

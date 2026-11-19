/** @brief DM-MC02 板载 BMI088：采样、姿态解算、零偏保存和温控。 */
#ifndef BURNING_TURTLE_IMU_H
#define BURNING_TURTLE_IMU_H

#include <stdint.h>
#include "Module.h"
#include "bsp_spi.h"

#ifdef __cplusplus
extern "C"
{
#endif

//这里设置反向
#define YAW_DTRTION_SET 1
#define PITCH_DTRTION_SET 1


#define IMU_OFFLINE_TIMEOUT_MS 50U

typedef enum
{
    IMU_STATUS_OK = 0,
    IMU_STATUS_INVALID_ARGUMENT,
    IMU_STATUS_NOT_STARTED,
    IMU_STATUS_NOT_READY,
    IMU_STATUS_NO_DATA,
    IMU_STATUS_STALE,
    IMU_STATUS_NO_SENSOR,
    IMU_STATUS_CONFIG_ERROR,
    IMU_STATUS_SPI_BUSY,
    IMU_STATUS_SPI_TIMEOUT,
    IMU_STATUS_SPI_ERROR,
    IMU_STATUS_PWM_ERROR,
    IMU_STATUS_OVER_TEMPERATURE,
    IMU_STATUS_NOT_CALIBRATED,
    IMU_STATUS_FLASH_ERROR,
    IMU_STATUS_FLASH_FULL,
    IMU_STATUS_CALIBRATION_ACCEL,
    IMU_STATUS_CALIBRATION_GYRO,
    IMU_STATUS_CALIBRATION_UNSTABLE
} IMU_Status;

typedef struct
{
    float accel[3];                /**< 芯片 X/Y/Z 轴含重力加速度，m/s^2。 */
    float gyro[3];                 /**< 零偏修正角速度，rad/s；未标定时使用零偏 0。 */
    float roll;                    /**< 横滚角，度，范围 +/-180。 */
    float pitch;                   /**< 俯仰角，度，范围 +/-90。 */
    float yaw;                     /**< 相对偏航角，度，范围 +/-180。 */
    float yaw_total;               /**< 连续累计的相对偏航角，度。 */
    float quaternion[4];           /**< w/x/y/z，芯片坐标到参考坐标的旋转。 */
    float linear_accel[3];         /**< 芯片 X/Y/Z 轴去重力加速度估计，m/s^2。 */
    float gyro_bias[3];            /**< 静止标定的陀螺仪零偏，rad/s。 */
    float calibration_temperature; /**< 标定时的平均温度，摄氏度。 */
    float temperature;             /**< 当前温度，摄氏度，约每 1.28 s 更新。 */
    float heater_duty;             /**< 实际加热占空比，范围 0..0.05。 */
    uint32_t timestamp_ms;         /**< 最近一次完整采样的 HAL 毫秒时间。 */
    uint32_t sequence;             /**< 完整采样计数，重新初始化后清零。 */
    uint32_t calibration_samples;  /**< 当前静止标定窗口的有效帧数，条件超限后清零。 */
    uint8_t calibrated;            /**< 已有可用零偏，来自手动标定或 Flash。 */
    uint8_t calibrating;           /**< 正在执行手动静止标定。 */
    uint8_t calibration_saved;     /**< 当前零偏已保存到 Flash。 */
    IMU_Status calibration_status; /**< 加载/保存结果；标定中保留最近一次重试原因。 */
    uint8_t valid;                 /**< 姿态有效标志；时效通过 IMURead 检查。 */
} IMU_Data;

/** @brief 完整解算结果，调试可直接观察；跨任务读取用 IMURead。 */
extern volatile IMU_Data imu_bmi088;

/** @brief 注册、初始化并加载 Flash 零偏，不上电自动标定。
 * @pre 已完成 MX_GPIO_Init、MX_SPI2_Init、MX_TIM3_Init。
 * @note 仅接受 SPI_BUS_2，同一 index 可重试，注册后不能换 index/bus。
 * 初始化约 250 ms，默认关闭加热。现有 IMUTask 已负责初始化和更新。
 */
IMU_Status IMUInit(ModuleIndex index, SPI_Bus bus);

/** @brief 采样、标定处理和姿态解算，更新 imu_bmi088 及在线检测。
 * @note 仅由同一任务调用，建议每 1 ms 一次；SPI2 由该任务独占。
 * 采样成功返回 OK；无已保存零偏时使用 0 解算，标定状态单独保留。
 */
IMU_Status IMUUpdate(void);

/** @brief 跨任务获取完整一致快照，失败时不修改输出参数。
 * @note 无零偏也提供角度，calibrated=0、calibration_status=NOT_CALIBRATED。
 * 标定中、故障或尚无姿态返回 NOT_READY。
 * 数据达到 50 ms 返回 STALE，仅从任务调用。输出沿用芯片右手坐标系。
 * yaw 在启动、故障恢复和重标定后置零，长期仍会漂移。
 */
IMU_Status IMURead(IMU_Data *sample);

/** @brief 提交手动标定请求，静止至少 1 s、200 帧后自动保存到 Flash。
 * @note 初始化完成后可从其他任务调用一次，不从中断调用。
 * 请停机并保持板子静止，标定期间不提供有效姿态，配置和加热设置保留。
 * 保存结果查看 calibration_saved 和 calibration_status。
 */
void IMUCalibrate(void);

/** @brief 开启恒温，目标范围 25..50 摄氏度，启用前需有新鲜有效采样。
 * @note 可跨任务调用，占空比上限 5%，55 摄氏度或通信故障停止加热。
 * 故障关断后需手动重新启用；控制器每 10 ms 更新，参数需实板验证。
 */
IMU_Status IMUSetTemperature(float target_celsius);

/** @brief 立即关闭加热，可跨任务调用。 */
void IMUDisableHeating(void);

#ifdef __cplusplus
}
#endif
#endif

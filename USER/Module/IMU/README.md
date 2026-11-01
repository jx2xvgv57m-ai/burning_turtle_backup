# DM-MC02 板载 IMU

IMU 的采样、温控、姿态解算和标定全部位于 `USER/Module/IMU`。
BSP 只提供 SPI 通信与通用参数 Flash 读写。

| 文件 | 职责 |
| --- | --- |
| `imu.h / imu.c` | 唯一对外数据结构 `IMU_Data`，初始化、更新、读取及手动标定 |
| `bmi088.c` | BMI088 寄存器配置、采样和温控 |
| `imu_ahrs.h / imu_ahrs.c` | 模块内部 Mahony 姿态融合 |
| `imu_calibration.c` | 模块内部标定记录格式、CRC、加载和保存 |
| `imu_internal.h` | 模块内部接口，业务任务不包含此头文件 |

## 调用

现有 `IMUTask` 已调用 `IMUInit(MODULE_IMU_MAIN, SPI_BUS_2)` 并每轮延时 1 ms 调用 `IMUUpdate()`。
其他任务只读取，不重复初始化或采样，不并发访问 SPI2。

```c
#include "imu.h"

IMU_Data imu;
if (IMURead(&imu) == IMU_STATUS_OK)
{
    float pitch_deg = imu.pitch;
    float yaw_deg = imu.yaw_total;
    float motion_ax = imu.linear_accel[0];
    (void)pitch_deg;
    (void)yaw_deg;
    (void)motion_ax;
}
```

`imu_bmi088` 保存同一份完整解算结果，可用于调试及单字段观察。
跨任务读取多个字段使用 `IMURead` 获取一致快照；失败不修改输出参数。
没有已保存零偏时仍正常输出角度，使用零偏 0，`calibrated=0`、`calibration_status=IMU_STATUS_NOT_CALIBRATED`。
标定中或尚未取得有效姿态返回 `IMU_STATUS_NOT_READY`，
数据距今达到 50 ms 返回 `IMU_STATUS_STALE`。`IMU_init_flag` 只表示传感器配置完成。

| IMU_Data 字段 | 含义 |
| --- | --- |
| `roll / pitch / yaw` | ZYX 欧拉角，度，roll/yaw 为 +/-180，pitch 为 +/-90 |
| `yaw_total` | 跨越 +/-180 后连续累计的相对 yaw，度 |
| `quaternion[4]` | w/x/y/z，芯片坐标旋转至参考坐标 |
| `accel[3]` | 芯片 X/Y/Z 轴含重力加速度，m/s^2 |
| `linear_accel[3]` | 芯片 X/Y/Z 轴去重力加速度估计，m/s^2 |
| `gyro[3] / gyro_bias[3]` | 去静止零偏后的角速度 / 静止零偏，rad/s |
| `temperature / calibration_temperature` | 当前温度 / 标定平均温度，摄氏度 |
| `heater_duty` | 当前实际加热占空比，0..0.05 |
| `timestamp_ms / sequence` | 最近完整采样的 HAL 毫秒时间 / 采样计数 |
| `calibration_samples` | 当前连续静止标定窗口的有效帧数，判定失败时清零 |
| `calibrated / calibrating / calibration_saved` | 有零偏 / 标定中 / 当前零偏已保存 |
| `calibration_status / valid` | 最近加载保存状态 / 姿态有效标志，时效以读取返回值为准 |

## 标定与保存

上电只加载已保存的零偏，不自动重新标定。没有保存值也先使用零偏 0 解算，保留未标定标志。
首帧用当前重力初始化倾角，yaw 从零开始；后续采样持续更新角度，不等待一秒静止窗口。
未标定时角速度误差与 yaw 漂移会更大。在停机、板子保持静止后从任务调用一次 `IMUCalibrate()`，不要放在循环里反复调用。
该函数只提交请求，IMU 任务连续采样至少 1 s、至少 200 帧，完成后自动保存到 Flash。
标定期间不提供有效姿态。配置和加热设置保留，可在恒温稳定后再标定。

标定检查角速度模长不超过 0.08 rad/s、加速度模长在重力的 +/-5% 内，
以及各轴陀螺仪标准差不超过 0.015 rad/s、加速度标准差不超过 0.1 m/s^2。
陀螺仪标准差门限针对本板完全静置、电机停止时实测约 0.008~0.011 rad/s 的波动留出余量。
运动或方差超限会重新累计；持续缓慢转动仍可能被当成零偏，需要实际保持静止。

标定一直无法完成时，观察 `calibration_samples` 和 `calibration_status`。
上电是否重新标定由 `USER/Application/IMU/imu_task.c` 顶部的
`IMU_CALIBRATE_ON_BOOT` 控制：默认 `0` 直接使用已有零偏，设为 `1` 在初始化成功后
请求一次标定。没有有效保存参数且开关为 `0` 时，先用零偏 0 解算；需要时手动调用
`IMUCalibrate()`。系统任务不负责标定或蜂鸣器。

IMU 任务初始化成功后每 1 ms 调用 `IMUUpdate()`，遇到标定时在本任务内完成提示。
等待标定和播放提示音期间仍持续采样：

- 开始标定：1 次 100 ms 短声。
- 标定完成且 Flash 保存成功：3 次 100 ms 短声，随后静音。
- 连续标定超过 5 s：每秒响 2 次，直到标定结束；统计窗口重试不会重置这 5 s。
- Flash 保存失败：每秒响 2 次，持续 2 s。

`imu_init_status` / `imu_update_status` 保留最近初始化和采样返回值；
`imu_buzzer_status` 保留蜂鸣器 HAL 返回值，均可在调试器观察。
发送任务用 `IMURead()` 获取 `imu_bmi088` 的完整快照，仅在姿态有效时发送给上位机。

新请求的状态为 `IMU_STATUS_NOT_READY`，帧数应随连续采样增加。
重试原因保留到标定成功或下次请求，避免短暂失败后被下一帧覆盖：

| `calibration_status` | 最近一次重试原因 |
| --- | --- |
| `IMU_STATUS_CALIBRATION_ACCEL` | 加速度模长超出重力的 +/-5%，或数据无效 |
| `IMU_STATUS_CALIBRATION_GYRO` | 角速度模长超过 0.08 rad/s，或数据无效 |
| `IMU_STATUS_CALIBRATION_UNSTABLE` | 窗口内至少一轴方差超限 |
| `IMU_STATUS_STALE` | 相邻采样间隔达到 50 ms，打断连续静止窗口 |

即使 `sequence` 递增，窗口也可能因以上条件反复清零。请连续运行观察，断点暂停会打断窗口。

保存成功后 `imu_bmi088.calibration_saved=1`。写入失败或区域满时，状态分别为
`IMU_STATUS_FLASH_ERROR`、`IMU_STATUS_FLASH_FULL`；当前新零偏仍在 RAM 中用于解算，
重初始化/重启后加载先前保存的记录。通信故障会重建姿态，不重新测量零偏。
启动、故障恢复、重标定都会重置 yaw 和累计 yaw。

参数区位于 `0x080E0000..0x080FFFFF`，单条记录 32 字节，最多 4096 条；格式与原先保存的版本保持一致。
模块校验版本、CRC32 和数值范围，读取最后一条有效的可读记录。
手动标定后追加保存，相同参数不重复写入；采样和上电不写 Flash，不在运行时擦除旧记录。
固件 HEX/BIN 不包含此区域；整片擦除会清掉标定参数。
Flash 编程可能短暂停顿同一 Flash bank，标定和保存应在停机时进行。

## 坐标与采样

沿用芯片右手坐标系，未按云台或底盘安装方向旋转；静止正面朝上时 Z 轴加速度约 +9.80665。
Mahony 使用 DWT 实测 dt，重力反馈增益 kp=2、ki=0.05，加速度模长偏离重力超过 15% 时暂停本次反馈。
去重力采用 `linear_accel = accel - gravity_body * 9.80665`，输出仍在芯片坐标中。
初始倾角和运动时融合会受线加速度影响，需在实物上验证安装方向与动态效果。
BMI088 无磁力计，yaw 长期仍会漂移；pitch 接近 +/-90 度时欧拉角奇异，四元数仍有效。

加速度计 +/-3g、800Hz，陀螺仪 +/-2000deg/s、2000Hz；异步读取，不保证采集每一帧。
SPI2 模式 3、8 位全双工；加速度读取丢弃额外 dummy byte，配置含回读检查。
采样成功自动更新 `MODULE_IMU_MAIN` 的 50 ms 在线检测。

| 功能 | 引脚/外设 |
| --- | --- |
| SPI 时钟 / MOSI / MISO | PB13 / PC1 / PC2，SPI2 |
| 加速度计 / 陀螺仪片选 | PC0 / PC3 |
| 加热 | PB1，TIM3_CH4 |

初始化前完成 MX_GPIO_Init、MX_SPI2_Init、MX_TIM3_Init。默认关闭加热，取得采样后可调用
`IMUSetTemperature(40.0f)` 开启恒温，`IMUDisableHeating()` 立即关闭。
目标范围 25..50 摄氏度，占空比上限 5%，55 摄氏度及通信故障停止加热；故障后需手动重新启用。
温度寄存器约每 1.28 s 更新，温控每 10 ms 计算；温控参数需实板验证。

## 检查

运行 `python tests/imu/run_tests.py`，可用 CC 指定主机编译器。
覆盖 SPI、数据解码、温控、完整 IMU_Data 读取、姿态融合、标定保存、免标定启动、故障和时间回绕。
模拟检查不覆盖实物断电时的 Flash ECC 异常，需实板检查方向、静止输出、动态精度、温漂与掉电保存。

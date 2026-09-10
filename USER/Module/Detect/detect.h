/** @brief 注册设备、记录反馈时间、统一扫描掉线状态。 */
#ifndef DETECT_H
#define DETECT_H
#include "Module.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    DETECT_STATUS_OK = 0,
    DETECT_STATUS_INVALID_ARGUMENT,
    DETECT_STATUS_DUPLICATE_ID
} Detect_Status;

typedef enum { DETECT_OFFLINE = 0, DETECT_ONLINE = 1 } Detect_State;

typedef struct
{
    uint32_t last_online_time;  /**< 最后一次有效反馈时间，单位ms。 */
    uint32_t offline_threshold; /**< 注册的超时阈值，单位ms；0表示未注册。 */
    uint8_t received;           /**< 曾经收到有效反馈，不代表当前在线。 */
    Detect_State status;       /**< 最近一次DetectCheck计算的状态。 */
} Detect_Device;

/** @brief 与Module.h一一对应，可监测时间戳和状态；上层只读，不直接修改。
 *  多字段读取不是原子快照。只有已注册的项目参与扫描。
 */
extern volatile Detect_Device detect_list[MODULE_COUNT];

/**
 * @brief 注册设备的超时时间，不创建任务，初始状态离线。
 * @param[in] index Module.h的设备名称，例如MOTOR_YAW、REMOTE_MAIN。
 * @param[in] timeout_ms 超时阈值，范围1..0x7FFFFFFF毫秒。
 * @retval DETECT_STATUS_OK 注册成功。
 * @retval DETECT_STATUS_INVALID_ARGUMENT 设备名称或阈值越界。
 * @retval DETECT_STATUS_DUPLICATE_ID 已注册，不修改原阈值或状态。
 * @pre 在接收任务/中断开始前串行注册，不支持运行中重新配置。
 */
Detect_Status DetectRegister(ModuleIndex index, uint32_t timeout_ms);

/**
 * @brief 有效数据解析完成后调用，更新时间和首帧标记。
 * @param[in] index 已注册的设备名称，未注册或越界时忽略。
 * @return 无返回值。
 * @note 可在接收中断调用，每个设备由单一接收入口更新；不直接修改status。
 *       DJI反馈已自动调用，应用不应在发送任务中为电机续期。
 */
void DetectUpdate(ModuleIndex index);

/**
 * @brief 扫描全部已注册设备，更新detect_list[index].status，无传入参数。
 * @return 无返回值，应用直接读取公开表中的status。
 * @note 由一个任务周期调用；首次反馈前离线，间隔>=阈值时离线，
 *       新反馈在下一次扫描后恢复在线。离线发现延迟至多一个正常扫描周期。
 *       与Update并发可能读取更新前的时间戳，下次扫描反映新反馈。
 *       不清PID、不停止电机、不复位。支持一次毫秒回绕，不用于超过完整
 *       32位毫秒周期的断流记录。告警等级等后续扩展见TODO。
 */
void DetectCheck(void);

#ifdef __cplusplus
}
#endif
#endif

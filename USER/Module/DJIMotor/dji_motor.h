/** @brief DJI 电机反馈解析与四电机报文发送。 */
#ifndef DJI_MOTOR_H
#define DJI_MOTOR_H
#include "Can/bsp_can.h"
#include "Module.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DJI_MOTOR_RX_BASE  0x201U
#define DJI_MOTOR_RX_COUNT 11U
#define DJI_MOTOR_MAX_COUNT MODULE_COUNT
#define DJI_MOTOR_TX_200   0x200U
#define DJI_MOTOR_TX_1FF   0x1FFU
#define DJI_MOTOR_TX_2FF   0x2FFU

typedef enum
{
    DJI_M2006 = 0,
    DJI_M3508,
    DJI_GM6020
} DJI_MotorType;

typedef struct DJI_MotorMeasure
{
    uint16_t ecd;          /**< 编码器 0..8191。 */
    uint16_t last_ecd;
    int16_t speed_rpm;     /**< 转子转速，未换算减速比。 */
    int16_t given_current; /**< 原始反馈电流。 */
    uint8_t temperate;     /**< 原始第6字节；M2006 无有效温度。 */
    uint8_t received;      /**< 收过反馈，不代表当前在线。 */
    int32_t round_cnt;
    int64_t total_ecd;     /**< round_cnt * 8192 + ecd。 */
    float angle_deg;
    float total_angle_deg;
} DJI_MotorMeasure;

/** @brief 下标为Module.h的设备名称，例如MOTOR_YAW，与注册顺序无关。
 *  中断更新，上层直接读取。
 *  volatile 不保证多字段快照一致；需要时由上层短临界区复制。
 */
extern volatile DJI_MotorMeasure dji_motor_measure[DJI_MOTOR_MAX_COUNT];

/** @brief 上层填写原始给定，Transmit 按型号限幅并分组发送，默认零。
 *  输出和反馈使用同一个设备名称；由同一电机任务计算、填写和发送。
 */
extern int16_t dji_motor_output[DJI_MOTOR_MAX_COUNT];

/**
 * @brief 启动所有已注册电机使用的 CAN 总线，无传入参数。
 * @pre 已完成对应 MX_FDCANx_Init，并完成电机注册。
 * @return CAN_STATUS_OK 表示所用总线均启动成功，或没有已注册电机；
 *         否则返回首个 CANInit 错误，同时仍尝试启动其他所用总线。
 * @note 不清除已有注册、反馈或输出，可以在启动失败后重试。
 */
CAN_Status DJIMotorInit(void);

/**
 * @brief 绑定固定软件编号与实际电机，注册掉线检测，自动计算反馈 ID 和发送组，不启动总线。
 * @param[in] index Module.h中的设备枚举，例如MOTOR_YAW，范围0..MODULE_COUNT-1。
 *                  直接作为反馈/输出数组下标，允许乱序注册。
 *                  应用负责选择电机名称，未注册为电机的列表项不参与发送。
 * @param[in] bus 电机连接的 CAN 总线：CAN_BUS_1、CAN_BUS_2 或 CAN_BUS_3。
 * @param[in] type 电机型号：DJI_M2006、DJI_M3508 或 DJI_GM6020。
 *                 用于选择协议 ID、发送分组和给定限幅。
 * @param[in] motor_id 电调/拨码设置的硬件编号：M2006/M3508 为 1..8，
 *                     GM6020 为 1..7；不是 0x201 等报文 ID，也不是软件 index。
 * @param[in] timeout_ms 掉线超时阈值，范围1..0x7FFFFFFF毫秒，成功时内部调用DetectRegister。
 * @retval CAN_STATUS_OK 注册成功。
 * @retval CAN_STATUS_INVALID_ARGUMENT 软件编号、总线、型号、硬件编号或超时阈值超出范围。
 * @retval CAN_STATUS_DUPLICATE_ID 电机或检测编号已占用，或同总线反馈 ID/发送槽冲突。
 * @retval CAN_STATUS_NO_RESOURCE BSP 接收路由容量不足。
 * @pre 在启动 CAN 和控制任务之前串行调用。
 * @note 失败不占用编号，不提供注销；同一电机只注册一次。
 *       成功时自动注册掉线检测，初始离线；应用无需另行DetectRegister。
 *       有效反馈自动DetectUpdate(index)，周期DetectCheck()后读取detect_list[index].status。
 *       多圈计算要求相邻反馈间转动小于半圈；首帧多圈角度等于单圈角度。
 */
CAN_Status DJIMotorRegister(ModuleIndex index, CAN_Bus bus, DJI_MotorType type, uint8_t motor_id, uint32_t timeout_ms);
/**
 * @brief 统一发送所有已注册电机的给定，每个已用组一帧，无传入参数。
 * @pre 已成功调用 DJIMotorInit；上层先填写 dji_motor_output[index]。
 * @return 返回首个 CANTransmit 错误，但继续尝试其他组。
 *         CAN_STATUS_OK 仅表示请求被接受（或无注册电机），不表示硬件发送完成。
 * @note 输入来自公开输出数组；未注册槽填零，发送后不清除数组。
 *       按型号限幅：M2006 为 ±10000、M3508 为 ±16384、GM6020 电压为 ±30000。
 *       M2006/M3508：0x200 对应 ID1..4，0x1FF 对应 ID5..8。
 *       GM6020：0x1FF 对应 ID1..4，0x2FF 对应 ID5..7，最后一槽自动填零。
 *       由上层同一任务固定周期调用；本函数不创建任务或等待硬件发完。
 * @warning CAN_STATUS_HAL_ERROR 时帧可能已进入 BSP 队列，不要立即重复提交同一批。
 */
CAN_Status DJIMotorTransmit(void);

#ifdef __cplusplus
}
#endif
#endif

/** @brief DM 电机 MIT/速度控制、反馈解析及管理命令。 */
#ifndef DM_MOTOR_H
#define DM_MOTOR_H
#include "Can/bsp_can.h"
#include "Module.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DM_MOTOR_MAX_COUNT MODULE_COUNT



typedef enum
{
    DM_MIT = 0,
    DM_SPEED
} DM_MotorMode;

typedef enum
{
    DM_DISABLED = 0,
    DM_ENABLED = 1,
    DM_OVER_VOLTAGE = 8,
    DM_UNDER_VOLTAGE = 9,
    DM_OVER_CURRENT = 10,
    DM_MOS_OVER_TEMP = 11,
    DM_ROTOR_OVER_TEMP = 12,
    DM_CMD_LOST = 13,
    DM_OVER_LOAD = 14
} DM_MotorState;

typedef enum
{
    DM_CLEAR_ERROR = 0xFB,
    DM_ENABLE = 0xFC,
    DM_DISABLE = 0xFD,
    DM_SAVE_ZERO = 0xFE
} DM_MotorCommand;

/** @brief 原始码零值/满值对应的物理量，须匹配电机配置。
 *  支持反向量程（如参考工程的位置8192..0）；端点须有限、不同且跨度有限。
 */
typedef struct
{
    float pos_min, pos_max;
    float vel_min, vel_max;
    float torq_min, torq_max;
} DM_MotorLimit;

typedef struct
{
    uint8_t motor_id;      /**< 反馈第0字节低4位，不是MASTER_ID。 */
    uint8_t state;         /**< 第0字节高4位，见DM_MotorState。 */
    uint16_t p_int, v_int, t_int;
    uint8_t mos_temperature, rotor_temperature;
    float position, velocity, torque; /**< 按注册量程换算，不作方向/减速比换算。 */
    uint8_t received;      /**< 收过反馈，不代表当前在线或已使能。 */
} DM_MotorMeasure;

typedef struct
{
    float position, velocity, kp, kd, torque;
} DM_MotorOutput;

/** @brief 下标为Module.h设备名称；中断更新，多字段快照需上层短临界区复制。 */
extern volatile DM_MotorMeasure dm_motor_measure[DM_MOTOR_MAX_COUNT];
/** @brief 同一控制任务填写并发送；MIT用全部字段，速度模式只用velocity。 */
extern DM_MotorOutput dm_motor_output[DM_MOTOR_MAX_COUNT];

/** @brief 启动已注册电机所用总线，不发送使能，不清除注册/反馈/输出。
 *  已完成MX_FDCANx_Init；返回首个错误，仍尝试其他总线；失败可重试。
 */
CAN_Status DMMotorInit(void);

/** @brief 启动CAN/任务前串行注册；按值传参，无动态分配，不提供注销。
 * @param index Module.h设备编号，由应用保证不与其他电机库复用同一设备名称。
 * @param bus CAN_BUS_1/2/3。
 * @param mode 电机预先配置的控制模式；本接口不修改电机内部模式。
 * @param motor_id 电机CAN_ID，1..0x7FF；速度模式需<=0x5FF。
 * @param master_id 电机MASTER_ID，反馈标准帧ID，0..0x7FF。
 * @param limit 发送及反馈量程，单位由电机配置决定，常规为rad、rad/s、N*m。
 * @return 参数错误INVALID_ARGUMENT；编号/同总线ID冲突DUPLICATE_ID；
 *         路由满NO_RESOURCE；成功OK。失败不占用编号。
 * @note 每台电机使用独立MASTER_ID；有效反馈自动DetectUpdate(index)。
 *       掉线检测需另行DetectRegister；跨库发送ID冲突由应用检查。
 */
CAN_Status DMMotorRegister(ModuleIndex index, CAN_Bus bus, DM_MotorMode mode,
                          uint16_t motor_id, uint16_t master_id, DM_MotorLimit limit);
/** @brief 每台注册电机发送一帧；限幅不改输出数组，非有限输入拒发该电机。
 *  MIT: CAN_ID/8字节，KP=0..500，KD=0..5；速度: CAN_ID+0x200/4字节小端float。
 *  返回首个错误并继续其他电机。无注册返回OK。由同一控制任务周期调用。
 *  不自动处理掉线/故障或清除给定；OK仅表示BSP接受请求。
 *  HAL_ERROR可能已入队，不要立即重复提交整批；零给定不等于失能。
 */
CAN_Status DMMotorTransmit(void);

/** @brief 向指定电机基础CAN_ID发送8字节管理命令。
 *  不等待反馈，不改变本地反馈状态；index须已注册，command须为枚举值。
 *  由控制任务与Transmit串行调用；保存零点由上层明确触发。
 *  返回CANTransmit结果；HAL_ERROR可能已入队，不要立即重发。
 */
CAN_Status DMMotorSendCommand(ModuleIndex index, DM_MotorCommand command);

#ifdef __cplusplus
}
#endif
#endif

/** @brief 4340电机量程限制，单位rad、rad/s、N*m。 */
        const DM_MotorLimit limit_4340 = {
            .pos_min  = -3.14159f,
            .pos_max  =  3.14159f,
            .vel_min  = -10.0f,
            .vel_max  =  10.0f,
            .torq_min = -28.0f,
            .torq_max =  28.0f
        };
/** @brief 4310电机量程限制，单位rad、rad/s、N*m。 */
        const DM_MotorLimit limit_4310 = {
            .pos_min  = -12.5f,
            .pos_max  =  12.5f,
            .vel_min  = -30.0f,
            .vel_max  =  30.0f,
            .torq_min = -10.0f,
            .torq_max =  10.0f
        };     

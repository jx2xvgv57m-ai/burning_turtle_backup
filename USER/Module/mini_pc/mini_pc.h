/** @brief 视觉上位机：USB CDC收发完整结构体，使用RM帧头和CRC。 */
#ifndef BURNING_TURTLE_MINI_PC_H
#define BURNING_TURTLE_MINI_PC_H

#include <stdint.h>
#include "Module.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MINI_PC_VISION_CMD_ID 0x0105U
#define MINI_PC_CONTROL_CMD_ID 0x0102U

typedef enum
{
    MINI_PC_STATUS_OK = 0,
    MINI_PC_STATUS_INVALID_ARGUMENT,
    MINI_PC_STATUS_ALREADY_INITIALIZED,
    MINI_PC_STATUS_NOT_INITIALIZED,
    MINI_PC_STATUS_NOT_READY,
    MINI_PC_STATUS_BUSY,
    MINI_PC_STATUS_NO_DATA,
    MINI_PC_STATUS_STALE,
    MINI_PC_STATUS_USB_ERROR
} MiniPC_Status;

/* 对齐上位机io/rm_serial_protocol.hpp：小端整数、32位float、无填充。 */
#pragma pack(push, 1)
typedef struct
{
    uint16_t id;                 /**< 队内定义：7蓝、107红，沿用旧视觉协议。 */
    uint16_t mode;               /**< 0普通、33自瞄、2小符、3大符。 */
    float pitch;                /**< 度。 */
    float yaw;                  /**< 度。 */
    float roll;                 /**< 度。 */
    float quaternion[4];        /**< w/x/y/z，必须是有效姿态，不能全零。 */
    float shoot;                /**< 主机原样保存为state.shoot，不作为bullet_speed。 */
} MiniPC_SendData;

typedef struct
{
    float vx;
    float vy;
    float vw;
    float yaw;
    float pitch;
    int8_t target_lock;          /**< 0x31锁定、0x32未锁定。 */
    int8_t fire_command;
} MiniPC_ReceiveData;
#pragma pack(pop)

/** @brief 最新合法控制数据，供调试观察；跨任务使用MiniPCRead取得一致快照。 */
extern volatile MiniPC_ReceiveData mini_pc_receive;

/** @brief 注册Detect并初始化接收缓存，不创建任务、不启动USB。
 * @pre 在USB启动前调用一次；index为Module.h设备名，timeout_ms为1..0x7FFFFFFF。
 * @note USB启动入口已在云台/单板调用MiniPCInit(MODULE_MINIPC, 100)。
 */
MiniPC_Status MiniPCInit(ModuleIndex index, uint32_t timeout_ms);

/** @brief 复制并发送整个结构体，调用返回后可立即修改data。
 * @note 仅从任务调用，data在复制期间须保持不变。BUSY表示本次没有发送，
 *       下一周期可再次发送最新数据；传输完成前内部缓存不会被覆盖。
 *       OK仅表示USB已接受发送，不表示上位机已解析。不自动填充任何业务字段。
 */
MiniPC_Status MiniPCTransmit(const MiniPC_SendData *data);

/** @brief 读取最近一帧一致快照；无数据或超时不修改data，调用方停止使用旧控制。
 * @note 超时按Init设置的毫秒阈值判断，不依赖DetectCheck扫描时机。
 */
MiniPC_Status MiniPCRead(MiniPC_ReceiveData *data);



/* 供USB接收回调和默认任务调用，业务层无需调用。 */
void MiniPCReceive(const uint8_t *data, uint32_t length);
void MiniPCProcess(void);
void MiniPCResetReceive(void);

#ifdef __cplusplus
}
#endif
#endif

/** @brief CAN单帧通信：配置绑定数据地址，回调直接更新接收数据。 */
#ifndef BOARD_CONTACT_H
#define BOARD_CONTACT_H

#include "../../Application/type.h"
#include "Can/bsp_can.h"
#include "Module.h"

#if defined(DOUBLE_BOARD)

typedef enum
{
    SENDER_CHASSIS,
    SENDER_GIMBAL
} sender_type;

enum { BOARD_CONTACT_MAX_COUNT = 20 };

typedef struct
{
    CAN_Bus bus;
    uint16_t id;
    sender_type sender;
    void *data;      /**< 实际业务数据，至少有length字节；不能指向局部临时变量。 */
    uint8_t length;  /**< 使用sizeof(实际数据)，范围1..8。 */

} BoardContactPacket;

/** @brief 对端板在Detect统一表中的设备名：上板检测下板，下板检测上板。
 *  任一匹配的合法接收帧自动DetectUpdate(BOARD_CONTACT_PEER_MODULE)，
 *  周期DetectCheck()后读取detect_list[BOARD_CONTACT_PEER_MODULE].status。
 */
#if defined(GIMBAL_BOARD)
#define BOARD_CONTACT_PEER_MODULE MODULE_BOARD_CHASSIS
#elif defined(CHASSIS_BOARD)
#define BOARD_CONTACT_PEER_MODULE MODULE_BOARD_GIMBAL
#endif

/** @brief 保存配置指针；本板为接收方时内部注册CAN回调。
 *  配置和数据使用全局/static存储，注册后不修改bus/id/sender/data/length。
 *  一个(bus,id)只注册一次；失败不占用槽位。启动CAN前完成全部注册。
 *  每种业务数据在定义处用_Static_assert(sizeof(数据类型) <= 8, "...")检查。
 */
CAN_Status BoardContactRegister(BoardContactPacket *packet);

/** @brief 启动已注册配置使用的CAN并武装对端板看门狗；先完成对应MX_FDCANx_Init，不自动发包。
 *  @param[in] peer_timeout_ms 对端板超时阈值，单位ms，范围1..0x7FFFFFFF；0表示不启用看门狗。
 *  @note 启用后任一匹配的合法接收帧自动DetectUpdate(BOARD_CONTACT_PEER_MODULE)；
 *        上层任务周期DetectCheck()后读取detect_list[BOARD_CONTACT_PEER_MODULE].status
 *        即为对端板在线状态。重复调用时已注册的看门狗视为成功，保持Init可重入。
 */
CAN_Status BoardContactInit(uint32_t peer_timeout_ms);

/** @brief 发送配置指向的当前数据，只发一帧；必须已注册且本板为发送方。
 *  同一任务修改发送数据并调用；HAL_ERROR可能已入队，不立即重发。
 */
CAN_Status BoardContactTransmit(BoardContactPacket *packet);

#endif
#endif

/** @brief SPI 阻塞发送接口，上层通过总线编号访问外设。 */
#ifndef BSP_SPI_H
#define BSP_SPI_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    SPI_BUS_1 = 0, /**< LCD。 */
    SPI_BUS_2,     /**< IMU。 */
    SPI_BUS_6,     /**< 板载 RGB 灯。 */
    SPI_BUS_COUNT
} SPI_Bus;

typedef enum
{
    SPI_STATUS_OK = 0,
    SPI_STATUS_INVALID_ARGUMENT,
    SPI_STATUS_NOT_STARTED,
    SPI_STATUS_BUSY,
    SPI_STATUS_TIMEOUT,
    SPI_STATUS_HAL_ERROR
} SPI_Status;

/**
 * @brief 按当前 CubeMX 配置阻塞发送字节，不操作设备片选。
 * @param bus SPI 总线编号。
 * @param data 发送数据，length 非零时不得为 NULL。
 * @param length 字节数，零长度不发送。
 * @param timeout_ms HAL 等待超时，单位毫秒。
 * @pre 已调用对应 MX_SPIx_Init()，数据宽度为 8 位。
 * @note 仅在任务或主循环调用；同一总线由调用方串行访问，
 *       互斥范围应覆盖设备完整事务（包括片选和命令/数据切换）。
 * @return 参数错误、未初始化、忙、超时、HAL 错误或成功。
 */
SPI_Status SPITransmit(SPI_Bus bus, const uint8_t data[], uint16_t length,
                       uint32_t timeout_ms);

/** @brief 8 位全双工阻塞交换；发送/接收缓冲必须有效且不得重叠。
 *  片选及完整事务的串行访问由调用方维护，禁止从中断调用。
 */
SPI_Status SPITransmitReceive(SPI_Bus bus, const uint8_t tx_data[], uint8_t rx_data[],
                              uint16_t length, uint32_t timeout_ms);

#ifdef __cplusplus
}
#endif
#endif

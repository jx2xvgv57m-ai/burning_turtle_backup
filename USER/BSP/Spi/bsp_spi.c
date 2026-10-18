/** @brief SPI 总线编号与 HAL 阻塞发送适配。 */
#include "bsp_spi.h"
#include "spi.h"
#include <stddef.h>

static SPI_HandleTypeDef *SPIHandle(SPI_Bus bus)
{
    switch (bus)
    {
        case SPI_BUS_1: return &hspi1;
        case SPI_BUS_2: return &hspi2;
        case SPI_BUS_6: return &hspi6;
        default: return NULL;
    }
}

static SPI_Status SPIResult(HAL_StatusTypeDef status)
{
    switch (status)
    {
        case HAL_OK: return SPI_STATUS_OK;
        case HAL_BUSY: return SPI_STATUS_BUSY;
        case HAL_TIMEOUT: return SPI_STATUS_TIMEOUT;
        default: return SPI_STATUS_HAL_ERROR;
    }
}

SPI_Status SPITransmit(SPI_Bus bus, const uint8_t data[], uint16_t length,
                       uint32_t timeout_ms)
{
    SPI_HandleTypeDef *handle;
    HAL_StatusTypeDef status;

    handle = SPIHandle(bus);
    if (handle == NULL || ((length != 0U) && (data == NULL)))
    {
        return SPI_STATUS_INVALID_ARGUMENT;
    }
    if (handle->State == HAL_SPI_STATE_RESET)
    {
        return SPI_STATUS_NOT_STARTED;
    }
    if (handle->Init.DataSize != SPI_DATASIZE_8BIT)
    {
        return SPI_STATUS_INVALID_ARGUMENT;
    }
    if (length == 0U)
    {
        return SPI_STATUS_OK;
    }
    status = HAL_SPI_Transmit(handle, (uint8_t *)data, length, timeout_ms);
    return SPIResult(status);
}

SPI_Status SPITransmitReceive(SPI_Bus bus, const uint8_t tx_data[], uint8_t rx_data[],
                              uint16_t length, uint32_t timeout_ms)
{
    SPI_HandleTypeDef *handle = SPIHandle(bus);

    if (handle == NULL || (length != 0U && (tx_data == NULL || rx_data == NULL)))
    {
        return SPI_STATUS_INVALID_ARGUMENT;
    }
    if (handle->State == HAL_SPI_STATE_RESET) return SPI_STATUS_NOT_STARTED;
    if (handle->Init.DataSize != SPI_DATASIZE_8BIT ||
        handle->Init.Direction != SPI_DIRECTION_2LINES)
        return SPI_STATUS_INVALID_ARGUMENT;
    if (length == 0U) return SPI_STATUS_OK;
    return SPIResult(HAL_SPI_TransmitReceive(handle, (uint8_t *)tx_data, rx_data,
                                            length, timeout_ms));
}

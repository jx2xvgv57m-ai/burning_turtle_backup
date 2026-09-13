/** @brief SPI 总线编号与 HAL 阻塞发送适配。 */
#include "bsp_spi.h"
#include "spi.h"
#include <stddef.h>

SPI_Status SPITransmit(SPI_Bus bus, const uint8_t data[], uint16_t length,
                       uint32_t timeout_ms)
{
    SPI_HandleTypeDef *handle;
    HAL_StatusTypeDef status;

    switch (bus)
    {
        case SPI_BUS_1: handle = &hspi1; break;
        case SPI_BUS_2: handle = &hspi2; break;
        case SPI_BUS_6: handle = &hspi6; break;
        default: return SPI_STATUS_INVALID_ARGUMENT;
    }
    if ((length != 0U) && (data == NULL))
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
    switch (status)
    {
        case HAL_OK: return SPI_STATUS_OK;
        case HAL_BUSY: return SPI_STATUS_BUSY;
        case HAL_TIMEOUT: return SPI_STATUS_TIMEOUT;
        default: return SPI_STATUS_HAL_ERROR;
    }
}

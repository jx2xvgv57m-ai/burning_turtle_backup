/** @brief STM32H723VG 的最后一个 128KB 扇区，仅追加编程，不运行时擦除。 */
#include "bsp_flash.h"
#include "main.h"
#include <stddef.h>

#define FLASH_STORAGE_ADDRESS 0x080E0000UL

extern uint8_t __parameter_flash_start__;
extern uint8_t __parameter_flash_end__;

_Static_assert(FLASH_NB_32BITWORD_IN_FLASHWORD == FLASH_STORAGE_WORDS,
    "Parameter storage requires 256-bit Flash words");

const uint32_t *FlashStorageData(void)
{
    uintptr_t begin = (uintptr_t)&__parameter_flash_start__;
    uintptr_t end = (uintptr_t)&__parameter_flash_end__;
    if (begin != FLASH_STORAGE_ADDRESS || end - begin != FLASH_STORAGE_BYTES ||
        FLASH_SIZE != 0x100000U)
    {
        return NULL;
    }
    /* Flash 数据可能曾被缓存；CPU 不会向此只读区域写回脏数据。 */
    if ((SCB->CCR & SCB_CCR_DC_Msk) != 0U)
    {
        SCB_InvalidateDCache_by_Addr((uint32_t *)begin, FLASH_STORAGE_BYTES);
    }
    return (const uint32_t *)begin;
}

Flash_Status FlashStorageWrite(uint32_t offset, const uint32_t words[FLASH_STORAGE_WORDS])
{
    const uint32_t *flash = FlashStorageData();
    HAL_StatusTypeDef status, lock_status;
    if (flash == NULL)
    {
        return FLASH_STATUS_ERROR;
    }
    if (words == NULL || (uintptr_t)words % 4U != 0U || offset % 32U != 0U ||
        offset > FLASH_STORAGE_BYTES - 32U)
    {
        return FLASH_STATUS_INVALID_ARGUMENT;
    }
    for (unsigned i = 0U; i < FLASH_STORAGE_WORDS; ++i)
    {
        if (flash[offset / 4U + i] != 0xFFFFFFFFU)
        {
            return FLASH_STATUS_ERROR;
        }
    }

    /* 调用方串行访问；不关中断，HAL 超时仍使用系统时基。 */
    status = HAL_FLASH_Unlock();
    if (status == HAL_OK)
    {
        __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_ALL_ERRORS_BANK1);
        status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_FLASHWORD, FLASH_STORAGE_ADDRESS + offset,
            (uint32_t)(uintptr_t)words);
    }
    lock_status = HAL_FLASH_Lock();
    return status == HAL_OK && lock_status == HAL_OK ? FLASH_STATUS_OK : FLASH_STATUS_ERROR;
}

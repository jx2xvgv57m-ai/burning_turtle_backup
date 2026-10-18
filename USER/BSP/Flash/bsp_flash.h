/** @brief STM32H723VG 预留参数区的 Flash 读取和单字编程。 */
#ifndef BSP_FLASH_H
#define BSP_FLASH_H

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define FLASH_STORAGE_BYTES (128U * 1024U)
#define FLASH_STORAGE_WORDS 8U

typedef enum
{
    FLASH_STATUS_OK = 0,
    FLASH_STATUS_INVALID_ARGUMENT,
    FLASH_STATUS_ERROR
} Flash_Status;

/** @brief 返回只读参数区地址，链接区域或芯片容量不匹配时返回 NULL。 */
const uint32_t *FlashStorageData(void);

/** @brief 在预留区写入一个空白的 32 字节 Flash word，不执行擦除。
 * @param offset 相对预留区的字节偏移，必须 32 字节对齐。
 * @param words 8 个 32 位字，输入地址必须 4 字节对齐。
 * @note 仅在任务串行调用，数据格式、校验和追加位置由模块层管理。
 */
Flash_Status FlashStorageWrite(uint32_t offset, const uint32_t words[FLASH_STORAGE_WORDS]);

#ifdef __cplusplus
}
#endif
#endif

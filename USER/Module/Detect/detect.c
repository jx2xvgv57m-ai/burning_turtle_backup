#include "detect.h"
#include "stm32h7xx_hal.h"

volatile Detect_Device detect_list[MODULE_COUNT];

Detect_Status DetectRegister(ModuleIndex index, uint32_t timeout_ms)
{
    if ((uint32_t)index >= MODULE_COUNT || timeout_ms == 0 || timeout_ms >= 0x80000000U)
        return DETECT_STATUS_INVALID_ARGUMENT;
    if (detect_list[index].offline_threshold != 0) return DETECT_STATUS_DUPLICATE_ID;
    detect_list[index].offline_threshold = timeout_ms;
    return DETECT_STATUS_OK;
}

void DetectUpdate(ModuleIndex index)
{
    if ((uint32_t)index >= MODULE_COUNT || detect_list[index].offline_threshold == 0) return;
    detect_list[index].last_online_time = HAL_GetTick();
    detect_list[index].received = 1;
}

void DetectCheck(void)
{
    for (uint32_t i = 0; i < MODULE_COUNT; ++i)
    {
        if (detect_list[i].offline_threshold == 0) continue;
        // 先读时间戳再取当前时间，避免中断更新导致时间差下溢。
        uint8_t received = detect_list[i].received;
        uint32_t last = detect_list[i].last_online_time;
        detect_list[i].status = received &&
            (uint32_t)(HAL_GetTick() - last) < detect_list[i].offline_threshold ?
            DETECT_ONLINE : DETECT_OFFLINE;
    }
}

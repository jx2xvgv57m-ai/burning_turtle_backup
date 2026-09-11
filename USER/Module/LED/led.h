/** @brief DM-MC02 板载 WS2812 RGB 灯（SPI6 / PA7）。 */
#ifndef LED_H
#define LED_H

#include "stm32h7xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 设置颜色并立即发送，RGB 各为 0~255。
 * @pre 已调用 MX_SPI6_Init()，保持工程的 6 MHz、8 位、MSB 配置。
 * @return HAL_OK / HAL_BUSY / HAL_ERROR / HAL_TIMEOUT。
 * @note 阻塞接口，仅在主循环或任务中调用。多任务访问 SPI6 时由调用方互斥。
 *       调用即停止闪烁，失败后可重新发送；禁止在中断中调用。
 */
HAL_StatusTypeDef LEDSetRGB(uint8_t red, uint8_t green, uint8_t blue);

/** @brief 发送全零颜色关闭板载灯，调用条件和返回值同 LEDSetRGB。 */
HAL_StatusTypeDef LEDOff(void);

/**
 * @brief 设置颜色、周期内完整亮灭次数和周期长度，均匀闪烁，亮灭各占一半。
 * @param flashes_per_period 周期内闪烁次数，0 表示常亮。
 * @param period_ms 周期毫秒数，必须非零；每次完整亮灭至少 10 ms。
 *       无效参数返回 HAL_ERROR 且保留旧模式。
 * @note 相同颜色、次数和周期重复设置时不发送、不重置计时，可在循环中调用。
 *       参数变化且发送成功后立即亮灯并重新计时，仍需周期调用 LEDUpdate()。
 *       发送失败则停止闪烁，返回 HAL 状态；所有 LED 接口须在同一任务调用
 *       或由调用方统一互斥，初始化和调用环境要求同 LEDSetRGB。
 */
HAL_StatusTypeDef LEDSetBlink(uint8_t red, uint8_t green, uint8_t blue,
                             uint16_t flashes_per_period, uint32_t period_ms);

/**
 * @brief 推进闪烁，建议任务中每 1 ms 调用一次，不等待闪烁间隔。
 * @return 无需切换时 HAL_OK，切换时返回 SPI 发送状态，失败在后续更新重试。
 * @note 仅切换时阻塞发送一帧；更新过慢会漏掉亮灭，相位精度受 tick 和调度影响。
 */
HAL_StatusTypeDef LEDUpdate(void);

#ifdef __cplusplus
}
#endif

#endif /* LED_H */

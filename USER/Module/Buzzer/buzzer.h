#ifndef BUZZER_H
#define BUZZER_H

#include "stm32h7xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 持续鸣叫；先调用 MX_TIM12_Init()。取消间歇鸣叫。 */
HAL_StatusTypeDef BuzzerOn(void);
/** @brief 停止鸣叫并清除设置记忆。 */
HAL_StatusTypeDef BuzzerOff(void);
/**
 * @brief 周期内均匀鸣叫，响和静音各占一半，持续循环。
 * @param beeps_per_period 周期内完整鸣叫次数，0 表示持续鸣叫。
 * @param period_ms 周期毫秒数，必须非零，每次完整响停至少 10 ms。
 * @note 相同参数不重置计时；改变参数后从响声开始。无效参数保留旧模式。
 *       PWM 启动失败时清除设置，可重试。需周期调用 BuzzerUpdate()。
 *       所有接口在同一任务调用或统一互斥，TIM12 CH2 由本模块独占。
 */
HAL_StatusTypeDef BuzzerSetBeep(uint16_t beeps_per_period, uint32_t period_ms);
/** @brief 建议每 1 ms 调用，无延时等待；迟到时同步当前相位，不补发旧响声。 */
HAL_StatusTypeDef BuzzerUpdate(void);

#ifdef __cplusplus
}
#endif
#endif /* BUZZER_H */

#include "buzzer.h"
#include "tim.h"

static uint8_t pwm_started;
static uint8_t config_valid;
static uint8_t is_sounding;
static uint16_t beep_count;
static uint32_t beep_period_ms;
static uint32_t last_tick;
static uint32_t phase;

static HAL_StatusTypeDef BuzzerOutput(uint8_t on)
{
    if (htim12.Instance != TIM12 || htim12.State == HAL_TIM_STATE_RESET)
        return HAL_ERROR;

    /* 静音保持 PWM 运行但 CCR=0，确保引脚为低，避免浮空或反复启停。 */
    if (on && !pwm_started)
    {
        __HAL_TIM_SET_COMPARE(&htim12, TIM_CHANNEL_2, 0U);
        HAL_StatusTypeDef status = HAL_TIM_PWM_Start(&htim12, TIM_CHANNEL_2);
        if (status != HAL_OK)
            return status;
        pwm_started = 1U;
    }
    uint32_t pulse = on ? (__HAL_TIM_GET_AUTORELOAD(&htim12) + 1U) / 2U : 0U;
    __HAL_TIM_SET_COMPARE(&htim12, TIM_CHANNEL_2, pulse);
    return HAL_OK;
}

HAL_StatusTypeDef BuzzerOn(void)
{
    config_valid = 0U;
    beep_count = 0U;
    return BuzzerOutput(1U);
}

HAL_StatusTypeDef BuzzerOff(void)
{
    config_valid = 0U;
    beep_count = 0U;
    return BuzzerOutput(0U);
}

HAL_StatusTypeDef BuzzerSetBeep(uint16_t beeps_per_period, uint32_t period_ms)
{
    if (period_ms == 0U || (uint64_t)beeps_per_period * 10U > period_ms)
        return HAL_ERROR;
    if (config_valid && beep_count == beeps_per_period && beep_period_ms == period_ms)
        return HAL_OK;

    config_valid = 0U;
    beep_count = 0U;
    HAL_StatusTypeDef status = BuzzerOutput(1U);
    if (status == HAL_OK)
    {
        beep_count = beeps_per_period;
        beep_period_ms = period_ms;
        phase = 0U;
        last_tick = HAL_GetTick();
        is_sounding = 1U;
        config_valid = 1U;
    }
    return status;
}

HAL_StatusTypeDef BuzzerUpdate(void)
{
    if (beep_count == 0U)
        return HAL_OK;

    uint32_t now = HAL_GetTick();
    uint32_t elapsed = now - last_tick;
    last_tick = now;
    /* 无符号 tick 差兼容回绕，64 位中间值避免长周期乘加溢出。 */
    phase = (uint32_t)(((uint64_t)phase + (uint64_t)elapsed * beep_count) % beep_period_ms);
    uint8_t on = ((uint64_t)phase * 2U < beep_period_ms);
    if (on == is_sounding)
        return HAL_OK;
    HAL_StatusTypeDef status = BuzzerOutput(on);
    if (status == HAL_OK)
        is_sounding = on;
    return status;
}

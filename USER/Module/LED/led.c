#include "led.h"
#include "spi.h"

/* 沿用厂家在 6 MHz SPI 下的编码：每个灯数据位占一个 SPI 字节。
 * 0: 01100000，1: 01111000；按 GRB 顺序、最高位先发。
 * 前后各 240 个零字节提供 320 us 低电平，确保首次及连续发送均能锁存。
 */
#define LED_RESET_BYTES 240U
#define LED_COLOR_BYTES 24U
#define LED_FRAME_BYTES (LED_RESET_BYTES * 2U + LED_COLOR_BYTES)
#define LED_SPI_TIMEOUT_MS 10U

static uint8_t blink_red, blink_green, blink_blue;
static uint16_t blink_count;
static uint32_t blink_period_ms;
static uint8_t blink_config_valid;
static uint8_t blink_is_on;
static uint32_t blink_last_tick;
static uint32_t blink_phase;

static HAL_StatusTypeDef LEDTransmit(uint8_t red, uint8_t green, uint8_t blue)
{
    static uint8_t frame[LED_FRAME_BYTES] = {0};
    const uint8_t grb[3] = {green, red, blue};

    if (hspi6.Instance != SPI6 || hspi6.State == HAL_SPI_STATE_RESET)
    {
        return HAL_ERROR;
    }

    for (uint32_t channel = 0; channel < 3U; ++channel)
    {
        for (uint32_t bit = 0; bit < 8U; ++bit)
        {
            frame[LED_RESET_BYTES + channel * 8U + bit] =
                (grb[channel] & (0x80U >> bit)) ? 0x78U : 0x60U;
        }
    }

    return HAL_SPI_Transmit(&hspi6, frame, (uint16_t)sizeof(frame),
                            LED_SPI_TIMEOUT_MS);
}

HAL_StatusTypeDef LEDSetRGB(uint8_t red, uint8_t green, uint8_t blue)
{
    blink_config_valid = 0U;
    blink_count = 0U;
    return LEDTransmit(red, green, blue);
}

HAL_StatusTypeDef LEDOff(void)
{
    return LEDSetRGB(0U, 0U, 0U);
}

HAL_StatusTypeDef LEDSetBlink(uint8_t red, uint8_t green, uint8_t blue,
                             uint16_t flashes_per_period, uint32_t period_ms)
{
    if (period_ms == 0U || (uint64_t)flashes_per_period * 10U > period_ms)
    {
        return HAL_ERROR;
    }
    if (blink_config_valid && blink_red == red && blink_green == green &&
        blink_blue == blue && blink_count == flashes_per_period && blink_period_ms == period_ms)
    {
        return HAL_OK;
    }
    /* 设置失败时也停止旧闪烁，调用方可重试新的设置。 */
    blink_config_valid = 0U;
    blink_count = 0U;
    HAL_StatusTypeDef status = LEDTransmit(red, green, blue);
    if (status == HAL_OK)
    {
        blink_red = red;
        blink_green = green;
        blink_blue = blue;
        blink_is_on = 1U;
        blink_phase = 0U;
        blink_last_tick = HAL_GetTick();
        blink_count = flashes_per_period;
        blink_period_ms = period_ms;
        blink_config_valid = 1U;
    }
    return status;
}

HAL_StatusTypeDef LEDUpdate(void)
{
    if (blink_count == 0U)
    {
        return HAL_OK;
    }

    uint32_t now = HAL_GetTick();
    uint32_t elapsed = now - blink_last_tick;
    blink_last_tick = now;
    /* 每周期 period_ms 个相位单位；64 位中间值避免长周期乘加溢出。
     * 无符号时间差兼容 tick 回绕，迟到时直接同步当前相位，不补发旧边沿。
     */
    blink_phase = (uint32_t)(((uint64_t)blink_phase +
                              (uint64_t)elapsed * blink_count) % blink_period_ms);
    uint8_t is_on = ((uint64_t)blink_phase * 2U < blink_period_ms);
    if (is_on == blink_is_on)
    {
        return HAL_OK;
    }

    HAL_StatusTypeDef status = LEDTransmit(is_on ? blink_red : 0U,
                                           is_on ? blink_green : 0U,
                                           is_on ? blink_blue : 0U);
    if (status == HAL_OK)
    {
        blink_is_on = is_on;
    }
    return status;
}

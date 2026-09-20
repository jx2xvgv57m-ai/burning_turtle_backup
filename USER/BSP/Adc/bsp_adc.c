/** @brief ADC1 DMA 两半缓冲采样与缓存维护。 */
#include "bsp_adc.h"
#include "adc.h"
#include <stddef.h>

/* 每半区 8 组双通道 = 32 字节，独占完整缓存行；位于 RAM_D1 的 .bss。 */
#define ADC_HALF_SAMPLES 16U
static uint16_t dma_samples[ADC_HALF_SAMPLES * 2U] __attribute__((aligned(32)));
static volatile uint16_t latest[ADC_INPUT_COUNT];
static volatile uint32_t sample_tick;
static volatile uint8_t ready;
static volatile uint8_t failed;
static uint8_t started;

ADC_Status ADCInit(void)
{
    if (started && !failed)
    {
        return ADC_STATUS_OK;
    }
    if ((hadc1.Instance != ADC1) || (hadc1.DMA_Handle == NULL) ||
        (hadc1.Init.Resolution != ADC_RESOLUTION_16B) ||
        (hadc1.Init.NbrOfConversion != ADC_INPUT_COUNT) ||
        (hadc1.Init.ConversionDataManagement != ADC_CONVERSIONDATA_DMA_CIRCULAR))
    {
        return ADC_STATUS_NOT_STARTED;
    }
    if (HAL_ADC_Stop_DMA(&hadc1) != HAL_OK)
    {
        return ADC_STATUS_HAL_ERROR;
    }
    started = 0U;
    ready = 0U;
    failed = 0U;
    if (HAL_ADCEx_Calibration_Start(&hadc1, ADC_CALIB_OFFSET, ADC_SINGLE_ENDED) != HAL_OK)
    {
        return ADC_STATUS_HAL_ERROR;
    }
    /* Disabled D-cache may have uninitialized tags after power-on. */
    if ((SCB->CCR & SCB_CCR_DC_Msk) != 0U)
    {
        SCB_CleanInvalidateDCache_by_Addr((uint32_t *)dma_samples, sizeof(dma_samples));
    }
    if (HAL_ADC_Start_DMA(&hadc1, (uint32_t *)dma_samples, ADC_HALF_SAMPLES * 2U) != HAL_OK)
    {
        failed = 1U;
        return ADC_STATUS_HAL_ERROR;
    }
    started = 1U;
    return ADC_STATUS_OK;
}

ADC_Status ADCRead(ADC_Input input, ADC_Sample *sample)
{
    ADC_Status status = ADC_STATUS_OK;
    uint32_t primask;
    ADC_Sample value;
    if (((uint32_t)input >= ADC_INPUT_COUNT) || (sample == NULL))
    {
        return ADC_STATUS_INVALID_ARGUMENT;
    }
    primask = __get_PRIMASK();
    __disable_irq();
    if (failed) status = ADC_STATUS_HAL_ERROR;
    else if (!started) status = ADC_STATUS_NOT_STARTED;
    else if (!ready) status = ADC_STATUS_NOT_READY;
    else
    {
        value.raw = latest[input];
        value.timestamp = sample_tick;
        if ((uint32_t)(HAL_GetTick() - value.timestamp) > 100U)
            status = ADC_STATUS_STALE;
    }
    __set_PRIMASK(primask);
    if (status == ADC_STATUS_OK) *sample = value;
    return status;
}

/** @brief 只处理已完成的半区，DMA 同时写另一半区。 */
static void ADCPublish(uint32_t offset)
{
    uint32_t sum[ADC_INPUT_COUNT] = {0U};
    uint32_t i;
    if (failed) return;
    if ((SCB->CCR & SCB_CCR_DC_Msk) != 0U)
    {
        SCB_InvalidateDCache_by_Addr((uint32_t *)&dma_samples[offset], 32);
    }
    for (i = 0U; i < ADC_HALF_SAMPLES; i += ADC_INPUT_COUNT)
    {
        sum[0] += dma_samples[offset + i];
        sum[1] += dma_samples[offset + i + 1U];
    }
    latest[0] = (uint16_t)(sum[0] / 8U);
    latest[1] = (uint16_t)(sum[1] / 8U);
    sample_tick = HAL_GetTick();
    ready = 1U;
}

void HAL_ADC_ConvHalfCpltCallback(ADC_HandleTypeDef *handle)
{
    if (handle == &hadc1) ADCPublish(0U);
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *handle)
{
    if (handle == &hadc1) ADCPublish(ADC_HALF_SAMPLES);
}

void HAL_ADC_ErrorCallback(ADC_HandleTypeDef *handle)
{
    if (handle == &hadc1)
    {
        failed = 1U;
        ready = 0U;
    }
}

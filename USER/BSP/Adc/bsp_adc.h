/** @brief ADC1 双通道循环 DMA 采样，顺序与 CubeMX Rank 一致。 */
#ifndef BSP_ADC_H
#define BSP_ADC_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    ADC_INPUT_VBAT = 0, /**< PC4 / ADC1_INP4，返回分压后的原始值。 */
    ADC_INPUT_LCD_KEY,  /**< PA5 / ADC1_INP19。 */
    ADC_INPUT_COUNT
} ADC_Input;

typedef enum
{
    ADC_STATUS_OK = 0,
    ADC_STATUS_INVALID_ARGUMENT,
    ADC_STATUS_NOT_STARTED,
    ADC_STATUS_NOT_READY,
    ADC_STATUS_HAL_ERROR,
    ADC_STATUS_STALE
} ADC_Status;

typedef struct
{
    uint16_t raw;         /**< 16 位 ADC 原始值，0..65535，8 次平均。 */
    uint32_t timestamp;   /**< 最近 DMA 数据块的 HAL 毫秒时间。 */
} ADC_Sample;

/** @brief 校准并启动循环 DMA，成功后重复调用不重新启动。
 * @pre MX_DMA_Init/MX_ADC1_Init 已完成；仅由任务串行调用。
 * @note BSP 独占 ADC1 的 DMA 和转换回调。错误恢复时再次调用本函数。
 */
ADC_Status ADCInit(void);
/** @brief 非阻塞读取最近样本。失败时 sample 不变，超过 100ms 返回 STALE。
 * @pre 在任务或主循环调用；输入有效且 sample 非空。
 */
ADC_Status ADCRead(ADC_Input input, ADC_Sample *sample);
#ifdef __cplusplus
}
#endif
#endif

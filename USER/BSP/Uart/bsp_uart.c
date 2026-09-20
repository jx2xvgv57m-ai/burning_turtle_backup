#include "bsp_uart.h"
#include "usart.h"
#include "detect.h"
#include <stddef.h>
#include <string.h>

static struct
{
    UART_HandleTypeDef *handle;
    ModuleIndex index;
    uint32_t baudrate;
    UART_Format format;
    UART_RxCallback callback;
    uint16_t rx_position;
    uint8_t tx_data[BSP_UART_MAX_DATA_SIZE];
    uint8_t registered;
    uint8_t initialized;
    volatile uint8_t tx_busy;
    volatile UART_Status rx_status; /* 调试时可观察接收重新启动是否失败。 */
} ports[UART_PORT_COUNT] =
{
    [UART_PORT_1] = {.handle=&huart1},
    [UART_PORT_2] = {.handle=&huart2},
    [UART_PORT_3] = {.handle=&huart3},
    [UART_PORT_5] = {.handle=&huart5},
    [UART_PORT_7] = {.handle=&huart7},
    [UART_PORT_8] = {.handle=&huart8},
    [UART_PORT_9] = {.handle=&huart9},
    [UART_PORT_10] = {.handle=&huart10}
};

UART_HandleTypeDef huart5;
DMA_HandleTypeDef hdma_uart5_rx;

/* 独占缓存行；.bss位于DMA1可访问的RAM_D1。 */
static uint8_t rx_data[UART_PORT_COUNT][BSP_UART_MAX_DATA_SIZE] __attribute__((aligned(32)));
static uint8_t UsesDMA(UART_Port port)
{
    return port == UART_PORT_1 || port == UART_PORT_5 || port == UART_PORT_7 || port == UART_PORT_10;
}
static UART_Status FromHAL(HAL_StatusTypeDef status)
{
    if (status == HAL_OK) return UART_STATUS_OK;
    if (status == HAL_BUSY) return UART_STATUS_BUSY;
    return UART_STATUS_HAL_ERROR;
}

static UART_Status StartReceive(UART_Port port)
{
    if (!UsesDMA(port))
        return FromHAL(HAL_UARTEx_ReceiveToIdle_IT(ports[port].handle, rx_data[port], BSP_UART_MAX_DATA_SIZE));
    if (ports[port].handle->hdmarx == NULL ||
        ports[port].handle->hdmarx->Init.Mode != DMA_CIRCULAR) return UART_STATUS_HAL_ERROR;
    ports[port].rx_position = 0;
#if defined(__DCACHE_PRESENT) && (__DCACHE_PRESENT == 1U)
    /* Cache presence does not mean it has been initialized and enabled. */
    if ((SCB->CCR & SCB_CCR_DC_Msk) != 0U)
    {
        SCB_CleanInvalidateDCache_by_Addr((uint32_t *)rx_data[port], BSP_UART_MAX_DATA_SIZE);
    }
#endif
    return FromHAL(HAL_UARTEx_ReceiveToIdle_DMA(ports[port].handle, rx_data[port], BSP_UART_MAX_DATA_SIZE));
}

static UART_Status UART5HardwareInit(void)
{
    GPIO_InitTypeDef gpio = {0};
    RCC_PeriphCLKInitTypeDef clock = {0};

    if (huart5.Instance != NULL) return UART_STATUS_OK;
    clock.PeriphClockSelection = RCC_PERIPHCLK_UART5;
    clock.Usart234578ClockSelection = RCC_USART234578CLKSOURCE_D2PCLK1;
    if (HAL_RCCEx_PeriphCLKConfig(&clock) != HAL_OK) return UART_STATUS_HAL_ERROR;
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_UART5_CLK_ENABLE();
    __HAL_RCC_DMA1_CLK_ENABLE();

    gpio.Pin = GPIO_PIN_2;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    gpio.Alternate = GPIO_AF8_UART5;
    HAL_GPIO_Init(GPIOD, &gpio);

    huart5.Instance = UART5;
    hdma_uart5_rx.Instance = DMA1_Stream1;
    hdma_uart5_rx.Init.Request = DMA_REQUEST_UART5_RX;
    hdma_uart5_rx.Init.Direction = DMA_PERIPH_TO_MEMORY;
    hdma_uart5_rx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_uart5_rx.Init.MemInc = DMA_MINC_ENABLE;
    hdma_uart5_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_uart5_rx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
    hdma_uart5_rx.Init.Mode = DMA_CIRCULAR;
    hdma_uart5_rx.Init.Priority = DMA_PRIORITY_VERY_HIGH;
    hdma_uart5_rx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_uart5_rx) != HAL_OK) return UART_STATUS_HAL_ERROR;
    __HAL_LINKDMA(&huart5, hdmarx, hdma_uart5_rx);

    HAL_NVIC_SetPriority(DMA1_Stream1_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(DMA1_Stream1_IRQn);
    HAL_NVIC_SetPriority(UART5_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(UART5_IRQn);
    return UART_STATUS_OK;
}

UART_Status UARTRegisterWithFormat(ModuleIndex index, UART_Port port, uint32_t baudrate,
                                   UART_Format format, UART_RxCallback callback)
{
    if ((uint32_t)index >= MODULE_COUNT || (uint32_t)port >= UART_PORT_COUNT || baudrate == 0 || baudrate > 12500000U)
        return UART_STATUS_INVALID_ARGUMENT;
    if ((uint32_t)format > UART_FORMAT_8E2) return UART_STATUS_INVALID_ARGUMENT;
    if (ports[port].registered) return UART_STATUS_ALREADY_REGISTERED;
    for (uint32_t i = 0; i < UART_PORT_COUNT; ++i)
        if (ports[i].registered && ports[i].index == index) return UART_STATUS_DUPLICATE_DEVICE;
    ports[port].index = index;
    ports[port].baudrate = baudrate;
    ports[port].format = format;
    ports[port].callback = callback;
    ports[port].registered = 1;
    return UART_STATUS_OK;
}

UART_Status UARTRegister(ModuleIndex index, UART_Port port, uint32_t baudrate, UART_RxCallback callback)
{
    return UARTRegisterWithFormat(index, port, baudrate, UART_FORMAT_8N1, callback);
}

UART_Status UARTInit(UART_Port port)
{
    UART_Status status;
    UART_HandleTypeDef *handle;
    if ((uint32_t)port >= UART_PORT_COUNT) return UART_STATUS_INVALID_ARGUMENT;
    if (!ports[port].registered) return UART_STATUS_NOT_REGISTERED;
    handle = ports[port].handle;
    if (!ports[port].initialized)
    {
        if (port == UART_PORT_5)
        {
            status = UART5HardwareInit();
            if (status != UART_STATUS_OK) return status;
        }
        UART_InitTypeDef previous_config = handle->Init;
        if (handle->Instance == NULL) return UART_STATUS_NOT_STARTED;
        if (port != UART_PORT_5 &&
            (handle->gState != HAL_UART_STATE_READY || handle->RxState != HAL_UART_STATE_READY))
            return UART_STATUS_BUSY;
        handle->Init.BaudRate = ports[port].baudrate;
        handle->Init.WordLength = ports[port].format == UART_FORMAT_8N1 ? UART_WORDLENGTH_8B : UART_WORDLENGTH_9B;
        handle->Init.StopBits = ports[port].format == UART_FORMAT_8E2 ? UART_STOPBITS_2 : UART_STOPBITS_1;
        handle->Init.Parity = ports[port].format == UART_FORMAT_8N1 ? UART_PARITY_NONE : UART_PARITY_EVEN;
        handle->Init.Mode = port == UART_PORT_5 ? UART_MODE_RX : UART_MODE_TX_RX;
        handle->Init.HwFlowCtl = UART_HWCONTROL_NONE;
        status = FromHAL(HAL_UART_Init(handle));
        if (status != UART_STATUS_OK)
        {
            // HAL配置失败可能留下BUSY状态；尝试恢复MX生成的旧配置。
            handle->Init = previous_config;
            (void)HAL_UART_Init(handle);
            return status;
        }
        ports[port].initialized = 1;
    }
    if (ports[port].callback != NULL && handle->RxState == HAL_UART_STATE_READY)
    {
        ports[port].rx_status = StartReceive(port);
        return ports[port].rx_status;
    }
    return UART_STATUS_OK;
}

UART_Status UARTTransmit(UART_Port port, const uint8_t data[], uint16_t length)
{
    UART_Status status;
    if ((uint32_t)port >= UART_PORT_COUNT || length > BSP_UART_MAX_DATA_SIZE ||
        (data == NULL && length != 0)) return UART_STATUS_INVALID_ARGUMENT;
    if (!ports[port].initialized) return UART_STATUS_NOT_STARTED;
    if (length == 0) return UART_STATUS_OK;
    if (ports[port].tx_busy) return UART_STATUS_BUSY;
    memcpy(ports[port].tx_data, data, length);
    ports[port].tx_busy = 1;
    status = FromHAL(HAL_UART_Transmit_IT(ports[port].handle, ports[port].tx_data, length));
    if (status != UART_STATUS_OK) ports[port].tx_busy = 0;
    return status;
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *handle)
{
    for (uint32_t i = 0; i < UART_PORT_COUNT; ++i)
        if (ports[i].handle == handle) { ports[i].tx_busy = 0; break; }
}

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *handle, uint16_t size)
{
    for (uint32_t i = 0; i < UART_PORT_COUNT; ++i)
    {
        if (ports[i].handle != handle || !ports[i].initialized || ports[i].callback == NULL) continue;
        UART_RxFrame frame = {.index=ports[i].index, .port=(UART_Port)i};
        if (UsesDMA((UART_Port)i))
        {
            // 实时位置避免IDLE先处理、旧HT后处理时重复交付。
            uint16_t position = BSP_UART_MAX_DATA_SIZE - __HAL_DMA_GET_COUNTER(handle->hdmarx);
            if (position == 0) position = BSP_UART_MAX_DATA_SIZE;
            uint16_t previous = ports[i].rx_position;
            if (position > BSP_UART_MAX_DATA_SIZE || position == previous) break;
#if defined(__DCACHE_PRESENT) && (__DCACHE_PRESENT == 1U)
            if ((SCB->CCR & SCB_CCR_DC_Msk) != 0U)
            {
                SCB_InvalidateDCache_by_Addr((uint32_t *)rx_data[i], BSP_UART_MAX_DATA_SIZE);
            }
#endif
            if (position > previous)
            {
                frame.length = position - previous;
                memcpy(frame.data, rx_data[i] + previous, frame.length);
            }
            else
            {
                uint16_t tail = BSP_UART_MAX_DATA_SIZE - previous;
                frame.length = tail + position;
                memcpy(frame.data, rx_data[i] + previous, tail);
                memcpy(frame.data + tail, rx_data[i], position);
            }
            ports[i].rx_position = position;
        }
        else
        {
            if (size <= BSP_UART_MAX_DATA_SIZE)
            {
                frame.length = size;
                memcpy(frame.data, rx_data[i], size);
            }
            ports[i].rx_status = StartReceive((UART_Port)i);
        }
        if (frame.length)
        {
            DetectUpdate(ports[i].index);
            ports[i].callback(frame);
        }
        break;
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *handle)
{
    for (uint32_t i = 0; i < UART_PORT_COUNT; ++i)
        if (ports[i].handle == handle && ports[i].initialized && ports[i].callback != NULL)
        {
            // ORE等错误会终止接收；非终止错误保留HAL正在进行的接收。
            if (handle->RxState == HAL_UART_STATE_READY)
                ports[i].rx_status = StartReceive((UART_Port)i);
            break;
        }
}

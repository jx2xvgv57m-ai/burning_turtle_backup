#ifndef TEST_CAPACITY_FDCAN_H
#define TEST_CAPACITY_FDCAN_H
#include <stdint.h>
#include <string.h>
typedef struct { struct { uint32_t StdFiltersNbr; } Init; } FDCAN_HandleTypeDef;
typedef struct { uint32_t IdType,FilterIndex,FilterType,FilterConfig,FilterID1,FilterID2; } FDCAN_FilterTypeDef;
typedef struct { uint32_t IdType,TxFrameType,ErrorStateIndicator,BitRateSwitch,FDFormat,
    TxEventFifoControl,Identifier,DataLength,RxFrameType; } FDCAN_TxHeaderTypeDef;
typedef FDCAN_TxHeaderTypeDef FDCAN_RxHeaderTypeDef;
extern FDCAN_HandleTypeDef hfdcan1,hfdcan2,hfdcan3;
enum { HAL_OK=0, FDCAN_RX_FIFO0=0, FDCAN_RX_FIFO1=1, FDCAN_STANDARD_ID=0,
    FDCAN_FILTER_RANGE=0,FDCAN_FILTER_TO_RXFIFO0=0,FDCAN_FILTER_TO_RXFIFO1=1,
    FDCAN_REJECT=0,FDCAN_REJECT_REMOTE=0,FDCAN_IT_RX_FIFO0_NEW_MESSAGE=1,
    FDCAN_IT_RX_FIFO1_NEW_MESSAGE=2,FDCAN_IT_TX_FIFO_EMPTY=4,FDCAN_DATA_FRAME=0,
    FDCAN_ESI_ACTIVE=0,FDCAN_BRS_OFF=0,FDCAN_CLASSIC_CAN=0,FDCAN_NO_TX_EVENTS=0,
    FDCAN_DLC_BYTES_0=0,FDCAN_DLC_BYTES_1=1,FDCAN_DLC_BYTES_2=2,
    FDCAN_DLC_BYTES_3=3,FDCAN_DLC_BYTES_4=4,FDCAN_DLC_BYTES_5=5,
    FDCAN_DLC_BYTES_6=6,FDCAN_DLC_BYTES_7=7,FDCAN_DLC_BYTES_8=8 };
static uint32_t mask, pending, test_rx_id;
static inline uint32_t __get_PRIMASK(void) { return mask; }
static inline void __disable_irq(void) { mask=1; }
static inline void __set_PRIMASK(uint32_t v) { mask=v; }
static inline void __DSB(void) { }
static inline void __ISB(void) { }
static inline int HAL_FDCAN_ConfigFilter(FDCAN_HandleTypeDef *h,FDCAN_FilterTypeDef *f) { (void)h;(void)f;return HAL_OK; }
static inline int HAL_FDCAN_ConfigGlobalFilter(FDCAN_HandleTypeDef *h,uint32_t a,uint32_t b,uint32_t c,uint32_t d)
{ (void)h;(void)a;(void)b;(void)c;(void)d;return HAL_OK; }
static inline int HAL_FDCAN_ActivateNotification(FDCAN_HandleTypeDef *h,uint32_t a,uint32_t b)
{ (void)h;(void)a;(void)b;return HAL_OK; }
static inline int HAL_FDCAN_Start(FDCAN_HandleTypeDef *h) { (void)h;return HAL_OK; }
static inline uint32_t HAL_FDCAN_GetTxFifoFreeLevel(FDCAN_HandleTypeDef *h) { (void)h;return 0; }
static inline int HAL_FDCAN_AddMessageToTxFifoQ(FDCAN_HandleTypeDef *h,FDCAN_TxHeaderTypeDef *t,uint8_t *d)
{ (void)h;(void)t;(void)d;return HAL_OK; }
static inline uint32_t HAL_FDCAN_GetRxFifoFillLevel(FDCAN_HandleTypeDef *h,uint32_t f)
{ (void)h;(void)f;return pending; }
static inline int HAL_FDCAN_GetRxMessage(FDCAN_HandleTypeDef *h,uint32_t f,FDCAN_RxHeaderTypeDef *r,uint8_t *d)
{ (void)h;(void)f;memset(r,0,sizeof(*r));r->Identifier=test_rx_id;r->DataLength=1;d[0]=42;pending=0;return HAL_OK; }
#endif

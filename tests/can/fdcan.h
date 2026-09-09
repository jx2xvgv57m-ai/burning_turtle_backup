#ifndef MOCK_FDCAN_H
#define MOCK_FDCAN_H
#include <stdint.h>
#define FDCAN_RX_FIFO0 100U
#define FDCAN_RX_FIFO1 101U
#define FDCAN_DLC_BYTES_0 0U
#define FDCAN_DLC_BYTES_1 1U
#define FDCAN_DLC_BYTES_2 2U
#define FDCAN_DLC_BYTES_3 3U
#define FDCAN_DLC_BYTES_4 4U
#define FDCAN_DLC_BYTES_5 5U
#define FDCAN_DLC_BYTES_6 6U
#define FDCAN_DLC_BYTES_7 7U
#define FDCAN_DLC_BYTES_8 8U
#define FDCAN_STANDARD_ID 102U
#define FDCAN_FILTER_RANGE 103U
#define FDCAN_FILTER_TO_RXFIFO0 104U
#define FDCAN_FILTER_TO_RXFIFO1 105U
#define FDCAN_REJECT 106U
#define FDCAN_REJECT_REMOTE 107U
#define FDCAN_IT_RX_FIFO0_NEW_MESSAGE 108U
#define FDCAN_IT_RX_FIFO1_NEW_MESSAGE 109U
#define FDCAN_IT_TX_FIFO_EMPTY 110U
#define FDCAN_DATA_FRAME 111U
#define FDCAN_ESI_ACTIVE 112U
#define FDCAN_BRS_OFF 113U
#define FDCAN_CLASSIC_CAN 114U
#define FDCAN_NO_TX_EVENTS 115U
#define HAL_OK 0
#define HAL_ERROR 1
typedef struct { struct { uint32_t StdFiltersNbr; } Init; } FDCAN_HandleTypeDef;
typedef struct { uint32_t IdType,FilterIndex,FilterType,FilterConfig,FilterID1,FilterID2; } FDCAN_FilterTypeDef;
typedef struct { uint32_t IdType,TxFrameType,ErrorStateIndicator,BitRateSwitch,FDFormat,TxEventFifoControl,Identifier,DataLength; } FDCAN_TxHeaderTypeDef;
typedef struct { uint32_t IdType,RxFrameType,FDFormat,Identifier,DataLength; } FDCAN_RxHeaderTypeDef;
extern FDCAN_HandleTypeDef hfdcan1,hfdcan2,hfdcan3;
static inline uint32_t __get_PRIMASK(void){return 0;}
static inline void __disable_irq(void){}
static inline void __DSB(void){}
static inline void __ISB(void){}
static inline void __set_PRIMASK(uint32_t x){(void)x;}
int HAL_FDCAN_ConfigFilter(FDCAN_HandleTypeDef*,FDCAN_FilterTypeDef*);
int HAL_FDCAN_ConfigGlobalFilter(FDCAN_HandleTypeDef*,uint32_t,uint32_t,uint32_t,uint32_t);
int HAL_FDCAN_ActivateNotification(FDCAN_HandleTypeDef*,uint32_t,uint32_t);
int HAL_FDCAN_Start(FDCAN_HandleTypeDef*);
uint32_t HAL_FDCAN_GetTxFifoFreeLevel(FDCAN_HandleTypeDef*);
int HAL_FDCAN_AddMessageToTxFifoQ(FDCAN_HandleTypeDef*,FDCAN_TxHeaderTypeDef*,uint8_t*);
uint32_t HAL_FDCAN_GetRxFifoFillLevel(FDCAN_HandleTypeDef*,uint32_t);
int HAL_FDCAN_GetRxMessage(FDCAN_HandleTypeDef*,uint32_t,FDCAN_RxHeaderTypeDef*,uint8_t*);
#endif

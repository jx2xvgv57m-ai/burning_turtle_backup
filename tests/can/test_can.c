#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../../USER/BSP/Can/bsp_can.c"
FDCAN_HandleTypeDef hfdcan1={{1}},hfdcan2={{1}},hfdcan3={{1}};
static int fail_start,tx_free,tx_count,pending,rx_calls[2];
static uint8_t last_data[8];
static FDCAN_RxHeaderTypeDef incoming;
int HAL_FDCAN_ConfigFilter(FDCAN_HandleTypeDef*h,FDCAN_FilterTypeDef*f){return HAL_OK;}
int HAL_FDCAN_ConfigGlobalFilter(FDCAN_HandleTypeDef*h,uint32_t a,uint32_t b,uint32_t c,uint32_t d){return HAL_OK;}
int HAL_FDCAN_ActivateNotification(FDCAN_HandleTypeDef*h,uint32_t a,uint32_t b){return HAL_OK;}
int HAL_FDCAN_Start(FDCAN_HandleTypeDef*h){return fail_start?HAL_ERROR:HAL_OK;}
uint32_t HAL_FDCAN_GetTxFifoFreeLevel(FDCAN_HandleTypeDef*h){return tx_free;}
int HAL_FDCAN_AddMessageToTxFifoQ(FDCAN_HandleTypeDef*h,FDCAN_TxHeaderTypeDef*t,uint8_t*d){assert(t->Identifier==0x200); memcpy(last_data,d,8); ++tx_count; return HAL_OK;}
uint32_t HAL_FDCAN_GetRxFifoFillLevel(FDCAN_HandleTypeDef*h,uint32_t f){return pending;}
int HAL_FDCAN_GetRxMessage(FDCAN_HandleTypeDef*h,uint32_t f,FDCAN_RxHeaderTypeDef*r,uint8_t*d){*r=incoming;memset(d,0x42,incoming.DataLength>8?64:incoming.DataLength);--pending;return HAL_OK;}
static void receive(CAN_RxFrame f){assert(f.id==0x201);assert(f.length==2);assert(f.data[0]==0x42);assert(f.data[2]==0);++rx_calls[f.bus];}
int main(void){
 uint8_t data[8]={7};
 assert(CANInit(CAN_BUS_COUNT)==CAN_STATUS_INVALID_ARGUMENT);
 assert(CANRegisterRx(CAN_BUS_1,0x800,receive)==CAN_STATUS_INVALID_ARGUMENT);
 assert(CANRegisterRx(CAN_BUS_1,0x201,NULL)==CAN_STATUS_INVALID_ARGUMENT);
 assert(CANRegisterRx(CAN_BUS_1,0x201,receive)==CAN_STATUS_OK);
 assert(CANRegisterRx(CAN_BUS_1,0x201,receive)==CAN_STATUS_DUPLICATE_ID);
 assert(CANRegisterRx(CAN_BUS_2,0x201,receive)==CAN_STATUS_OK);
 assert(CANTransmit(CAN_BUS_1,0x200,data,8)==CAN_STATUS_NOT_STARTED);
 fail_start=1;assert(CANInit(CAN_BUS_1)==CAN_STATUS_HAL_ERROR);fail_start=0;
 assert(CANInit(CAN_BUS_1)==CAN_STATUS_OK);assert(CANInit(CAN_BUS_2)==CAN_STATUS_OK);
 assert(CANTransmit(CAN_BUS_1,0x800,data,8)==CAN_STATUS_INVALID_ARGUMENT);
 assert(CANTransmit(CAN_BUS_1,0x200,NULL,8)==CAN_STATUS_INVALID_ARGUMENT);
 assert(CANTransmit(CAN_BUS_1,0x200,data,9)==CAN_STATUS_INVALID_ARGUMENT);
 for(int i=0;i<16;++i)assert(CANTransmit(CAN_BUS_1,0x200,data,8)==CAN_STATUS_OK);
 data[0]=99;assert(CANInit(CAN_BUS_1)==CAN_STATUS_OK);
 assert(CANTransmit(CAN_BUS_1,0x200,data,8)==CAN_STATUS_QUEUE_FULL);
 assert(CANGetTxDropCount(CAN_BUS_1)==1);
 tx_free=1;HAL_FDCAN_TxFifoEmptyCallback(&hfdcan1);assert(tx_count==16);assert(last_data[0]==7);
 incoming=(FDCAN_RxHeaderTypeDef){FDCAN_STANDARD_ID,FDCAN_DATA_FRAME,FDCAN_CLASSIC_CAN,0x201,2};
 pending=2;HAL_FDCAN_RxFifo0Callback(&hfdcan1,FDCAN_IT_RX_FIFO0_NEW_MESSAGE);assert(rx_calls[0]==2);
 pending=1;HAL_FDCAN_RxFifo1Callback(&hfdcan2,FDCAN_IT_RX_FIFO1_NEW_MESSAGE);assert(rx_calls[1]==1);
 incoming.Identifier=0x202;pending=1;CANReceive(&hfdcan1,FDCAN_RX_FIFO0);assert(rx_calls[0]==2);
 incoming.Identifier=0x201;incoming.DataLength=15;pending=1;CANReceive(&hfdcan1,FDCAN_RX_FIFO0);assert(rx_calls[0]==2);
 for(int i=0;i<14;++i)assert(CANRegisterRx(CAN_BUS_3,i,receive)==CAN_STATUS_OK);
 assert(CANRegisterRx(CAN_BUS_3,20,receive)==CAN_STATUS_NO_RESOURCE);
 puts("PASS: validation, init failure, routing, capacity, queue copy/full/drain, oversized RX");
}

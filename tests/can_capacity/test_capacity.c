#include <assert.h>
#include <stdio.h>
#include "../../USER/BSP/Can/bsp_can.c"
FDCAN_HandleTypeDef hfdcan1={.Init={1}},hfdcan2={.Init={1}},hfdcan3={.Init={1}};
static unsigned received;
static void Receive(CAN_RxFrame frame)
{
    assert(frame.id==test_rx_id && frame.data[0]==42);
    ++received;
}
int main(void)
{
    // 真实BSP实现：三条总线共享容量，同一总线可超过16条路由。
    for(uint32_t i=0;i<BSP_CAN_MAX_RX_ROUTES;++i)
        assert(CANRegisterRx((CAN_Bus)(i%3),0x100+i/3,Receive)==CAN_STATUS_OK);
    assert(CANRegisterRx(CAN_BUS_1,0x100,Receive)==CAN_STATUS_DUPLICATE_ID);
    assert(CANRegisterRx(CAN_BUS_1,0x700,Receive)==CAN_STATUS_NO_RESOURCE);
    uint32_t last=BSP_CAN_MAX_RX_ROUTES-1;
    FDCAN_HandleTypeDef *handles[]={&hfdcan1,&hfdcan2,&hfdcan3};
    test_rx_id=0x100+last/3;
    pending=1;
    HAL_FDCAN_RxFifo0Callback(handles[last%3],FDCAN_IT_RX_FIFO0_NEW_MESSAGE);
    assert(received==1 && mask==0);
    assert(CANInit(CAN_BUS_1)==CAN_STATUS_OK);
    for(unsigned i=0;i<BSP_CAN_TX_QUEUE_SIZE;++i)
        assert(CANTransmit(CAN_BUS_1,0x200,NULL,0)==CAN_STATUS_OK);
    assert(CANTransmit(CAN_BUS_1,0x200,NULL,0)==CAN_STATUS_QUEUE_FULL);
    assert(CANGetTxDropCount(CAN_BUS_1)==1);
    printf("BSP %u routes / independent TX queue tests passed\n",BSP_CAN_MAX_RX_ROUTES);
    return 0;
}

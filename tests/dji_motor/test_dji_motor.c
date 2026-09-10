#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "dji_motor.h"

static struct { CAN_Bus bus; uint32_t id; CAN_RxCallback callback; } routes[16];
static unsigned route_count, init_count, tx_count;
static CAN_Status register_result;
static CAN_Status init_result[CAN_BUS_COUNT], tx_result[CAN_BUS_COUNT];
static struct { CAN_Bus bus; uint32_t id; uint8_t data[8]; } sent[16];

CAN_Status CANInit(CAN_Bus bus) { ++init_count; return init_result[bus]; }
CAN_Status CANRegisterRx(CAN_Bus bus, uint32_t id, CAN_RxCallback callback)
{
    if (register_result != CAN_STATUS_OK) return register_result;
    for (unsigned i = 0; i < route_count; ++i)
        if (routes[i].bus == bus && routes[i].id == id) return CAN_STATUS_DUPLICATE_ID;
    if (route_count == 16) return CAN_STATUS_NO_RESOURCE;
    routes[route_count].bus = bus;
    routes[route_count].id = id;
    routes[route_count++].callback = callback;
    return CAN_STATUS_OK;
}
CAN_Status CANTransmit(CAN_Bus bus, uint32_t id, const uint8_t data[], uint8_t length)
{
    assert(length == 8 && tx_count < 16);
    sent[tx_count].bus = bus;
    sent[tx_count].id = id;
    memcpy(sent[tx_count++].data, data, 8);
    return tx_result[bus];
}
static void Feed(CAN_Bus bus, uint32_t id, uint16_t ecd)
{
    CAN_RxFrame frame = {.bus=bus, .id=id, .length=8,
        .data={(uint8_t)(ecd>>8), (uint8_t)ecd, 0xFF,0x9C,0xFB,0x2E,55,0}};
    for (unsigned i=0; i<route_count; ++i)
        if (routes[i].bus==bus && routes[i].id==id) routes[i].callback(frame);
}
static int Value(unsigned frame, unsigned slot)
{
    unsigned v = ((unsigned)sent[frame].data[slot*2]<<8) | sent[frame].data[slot*2+1];
    return v >= 32768 ? (int)v - 65536 : (int)v;
}
int main(void)
{
    assert(DJIMotorInit()==CAN_STATUS_OK && init_count==0);
    assert(DJIMotorTransmit()==CAN_STATUS_OK && tx_count==0);
    enum { a=7, b=2, c=15, d=0, e=10 };
    assert(DJIMotorRegister(a,CAN_BUS_1,DJI_GM6020,8)==CAN_STATUS_INVALID_ARGUMENT);
    assert(DJIMotorRegister(a,CAN_BUS_1,DJI_M3508,0)==CAN_STATUS_INVALID_ARGUMENT);
    assert(DJIMotorRegister(a,CAN_BUS_COUNT,DJI_M3508,1)==CAN_STATUS_INVALID_ARGUMENT);
    assert(DJIMotorRegister(a,CAN_BUS_1,(DJI_MotorType)-1,1)==CAN_STATUS_INVALID_ARGUMENT);
    assert(DJIMotorRegister(DJI_MOTOR_MAX_COUNT,CAN_BUS_1,DJI_M3508,1)==CAN_STATUS_INVALID_ARGUMENT);
    assert(DJIMotorRegister((uint32_t)-1,CAN_BUS_1,DJI_M3508,1)==CAN_STATUS_INVALID_ARGUMENT);
    register_result=CAN_STATUS_NO_RESOURCE;
    assert(DJIMotorRegister(a,CAN_BUS_1,DJI_M3508,1)==CAN_STATUS_NO_RESOURCE);
    register_result=CAN_STATUS_OK;
    assert(DJIMotorRegister(a,CAN_BUS_1,DJI_M2006,1)==CAN_STATUS_OK);
    assert(DJIMotorRegister(b,CAN_BUS_1,DJI_M3508,4)==CAN_STATUS_OK);
    assert(DJIMotorRegister(c,CAN_BUS_1,DJI_M3508,5)==CAN_STATUS_OK);
    // 新硬件但重复软件编号不能覆盖已有绑定，也不能占用BSP路由。
    assert(DJIMotorRegister(a,CAN_BUS_3,DJI_M3508,2)==CAN_STATUS_DUPLICATE_ID);
    assert(DJIMotorRegister(d,CAN_BUS_1,DJI_GM6020,1)==CAN_STATUS_DUPLICATE_ID);
    assert(DJIMotorRegister(d,CAN_BUS_1,DJI_M3508,1)==CAN_STATUS_DUPLICATE_ID);
    assert(DJIMotorRegister(d,CAN_BUS_2,DJI_GM6020,1)==CAN_STATUS_OK);
    assert(DJIMotorRegister(e,CAN_BUS_3,DJI_GM6020,7)==CAN_STATUS_OK);
    assert(route_count==5);
    init_result[0]=CAN_STATUS_HAL_ERROR;
    assert(DJIMotorInit()==CAN_STATUS_HAL_ERROR && init_count==3);
    init_result[0]=CAN_STATUS_OK;
    assert(DJIMotorInit()==CAN_STATUS_OK && init_count==6);
    Feed(CAN_BUS_1,0x201,8000);
    assert(dji_motor_measure[a].total_ecd==8000 && dji_motor_measure[a].round_cnt==0);
    assert(dji_motor_measure[a].speed_rpm==-100 && dji_motor_measure[a].given_current==-1234);
    Feed(CAN_BUS_1,0x201,100);
    assert(dji_motor_measure[a].total_ecd==8292);
    Feed(CAN_BUS_1,0x201,8000);
    assert(dji_motor_measure[a].total_ecd==8000);
    Feed(CAN_BUS_1,0x205,0);
    Feed(CAN_BUS_2,0x205,4100);
    assert(dji_motor_measure[c].ecd==0 && dji_motor_measure[d].ecd==4100);
    Feed(CAN_BUS_3,0x20B,8191);
    assert(dji_motor_measure[e].ecd==8191);
    Feed(CAN_BUS_3,0x20B,8192);
    assert(dji_motor_measure[e].ecd==8191);
    CAN_RxFrame bad={.bus=CAN_BUS_1,.id=0x201,.length=7};
    routes[0].callback(bad);
    assert(dji_motor_measure[a].ecd==8000);

    dji_motor_output[a]=20000; dji_motor_output[b]=-20000;
    dji_motor_output[c]=1234; dji_motor_output[d]=32767; dji_motor_output[e]=-32768;
    dji_motor_output[1]=12345; // 未注册编号即使填写输出也不应发送
    assert(DJIMotorTransmit()==CAN_STATUS_OK && tx_count==4);
    assert(sent[0].bus==CAN_BUS_1 && sent[0].id==0x200);
    assert(Value(0,0)==10000 && Value(0,1)==0 && Value(0,2)==0 && Value(0,3)==-16384);
    assert(sent[1].id==0x1FF && Value(1,0)==1234);
    assert(sent[2].bus==CAN_BUS_2 && sent[2].id==0x1FF && Value(2,0)==30000);
    assert(sent[3].bus==CAN_BUS_3 && sent[3].id==0x2FF && Value(3,2)==-30000 && Value(3,3)==0);
    assert(dji_motor_output[a]==20000); // 限幅不改上层给定
    memset(dji_motor_output,0,sizeof(dji_motor_output));
    tx_count=0; tx_result[0]=CAN_STATUS_QUEUE_FULL; tx_result[1]=CAN_STATUS_HAL_ERROR;
    assert(DJIMotorTransmit()==CAN_STATUS_QUEUE_FULL && tx_count==4);
    for(unsigned i=0;i<tx_count;++i) for(unsigned j=0;j<8;++j) assert(sent[i].data[j]==0);
    tx_count=0; tx_result[0]=CAN_STATUS_OK;
    assert(DJIMotorTransmit()==CAN_STATUS_HAL_ERROR && tx_count==4);

    // 将其余固定软件编号填满；失败注册不占用软件编号。
    unsigned index=0;
    for(unsigned bus=0;bus<3;++bus)
        for(unsigned id=1;id<=8;++id)
        {
            while(index==a || index==b || index==c || index==d || index==e) ++index;
            if(index>=DJI_MOTOR_MAX_COUNT) break;
            if(DJIMotorRegister(index,(CAN_Bus)bus,DJI_M3508,(uint8_t)id)==CAN_STATUS_OK) ++index;
        }
    assert(route_count==16);
    assert(DJIMotorRegister(a,CAN_BUS_3,DJI_GM6020,6)==CAN_STATUS_DUPLICATE_ID);
    puts("DJI registration/group transmit tests passed");
    return 0;
}

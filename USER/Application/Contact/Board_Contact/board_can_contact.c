//
// Created by 51791 on 2026/9/20.
//

#include "board_can_contact.h"

#include <stdbool.h>
#include "board_contact.h"
#include "board_protocol.h"
#include "cmsis_os.h"
#include "FS_16/fs_16.h"
/*********************************************************************************************************
*                                              内部函数声明
*********************************************************************************************************/
bool BoardContact_init(void);
void BoardContact_Send(void);


/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
bool BoardContact_init_flag = false;
Chassis_info_pack1_t Chassis_info_pack1;
Gimbal_info_pack1_t Gimbal_info_pack1;
Gimbal_DETECT_info_t Gimbal_DETECT_info;
/*********************************************************************************************************
*                                              内部变量
*********************************************************************************************************/
BoardContactPacket board_contact_packet;
BoardContactPacket board_contact_packet1;
BoardContactPacket board_contact_packet2;

/*********************************************************************************************************
*                                              函数实现
*********************************************************************************************************/
void BoardContactTask(void const *argument) {
    (void)argument;
    BoardContact_init_flag = BoardContact_init();
    for (;;) {
        // 这里可以添加板间通信的处理逻辑
        BoardContact_Send();
        osDelay(10); // 延迟以避免占用过多CPU资源
    }
}
bool BoardContact_init() {
    /*****************************************
     * @brief 云台通信协议包
     *****************************************/
    board_contact_packet1 = (BoardContactPacket){
        .bus = CAN_BUS_3,
        .id = GIMBAL_DETEDCT_ID,
        .sender = SENDER_GIMBAL,
        .data =  &Gimbal_DETECT_info,
        .length = sizeof(Gimbal_DETECT_info)
      };//云台检测信息包
    BoardContactRegister(&board_contact_packet1);
   


    return true;
}

void BoardContact_Send() {
    // 发送板间通信数据

    BoardContactTransmit(&board_contact_packet1);

}

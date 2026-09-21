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
void BoardContact_init(void);
void BoardContact_ctrl(void);


/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
bool BoardContact_init_flag = false;
Chassis_info_pack1_t Chassis_info_pack1;
Gimbal_info_pack1_t Gimbal_info_pack1;
BoardContactPacket board_contact_packet;
BoardContactPacket board_contact_packet1;
BoardContactPacket board_contact_packet2;

/*********************************************************************************************************
*                                              内部变量
*********************************************************************************************************/
void BoardContactTask(void const *argument) {
    (void)argument;
    BoardContact_init();
    for (;;) {
        // 这里可以添加板间通信的处理逻辑
        BoardContactTransmit(&board_contact_packet);
        BoardContactTransmit(&board_contact_packet1);
        BoardContactTransmit(&board_contact_packet2);
        osDelay(10); // 延迟以避免占用过多CPU资源
    }
}

void BoardContact_init() {



    board_contact_packet1 = (BoardContactPacket){
        .bus = CAN_BUS_3,
        .id = 0x101,
        .sender = SENDER_CHASSIS,
        .data =  &Chassis_info_pack1,
        .length = sizeof(Chassis_info_pack1)
      };

    board_contact_packet2 = (BoardContactPacket){
        .bus = CAN_BUS_3,
        .id = 0x102,
        .sender = SENDER_GIMBAL,
        .data =  &Gimbal_info_pack1,
        .length = sizeof(Gimbal_info_pack1)
      };


    BoardContactRegister(&board_contact_packet);
    BoardContactRegister(&board_contact_packet1);
    BoardContactRegister(&board_contact_packet2);
    BoardContact_init_flag = true;
}

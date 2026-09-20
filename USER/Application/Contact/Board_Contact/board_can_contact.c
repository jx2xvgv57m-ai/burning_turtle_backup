//
// Created by 51791 on 2026/9/20.
//

#include "board_can_contact.h"

#include <stdbool.h>
#include "board_contact.h"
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
BoardContactPacket board_contact_packet;
/*********************************************************************************************************
*                                              内部变量
*********************************************************************************************************/
void BoardContactTask(void const *argument) {
    (void)argument;
    BoardContact_init();
    for (;;) {
        // 这里可以添加板间通信的处理逻辑
        BoardContactTransmit(&board_contact_packet);
        osDelay(10); // 延迟以避免占用过多CPU资源
    }
}

void BoardContact_init() {

    board_contact_packet = (BoardContactPacket){
        .bus = CAN_BUS_3,
        .id = 0x100,
        .sender = SENDER_CHASSIS,
        .data =  &remote_fs16.channel[0],
        .length = sizeof(remote_fs16.channel[0])
      };


    BoardContactRegister(&board_contact_packet);
    BoardContact_init_flag = true;
}
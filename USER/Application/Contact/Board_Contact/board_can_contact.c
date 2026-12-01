//
// Created by 51791 on 2026/9/20.
//

#include "board_can_contact.h"

#include <stdbool.h>
#include "board_contact.h"
#include "board_protocol.h"
#include "cmsis_os.h"
#include "FS_16/fs_16.h"
#include "detect.h"
#include "dm_motor.h"
/*********************************************************************************************************
*                                              内部函数声明
*********************************************************************************************************/
bool BoardContact_init(void);
void BoardContact_Send(void);
void Gimbal_send_message_update(void);
void Gimbal_recive_message_update(void);
void Chassis_send_message_update(void);
void Chassis_recive_message_update(void);
void message_update(void);
void Gimbal_raw_message_update(void);

/*********************************************************************************************************
*                                              外部变量
*********************************************************************************************************/
bool BoardContact_init_flag = false;

extern robot_ctrl_t robot_ctrl; 
extern robot_info_t robot_info;

Gimbal_DETECT_info_t Gimbal_DETECT_info;
Chassis_ctrl_info1 chassis_ctrl_info1;
Chassis_ctrl_info2 chassis_ctrl_info2;

Gimbal_MotorRaw gimbal_raw_down_pitch;
Gimbal_MotorRaw gimbal_raw_up_pitch;
Gimbal_MotorRaw gimbal_raw_yaw;
/*********************************************************************************************************
*                                              内部变量
*********************************************************************************************************/
BoardContactPacket board_contact_packet1;
BoardContactPacket board_contact_packet2;
BoardContactPacket board_contact_packet3;
BoardContactPacket board_contact_packet4;

BoardContactPacket board_contact_packet5;
BoardContactPacket board_contact_packet6;
/*********************************************************************************************************
*                                              函数实现
*********************************************************************************************************/
void BoardContactTask(void const *argument) {
    (void)argument;
    BoardContact_init_flag = BoardContact_init();
    for (;;) {
        // 这里可以添加板间通信的处理逻辑
        BoardContact_Send();
        osDelay(1); 
    }
}
bool BoardContact_init() {
    /*****************************************
     * @brief 云台给底盘的通信协议包
     *****************************************/
    board_contact_packet1 = (BoardContactPacket){
        .bus = CAN_BUS_3,
        .id = GIMBAL_DETEDCT_ID,
        .sender = SENDER_GIMBAL,
        .data =  &Gimbal_DETECT_info,
        .length = sizeof(Gimbal_DETECT_info)
      };//云台给底盘看门狗信息包
    BoardContactRegister(&board_contact_packet1);

    board_contact_packet2 = (BoardContactPacket){
        .bus = CAN_BUS_3,
        .id = CTRL_CHASSIS_INFO_1_ID,
        .sender = SENDER_GIMBAL,
        .data =  &chassis_ctrl_info1,
        .length = sizeof(chassis_ctrl_info1)
      };//云台给底盘控制信息包1
    BoardContactRegister(&board_contact_packet2);
   
    board_contact_packet3 = (BoardContactPacket){
        .bus = CAN_BUS_3,
        .id = CTRL_CHASSIS_INFO_2_ID,
        .sender = SENDER_GIMBAL,
        .data =  &chassis_ctrl_info2,
        .length = sizeof(chassis_ctrl_info2)
      };//云台给底盘控制信息包2
    BoardContactRegister(&board_contact_packet3);

    board_contact_packet4 = (BoardContactPacket){
        .bus = CAN_BUS_3,
        .id = GIMBAL_RAW_DOWN_PITCH_ID,
        .sender = SENDER_GIMBAL,
        .data = &gimbal_raw_down_pitch,
        .length = sizeof(Gimbal_MotorRaw)
      };
    BoardContactRegister(&board_contact_packet4);

    board_contact_packet5 = (BoardContactPacket){
        .bus = CAN_BUS_3,
        .id = GIMBAL_RAW_UP_PITCH_ID,
        .sender = SENDER_GIMBAL,
        .data = &gimbal_raw_up_pitch,
        .length = sizeof(Gimbal_MotorRaw)
      };
    BoardContactRegister(&board_contact_packet5);

    board_contact_packet6 = (BoardContactPacket){
        .bus = CAN_BUS_3,
        .id = GIMBAL_RAW_YAW_ID,
        .sender = SENDER_GIMBAL,
        .data = &gimbal_raw_yaw,
        .length = sizeof(Gimbal_MotorRaw)
      };
    BoardContactRegister(&board_contact_packet6);


    return true;
}

void BoardContact_Send() {
    #ifdef GIMBAL_BOARD
    Gimbal_send_message_update();  //云台板发送数据
    Gimbal_recive_message_update(); //云台板接收数据
    #elif defined(CHASSIS_BOARD)
    //Chassis_send_message_update();  //云台板发送数据
    //Chassis_recive_message_update(); //云台板接收数据
    //todo 单板调试，暂时不让底盘板发送数据，避免干扰
    #endif

    // 发送板间通信数据
    BoardContactTransmit(&board_contact_packet1);
    BoardContactTransmit(&board_contact_packet2);
    BoardContactTransmit(&board_contact_packet3);

#ifdef GIMBAL_BOARD
    static uint32_t raw_tick = 0;
    if (++raw_tick >= 100) {
        raw_tick = 0;
        Gimbal_raw_message_update();
        BoardContactTransmit(&board_contact_packet4);
        BoardContactTransmit(&board_contact_packet5);
        BoardContactTransmit(&board_contact_packet6);
    }
#endif
}


void Gimbal_send_message_update(void){
    /*********** 云台设备状态填充发送消息 ***********/
    Gimbal_DETECT_info.DOWN_PITCH_DETECT_STATE = detect_list[MODULE_GIMBAL_DOWN_PITCH].status;
    Gimbal_DETECT_info.UP_PITCH_DETECT_STATE   = detect_list[MODULE_GIMBAL_UP_PITCH].status;
    Gimbal_DETECT_info.YAW_DETECT_STATE        = detect_list[MODULE_GIMBAL_YAW].status;
    Gimbal_DETECT_info.LAUNCHER_L_DETECT_STATE = detect_list[MODULE_LAUNCHER_MOTOR_3508_L].status;
    Gimbal_DETECT_info.LAUNCHER_R_DETECT_STATE = detect_list[MODULE_LAUNCHER_MOTOR_3508_R].status;
    Gimbal_DETECT_info.LAUNCHER_M_DETECT_STATE = detect_list[MODULE_LAUNCHER_MOTOR_3508_M].status;
    Gimbal_DETECT_info.REMOTE                  = detect_list[MODULE_REMOTE_MAIN].status;
    Gimbal_DETECT_info.MINIPC_DETECT_STATE     = detect_list[MODULE_MINIPC].status;
    
    /*********** 底盘控制信息填充发送消息 ***********/
    chassis_ctrl_info1.vx = robot_ctrl.vx;
    chassis_ctrl_info1.vy = robot_ctrl.vy;
    chassis_ctrl_info2.vw = robot_ctrl.vw;
    chassis_ctrl_info2.chassis_mode = robot_ctrl.chassis_mode;

    /*********** 云台状态发送消息 ***********/
    chassis_ctrl_info2.gimbal_relative_yaw =(int16_t)(*robot_info.relative_gyro_yaw_get * 100.0f);
}
void Gimbal_recive_message_update(void){
           





}

void Chassis_send_message_update(void){

}   

void Chassis_recive_message_update(void){
    /*********** 底盘设备状态获取消息 ***********/
    detect_list[MODULE_GIMBAL_DOWN_PITCH].status      =  Gimbal_DETECT_info.DOWN_PITCH_DETECT_STATE;  
    detect_list[MODULE_GIMBAL_UP_PITCH].status        =  Gimbal_DETECT_info.UP_PITCH_DETECT_STATE;    
    detect_list[MODULE_GIMBAL_YAW].status             =  Gimbal_DETECT_info.YAW_DETECT_STATE;
    detect_list[MODULE_LAUNCHER_MOTOR_3508_L].status  =  Gimbal_DETECT_info.LAUNCHER_L_DETECT_STATE;
    detect_list[MODULE_LAUNCHER_MOTOR_3508_R].status  =  Gimbal_DETECT_info.LAUNCHER_R_DETECT_STATE;
    detect_list[MODULE_LAUNCHER_MOTOR_3508_M].status  =  Gimbal_DETECT_info.LAUNCHER_M_DETECT_STATE;
    detect_list[MODULE_REMOTE_MAIN].status            =  Gimbal_DETECT_info.REMOTE;
    detect_list[MODULE_MINIPC].status                 =  Gimbal_DETECT_info.MINIPC_DETECT_STATE;

    /*********** 底盘控制信息获取消息 ***********/
    robot_ctrl.vx = chassis_ctrl_info1.vx;
    robot_ctrl.vy = chassis_ctrl_info1.vy;
    robot_ctrl.vw = chassis_ctrl_info2.vw;
    robot_ctrl.chassis_mode = chassis_ctrl_info2.chassis_mode;


    /*********** 云台状态获取消息 ***********/
    {
    static float received_relative_yaw;
    received_relative_yaw = (float)chassis_ctrl_info2.gimbal_relative_yaw / 100.0f;
    robot_info.relative_gyro_yaw_get = &received_relative_yaw;
    }//yaw信息解码，从int16_t转为float，单位rad
}

#ifdef GIMBAL_BOARD
void Gimbal_raw_message_update(void){
    gimbal_raw_down_pitch.p_int = dm_motor_measure[MODULE_GIMBAL_DOWN_PITCH].p_int;
    gimbal_raw_down_pitch.v_int = dm_motor_measure[MODULE_GIMBAL_DOWN_PITCH].v_int;
    gimbal_raw_down_pitch.mos_temp = dm_motor_measure[MODULE_GIMBAL_DOWN_PITCH].mos_temperature;
    gimbal_raw_down_pitch.rotor_temp = dm_motor_measure[MODULE_GIMBAL_DOWN_PITCH].rotor_temperature;
    gimbal_raw_down_pitch.state = dm_motor_measure[MODULE_GIMBAL_DOWN_PITCH].state;
    gimbal_raw_down_pitch.reserve = 0;

    gimbal_raw_up_pitch.p_int = dm_motor_measure[MODULE_GIMBAL_UP_PITCH].p_int;
    gimbal_raw_up_pitch.v_int = dm_motor_measure[MODULE_GIMBAL_UP_PITCH].v_int;
    gimbal_raw_up_pitch.mos_temp = dm_motor_measure[MODULE_GIMBAL_UP_PITCH].mos_temperature;
    gimbal_raw_up_pitch.rotor_temp = dm_motor_measure[MODULE_GIMBAL_UP_PITCH].rotor_temperature;
    gimbal_raw_up_pitch.state = dm_motor_measure[MODULE_GIMBAL_UP_PITCH].state;
    gimbal_raw_up_pitch.reserve = 0;

    gimbal_raw_yaw.p_int = dm_motor_measure[MODULE_GIMBAL_YAW].p_int;
    gimbal_raw_yaw.v_int = dm_motor_measure[MODULE_GIMBAL_YAW].v_int;
    gimbal_raw_yaw.mos_temp = dm_motor_measure[MODULE_GIMBAL_YAW].mos_temperature;
    gimbal_raw_yaw.rotor_temp = dm_motor_measure[MODULE_GIMBAL_YAW].rotor_temperature;
    gimbal_raw_yaw.state = dm_motor_measure[MODULE_GIMBAL_YAW].state;
    gimbal_raw_yaw.reserve = 0;
}
#endif



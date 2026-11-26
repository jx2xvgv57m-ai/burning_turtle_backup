/**
 * @file board_protocol.h
 * @author sanyue
 * @warning 一定要静态检查_Static_assert！！！，小心超数据啊
 * @note 我其实认为这样去写其实还不是不够封装，因为传数据不能去直接传指针，而且受限于结构体大小，所以我只能采用自己注册包的方式去传数据
         但是这样就是传数据就要注册数据包，去设计包结构（或许这点并没有什么问题），然后要在变量更新函数把数据传回去，很不简洁，不是很优雅，但本人
         才疏学浅，只能留下这个问题，看看以后自己会不会去改或者交由后人去完善了。   
 */

#pragma once
#include <stdint.h>

#include "board_contact.h"
#include "Launcher.h"

typedef enum
{
    GIMBAL_DETEDCT_ID = 0x080,
    CTRL_CHASSIS_INFO_1_ID = 0x081,
    CTRL_CHASSIS_INFO_2_ID = 0x082,

    GIMBAL_RAW_DOWN_PITCH_ID = 0x083,     //日志板拿云台电机数据包
    GIMBAL_RAW_UP_PITCH_ID   = 0x084,
    GIMBAL_RAW_YAW_ID        = 0x085,

    
    SEND_CHASSIS_INFO_1_ID = 0x090,
    SEND_CHASSIS_INFO_2_ID = 0x091,

} BoardContactId;




/************************************************
 * @brief Gimbal检测信息
 * @NOTE 由云台向底盘发送
 ************************************************/
 typedef enum { GIMBAL_DETECT_OFFLINE = 0, GIMBAL_DETECT_ONLINE = 1 } gimbal_Detect_State;
 typedef struct{
    unsigned char DOWN_PITCH_DETECT_STATE : 1;
    unsigned char UP_PITCH_DETECT_STATE   : 1;
    unsigned char YAW_DETECT_STATE        : 1;
    unsigned char LAUNCHER_L_DETECT_STATE : 1;
    unsigned char LAUNCHER_R_DETECT_STATE : 1;
    unsigned char LAUNCHER_M_DETECT_STATE : 1;
    unsigned char TIGGER_DETECT_STATE     : 1;
    unsigned char REMOTE                  : 1;
    unsigned char MINIPC_DETECT_STATE     : 1;  


 }Gimbal_DETECT_info_t;
 extern Gimbal_DETECT_info_t Gimbal_DETECT_info;

 typedef struct Chassis_ctrl_info1{
    float vx;
    float vy;
 }Chassis_ctrl_info1;
 extern Chassis_ctrl_info1 chassis_ctrl_info1;

 /**
 * @brief 底盘控制信息2
 * @note 这里yaw角度用int16_t传输，单位为rad*100，范围为-327.68~327.67rad，，够用了，直接用float有点大，不好
 */
typedef struct Chassis_ctrl_info2{
    uint16_t chassis_mode;
    int16_t gimbal_relative_yaw;
    float vw;
 }Chassis_ctrl_info2;
 extern Chassis_ctrl_info2 chassis_ctrl_info2;



typedef struct Chassis_send_info1{
   int16_t chassis_pitch_angle;           //用来做底盘pitch角度的传输
   uint16_t shooter_barrel_cooling_value;  // 机器人射击热量每秒冷却值
   uint16_t shooter_barrel_heat_limit;     // 机器人射击热量上限
   uint16_t shooter_17mm_barrel_heat;      // 第1个 17mm 发射机构的枪口热量
 }Chassis_send_info1;

 typedef struct Chassis_send_info2{
   uint8_t  robot_team : 1;         //做队伍判断
   unsigned char  gimbal_power : 1;       //做云台电源判断
 }Chassis_send_info2;
 /************************************************/

/*日志板用 云台电机原始数据经CAN_BUS3转发给底盘*/
typedef struct {
    uint16_t p_int;
    uint16_t v_int;
    uint8_t  mos_temp;
    uint8_t  rotor_temp;
    uint8_t  state;
    uint8_t  reserve;
} Gimbal_MotorRaw;
extern Gimbal_MotorRaw gimbal_raw_down_pitch;
extern Gimbal_MotorRaw gimbal_raw_up_pitch;
extern Gimbal_MotorRaw gimbal_raw_yaw;
 
/* 检查实际sizeof，包含对齐填充。新增类型时一起添加断言。 */
 _Static_assert(sizeof(Gimbal_DETECT_info_t) <= 8, "Gimbal_DETECT_info_t exceeds one CAN frame");
 _Static_assert(sizeof(Chassis_ctrl_info1) <= 8, "Chassis_ctrl_info1 exceeds one CAN frame");
 _Static_assert(sizeof(Chassis_ctrl_info2) <= 8, "Chassis_ctrl_info2 exceeds one CAN frame");
 _Static_assert(sizeof(Chassis_send_info1) <= 8, "Chassis_send_info1 exceeds one CAN frame");
 _Static_assert(sizeof(Chassis_send_info2) <= 8, "Chassis_send_info2 exceeds one CAN frame");

_Static_assert(sizeof(Gimbal_MotorRaw) <= 8, "Gimbal_MotorRaw exceeds one CAN frame");




extern BoardContactPacket board_contact_packet;

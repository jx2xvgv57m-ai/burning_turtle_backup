# 日志发送

乌龟侧电机原始数据日志，经 UART7 原样发到日志板落盘。

## 数据流

云台板每100ms把3个DM电机原始值经CAN_BUS_3转发给底盘板，底盘板收进gimbal_raw_*，再由LogRawTask每100ms把4个DJI加3个DM打包成78字节一帧，经UART7发日志板。

## 文件

- log_raw_send 底盘板打包发送任务，Log_RawInit初始化UART7，LogRawTask每100ms发一帧
- log_port_turtle 注册UART7为仅发送口
- board_protocol.h 定义Gimbal_MotorRaw结构和0x083/0x084/0x085三个云台原始数据包
- board_can_contact.c 云台板填充并发送，底盘板自动接收
- log_sdk 旧的格式化日志，已注释停用，保留备用

## 帧格式

78字节一帧：帧头1字节加7个电机各11字节。帧头0x5C用于重同步。

每个电机11字节，id取Module.h的ModuleIndex枚举值，id决定类型DJI还是DM：

| 偏移 | 长度 | DJI | DM |
| --- | --- | --- | --- |
| 0 | 1 | id | id |
| 1 | 2 | ecd | p_int |
| 3 | 2 | speed_rpm | v_int |
| 5 | 2 | given_current | 0 |
| 7 | 1 | temperate | mos_temp |
| 8 | 1 | 0 | rotor_temp |
| 9 | 1 | 0 | state |
| 10 | 1 | offline | offline |

多字节字段小端序。

## 电机顺序

| 帧偏移 | 电机 | 类型 |
| --- | --- | --- |
| 1 | 底盘右前RF | DJI |
| 12 | 底盘左前LF | DJI |
| 23 | 底盘右后RB | DJI |
| 34 | 底盘左后LB | DJI |
| 45 | 云台下PITCH | DM |
| 56 | 云台上PITCH | DM |
| 67 | 云台YAW | DM |

## 字段

- ecd 编码器0..8191单圈原始值
- speed_rpm 转子转速，未换算减速比
- given_current 原始反馈电流
- temperate DJI电机温度
- p_int v_int DM位置速度原始整型，未换算rad
- mos_temp rotor_temp DM MOS转子温度
- state DM故障码 0失能 1使能 8过压 9欠压 10过流 11MOS过温 12转子过温 13丢命令 14过载
- offline 在线状态 0离线 1在线，取detect_list状态

## 说明

- UART7 921600波特率 8N1，仅发送不接收
- 周期100ms
- DJI无state故障码，该字节固定0
- DM无电流，该字节固定0

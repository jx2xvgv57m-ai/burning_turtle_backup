# DM 电机库

参考 `D:/git_1/26_infantry/component/Motor/DM_motor.c` 及其 Climb/Gimbal 调用方式，采用现有 DJI 库的设备编号、公开数组、CAN BSP 和 Detect 接口。不创建任务，不自动使能。

```c
#include "dm_motor.h"
#include "detect.h"

CAN_Status MotorSetup(void)
{
    // 外部先完成MX_FDCAN2_Init；量程示例来自参考工程，不是所有DM型号的默认值。
    DM_MotorLimit limit = {8192.0f, 0.0f, -45.0f, 45.0f, -18.0f, 18.0f};
    if (DetectRegister(MOTOR_PITCH, 100) != DETECT_STATUS_OK)
        return CAN_STATUS_INVALID_ARGUMENT;
    CAN_Status status = DMMotorRegister(MOTOR_PITCH, CAN_BUS_2, DM_MIT, 0x05, 0x15, limit);
    if (status != CAN_STATUS_OK) return status;
    return DMMotorInit();
}

// 完成初始化后，上层按启动流程单独调用并检查返回值：
// DMMotorSendCommand(MOTOR_PITCH, DM_ENABLE);

CAN_Status MotorStep(float torque)
{
    DetectCheck();
    DM_MotorOutput output = {0}; // KP/KD为零时不使用位置/速度闭环项
    if (detect_list[MOTOR_PITCH].status == DETECT_ONLINE &&
        dm_motor_measure[MOTOR_PITCH].state == DM_ENABLED)
        output.torque = torque;
    dm_motor_output[MOTOR_PITCH] = output;
    return DMMotorTransmit();
}
```

示例为MIT转矩给定，启动、故障、掉线后的恢复由业务决定。零给定不等于失能；停机命令为 `DMMotorSendCommand(index, DM_DISABLE)`。另外支持 `DM_CLEAR_ERROR`、`DM_SAVE_ZERO`，不自动清错或保存零点。管理命令按参考例程发到基础CAN_ID；速度控制帧发到CAN_ID+0x200。所用固件必须支持这一命令寻址方式。

| 接口/数据 | 用法 |
| --- | --- |
| DMMotorRegister | 固定ModuleIndex、总线、模式、CAN_ID、MASTER_ID、量程，启动前调用 |
| DMMotorInit | 启动所有已用总线；失败保留注册，仅重试Init |
| dm_motor_output[index] | MIT使用position/velocity/kp/kd/torque；DM_SPEED只使用velocity |
| DMMotorTransmit | 每台电机一帧，统一发送全部注册电机 |
| dm_motor_measure[index] | 原始位置/速度/转矩码、换算值、状态、MOS/转子温度 |
| DMMotorSendCommand | 单台使能、失能、清错、保存零点 |

量程是原始码0和满码对应的数值，发送和反馈共用，支持8192..0这样的反向映射。常规物理量单位为rad、rad/s、N*m，实际必须匹配电机配置；不预设型号参数、不累计多圈、不做减速比换算。MIT位置16位，速度/KP/KD/转矩12位，KP限幅0..500，KD限幅0..5。速度模式发送4字节小端IEEE754浮点数。发送限幅不修改公开数组，NaN/Inf拒发对应电机并返回INVALID_ARGUMENT。

每台电机使用不同MASTER_ID；同总线DM电机的控制、管理、反馈ID相互冲突会被拒绝。软件编号由Module.h决定，应用保证同一名称不同时注册进DJI和DM库，并检查跨库发送ID冲突。BSP统一拒绝重复接收路由；注册失败不占用DM槽位。不支持运行中重绑或切换模式，电机内部模式须事先配置。

反馈在中断更新，多字段快照需要上层短临界区复制。received只表示收过反馈；Detect在线也不代表电机已使能，应同时检查state。每帧有效反馈调用DetectUpdate，包括故障反馈。

Init/Transmit返回首个错误并继续其他设备/总线；OK不代表硬件发送完成，HAL_ERROR可能已入BSP队列，不能立即整批重发。每总线软件队列16帧；失能/零给定不能撤销旧排队帧，上层应结合控制周期处理队列满和故障。

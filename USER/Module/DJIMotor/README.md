# DJI 电机库

三个对外接口：

| 接口 | 用途 |
| --- | --- |
| DJIMotorRegister(index, bus, type, motor_id) | 指定固定软件编号，绑定总线、型号、电调ID |
| DJIMotorInit() | 启动所有已注册电机使用的CAN总线 |
| DJIMotorTransmit() | 将全部电机的给定按组发送，每组一帧 |

软件编号由应用层枚举固定定义，范围0..DJI_MOTOR_MAX_COUNT-1，允许跳号和乱序注册，不随注册顺序改变。三个接口均返回CAN_Status，成功为CAN_STATUS_OK。失败不占用编号；重复软件编号返回CAN_STATUS_DUPLICATE_ID，不覆盖旧绑定。反馈和给定共用编号：`dji_motor_measure[MOTOR_CHASSIS_LF]`、`dji_motor_output[MOTOR_CHASSIS_LF]`。未注册编号不参与发送。

## 使用

```c
#include "dji_motor.h"
#include "pid.h"

// 放在应用层的电机配置头文件中，编号显式固定，方便调试监测。
typedef enum
{
    MOTOR_CHASSIS_LF = 0,
    MOTOR_CHASSIS_RF = 1,
    MOTOR_YAW = 2,
    MOTOR_PITCH = 3
} MotorIndex;
static PID wheel_speed;

// 完成对应MX_FDCANx_Init后、启动CAN和控制任务前，串行注册。
CAN_Status MotorSetup(void)
{
    CAN_Status status = DJIMotorRegister(MOTOR_CHASSIS_LF, CAN_BUS_1, DJI_M3508, 1);
    if (status != CAN_STATUS_OK) return status;
    // 仅示例，实机需要调参；PID限幅应按实际工作需求设置。
    PIDInit(&wheel_speed, 1.0f, 0.0f, 0.0f, 2000.0f, 500.0f);
    return DJIMotorInit();
}

// 放在一个固定周期的电机任务里；全部电机算完后只调用一次Transmit。
CAN_Status MotorStep(float target_rpm)
{
    float rpm = dji_motor_measure[MOTOR_CHASSIS_LF].speed_rpm;
    dji_motor_output[MOTOR_CHASSIS_LF] = (int16_t)PIDCalculate(&wheel_speed, rpm, target_rpm);
    // 在这里计算并填写其他电机的 dji_motor_output[编号]。
    return DJIMotorTransmit();
}

// 停止某台电机：清其PID和输出；任务仍周期调用Transmit。
// PIDClear(&wheel_speed);
// dji_motor_output[MOTOR_CHASSIS_LF] = 0;
```

若注册多个电机，每次都检查返回状态。更换接线或电调ID只需改注册参数，软件名称保持不变。枚举属于应用层，库不依赖底盘或云台名称。Init失败后保留注册结果，仅重试Init；重复Init不会清除输出。注册不启动CAN，建议一次性注册完成后再启动。没有电机时Init/Transmit不执行CAN操作，返回OK。

电机库不建立任务、独立发送队列或电机对象指针。PID独立在算法库。上层在一个电机任务中计算PID、填写所有给定，然后统一调用Transmit；BSP已有发送队列和中断续发。任务创建、周期和业务启停交给应用层，待接入事项统一见根目录TODO.md。

## 型号与ID

motor_id是电调/拨码设置的1、2等编号，不是0x201等报文ID。

| 型号 | 电调ID | 反馈ID | 自动发送分组 | 协议给定限幅 |
| --- | --- | --- | --- | --- |
| DJI_M2006 | 1..8 | 0x200+ID | 1..4用0x200，5..8用0x1FF | ±10000 |
| DJI_M3508 | 1..8 | 0x200+ID | 1..4用0x200，5..8用0x1FF | ±16384 |
| DJI_GM6020 | 1..7 | 0x204+ID | 1..4用0x1FF，5..7用0x2FF | ±30000，传统电压协议 |

按三条总线分别分组；只发送已注册电机用到的组，未注册槽始终填零。每帧四路给定，高字节在前。GM6020最后一组第四槽为零。型号限幅只作用于打包值，不修改上层的输出数组；上层将浮点PID结果转换成int16_t之前仍须保证在int16_t范围内。原始给定不是统一的安培单位。

同一总线的反馈ID或控制槽冲突会拒绝，例如M3508 ID5与GM6020 ID1；不同总线可使用相同ID。全库最多BSP_CAN_MAX_RX_ROUTES台，且与其他模块共享BSP路由容量。不能识别实际接线中未注册的重复ID。同组实际接着的未注册电机会收到零槽给定，其他模块不要再发送相同控制组。

## 反馈与发送约定

反馈解析保留26_infantry的直接结构体风格。速度和角度均为转子值；未换算减速比或方向。首帧多圈角度等于单圈角度，跨圈阈值4096。相邻反馈之间必须转动小于半圈；掉线后丢失的圈数无法自动恢复。received仅表示收过反馈，M2006的temperate字节不是有效温度。

反馈由中断写入。volatile不保证多个字段为同一帧，严格一致快照由上层短临界区复制。输出数组由同一个任务填写和发送，电机层不增加锁或屏障。Transmit持续使用当前给定，不自动清零或判断掉线。

Init/Transmit返回首个错误，同时继续尝试其他总线/发送组。OK只是BSP接受请求；HAL_ERROR时帧可能已经入队，不能立即重复提交整批。零给定不能撤销已入队的旧帧。代码已加入CMake，示例未自动接入main或实机任务。

# DJI 电机库

三个接口：

```c
CAN_Status DJIMotorRegister(ModuleIndex index, CAN_Bus bus, DJI_MotorType type, uint8_t motor_id, uint32_t timeout_ms);
CAN_Status DJIMotorInit(void);
CAN_Status DJIMotorTransmit(void);
```

设备名称在Module.h的统一列表中定义，编号就是`dji_motor_measure`和`dji_motor_output`的下标。软件编号固定，不随注册顺序变化。重复软件编号或同总线的反馈ID/发送槽冲突返回CAN_STATUS_DUPLICATE_ID，不覆盖原绑定。单表不保存类别，任何小于`MODULE_COUNT`的编号都能注册成电机，由应用保证只注册电机名称。

`DJIMotorRegister`内部调用`DetectRegister`，同时注册电机和在线检测。`timeout_ms`为必填的掉线超时，单位为毫秒，允许范围为`1..0x7FFFFFFF`；超出范围返回`CAN_STATUS_INVALID_ARGUMENT`。同编号已注册检测时返回`CAN_STATUS_DUPLICATE_ID`，应用无需另行调用`DetectRegister`。

```c
#include "dji_motor.h"
#include "detect.h"
#include "pid.h"

static PID speed_pid;
CAN_Status MotorSetup(void)
{
    // 外部已完成MX_FDCAN1_Init；同时注册电机和100ms掉线检测。
    CAN_Status status = DJIMotorRegister(MOTOR_CHASSIS_LF, CAN_BUS_1, DJI_M3508, 1, 100U);
    if (status != CAN_STATUS_OK) return status;
    PIDInit(&speed_pid, 1.0f, 0.0f, 0.0f, 2000.0f, 500.0f); // 仅示例，需要实机调参
    return DJIMotorInit();
}

// 上层同一电机任务固定周期调用：先扫描检测，再算所有电机，最后发送一次。
CAN_Status MotorStep(float target_rpm)
{
    DetectCheck(); // 一个函数更新全表状态
    float rpm = dji_motor_measure[MOTOR_CHASSIS_LF].speed_rpm;
    if (detect_list[MOTOR_CHASSIS_LF].status == DETECT_ONLINE)
        dji_motor_output[MOTOR_CHASSIS_LF] = (int16_t)PIDCalculate(&speed_pid, rpm, target_rpm);
    else
    {
        PIDClear(&speed_pid);
        dji_motor_output[MOTOR_CHASSIS_LF] = 0;
    }
    return DJIMotorTransmit();
}
```

示例不自动接入main，也不是完整业务停机策略。初次无反馈时状态为离线；重连后恢复在线，应用按需要决定是否允许自动恢复运行。Init失败保留注册结果，仅重试Init。电机和检测注册在CAN启动前完成，不支持运行中重新绑定。

## ID 与容量

| 型号 | 电调/拨码ID | 自动反馈ID | 自动发送组 | 原始给定限幅 |
| --- | --- | --- | --- | --- |
| DJI_M2006 | 1..8 | 0x200+ID | 1..4为0x200，5..8为0x1FF | ±10000 |
| DJI_M3508 | 1..8 | 0x200+ID | 1..4为0x200，5..8为0x1FF | ±16384 |
| DJI_GM6020 | 1..7 | 0x204+ID | 1..4为0x1FF，5..7为0x2FF | ±30000，传统电压协议 |

每条总线分组独立，每组一帧，未注册槽填零。M3508/M2006 ID5..8与GM6020 ID1..4在同总线冲突。软件编号不是硬件ID，可取0..`MODULE_COUNT-1`，即Module.h设备列表的全部槽位，数量就是列表长度。BSP接收容量另设为整板64条路由，可配置；两种容量独立。

给定限幅仅作用于打包值，不修改输出数组。上层浮点转int16_t之前仍须保证范围有效。反馈转速和角度是转子值，未换算方向/减速比；M2006温度字节无效。多圈计数要求相邻反馈间转动小于半圈，首帧多圈角度等于单圈角度，掉线后丢失圈数无法自动恢复。

注册时自动配置在线检测，有效反馈后自动`DetectUpdate`对应设备；应用仍需周期调用`DetectCheck`更新在线状态。volatile反馈数组不保证多字段一致快照，需要时上层短临界区复制。Transmit本身不做掉线处理，也不会清给定；业务策略集中写在上层。

Init/Transmit返回首个错误，但继续尝试其他总线/组。OK不表示硬件发送完成；HAL_ERROR时可能已进入BSP队列，不要立即重发整批。零输出不能撤销队列中的旧帧。参考26_infantry的直接解析和分组发送风格，PID独立在算法库，待办见根目录TODO.md。

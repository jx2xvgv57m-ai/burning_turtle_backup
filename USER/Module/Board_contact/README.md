# CAN 单帧配置通信

```c
CAN_Status BoardContactRegister(BoardContactPacket *packet);
CAN_Status BoardContactInit(uint32_t peer_timeout_ms);
CAN_Status BoardContactTransmit(BoardContactPacket *packet);
```

每一帧对应一个配置。配置保存CAN、ID、发送方、数据地址和长度。
通信库不包含board_protocol.h、不认识业务字段，没有业务类型表、拆包或Get接口。

## 配置示例

```c
#include "Board_contact/board_contact.h"
#include "Board_contact/board_protocol.h"

static BoardChassisCommand chassis_command;
_Static_assert(sizeof(chassis_command) <= BSP_CAN_MAX_DATA_SIZE,
               "chassis_command exceeds one CAN frame");

static BoardContactPacket chassis_config =
{
    .bus = CAN_BUS_2,
    .id = BOARD_CHASSIS_COMMAND,
    .sender = SENDER_GIMBAL,
    .data = &chassis_command,
    .length = sizeof(chassis_command)
};
```

两板可使用同一配置代码（CAN编号按各自接线选择）：
- 上板编译GIMBAL_BOARD，与sender相同，登记为发送配置。
- 下板编译CHASSIS_BOARD，与sender不同，内部调用CANRegisterRx注册接收。

每个配置的ID只有一个，反方向数据使用另一个配置。
配置和数据均使用全局或static存储，注册后不改变bus/id/sender/data/length，只更新数据内容。
最多保存20个配置，同一(bus,id)不重复注册，不同CAN允许相同ID。

## 注册、初始化

```c
CAN_Status status = BoardContactRegister(&chassis_config);
if (status == CAN_STATUS_OK)
{
    status = BoardContactInit(100); // 100ms 内未收到对端任何合法帧视为离线
}
```

先完成对应MX_FDCANx_Init，在启动CAN和业务任务之前注册所有配置。
Init 启动配置用到的CAN并武装对端板看门狗，不自动发包；无配置时返回OK。
peer_timeout_ms 传 0 表示不启用看门狗；同一配置(bus,id)只注册一次。
未注册或未主动发送的配置保持静默。

## 发送、接收

上板任务填写数据并发送：

```c
chassis_command.vx = 1.0f;
chassis_command.vy = 0.0f;
CAN_Status status = BoardContactTransmit(&chassis_config);
```

下板CAN中断收到相同ID且长度匹配的帧后，直接写入下板的chassis_command。
不保存接收计数、时间或标志，不必调用接收函数或Get。
数据在中断中修改；任务需要读取一致的一组字段时，由业务短临界区复制，不能把普通数据变量当成原子快照。
发送由同一任务修改数据并调用，CAN BSP在调用期间复制数据，返回后即可继续修改发送数据。
HAL_ERROR可能已入队，不立即重复发送。

## 对端板看门狗

复用 Detect 统一表（Module.h/detect_list），在 BoardContactInit 里注册、接收时自动续期：

- 上板编译 `GIMBAL_BOARD`，检测下板，对应 `MODULE_BOARD_CHASSIS`；
- 下板编译 `CHASSIS_BOARD`，检测上板，对应 `MODULE_BOARD_GIMBAL`；
- 宏 `BOARD_CONTACT_PEER_MODULE` 按当前板型指向对端板，上层直接用它读状态。

```c
DetectCheck(); // 周期扫描（与电机、遥控器等设备共用）
uint8_t peer_online = detect_list[BOARD_CONTACT_PEER_MODULE].status == DETECT_ONLINE;
```

任一匹配(bus,id)且长度一致的接收帧都会续期。看门狗只表示仍在通信，不校验帧内业务字段；
首次收到对端帧前离线，恢复通信后在下一次 DetectCheck 变回在线。超时阈值按对端发送周期选择。

## 超长检查

1. 编译期：业务类型/变量旁写_Static_assert(sizeof(...) <= 8, "...")。
   公共协议里的每种类型均已写好断言，新增类型也要添加，包含编译器对齐填充。
   应用层board_protocol_check.c包含公共协议，使这些断言实际参与工程构建。
2. 配置长度使用sizeof(实际数据)，不手写常数，不对数据指针本身取sizeof。
3. 注册与发送检查length是否为1..8，手动配置超过8会返回INVALID_ARGUMENT；接收只接受完全相同的长度。

普通void指针不能反推出对象类型和容量，所以编译期断言必须在仍然知道业务类型的地方写。
不定义声明/发送宏，长度和数据地址的对应关系由上述写法保证。

## 公共协议示例

| ID | 数据类型 | 内容 | 长度 |
| --- | --- | --- | --- |
| 0x079 | BoardChassisCommand | vx、vy | 8 |
| 0x07A | BoardChassisRotation | wz、mode | 8 |
| 0x083 | BoardChassisFeedback | 实际vx、vy | 8 |
| 0x084 | BoardRefereeData | 功率上限、缓冲能量、热量上限、当前热量 | 8 |
| 0x085 | BoardChassisRotationFeedback | 实际wz、state | 8 |

这些类型供业务选用，库不强制使用这些ID或类型。标准CAN ID支持0..0x7FF，用uint16_t保存。
原16字节指令/反馈分别变成两份独立配置，不再保证两个ID的数据同时更新。
现在直接发送结构体原始字节，没有自定义包头、版本或CRC字段；两板使用相同布局和字节序。
和之前的拆包协议不兼容，两板需要一起更新固件。

## 验证

运行 `python tests/board_contact/run_tests.py`。
覆盖两板、三个CAN、1..8字节、配置容量/重复/错误参数、跨板单帧互通、接收长度匹配、
数据更新、单次只发送一帧，以及五种协议超长和填充超长的编译失败检查。
尚未接入实际控制任务或实机验证。

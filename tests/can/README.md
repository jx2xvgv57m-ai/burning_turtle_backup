# CAN BSP 使用说明

接口位于 USER/BSP/Can/bsp_can.h。参考 26_infantry 的直接总线/ID 用法，BSP 不包含 chassis、motor、detect 等业务模块，也不保存上层对象指针。

```c
#include "bsp_can.h" // 按工程实际包含路径引用

static void MotorReceive(CAN_RxFrame frame)
{
    if (frame.length != 8U) return;
    // 在电机模块解析 frame.data；这里可访问本模块的电机对象。
    // frame.bus 和 frame.id 区分设备。回调在中断内，不得阻塞。
}

CAN_Status MotorCanInit(void)
{
    // 先由 main 完成 MX_FDCAN1_Init()。
    CAN_Status status = CANRegisterRx(CAN_BUS_1, 0x201, MotorReceive);
    if (status != CAN_STATUS_OK) return status;
    return CANInit(CAN_BUS_1);
}

CAN_Status MotorSend(void)
{
    uint8_t data[8] = {0}; // 在电机模块按协议打包，示例全零不是通用控制命令。
    return CANTransmit(CAN_BUS_1, 0x200, data, sizeof(data));
}
```

- 每个接收 ID 注册一次；最多 16 条路由，不同总线允许同 ID。发送不依赖接收注册。
- CANInit 仅启动指定总线，可重复调用；注册不启动硬件。只发送的总线也需 CANInit。
- 回调仍然是函数指针，但调用者只传函数名；接收帧按值传递。数组发送参数在 C 中仍是指针，内部会复制数据，不保留调用者地址。
- 电机反馈解析、四电机电流打包、底盘控制和离线检测放在业务模块。增加一种设备协议不需要修改 BSP。
- 保留每总线 16 帧发送队列、临界区保护、FIFO 排空和队列满计数。OK 不代表总线已完成发送；HAL_ERROR 时帧可能已入队，不能直接重复提交。未增加总线掉线/Bus-Off 自动恢复。
- 当前只接受经典 CAN 标准数据帧，0..8 字节。收包暂存区允许 HAL 按 DLC 复制最多 64 字节，再过滤不支持的帧。
- 当前工程未发现上层旧 CANRegister/CANTransmit 调用，无需迁移现有调用；以上示例未自动接入 main，也未发送电机控制指令。

## 验证

CLion ARM 工具链编译、链接通过。主机模拟测试覆盖参数检查、启动失败、重复 ID/路由容量、不同总线同 ID 分发、FIFO 排空、发送数据复制、队列满与排空、超长接收帧过滤。模拟测试不验证真实中断时序和硬件通信，尚未烧录实测。

PowerShell 运行主机测试：

```powershell
$env:PATH = 'D:/CLion 2025.2.3/bin/mingw/bin;' + $env:PATH
& 'D:/CLion 2025.2.3/bin/mingw/bin/gcc.exe' -std=c11 -I tests/can tests/can/test_can.c -o tests/can/test_can.exe
if ($LASTEXITCODE -eq 0) { & ./tests/can/test_can.exe }
```

测试只使用 tests/can/fdcan.h 模拟 HAL，与固件构建分开。

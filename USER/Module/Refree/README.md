# 裁判系统解析

USART1/UART7/USART10已通过bsp_uart使用循环DMA+HT/TC/IDLE接收，其他端口使用接收中断。使用当前bsp_uart接收字节流，不再自行操作USART6/DMA寄存器或定义串口中断。单实例，结果公开在`Referee`，设备使用Module.h中已有的`REFREE`。

```c
#include "Referee.h"
#include "detect.h"

// 对应MX_USARTx_UART_Init执行后调用；UART_PORT_1仅为示例，按接线选择。
// 该端口不要再单独调用UARTRegister，RefereeRegister内部完成绑定。
UART_Status SetupReferee(void)
{
    UART_Status status = RefereeRegister(REFREE, UART_PORT_1, 115200);
    if (status != UART_STATUS_OK) return status;
    if (DetectRegister(REFREE, 1000) != DETECT_STATUS_OK)
        return UART_STATUS_INVALID_ARGUMENT;
    return RefereeInit();
}

// 在现有检测任务中周期调用DetectCheck()。
// 在线状态：detect_list[REFREE].status
// 机器人状态：Referee.GameRobotStat
// 缓冲能量与热量：Referee.PowerHeatData
// 比赛状态：Referee.GameState
```

RefereeReceive由UART自动调用，按真实长度累计数据；支持跨回调半帧、粘包和最大309字节完整帧。先检查5字节帧头CRC8与长度，再检查CRC16和命令数据长度，最后写入对应结构体。坏帧滑动寻找下一帧头；未知命令跳过。错误帧不覆盖已有业务数据。收到一个CRC8正确但尚未收全的帧时等待后续字节，断流半帧的超时清理见TODO。

保留提供的头文件字段定义。0x0203接受12/16字节、0x0303接受12/15字节，仅复制已定义字段；0x0307接受103/105字节，缺少sender_id时清零。其他固定长度命令要求长度相等，0x0301允许6~118字节。已补齐0x0A01~0x0A06存储和分发。没有宣称这些布局适用所有赛季，实际版本须与发送端匹配。

CRC位于USER/Algorithm/CRC，移植自提供的26_infantry工程，保留原作者标记。解析在UART中断回调内执行，任务读取多个字段不是原子快照。

Detect沿用UART的非空字节流续期机制，所以CRC错误数据也可能让通信状态保持在线。协议有效帧检测、发送/UI、上板验证在TODO中。未替应用选择物理串口，也未改动现有电机任务；应用需调用上面的注册与初始化。

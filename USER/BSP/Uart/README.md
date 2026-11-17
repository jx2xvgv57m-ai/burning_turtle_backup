# UART串口通信

三个接口：UARTRegister(index, port, baudrate, callback)、UARTInit(port)、UARTTransmit(port, data, length)。参考CAN的直接端口和回调用法，不返回实例指针。支持本板USART1/2/3/10、UART7/8/9。

## 使用

```c
#include "bsp_uart.h"
#include "detect.h"

static void Receive(UART_RxFrame frame)
{
    // 在中断中执行，只做简短字节流解析或通知任务。
    // frame.index：绑定设备；frame.port：串口；frame.length：长度；frame.data：字节数据。
}

// 在MX_USART1_UART_Init()执行之后调用。
UART_Status SerialSetup(void)
{
    if (DetectRegister(IMU_MAIN, 100) != DETECT_STATUS_OK)
        return UART_STATUS_INVALID_ARGUMENT;
    UART_Status status = UARTRegister(IMU_MAIN, UART_PORT_1, 115200, Receive);
    if (status != UART_STATUS_OK) return status;
    return UARTInit(UART_PORT_1);
}

UART_Status SerialSend(void)
{
    uint8_t data[] = {0xAA, 0x55, 0x01};
    return UARTTransmit(UART_PORT_1, data, sizeof(data));
}
```

注册时可改为9600、57600、921600等波特率，实际支持由外设时钟和HAL配置决定。代码会在UARTInit中应用注册值，因此不用为这个值重新生成CubeMX。MX初始化仍负责GPIO、时钟、NVIC等底层配置；本版使用8数据位、无校验、1停止位、无流控。传NULL回调为仅发送。每个端口只注册一次；未实现运行中切换波特率。

## 收发机制

发送先复制到该端口的内部160字节缓冲区，然后调用HAL_UART_Transmit_IT。返回OK后，调用者原数组可以复用。完成中断释放缓冲区；如果上次没发完，返回BUSY且不接受新数据，应用任务之后重试。没有额外软件发送队列，不同端口独立工作。所有发送长度以字节为单位，最大160，零长度不发送。

USART1、UART7、USART10使用HAL_UARTEx_ReceiveToIdle_DMA循环接收，RX DMA已在usart.c和.ioc中改为DMA_CIRCULAR。保留HT/TC/IDLE事件，读取DMA实时写入位置，只交付新增字节；同位置事件不重复交付，跨缓冲区尾部的数据按顺序拼接，正常接收不停止或重启DMA。USART2/3、UART8/9继续使用HAL_UARTEx_ReceiveToIdle_IT。

DMA缓冲区按32字节对齐并独占缓存行，位于当前链接脚本的RAM_D1，启动前清理/失效缓存，读取前失效缓存。DMA和UART中断维持相同抢占优先级。160字节循环缓冲区不是无限队列，必须及时处理中断和回调，处理延迟超过一圈可能覆盖未处理数据；任务分发和溢出统计留在TODO。

接收回调仍然是字节流，协议层自行组帧。Refree已支持跨多次回调解析，注册时选择上述DMA端口即可。

ORE等导致HAL停止接收的错误会尝试重新启动；失败状态保存在内部ports[端口].rx_status供调试，之后任务可以再次UARTInit尝试恢复接收，不会重置正在发送的数据。未终止接收的错误沿用HAL后续处理，上层协议应校验数据有效性。没有独立后台重试任务。

同一端口的Init/Transmit由任务串行调用，不从中断发送，不与其他模块直接调用HAL收发API混用。接收占用HAL_UARTEx_RxEventCallback，发送占用HAL_UART_TxCpltCallback，错误使用HAL_UART_ErrorCallback，其他模块通过BSP注册回调。

DMA接收中断由现有DMA1 Stream2/4/6分发，串口事件由HAL_UART_IRQHandler分发。发送仍为HAL_UART_Transmit_IT。没有自动选择物理接线或修改main进行发送，也未上板测试。硬件连接和相同波特率须由实际对端匹配。

设备名称统一在Module.h定义，一个设备绑定一个端口。任务周期调用DetectCheck()，读取detect_list[IMU_MAIN].status。首次接收前离线；非空接收自动更新时间，发送和错误回调不续期。此处检测字节流是否断流，不表示协议报文校验通过；协议有效性检测后续见TODO。

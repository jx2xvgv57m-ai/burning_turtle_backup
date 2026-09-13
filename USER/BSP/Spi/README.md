# SPI BSP

`SPITransmit(bus, data, length, timeout_ms)` 提供 8 位阻塞发送。
按工程的总线枚举风格将 SPI_BUS_1/2/6 映射到 HAL 句柄，返回 SPI_Status。
外设时钟、引脚及模式继续由 Core/Src/spi.c 的 CubeMX 初始化维护。
先调用对应 MX_SPIx_Init，再发送；BSP 不控制设备片选或命令/数据引脚。

当前 LCD 使用 SPI_BUS_1；其他已有模块未改变调用方式。
本接口不提供 DMA、接收、队列或内部互斥；同一总线由调用方串行使用，
并覆盖从片选到整个设备事务完成的范围。禁止从中断中调用。

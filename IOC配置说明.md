# DM-MC-Board02 配置说明

目标文件：`burning_turtle.ioc`。原始配置备份：`backup/burning_turtle.before-board-config.ioc.bak`。

依据参考目录内 V1.1 使用说明书、V1.0 原理图、ALL / DBUS / OV5640 示例配置，并用本机 CubeMX 6.14.1 的 STM32H723VGTx 引脚数据库核对复用功能。

## 已配置功能

| 功能 | 配置 |
| --- | --- |
| MCU / 时钟 | STM32H723VGT6，24 MHz HSE，CPU 480 MHz，AHB 240 MHz，APB 120 MHz，SWD |
| 三路 CAN | FDCAN1 PD0/PD1、FDCAN2 PB5/PB6、FDCAN3 PD12/PD13；保留原工程 1 Mbps 经典 CAN、过滤器数量及 FIFO/RAM 分配 |
| 遥控器 | UART5 RX = PD2，100000 baud、8 数据位 + 偶校验、2 停止位；HAL 使用 9-bit 字长包含校验位；循环 RX DMA |
| 普通串口 | USART1 PA9/PA10、UART7 PE8/PE7、USART10 PE3/PE2，沿用 ALL 示例 921600 baud |
| 扩展串口 | UART8 PE1/PE0、UART9 PD15/PD14，默认 115200 baud |
| 两路 RS485 | USART2 PD5/PD6，DE PD4；USART3 PD8/PD9，DE PB14；921600 baud，硬件 DE |
| USB | PA11/PA12，OTG_HS 内置全速 PHY，CDC 虚拟串口；48 MHz HSI48 时钟 |
| BMI088 | SPI2 PB13/PC1/PC2_C，3.75 Mbps，模式 3；ACC_CS PC0、GYRO_CS PC3_C，初始高；PE10/PE12 外部中断 |
| IMU 加热 | PB1 TIM3_CH4，1 kHz PWM，初始占空比 0 |
| LCD | SPI1 PB3/PD7，30 Mbps；PE15 CS 初始高，PB10 背光、PB11 复位、PD10 DC |
| 按键与电压 | PA15 用户按键输入；ADC1 扫描 PC4 INP4 电压、PA5 INP19 LCD 按键，循环 DMA |
| WS2812 | SPI6 MOSI PA7，SCK PC12，HSE 分频得到 6 Mbps，沿用官方编码所需配置 |
| 蜂鸣器 | PB15 TIM12_CH2，4 kHz PWM，初始占空比 0 |
| 四路 PWM | PA0/PA2 TIM2_CH1/CH3、PE9/PE13 TIM1_CH1/CH3，计数 1 MHz、周期 20 ms，初始脉宽 0 |
| W25Q64 | OCTOSPI2 Quad，经 OCTOSPIM Port1：PE11/PB2/PD11/PB0/PA3/PA1；8 MiB |
| 摄像头 | 8-bit DCMI + DMA；PA8 输出 HSE 24 MHz；PB12 RESET、PC5 PWDN；PB8/PB9 开漏软件 SCCB，初始释放为高 |
| 可控电源 | PC14 POWER_24V_1、PC13 POWER_24V_2、PC15 POWER_5V；沿用官方 ALL 配置，初始高电平使能 |
| 扩展 GPIO | PE14 输入 |
| RTOS | 保留 defaultTask、ChassisTask、Detect_Task；CMSIS V1；HAL 时基使用 TIM23 |
| DMA | ADC1 → DMA1_Stream0；UART5_RX → Stream1；USART1 RX/TX → Stream2/3；UART7 RX/TX → Stream4/5；USART10 RX/TX → Stream6/7；DCMI → DMA2_Stream0；中断优先级 5。USART2/3（RS485）未配置 DMA |

## 复用限制与生成后的工作

- 当前采用板载 LCD / WS2812 优先的配置。PB10/PB11 用于 LCD，不能同时作为 I2C2；PC12 用于 SPI6 时钟，不能同时作为扩展 SPI3 MOSI。扩展 SPI3 未启用，PC10/PC11、LCD 接口 PB4 保留未分配。这些接口替代功能不能直接全部同时启用。
- PB8/PB9 按官方摄像头驱动配置为软件 SCCB GPIO，也连接扩展口；当前没有启用硬件 I2C1。需要硬件 I2C 时应切换这两个引脚并配套更改摄像头驱动。
- 官方说明书部分文字引脚标注有误：SBUS 实际为 PD2，PA5 的 ADC 实际为 INP19；这里以原理图接线、芯片数据库和示例代码交叉核对后的结果为准。
- CubeMX 生成的是外设初始化及中间件框架。BMI088、LCD、WS2812、Flash、摄像头 SCCB/寄存器设置、遥控器解码、电机协议、CAN 过滤器规则和启动接收逻辑仍需应用代码。
- PWM 初始化不会自动调用 HAL_TIM_PWM_Start；加热及蜂鸣器初始脉宽为 0。电源控制 GPIO 初始化后则直接使能三路可控电源。
- 为避免未安排 DMA 缓冲区前发生缓存一致性问题，保持 I/D Cache 关闭。生成后 DMA 缓冲区必须放在 DMA 可访问的 SRAM，不能放在 DTCM；若以后开启 D-Cache，需另外处理缓存维护或 MPU。
- 使用 CubeMX 6.14.1 打开 IOC，保留 STM32Cube FW_H7 V1.12.1 与 STM32CubeIDE 工具链设置，然后生成代码。未执行代码生成或板上测试。

## 验证记录

已检查 IOC 键名唯一性、31 个外设与 84 个物理/虚拟引脚的注册表一致性、芯片数据库中的硬件复用映射、三路 DMA 无冲突、CAN 1 Mbps 时序以及三路 CAN RAM 区间不重叠。

尝试以 CubeMX 6.14.1 命令行加载并导出配置，软件停留在更新检查及内部提示 `Pin84 (VP_RIF_VS_RIF1) cannot be retrieved for this MCU`，未成功完成加载/导出，已停止该验证进程。原 IOC 内没有此 RIF 虚拟引脚；此项兼容性提示尚未解决，不能视为 CubeMX 加载验证通过。日志保留在 `tmp/mx-validation.log`。打开图形界面后需确认配置页及 Clock Configuration 无错误再生成代码。

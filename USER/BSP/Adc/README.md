# ADC BSP

`ADCInit()`：在 MX_DMA_Init/MX_ADC1_Init 后校准并启动 ADC1 双通道循环 DMA。
`ADCRead(input, &sample)`：非阻塞读取，成功时返回 ADC_STATUS_OK。

- ADC_INPUT_VBAT：Rank 1，PC4 / ADC1_INP4，电池分压端原始值，不是电池电压。
- ADC_INPUT_LCD_KEY：Rank 2，PA5 / ADC1_INP19，LCD 摇杆。
- 每路 16 位、每个完成的半缓冲区平均 8 次采样；启动后首块完成前返回 NOT_READY。
- 样本超过 100ms 返回 STALE；DMA/ADC 回调报错后返回 HAL_ERROR，调用 ADCInit 可尝试恢复。
- 两个 32 字节半区对齐缓存行，位于当前链接脚本 RAM_D1 的 .bss；DMA 完成后使对应缓存失效。
- BSP 独占 ADC1，不能另行 HAL_ADC_Start/Start_DMA 或重复定义 HAL ADC 回调。
- DMA 中断应及时运行；长时间屏蔽中断超过半缓冲填充周期可能丢样。
- 初始化和读取在任务串行调用；不改变 CubeMX 通道和外设时钟配置。

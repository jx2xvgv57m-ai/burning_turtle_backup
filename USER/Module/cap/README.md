# 电容

按 `26_infantry/application/Chassis/Cap.c`、`Cap.h` 适配，只有一个电容。

- 保留源工程的 `Supercap_ControlFrame_t`、`Supercap_FeedbackFrame_t` 和全局 `feedback_frame`。
- `Cap_task` 位于 `USER/Application/Chassis/cap_task.c`，延时357ms后调用 `Cap_init(MODULE_CAP)`，然后每1000ms发送“裁判功率上限减3W”、使能电容。`error_count`、`ret` 和任务延时配置归应用层管理。
- 保留 `Cap_Data_Get(can_id, rx_data)` 和 `cap_Get_Boosting_Power(_upper, _mid, _lower)`，boost公式及未使用的upper参数均与源工程一致。
- CAN2改为本工程的 `CAN_BUS_2`，ID仍为控制 `0x301`、反馈 `0x302`。用 `CANRegisterRx` 注册接收、`CANInit` 启动、`CANTransmit` 发送，不再使用旧HAL的邮箱等待。
- `Cap_init(ModuleIndex index)` 接收应用传入的设备编号，模块保存它并用于Detect注册和反馈续期，阈值100ms；模块内不写死 `MODULE_CAP`。同一编号可重试初始化，不同编号不能重复绑定唯一电容；系统已有 `DetectCheck()`。

保留的必要检查：反馈接收长度为6或8字节；控制帧尾部清零；发送功率限制在0..255W，避免负数或过大值转换越界。未增加实例数组、通用设备注册接口或新的boost控制策略。

接入时包含 `cap_task.h` 并在底盘应用创建一次 `Cap_task` 即可，对应 `MX_FDCAN2_Init()` 应先完成；本次未修改系统任务创建代码。模块层不依赖RTOS或裁判系统，也可由其他应用调用 `Cap_init(index)` 和 `Cap_Can_Control(power_limit, state)`。实际接线不在CAN2时，修改 `cap.h` 中的 `CAP_CAN_BUS`。

读取示例：`feedback_frame.voltage / 100.0f` 得到电压V。反馈由中断更新，读取多个字段需要一致快照时由应用加短临界区。`CAN_STATUS_HAL_ERROR` 可能表示帧已在BSP队列中，不应立即重发同一帧。

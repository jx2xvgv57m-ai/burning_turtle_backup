# 设备掉线检测

只有一张表：`detect_list[MODULE_COUNT]`与Module.h的设备列表一一对应，下标就是设备名称。没有类别或分组表格，注册、更新、扫描各一个接口。

```c
DetectRegister(MOTOR_CHASSIS_LF, 100); // 超时100ms
DetectRegister(REMOTE_MAIN, 50);

// 电机反馈已自动调用；其他设备在有效数据解析完成后调用：
DetectUpdate(REMOTE_MAIN);

DetectCheck(); // 一个函数扫描全表
uint8_t remote_online = detect_list[REMOTE_MAIN].status == DETECT_ONLINE;
```

`DetectRegister`返回`Detect_Status`，应检查是否成功；`DetectUpdate`和`DetectCheck`无返回值。三个接口都按值传入`ModuleIndex`，参数说明见detect.h。名称和数量都在Module.h定义，新增设备只改那一处。

注册后首次反馈前离线；有效数据到达即在线，距更新时间达到timeout_ms时离线。timeout_ms范围1..0x7FFFFFFF毫秒。重复注册同一设备被拒绝，不改变原阈值。越界名称或未注册设备的更新被忽略，未注册项始终离线。合法新数据自动恢复在线，不锁存故障。HAL毫秒支持一次回绕，不用于超过完整32位毫秒周期的断流记录。

配置在接收中断/任务开始前完成，每个设备由一个有效数据入口更新，发送控制数据不会续期。时间戳和标记由接收入口写入，扫描与更新并发时可能读到旧时间戳，下次扫描反映新数据。没有新建RTOS任务、对象指针或额外临界区。扫描由上层任务周期调用，周期应明显小于最短阈值，否则离线发现延迟超过一个周期。

DJI解析函数在完整合法反馈且匹配注册电机后更新对应设备。掉线检测不自动停止电机、清PID或复位；应用层决定策略。默认任务未自动接入。调试器可查看detect_list[MOTOR_YAW]的时间戳，实时在线状态以最近一次DetectCheck为准。

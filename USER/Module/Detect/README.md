# 设备掉线检测

实例标识由Module.h统一定义，Detect不再自设设备类别或全局编号池。内部是`devices[类别][组内编号]`二维表，按各组配置的COUNT检查边界。

```c
DetectRegister(MOTOR_CHASSIS_LF, 100); // 电机组id0
DetectRegister(REMOTE_MAIN, 50);      // 遥控器组id0，两者互不影响

// 电机解析已自动调用；其他设备在有效数据解析完成后调用：
DetectUpdate(REMOTE_MAIN);

uint8_t motor_online = DetectCheck(MOTOR_CHASSIS_LF);
uint8_t remote_online = DetectCheck(REMOTE_MAIN);
```

注册返回Detect_Status，应检查是否成功；另两个接口分别为void和uint8_t。三个接口均按值传入ModuleIndex，参数说明见detect.h。名称、类别、组内编号和数量都在Module.h定义；需要增加设备时修改该配置，不再把遥控器编号强制安排到电机后面。

注册后首次反馈前离线；有效数据到达即在线，距更新时间达到timeout_ms时离线。timeout_ms范围1..0x7FFFFFFF毫秒。重复注册同(type,id)被拒绝，不改变旧参数。越界/未注册更新忽略，查询返回0。合法新数据自动恢复在线，不锁存故障。HAL毫秒计数支持一次回绕，不用于超过完整32位毫秒周期的断流记录。

配置在接收中断/任务开始前完成，每个实例由一个有效数据入口更新，发送控制数据不会续期。时间戳和标记由接收入口写入，查询时并发更新可能读到旧状态，下次查询反映新数据。没有新建RTOS任务、对象指针或额外临界区。

DJI解析函数在完整合法反馈且匹配注册电机后更新其ModuleIndex。掉线检测不自动停止电机、清PID或复位；应用层决定策略。默认任务未自动接入。调试器可查看devices[MODULE_TYPE_DJI_MOTOR][MOTOR_CHASSIS_LF.id]的时间戳，实时在线状态以DetectCheck为准。

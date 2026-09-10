# 算法库

`PID/pid.h/.c` 提供固定周期的位置式PID，没有电机或HAL依赖。上层直接定义 `PID speed_pid;`，使用 `PIDInit`、`PIDCalculate`、`PIDClear`。

```c
PIDInit(&speed_pid, 1.0f, 0.01f, 0.0f, 2000.0f, 500.0f);
float output = PIDCalculate(&speed_pid, measured_rpm, target_rpm);
PIDClear(&speed_pid); // 停机时清状态，保留参数
```

算法是 `P=kp*error`，`I+=ki*error`，`D=kd*(error-last_error)`，积分和总输出分别限幅。与26_infantry的基本位置式PID使用相同周期约定；ki、kd包含周期影响，必须固定周期调用。它与旧电机库带dt的PID参数含义不同，迁移需重新换算/调参。

PID结构体由调用者持有，仅通过一个对象指针修改状态；不建立注册表或动态分配。调用者提供有效对象、有限数值和非负限幅。第一次计算以上一次误差0计算微分。当前不额外加入异常数检测或控制状态机。待实现算法统一见根目录 TODO.md。

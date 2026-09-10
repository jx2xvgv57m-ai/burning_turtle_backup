# 统一模块实例与容量

`Module.h`是项目的实例配置入口，不执行硬件注册。沿用Module_list设备类别，以ModuleIndex表示一个实例：

```c
typedef struct
{
    enum Module_list type;
    uint32_t id;
} ModuleIndex;
```

实例名称和固定编号全部放在该头文件中，例如MOTOR_CHASSIS_LF、MOTOR_YAW、REMOTE_MAIN、IMU_MAIN。每个名称是结构体常量，可直接按值传参；不同类别允许id相同。不要再在业务文件中定义同名枚举。

## 扩展实例

1. 在Module.h新增固定实例，例如 `static const ModuleIndex MOTOR_TRIGGER = {MODULE_TYPE_DJI_MOTOR, 4U};`。
2. 确认对应类别COUNT覆盖最大id+1。COUNT是编号空间大小，包括预留槽，不是运行时已注册数量。
3. 启动前调用对应模块的注册接口；名称定义本身不会连接或启动设备。

当前配置：DJI组预留32个编号，遥控器和IMU各1个。电机数组使用MODULE_DJI_MOTOR_COUNT；Detect为类别×最大组容量的二维表，并按每组各自COUNT检查边界。以后新增类别时，在Module_list及COUNT中配置，并更新Detect内部group_count映射。

CAN BSP独立配置BSP_CAN_MAX_RX_ROUTES，默认所有总线合计64条接收路由。一条路由是(bus,rx_id)，设备使用多个接收ID会占多条，只发送的设备不占。可修改BSP宏或通过构建定义覆盖，运行时满表返回NO_RESOURCE。电机数量不再引用这个宏。

CAN发送队列仍是每总线16帧，与注册设备数无关。扩大表只扩大软件容量，不增加总线带宽；实际负载、反馈频率和控制周期仍需实机验证。

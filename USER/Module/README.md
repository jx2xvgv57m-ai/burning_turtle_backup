# 统一设备列表

`Module.h`是全板设备的唯一列表，按云台、底盘、共用设备分段，末尾的`MODULE_COUNT`是全局数组容量。结构示例：

```c
typedef enum Module_list
{
    MODULE_MOTOR_4340_TEST = 0,
    MODULE_BOARD_CHASSIS,
    /* 其他云台设备加在这里 */
    MODULE_GIMBAL_COUNT,

    MODULE_CHASSIS_MOTOR_3508_RF,
    MODULE_BOARD_GIMBAL,
    /* 其他底盘设备加在这里 */
    MODULE_CHASSIS_COUNT,

    MODULE_IMU_MAIN,
    /* 两块板共用的设备加在这里 */
    MODULE_COUNT /**< 列表长度，自动决定模块数组容量，不是有效设备。 */
} ModuleIndex;
```

所有模块共用这一张表，不再有类别×容量的二维结构：Detect的状态表、电机的反馈表和输出表都以`ModuleIndex`为下标，容量统一为`MODULE_COUNT`。设备名称本身就是编号，注册和读取都按值传`ModuleIndex`。

## 扩展设备

1. 云台设备加在`MODULE_GIMBAL_COUNT`前，底盘设备加在`MODULE_CHASSIS_COUNT`前，共用设备加在`MODULE_COUNT`前。后续枚举值会自动顺移，代码使用枚举名访问设备。
2. 在`USER/Application/System/Monitor/monitor.c`的`module_device_meta`中补显示名，放到对应板型的条件编译段；共用设备放在条件编译段外。
3. 启动前调用对应模块的注册接口；DJI电机使用`DJIMotorRegister(index, bus, type, motor_id, timeout_ms)`同时注册电机和掉线检测，无需另行`DetectRegister`。名称定义本身不连接或启动设备。

监测界面的`module_count`由上述分段长度自动计算，创建、排序、翻页都使用此长度。`Monitor_GetDeviceIndex`把列表序号转换为全局设备编号，跳过中间两个计数标记，并把末尾共用设备加入当前板型列表。底盘列表还保留原配置中的`MODULE_MOTOR_4340_TEST`。新增设备无需修改界面循环或手填数量；漏填显示名时会保留设备行并显示`Unnamed`。

未注册的槽位不参与发送，也不参与检测扫描，读取时保持离线。单表不保存类别信息，因此`DJIMotorRegister`只检查编号是否小于`MODULE_COUNT`，由应用负责只把电机名称注册为电机。

CAN BSP独立配置BSP_CAN_MAX_RX_ROUTES，默认所有总线合计64条接收路由。一条路由是(bus,rx_id)，设备使用多个接收ID会占多条，只发送的设备不占。可修改BSP宏或通过构建定义覆盖，运行时满表返回NO_RESOURCE。电机数量不再引用这个宏。

CAN发送队列仍是每总线16帧，与注册设备数无关。扩大表只扩大软件容量，不增加总线带宽；实际负载、反馈频率和控制周期仍需实机验证。

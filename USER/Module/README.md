# 统一设备列表

`Module.h`是全板设备的唯一列表，按编号顺序把所有设备列在一起，末尾的`MODULE_COUNT`就是表长：

```c
typedef enum Module_list
{
    MOTOR_CHASSIS_LF = 0,
    MOTOR_CHASSIS_RF,
    MOTOR_YAW,
    MOTOR_PITCH,
    REMOTE_MAIN,
    IMU_MAIN,
    MODULE_COUNT /**< 列表长度，自动决定模块数组容量，不是有效设备。 */
} ModuleIndex;
```

所有模块共用这一张表，不再有类别×容量的二维结构：Detect的状态表、电机的反馈表和输出表都以`ModuleIndex`为下标，容量统一为`MODULE_COUNT`。设备名称本身就是编号，注册和读取都按值传`ModuleIndex`。

## 扩展设备

1. 在`MODULE_COUNT`之前加一个名称，编号自动接在后面，已有设备编号不变。
2. 启动前调用对应模块的注册接口；DJI电机使用`DJIMotorRegister(index, bus, type, motor_id, timeout_ms)`同时注册电机和掉线检测，无需另行`DetectRegister`。名称定义本身不连接或启动设备。
3. 表长就是整板容量，需要几台设备就列几项，没有按类别预留的备用编号。

未注册的槽位不参与发送，也不参与检测扫描，读取时保持离线。单表不保存类别信息，因此`DJIMotorRegister`只检查编号是否小于`MODULE_COUNT`，由应用负责只把电机名称注册为电机。

CAN BSP独立配置BSP_CAN_MAX_RX_ROUTES，默认所有总线合计64条接收路由。一条路由是(bus,rx_id)，设备使用多个接收ID会占多条，只发送的设备不占。可修改BSP宏或通过构建定义覆盖，运行时满表返回NO_RESOURCE。电机数量不再引用这个宏。

CAN发送队列仍是每总线16帧，与注册设备数无关。扩大表只扩大软件容量，不增加总线带宽；实际负载、反馈频率和控制周期仍需实机验证。

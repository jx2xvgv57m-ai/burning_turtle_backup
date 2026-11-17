# 日志发送

乌龟侧结构化日志发送，经 UART7 发到日志板落盘。

## 分层

- log_shared 协议、CRC8/CRC32、封帧、标签身份，与日志板逐字节一致，收发两端共用
- log_sdk 四级发送接口 Log_Debug/Info/Warn/Error
- log_port_turtle 注册 UART7 为仅发送口并发送

## 用法

```c
#include "log_sdk.h"

Log_Error("motor", "temp=%d", temp);
Log_Info("chassis", "speed=%.1f", vx);
```

system_init 开机已调用 Log_Init，无需手动初始化。

## 说明

- 标签名即身份，同名必同 CRC32，日志板按 CRC32 反查名字
- 日志板已登记的标签显示名字，未登记的显示 tag=0xXXXXXXXX
- 等级 Debug=0 Info=1 Warn=2 Error=3，帧头低3位携带
- 正文最长 128字节，超出截断
- UART7 921600波特率 8N1，仅发送不接收
- 上一帧未发完时新帧丢弃

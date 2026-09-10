# CAN 路由容量测试

编译真实bsp_can.c，只有HAL使用测试替身。验证跨三总线填满64条路由、同线超过16条、末尾路由分发、重复与容量拒绝、发送队列仍为独立16帧。

```powershell
$env:PATH = 'D:/CLion 2025.2.3/bin/mingw/bin;' + $env:PATH
& 'D:/CLion 2025.2.3/bin/mingw/bin/gcc.exe' -std=c11 -Wall -Wextra -Werror -O2 -I tests/can_capacity tests/can_capacity/test_capacity.c -o tests/can_capacity/test_capacity.exe
if ($LASTEXITCODE -eq 0) { & ./tests/can_capacity/test_capacity.exe }
```

增加 `-DBSP_CAN_MAX_RX_ROUTES=300` 可验证可配置容量以及超过255条时计数器不会截断。

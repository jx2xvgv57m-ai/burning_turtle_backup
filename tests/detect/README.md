# Detect测试

在仓库根目录执行：

```powershell
$env:PATH = 'D:/CLion 2025.2.3/bin/mingw/bin;' + $env:PATH
& 'D:/CLion 2025.2.3/bin/mingw/bin/gcc.exe' -std=c11 -Wall -Wextra -Werror -O2 -I tests/detect -I USER/Module -I USER/Module/Detect tests/detect/test_detect.c USER/Module/Detect/detect.c -o tests/detect/test_detect.exe
if ($LASTEXITCODE -eq 0) { & ./tests/detect/test_detect.exe }
```

模拟HAL_GetTick验证未注册更新、未收到首帧、0时刻首帧、超时边界、重连、跨类别同编号隔离与各组独立容量、重复注册不改状态、非法配置、计时回绕。电机有效/无效帧与Detect集成测试见tests/dji_motor。未验证硬件中断时序。

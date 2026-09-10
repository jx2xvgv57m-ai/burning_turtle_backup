# 电机分组测试

在仓库根目录执行：

```powershell
$env:PATH = 'D:/CLion 2025.2.3/bin/mingw/bin;' + $env:PATH
& 'D:/CLion 2025.2.3/bin/mingw/bin/gcc.exe' -std=c11 -Wall -Wextra -Werror -O2 -I tests/detect -I USER/Module -I USER/BSP -I USER/Module/DJIMotor -I USER/Module/Detect tests/dji_motor/test_dji_motor.c USER/Module/DJIMotor/dji_motor.c USER/Module/Detect/detect.c -o tests/dji_motor/test_dji_motor.exe
if ($LASTEXITCODE -eq 0) { & ./tests/dji_motor/test_dji_motor.exe }
```

验证固定软件编号的乱序/跳号注册（7、2、15、0、10）、编号越界与重复注册、失败不占编号、不覆盖已有绑定、未注册编号不发送、混合型号ID冲突、跨总线同ID、初始化错误后继续其他总线、首帧/跨圈/负反馈、三总线四组打包、型号限幅、空槽与零输出、发送错误后继续其他组、结构体类型检查和25台电机注册/高编号反馈发送。测试模拟CAN接口，不验证硬件时序。PID库本次未修改。

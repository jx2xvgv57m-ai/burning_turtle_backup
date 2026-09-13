# LCD 模块

来源：达妙 `CtrBoard-H7_LCD/User/lcd.c、lcd.h、lcdfont.h`。
保留厂家 LCD 函数名称、参数、初始化序列和绘图算法；仅将
`LCD_Writ_Bus` 的 SPI 发送改为 BSP 的 `SPITransmit`。
当前移植使用硬件 SPI1，不包含软件 SPI、图片示例；摇杆由 lcd_joystick.c 独立提供。

## 调用

CubeMX 的 `MX_GPIO_Init()` 和 `MX_SPI1_Init()` 已由 main 调用。
应用在单一显示任务或调度器启动前执行：

```c
#include "lcd.h"

LCD_Init();
LCD_Fill(0, 0, LCD_W, LCD_H, BLACK);
LCD_ShowString(20, 20, (const uint8_t *)"dmBot", WHITE, BLACK, 24, 0);
LCD_ShowIntNum(20, 60, 1234, 5, GREEN, BLACK, 32);
/* GBK 编码的“达妙科技”，避免 UTF-8 源码直接传中文。 */
LCD_ShowChinese(20, 100, (uint8_t *)"\xB4\xEF\xC3\xEE\xBF\xC6\xBC\xBC",
                WHITE, BLACK, 32, 0);
```

本次只接入库和构建路径，不自动初始化屏幕或添加显示任务。
`LCD_Init()` 含约 420ms 的 HAL_Delay；显示接口也阻塞，不能放在中断或电机实时控制循环中。
多任务使用时对完整 LCD 调用互斥，仅锁单次 SPI 发送不够。

## 硬件与显示

- SPI1：PB3 SCK、PD7 MOSI；PE15 CS、PD10 DC、PB11 RES、PB10 BLK。
- CubeMX 保留外设初始化；BSP 不重复初始化，也不修改 SPI2/SPI6 的配置。
- 当前 PLL1Q / 4 与厂家 PLL1Q / 8 的时钟组合得到相同 SPI1 时钟。
- `USE_HORIZONTAL=2`：280×240；0/1 为 240×280，2/3 为 280×240。
- RGB565，每像素两字节、高字节在前；图片须预先取模成数组。
- ASCII 字高 12/16/24/32；中文为对应大小的正方形字模。
- 字库文件保存为 UTF-8，但中文索引用 GBK 十六进制转义，保持厂家原始索引。
  只在 lcd.c 中包含 lcdfont.h，新增汉字也应使用 GBK 索引。
- mode=0 绘制背景，mode=1 只绘制笔画；更新数字优先使用 mode=0。
- `LCD_Fill` 的结束坐标不包含在范围内；其他接口请自行保证不越界。

## 保留的厂家限制

- void 显示接口不返回 SPI 错误；BSP 本身返回发送状态。
- 逐字节阻塞发送，无 LCD DMA，建议只更新变化区域。
- 中文输入按两字节步进，不支持直接传 UTF-8 字符串。
- 浮点函数内部使用 int16_t 存储放大后的值，有范围和格式限制。
- 不提供自动裁剪、自动换行、菜单或按键解码。

## 无显示时的调试观察

在 Watch 中添加 `lcd_debug`，让程序运行后查看：

- `init_stage`：1 复位延时，2 背光后延时，3 发送初始化命令，4 初始化函数结束。
- `attempted_bytes` / `completed_bytes`：尝试/成功发送字节数。
- `error_count`：发送失败次数；`first_error` 保存首次失败状态，不被后续成功覆盖。
- `first_error_command`：首次失败时对应的 LCD 命令。
- SPI 状态：0 成功、1 参数错误、2 未初始化、3 忙、4 超时、5 HAL 错误。

若阶段长期停在 2，检查 HAL tick 是否递增；若停在 3，检查 SPI 返回状态和 tick。
阶段 4 且错误数为零，仅证明 MCU 完成发送，不证明线路或屏幕接收正常；
进一步测量 PB3 SCK、PD7 MOSI、PE15 CS、PD10 DC、PB11 RES 及屏幕供电。
厂家超时仍为 65535ms，所以卡在第一次发送时计数可能暂未记录超时。

SPI1 时序已修正为模式 3（CPOL=HIGH、CPHA=2EDGE）：ST7789V2 手册
第 56 页规定 SDA 在 SCL 上升沿采样，因此主控在下降沿更新数据。
开启 MasterKeepIOState，避免逐字节 HAL 发送关闭 SPI 后释放引脚状态。
该修正同步于 Core/Src/spi.c 和 burning_turtle.ioc；需重新烧录后验证屏幕。

## 五向摇杆

包含 `lcd_joystick.h`，初始化时调用 `LCDJoystickInit()`，检查返回值。
它启动 ADC BSP，不依赖 LCD_Init，也不自动修改电机指令。
任务中每 1~5ms 调用以下代码：

```c
if (LCDJoystickUpdate() == ADC_STATUS_OK)
{
    LCD_JoystickState joystick = LCDJoystickGetState();
    if (joystick.valid && joystick.pressed == LCD_JOYSTICK_CENTER)
    {
        /* 本次更新产生中键按下事件，在这里处理确认操作。 */
    }
}
```

`key` 是持续方向，`pressed/released` 是本次更新的事件，下一次 Update 清除；
长按不会重复触发，方向切换可同时产生旧方向释放、新方向按下。
`valid=0` 表示还未去抖完成或采样不可用；必须检查后再使用方向。

按原理图，0/0.66/1.32/1.98/2.64/3.3V 对应中/左/右/上/下/松开。
使用 16 位 ADC 的相邻档位中点判定，稳定 20ms 才确认；中途抖动重新计时。
不支持多方向同时按下。以实际 `raw` 测量校验阈值，不能套用原理图 12 位 ADC 数值。
此次提供库和调用示例，未向现有电机实验任务绑定摇杆动作。

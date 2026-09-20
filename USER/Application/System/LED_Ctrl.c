//
// Created by 51791 on 2026/9/20.
//

#include "LED_Ctrl.h"
#include "cmsis_os.h"
#include "led.h"

void LEDTask(void const *argument) {
    (void)argument;

#ifdef CHASSIS_BOARD
    LEDSetBlink(0, 255, 255, 1,2000); // 每 2 秒闪 1 次
#elif defined(GIMBAL_BOARD)
    LEDSetBlink(0, 0, 255, 1,2000);
#endif

    for (;;) {
        // 这里可以添加LED控制的处理逻辑
        LEDUpdate();
        osDelay(100); // 延迟以避免占用过多CPU资源
    }
}

//
// Created by 51791 on 2026/9/20.
//

#include "Remote.h"

#include "cmsis_os.h"

void RemoteTask(void const *argument) {
    (void)argument;
    for (;;) {
        // 这里可以添加遥控处理的逻辑
        osDelay(10); // 延迟以避免占用过多CPU资源
    }
}

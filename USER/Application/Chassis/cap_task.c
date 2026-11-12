#include "cap_task.h"
#include "cmsis_os.h"
#include "Referee.h"

static uint32_t error_count = 0;
CAN_Status ret;

void Cap_task(void const *pvParameters)
{
    (void)pvParameters;
    osDelay(CAP_TASK_INIT_TIME);
    while ((ret = Cap_init(MODULE_CAP)) != CAN_STATUS_OK)
    {
        error_count++;
        osDelay(1000);
    }

    while (1)
    {
        ret = Cap_Can_Control((float)Referee.GameRobotStat.chassis_power_limit - 3.0f, 1U);
        if (ret != CAN_STATUS_OK)
        {
            error_count++;
        }
        osDelay(1000);
    }
}

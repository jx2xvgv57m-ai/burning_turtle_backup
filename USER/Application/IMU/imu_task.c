#include "imu_task.h"
#include "imu.h"
#include "cmsis_os.h"
#include "main.h"

bool IMU_init_flag = false;

void IMUTask(void const *argument)
{
    (void)argument;
    for (;;)
    {
        /* 与 Remote_Init 中 RemoteInit(MODULE_REMOTE_MAIN, ...) 相同的注册方式。 */
        while (IMUInit(MODULE_IMU_MAIN, SPI_BUS_2) != IMU_STATUS_OK)
        {
            osDelay(100U);
        }
        IMU_init_flag = true;
        uint32_t last_sample = HAL_GetTick();
        for (;;)
        {
            IMU_Status status = IMUUpdate();
            if (status == IMU_STATUS_OK)
            {
                last_sample = HAL_GetTick();
            }
            else if (status != IMU_STATUS_NO_DATA && status != IMU_STATUS_NOT_READY)
            {
                break;
            }
            /* 首次温度更新约需 1.28 s；一直没有首帧也应重试初始化。 */
            if ((uint32_t)(HAL_GetTick() - last_sample) >= 2000U)
            {
                break;
            }
            osDelay(1U);
        }
        IMU_init_flag = false;
        IMUDisableHeating();
        osDelay(100U);
    }
}

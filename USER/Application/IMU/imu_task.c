/*********************************************************************************************************
*                                              包含头文件
*********************************************************************************************************/
#include "imu_task.h"
#include "cmsis_os.h"
#include "main.h"
#include "buzzer.h"
#include "type.h"
/*********************************************************************************************************
*                                              参数选择
*********************************************************************************************************/
/* 0：加载已有零偏，不上电标定；1：每次上电重新标定并保存。 */
#ifndef IMU_CALIBRATE_ON_BOOT
#define IMU_CALIBRATE_ON_BOOT 0
#endif

/* 采用imu选择 0为板载imu，1为外置imu。 */
#ifndef IMU_USE_EXTERNAL
#define IMU_USE_EXTERNAL 0
#endif

/*********************************************************************************************************
*                                              内部变量
*********************************************************************************************************/
volatile bool IMU_init_flag = false;
volatile IMU_Status imu_init_status = IMU_STATUS_NOT_STARTED;
volatile IMU_Status imu_update_status = IMU_STATUS_NOT_STARTED;
volatile HAL_StatusTypeDef imu_buzzer_status = HAL_OK;


/*********************************************************************************************************
*                                              内部函数声明
*********************************************************************************************************/
bool IMU_init(void);
static void IMUBeep(uint16_t count, uint32_t period_ms);
static void IMUCalibration(void);


/*********************************************************************************************************
*                                              外部变量
*****************************************************************************************************************************************/
extern robot_info_t robot_info;



/*********************************************************************************************************
*                                              函数实现
*********************************************************************************************************/


void IMUTask(void const *argument)
{

    IMU_init_flag = IMU_init();
#if IMU_CALIBRATE_ON_BOOT
    IMUCalibrate();
#endif

    for (;;)
    {
        imu_update_status = IMUUpdate();
        if (imu_bmi088.calibrating) IMUCalibration();
        osDelay(1);
    }
}


bool IMU_init(void)
{
    //板载imu初始化
    while ((imu_init_status = IMUInit(MODULE_IMU_MAIN, SPI_BUS_2)) != IMU_STATUS_OK)
    {
        osDelay(100);
    }

    //todo:外置imu初始化
    #if IMU_USE_EXTERNAL

    #endif

    //角度获取info发布
    #if IMU_USE_EXTERNAL 
    //todo:外置imu角度获取info发布
    #else 
    //todo 注意这里可能会因为安装是反的，可能pitch和yaw的角度获取需要反向
    robot_info.absolute_gyro_yaw_get = &imu_bmi088.yaw;
    robot_info.absolute_gyro_pitch_get = &imu_bmi088.pitch;

    #endif

    return true;
}





/* 提示音期间继续采样，所有蜂鸣器操作均在IMU任务内完成。 */
static void IMUBeep(uint16_t count, uint32_t period_ms)
{
    while ((imu_buzzer_status = BuzzerSetBeep(count, period_ms)) != HAL_OK)
    {
        imu_update_status = IMUUpdate();
        osDelay(1);
    }
    uint32_t start = HAL_GetTick();
    while ((uint32_t)(HAL_GetTick() - start) < period_ms)
    {
        imu_update_status = IMUUpdate();
        imu_buzzer_status = BuzzerUpdate();
        osDelay(1);
    }
    imu_buzzer_status = BuzzerOff();
}

static void IMUCalibration(void)
{
    uint32_t start = HAL_GetTick();
    IMUBeep(1, 200); /* 开始：一短声。 */
    while (imu_bmi088.calibrating)
    {
        imu_update_status = IMUUpdate();
        if ((uint32_t)(HAL_GetTick() - start) >= 5000U)
        {
            imu_buzzer_status = BuzzerSetBeep(2, 1000);
            if (imu_buzzer_status == HAL_OK) imu_buzzer_status = BuzzerUpdate();
        }
        osDelay(1);
    }
    imu_buzzer_status = BuzzerOff();
    if (imu_bmi088.valid && imu_bmi088.calibrated && imu_bmi088.calibration_saved)
        IMUBeep(3, 600);  /* 标定并保存成功：三短声。 */
    else
        IMUBeep(4, 2000); /* 保存失败：每秒两声，持续两秒。 */
}

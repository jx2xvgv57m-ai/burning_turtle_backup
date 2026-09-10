#include <assert.h>
#include <stdio.h>
#include "detect.h"

static uint32_t tick;
uint32_t HAL_GetTick(void) { return tick; }
int main(void)
{
    assert(!DetectCheck(MOTOR_CHASSIS_LF));
    DetectUpdate(MOTOR_CHASSIS_LF);
    assert(DetectRegister(MOTOR_CHASSIS_LF,100)==DETECT_STATUS_OK);
    assert(DetectRegister(REMOTE_MAIN,20)==DETECT_STATUS_OK);
    assert(DetectRegister(IMU_MAIN,5)==DETECT_STATUS_OK);
    assert(!DetectCheck(MOTOR_CHASSIS_LF));
    DetectUpdate(MOTOR_CHASSIS_LF);
    assert(DetectCheck(MOTOR_CHASSIS_LF) && !DetectCheck(REMOTE_MAIN));
    DetectUpdate(REMOTE_MAIN);
    tick=20;
    assert(DetectCheck(MOTOR_CHASSIS_LF) && !DetectCheck(REMOTE_MAIN));
    assert(!DetectCheck(IMU_MAIN));
    tick=99; assert(DetectCheck(MOTOR_CHASSIS_LF));
    tick=100; assert(!DetectCheck(MOTOR_CHASSIS_LF));
    DetectUpdate(MOTOR_CHASSIS_LF); assert(DetectCheck(MOTOR_CHASSIS_LF));
    assert(DetectRegister(MOTOR_CHASSIS_LF,1000)==DETECT_STATUS_DUPLICATE_ID);
    tick=200; assert(!DetectCheck(MOTOR_CHASSIS_LF));
    ModuleIndex last={MODULE_TYPE_DJI_MOTOR,MODULE_DJI_MOTOR_COUNT-1};
    assert(DetectRegister(last,1)==DETECT_STATUS_OK);
    DetectUpdate(last); assert(DetectCheck(last));
    tick=201; assert(!DetectCheck(last));
    ModuleIndex bad_motor={MODULE_TYPE_DJI_MOTOR,MODULE_DJI_MOTOR_COUNT};
    ModuleIndex bad_remote={MODULE_TYPE_REMOTE,MODULE_REMOTE_COUNT};
    ModuleIndex bad_type={MODULE_TYPE_COUNT,0};
    ModuleIndex negative_type={(enum Module_list)-1,0};
    ModuleIndex invalids[]={bad_motor,bad_remote,bad_type,negative_type};
    for(unsigned i=0;i<4;++i)
    {
        assert(DetectRegister(invalids[i],100)==DETECT_STATUS_INVALID_ARGUMENT);
        DetectUpdate(invalids[i]); assert(!DetectCheck(invalids[i]));
    }
    assert(DetectRegister(MOTOR_YAW,0)==DETECT_STATUS_INVALID_ARGUMENT);
    assert(DetectRegister(MOTOR_YAW,0x80000000U)==DETECT_STATUS_INVALID_ARGUMENT);
    assert(DetectRegister(MOTOR_YAW,20)==DETECT_STATUS_OK);
    tick=UINT32_MAX-5; DetectUpdate(MOTOR_YAW);
    tick=13; assert(DetectCheck(MOTOR_YAW));
    tick=14; assert(!DetectCheck(MOTOR_YAW));
    DetectUpdate(MOTOR_YAW); assert(DetectCheck(MOTOR_YAW));
    puts("Detect ModuleIndex tests passed");
    return 0;
}

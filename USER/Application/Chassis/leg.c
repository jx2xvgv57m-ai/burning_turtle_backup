#include "cmsis_os.h"
#include "leg.h"
void LegTask(void const *argument) {
    (void)argument;
    //todo Leg_Init();
    for (;;) {
        //todo Leg_Ctrl();
        osDelay(1);
    }
}
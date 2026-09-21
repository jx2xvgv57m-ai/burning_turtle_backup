
#ifndef BURNING_TURTLE_LAUNCHER_H
#define BURNING_TURTLE_LAUNCHER_H
#include <stdbool.h>
#include <stdint.h>
void LauncherTask(void const *argument);
extern bool launcher_init_flag;

typedef struct {
    int16_t trigger_target_speed_rpm;
}launcher_gimbal_send_t;

typedef struct {
    int16_t trigger_speed_rpm;
}launcher_chassis_send_t;

typedef struct {
    launcher_gimbal_send_t *gimbal_send;
    launcher_chassis_send_t *chassis_send;

}launcher_t;



extern launcher_t launcher;


#endif //BURNING_TURTLE_LAUNCHER_H
#include "log_raw_send.h"
#ifdef CHASSIS_BOARD
#include "log_port_turtle.h"
#include "dji_motor.h"
#include "detect.h"
#include "Module.h"
#include "board_protocol.h"
#include "cmsis_os.h"
#define LOG_RAW_FRAME_LEN 78u
void Log_RawInit(void) { log_port_init(); }
static void pack_dji(uint8_t *p, ModuleIndex id, const volatile DJI_MotorMeasure *m, uint8_t offline) {
    uint16_t ecd = m->ecd; int16_t spd = m->speed_rpm; int16_t cur = m->given_current;
    p[0]=(uint8_t)id; p[1]=(uint8_t)ecd; p[2]=(uint8_t)(ecd>>8);
    p[3]=(uint8_t)spd; p[4]=(uint8_t)((uint16_t)spd>>8);
    p[5]=(uint8_t)cur; p[6]=(uint8_t)((uint16_t)cur>>8);
    p[7]=m->temperate; p[8]=0; p[9]=0; p[10]=offline;
}
static void pack_dm(uint8_t *p, ModuleIndex id, const Gimbal_MotorRaw *m, uint8_t offline) {
    p[0]=(uint8_t)id; p[1]=(uint8_t)m->p_int; p[2]=(uint8_t)(m->p_int>>8);
    p[3]=(uint8_t)m->v_int; p[4]=(uint8_t)(m->v_int>>8);
    p[5]=0; p[6]=0; p[7]=m->mos_temp; p[8]=m->rotor_temp; p[9]=m->state; p[10]=offline;
}
void LogRawTask(void const *argument) {
    (void)argument;
    Log_RawInit();
    uint8_t frame[LOG_RAW_FRAME_LEN];
    frame[0] = 0x5Cu;
    for (;;) {
        pack_dji(&frame[1],  MODULE_CHASSIS_MOTOR_3508_RF, &dji_motor_measure[MODULE_CHASSIS_MOTOR_3508_RF], (uint8_t)detect_list[MODULE_CHASSIS_MOTOR_3508_RF].status);
        pack_dji(&frame[12], MODULE_CHASSIS_MOTOR_3508_LF, &dji_motor_measure[MODULE_CHASSIS_MOTOR_3508_LF], (uint8_t)detect_list[MODULE_CHASSIS_MOTOR_3508_LF].status);
        pack_dji(&frame[23], MODULE_CHASSIS_MOTOR_3508_RB, &dji_motor_measure[MODULE_CHASSIS_MOTOR_3508_RB], (uint8_t)detect_list[MODULE_CHASSIS_MOTOR_3508_RB].status);
        pack_dji(&frame[34], MODULE_CHASSIS_MOTOR_3508_LB, &dji_motor_measure[MODULE_CHASSIS_MOTOR_3508_LB], (uint8_t)detect_list[MODULE_CHASSIS_MOTOR_3508_LB].status);
        pack_dm(&frame[45], MODULE_GIMBAL_DOWN_PITCH, &gimbal_raw_down_pitch, (uint8_t)detect_list[MODULE_GIMBAL_DOWN_PITCH].status);
        pack_dm(&frame[56], MODULE_GIMBAL_UP_PITCH,   &gimbal_raw_up_pitch,   (uint8_t)detect_list[MODULE_GIMBAL_UP_PITCH].status);
        pack_dm(&frame[67], MODULE_GIMBAL_YAW,        &gimbal_raw_yaw,        (uint8_t)detect_list[MODULE_GIMBAL_YAW].status);
        log_port_send(frame, LOG_RAW_FRAME_LEN);
        osDelay(100);
    }
}
#endif
//底盘电机打包发送

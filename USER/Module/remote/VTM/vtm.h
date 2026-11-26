#ifndef BURNING_TURTLE_VTM_H
#define BURNING_TURTLE_VTM_H

#include <stdbool.h>
#include <stdint.h>
#include "bsp_uart.h"
#include "key_board.h"

#define REMOTE_VTM_FRAME_LENGTH 21U
#define REMOTE_VTM_CHANNEL_CENTER 1024
#define REMOTE_VTM_SOF_1 0xA9U
#define REMOTE_VTM_SOF_2 0x53U

/* VTM 原始档位编码，与 Remote_Switch 的编码不同。 */
typedef enum
{
    REMOTE_VTM_MODE_C = 0,
    REMOTE_VTM_MODE_N = 1,
    REMOTE_VTM_MODE_S = 2
} Remote_VtmMode;

typedef struct
{
    int16_t channel[5]; /**< ch_0..ch_3、wheel，减去1024，范围-660..660。 */
    Remote_VtmMode mode_sw;
    bool pause;
    bool fn_left;
    bool fn_right;
    bool trigger;
    int16_t mouse_x;
    int16_t mouse_y;
    int16_t mouse_z;
    uint8_t mouse_left;   /**< 保留协议的2位原值。 */
    uint8_t mouse_right;
    uint8_t mouse_middle;
    uint16_t keyboard; /**< bit0..15: W S A D Shift Ctrl Q E R F G Z X C V B。 */
} Remote_Vtm;

extern volatile Remote_Vtm remote_vtm;
extern volatile Vtm_KeyBoard remote_vtm_keys; /**< 有效帧自动更新，读取时用短临界区取快照。 */

/**
 * @brief 注册并启动VTM接收，固定协议串口格式8N1。
 * @param index 设备编号，由调用方选择；与其他串口设备的编号不能重复。
 * @param port UART_PORT_*，由调用方选择。
 * @param baudrate 串口波特率，范围1..12500000。
 * @param timeout_ms 掉线检测阈值，范围1..0x7FFFFFFF毫秒。
 * @note 与FS16/DR16独立注册，可同时使用。相同参数重复调用可重试UARTInit，
 *       不支持运行中换端口或配置。任务读取remote_vtm时需在短临界区内取快照。
 *       掉线状态从detect_list[index]读取；本模块不决定整车控制映射。
 *       BSP也会按收到字节更新在线检测，在线不等于CRC有效。
 */
UART_Status VtmInit(ModuleIndex index, UART_Port port, uint32_t baudrate, uint32_t timeout_ms);

/** @brief 配置三组长按阈值，单位ms，范围1..0x7FFFFFFF；初始化阶段、接收启动前调用。
 *  默认键盘100ms、鼠标120ms、遥控按钮100ms。非法参数或接收已注册时返回false且不修改配置。
 *  status只读：RELAX松开、DOWN按下、CLICK短按松开、PRESS长按。
 *  CLICK维持到下一有效帧；click_flag保持到使用后清零，读取并清零需放在同一短临界区。
 *  超时后的首帧取消之前的按压重新计时，不会生成虚假的单击。
 *  无帧时状态不更新，任务仍须根据在线检测禁止使用过期输入，必要时调用VtmKeysReset。
 *  鼠标2位值沿用原键盘库的bit0判定：0/2松开、1/3按下；原始值仍保留。
 */
bool VtmSetKeyTiming(uint32_t keyboard_ms, uint32_t mouse_ms, uint32_t button_ms);

#endif

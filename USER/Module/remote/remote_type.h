#ifndef BURNING_TURTLE_REMOTE_TYPE_H
#define BURNING_TURTLE_REMOTE_TYPE_H

#include <stdbool.h>
#include <stdint.h>
#include "bsp_uart.h"
#include "remote_common.h"
#include "VTM/vtm.h"

#define REMOTE_CONTROLLER_FS16
//#define REMOTE_CONTROLLER_DJI_DR16

#if defined(REMOTE_CONTROLLER_DJI_DR16) == defined(REMOTE_CONTROLLER_FS16)
#error "Select exactly one remote controller in CMake: FS16 or DJI_DR16"
#endif

#if defined(REMOTE_CONTROLLER_DJI_DR16)
#include "DR16/dji_dr16.h"
#else
#include "FS_16/fs_16.h"
#endif

UART_Status RemoteInit(ModuleIndex index, UART_Port port, uint32_t baudrate);

#endif

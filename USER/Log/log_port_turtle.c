#include "log_port_turtle.h"
#include "bsp_uart.h"

#define LOG_UART_PORT UART_PORT_7
#define LOG_UART_BAUD 921600u

void log_port_init(void)
{
    UARTRegister(MODULE_LOG, LOG_UART_PORT, LOG_UART_BAUD, NULL);
    UARTInit(LOG_UART_PORT);
}

void log_port_send(const uint8_t *data, uint16_t len)
{
    (void)UARTTransmit(LOG_UART_PORT, data, len);
}

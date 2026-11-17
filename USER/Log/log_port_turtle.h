#ifndef LOG_PORT_TURTLE_H
#define LOG_PORT_TURTLE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

void log_port_init(void);
void log_port_send(const uint8_t *data, uint16_t len);

#ifdef __cplusplus
}
#endif
#endif

#ifndef LOG_CRC_H
#define LOG_CRC_H
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

uint8_t  log_crc8 (const uint8_t *data, uint32_t len);
uint32_t log_crc32(const uint8_t *data, uint32_t len);

#ifdef __cplusplus
}
#endif

#endif

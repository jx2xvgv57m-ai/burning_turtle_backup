#ifndef LOG_PROTOCOL_H
#define LOG_PROTOCOL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LOG_PREFIX       0x5Cu  //约定帧头开始
#define LOG_HEADER_LEN   9u     //帧格式9字节 prefix 1+tag_crc32 4+flag(level)1+len 2+header_crc8 1
#define LOG_PAYLOAD_MAX  128u   //日志payload上限

//四等级提示
typedef enum {
    LOG_LEVEL_DEBUG = 0,
    LOG_LEVEL_INFO  = 1,
    LOG_LEVEL_WARN  = 2,
    LOG_LEVEL_ERROR = 3,
} log_level_t;

typedef enum {
    LOG_OK         = 0,
    LOG_ERR_ARG    = -1,
    LOG_ERR_LEN    = -2,
    LOG_ERR_PREFIX = -3,
    LOG_ERR_HEADER = -4,
    LOG_ERR_DATA   = -5,
} log_status_t;

typedef struct {
    uint32_t       tag_crc32;
    uint8_t        level;
    uint16_t       length;
    const uint8_t *payload;
} log_frame_t;

int log_frame_pack(uint8_t *out, uint32_t tag_crc32, uint8_t level, const uint8_t *payload, uint16_t len);
int log_frame_parse(const uint8_t *buf, uint16_t total_len, log_frame_t *frame);

#ifdef __cplusplus
}
#endif

#endif

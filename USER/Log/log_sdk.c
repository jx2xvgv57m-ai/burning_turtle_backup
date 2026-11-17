#include "log_sdk.h"
#include "log_protocol.h"
#include "log_tag.h"
#include "log_port_turtle.h"
#include <stdarg.h>
#include <stdio.h>

void Log_Init(void)
{
    log_port_init();
}

static void log_emit(uint8_t level, const char *tag, const char *fmt, va_list ap)
{
    uint32_t crc = log_tag_register(tag);
    if (crc == 0u) return;

    char payload[LOG_PAYLOAD_MAX + 1u];
    int n = vsnprintf(payload, sizeof(payload), fmt, ap);
    if (n < 0) return;
    if ((unsigned)n >= sizeof(payload)) n = (int)sizeof(payload) - 1;

    uint8_t frame[LOG_HEADER_LEN + LOG_PAYLOAD_MAX + 1u];
    int len = log_frame_pack(frame, crc, level, (const uint8_t *)payload, (uint16_t)n);
    if (len <= 0) return;
    log_port_send(frame, (uint16_t)len);
}

void Log_Debug(const char *tag, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    log_emit(LOG_LEVEL_DEBUG, tag, fmt, ap);
    va_end(ap);
}

void Log_Info(const char *tag, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    log_emit(LOG_LEVEL_INFO, tag, fmt, ap);
    va_end(ap);
}

void Log_Warn(const char *tag, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    log_emit(LOG_LEVEL_WARN, tag, fmt, ap);
    va_end(ap);
}

void Log_Error(const char *tag, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    log_emit(LOG_LEVEL_ERROR, tag, fmt, ap);
    va_end(ap);
}

#include <stddef.h>
#include "log_protocol.h"
#include "log_crc.h"

int log_frame_pack(uint8_t *out, uint32_t tag_crc32, uint8_t level,
                   const uint8_t *payload, uint16_t len)
{
    if (out == NULL) return LOG_ERR_ARG;
    if (payload == NULL && len != 0) return LOG_ERR_ARG;
    if (len > LOG_PAYLOAD_MAX) return LOG_ERR_LEN;

    uint8_t lv = level;
    if (lv > (uint8_t)LOG_LEVEL_ERROR) lv = (uint8_t)LOG_LEVEL_ERROR;

    out[0] = LOG_PREFIX;
    out[1] = (uint8_t)(tag_crc32);
    out[2] = (uint8_t)(tag_crc32 >> 8);
    out[3] = (uint8_t)(tag_crc32 >> 16);
    out[4] = (uint8_t)(tag_crc32 >> 24);
    out[5] = lv & 0x07u;
    out[6] = (uint8_t)(len);
    out[7] = (uint8_t)(len >> 8);

    out[8] = log_crc8(out, 8u);  //header_crc8 覆盖前8字节校验前八字节

    for (uint16_t i = 0; i < len; i++) {
        out[9 + i] = payload[i];     //正文拷贝
    }

    out[9 + len] = log_crc8(out, (uint32_t)(9 + len)); //data_crc8 覆盖除自己以外的全部字节 检验除自己以外的整帧

    return (int)(LOG_HEADER_LEN + len + 1u);
}

int log_frame_parse(const uint8_t *buf, uint16_t total_len, log_frame_t *frame)
{
    if (buf == NULL || frame == NULL) return LOG_ERR_ARG;
    if (total_len < LOG_HEADER_LEN + 1u) return LOG_ERR_LEN;
    if (buf[0] != LOG_PREFIX) return LOG_ERR_PREFIX;
    if (buf[8] != log_crc8(buf, 8u)) return LOG_ERR_HEADER;

    uint32_t tag_crc32 = (uint32_t)buf[1] | ((uint32_t)buf[2] << 8)
                       | ((uint32_t)buf[3] << 16) | ((uint32_t)buf[4] << 24);
    uint8_t  level     = buf[5] & 0x07u;
    uint16_t length    = (uint16_t)buf[6] | ((uint16_t)buf[7] << 8);

    if (length > LOG_PAYLOAD_MAX) return LOG_ERR_LEN;
    if (total_len != (uint16_t)(LOG_HEADER_LEN + length + 1u)) return LOG_ERR_LEN;
    if (buf[9 + length] != log_crc8(buf, (uint32_t)(9 + length))) return LOG_ERR_DATA;

    frame->tag_crc32 = tag_crc32;
    frame->level     = level;
    frame->length    = length;
    frame->payload   = &buf[9];
    return LOG_OK;
}

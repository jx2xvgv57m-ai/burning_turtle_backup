#include "log_tag.h"
#include "log_crc.h"
#include <string.h>

//标签名与4字节CRC32身份的对照表，收发两端共用
typedef struct {
    uint32_t crc32;
    char     name[LOG_TAG_NAME_MAX + 1u];
} log_tag_entry_t;

static log_tag_entry_t s_tags[LOG_TAG_MAX];
static uint16_t        s_tag_count;

uint32_t log_tag_register(const char *name)
{
    if (name == NULL) return 0u;

    size_t n = strlen(name);
    if (n == 0u || n > LOG_TAG_NAME_MAX) return 0u;

    uint32_t crc = log_crc32((const uint8_t *)name, (uint32_t)n);

    for (uint16_t i = 0; i < s_tag_count; i++) {
        if (strcmp(s_tags[i].name, name) == 0) return s_tags[i].crc32;
    }
    for (uint16_t i = 0; i < s_tag_count; i++) {
        if (s_tags[i].crc32 == crc) return 0u;
    }
    if (s_tag_count >= LOG_TAG_MAX) return 0u;

    s_tags[s_tag_count].crc32 = crc;
    memcpy(s_tags[s_tag_count].name, name, n + 1u);
    s_tag_count++;

    return crc;
}

const char *log_tag_name(uint32_t crc32)
{
    for (uint16_t i = 0; i < s_tag_count; i++) {
        if (s_tags[i].crc32 == crc32) return s_tags[i].name;
    }
    return NULL;
}

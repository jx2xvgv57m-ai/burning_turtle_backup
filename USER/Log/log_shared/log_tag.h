#ifndef LOG_TAG_H
#define LOG_TAG_H
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LOG_TAG_MAX       32u   // 最多登记 32 个标签
#define LOG_TAG_NAME_MAX  24u   // 标签名最长 24 字符

uint32_t log_tag_register(const char *name);   // 名字登记为 CRC32 身份
const char *log_tag_name(uint32_t crc32);      // CRC32 反查名字

#ifdef __cplusplus
}
#endif

#endif

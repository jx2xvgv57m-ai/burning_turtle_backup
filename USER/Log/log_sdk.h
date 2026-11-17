#ifndef LOG_SDK_H
#define LOG_SDK_H
#ifdef __cplusplus
extern "C" {
#endif

void Log_Init(void);
void Log_Debug(const char *tag, const char *fmt, ...);
void Log_Info(const char *tag, const char *fmt, ...);
void Log_Warn(const char *tag, const char *fmt, ...);
void Log_Error(const char *tag, const char *fmt, ...);

#ifdef __cplusplus
}
#endif
#endif

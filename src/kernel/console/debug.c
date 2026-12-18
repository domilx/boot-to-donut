#include "debug.h"

static const char *const g_LogSeverityColors[] = {
    [LVL_INFO] = "\033[37m", [LVL_WARN] = "\033[1;33m",
    [LVL_ERROR] = "\033[1;31m", [LVL_CRITICAL] = "\033[1;37;41m",
};

void logf(const char *module, DebugLevel level, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);

    debugs(g_LogSeverityColors[level]);
    debugf("[%s] ", module);
    vdebugf(fmt, args);
    debugs("\033[0m\n");

    va_end(args);
}

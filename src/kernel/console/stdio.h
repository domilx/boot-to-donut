#pragma once
#include <stdarg.h>

void debugs(const char *str);
void vdebugf(const char *fmt, va_list args);
__attribute__((format(printf, 1, 2))) void debugf(const char *fmt, ...);

#include "stdio.h"
#include <platform.h>

void debugs(const char *str) {
    while (*str)
        Platform_DebugWrite(*str++);
}

static void print_number(unsigned long number, unsigned int base) {
    static const char digits[] = "0123456789abcdef";
    char buffer[20];
    int pos = 0;

    // digits come out backwards
    do {
        buffer[pos++] = digits[number % base];
        number /= base;
    } while (number);

    while (pos)
        Platform_DebugWrite(buffer[--pos]);
}

void vdebugf(const char *fmt, va_list args) {
    while (*fmt) {
        if (*fmt != '%') {
            Platform_DebugWrite(*fmt++);
            continue;
        }

        fmt++;
        bool wide = *fmt == 'l';
        if (wide)
            fmt++;

        switch (*fmt) {
        case 'd': {
            long value = wide ? va_arg(args, long) : va_arg(args, int);
            if (value < 0) {
                Platform_DebugWrite('-');
                print_number(0UL - (unsigned long)value, 10);
            } else {
                print_number((unsigned long)value, 10);
            }
            break;
        }
        case 'u':
        case 'x': {
            unsigned long value = wide ? va_arg(args, unsigned long) : va_arg(args, unsigned int);
            print_number(value, *fmt == 'x' ? 16 : 10);
            break;
        }
        case 's':
            debugs(va_arg(args, const char *));
            break;
        case '%':
            Platform_DebugWrite('%');
            break;
        default:
            Platform_DebugWrite('%');
            if (wide)
                Platform_DebugWrite('l');
            if (!*fmt)
                return;
            Platform_DebugWrite(*fmt);
            break;
        }
        fmt++;
    }
}

void debugf(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vdebugf(fmt, args);
    va_end(args);
}

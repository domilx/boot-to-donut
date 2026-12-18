#include "pit.h"
#include "io.h"
#include <stdint.h>

#define PIT_CHANNEL0 0x40
#define PIT_COMMAND 0x43

static uint16_t PIT_Read() {
    x86_64_outb(PIT_COMMAND, 0x00);
    uint8_t lo = x86_64_inb(PIT_CHANNEL0);
    uint8_t hi = x86_64_inb(PIT_CHANNEL0);
    return (uint16_t)(hi << 8 | lo);
}

void x86_64_PIT_WaitWrap() {
    uint16_t prev = PIT_Read();
    for (;;) {
        uint16_t now = PIT_Read();
        if (now > prev)
            return;
        prev = now;
    }
}

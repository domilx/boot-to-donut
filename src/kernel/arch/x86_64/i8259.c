#include "i8259.h"
#include "io.h"

#define PIC1_COMMAND_PORT 0x20
#define PIC1_DATA_PORT 0x21
#define PIC2_COMMAND_PORT 0xa0
#define PIC2_DATA_PORT 0xa1

#define PIC_REMAP 0x11
#define PIC_MODE_8086 0x01
#define PIC_END_OF_INTERRUPT 0x20

static void write_pic(uint16_t port, uint8_t value) {
    x86_64_outb(port, value);
    x86_64_iowait();
}

static void mask_irqs(uint16_t mask) {
    write_pic(PIC1_DATA_PORT, mask & 0xff);
    write_pic(PIC2_DATA_PORT, mask >> 8);
}

bool i8259_Initialize(uint8_t offset) {
    mask_irqs(0x1337);
    uint16_t mask = x86_64_inb(PIC1_DATA_PORT) | (x86_64_inb(PIC2_DATA_PORT) << 8);
    if (mask != 0x1337)
        return false;

    mask_irqs(0xffff);
    write_pic(PIC1_COMMAND_PORT, PIC_REMAP);
    write_pic(PIC2_COMMAND_PORT, PIC_REMAP);

    write_pic(PIC1_DATA_PORT, offset);
    write_pic(PIC2_DATA_PORT, offset + 8);

    // the second pic hangs off irq2 on the first
    write_pic(PIC1_DATA_PORT, 1 << 2);
    write_pic(PIC2_DATA_PORT, 2);

    write_pic(PIC1_DATA_PORT, PIC_MODE_8086);
    write_pic(PIC2_DATA_PORT, PIC_MODE_8086);

    // leave all irq lines masked for now
    mask_irqs(0xffff);
    return true;
}

void i8259_Acknowledge(int irq) {
    if (irq >= 8)
        x86_64_outb(PIC2_COMMAND_PORT, PIC_END_OF_INTERRUPT);
    x86_64_outb(PIC1_COMMAND_PORT, PIC_END_OF_INTERRUPT);
}

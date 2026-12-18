#include "irq.h"
#include "i8259.h"
#include "io.h"
#include "isr.h"
#include <console/debug.h>

#define PIC_REMAP_OFFSET 0x20

static void irq_handler(Registers *regs) {
    int irq = regs->interrupt - PIC_REMAP_OFFSET;
    log_warn("PIC", "Unhandled IRQ %d...", irq);
    i8259_Acknowledge(irq);
}

void x86_64_IRQ_Initialize() {
    if (!i8259_Initialize(PIC_REMAP_OFFSET)) {
        log_warn("PIC", "No PIC found!");
        return;
    }

    log_info("PIC", "Found 8259 PIC.");
    for (int i = 0; i < 16; i++)
        x86_64_ISR_RegisterHandler(PIC_REMAP_OFFSET + i, irq_handler);
    x86_64_EnableInterrupts();
}

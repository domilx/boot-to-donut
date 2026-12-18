#include "isr.h"
#include "idt.h"
#include "gdt.h"
#include "io.h"
#include <stddef.h>
#include <console/debug.h>

#define MODULE "ISR"

extern void (*const x86_64_ISRStubs[256])(void);
static ISRHandler g_ISRHandlers[256];

static const char *const g_Exceptions[] = {"Divide by zero error",
                                           "Debug",
                                           "Non-maskable Interrupt",
                                           "Breakpoint",
                                           "Overflow",
                                           "Bound Range Exceeded",
                                           "Invalid Opcode",
                                           "Device Not Available",
                                           "Double Fault",
                                           "Coprocessor Segment Overrun",
                                           "Invalid TSS",
                                           "Segment Not Present",
                                           "Stack-Segment Fault",
                                           "General Protection Fault",
                                           "Page Fault",
                                           "",
                                           "x87 Floating-Point Exception",
                                           "Alignment Check",
                                           "Machine Check",
                                           "SIMD Floating-Point Exception",
                                           "Virtualization Exception",
                                           "Control Protection Exception ",
                                           "",
                                           "",
                                           "",
                                           "",
                                           "",
                                           "",
                                           "Hypervisor Injection Exception",
                                           "VMM Communication Exception",
                                           "Security Exception",
                                           ""};

void x86_64_ISR_Initialize() {
    for (int i = 0; i < 256; i++) {
        uint8_t flags = IDT_FLAG_GATE_INTERRUPT;
        if (i != 0x80)
            flags |= IDT_FLAG_PRESENT;
        x86_64_IDT_SetGate(i, x86_64_ISRStubs[i], x86_64_GDT_CODE_SEGMENT, flags);
    }
}

void x86_64_ISR_Handler(Registers *regs) {
    if (g_ISRHandlers[regs->interrupt] != NULL)
        g_ISRHandlers[regs->interrupt](regs);

    else if (regs->interrupt >= 32)
        log_err(MODULE, "Unhandled interrupt %d!", (int)regs->interrupt);

    else {
        log_crit(MODULE, "Unhandled exception %d %s", (int)regs->interrupt,
                 g_Exceptions[regs->interrupt]);

        log_crit(MODULE, "  rax=%lx  rbx=%lx  rcx=%lx  rdx=%lx", regs->rax, regs->rbx, regs->rcx,
                 regs->rdx);
        log_crit(MODULE, "  rsi=%lx  rdi=%lx  rbp=%lx  rsp=%lx", regs->rsi, regs->rdi, regs->rbp,
                 regs->rsp);
        log_crit(MODULE, "  r8=%lx  r9=%lx  r10=%lx  r11=%lx", regs->r8, regs->r9, regs->r10,
                 regs->r11);
        log_crit(MODULE, "  r12=%lx  r13=%lx  r14=%lx  r15=%lx", regs->r12, regs->r13, regs->r14,
                 regs->r15);
        log_crit(MODULE, "  rip=%lx  rflags=%lx  cs=%lx  ss=%lx", regs->rip, regs->rflags,
                 regs->cs, regs->ss);
        log_crit(MODULE, "  interrupt=%lx  errorcode=%lx", regs->interrupt, regs->error);

        log_crit(MODULE, "KERNEL PANIC!");
        x86_64_Panic();
    }
}

void x86_64_ISR_RegisterHandler(int interrupt, ISRHandler handler) {
    if (interrupt < 0 || interrupt >= 256)
        return;
    g_ISRHandlers[interrupt] = handler;
    x86_64_IDT_EnableGate(interrupt);
}

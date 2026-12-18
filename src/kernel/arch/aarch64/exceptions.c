#include <console/debug.h>
#include <platform.h>
#include <stdint.h>

#define MODULE "EXCEPTION"

typedef struct {
    uint64_t x[31];
} ExceptionFrame;

static const char *const g_Kinds[16] = {
    "Synchronous (SP0)",     "IRQ (SP0)",           "FIQ (SP0)",
    "SError (SP0)",          "Synchronous",         "IRQ",
    "FIQ",                   "SError",              "Synchronous (EL0 64-bit)",
    "IRQ (EL0 64-bit)",      "FIQ (EL0 64-bit)",    "SError (EL0 64-bit)",
    "Synchronous (EL0 32-bit)", "IRQ (EL0 32-bit)", "FIQ (EL0 32-bit)",
    "SError (EL0 32-bit)",
};

#define READ_SYSREG(name)                                                                          \
    ({                                                                                             \
        uint64_t value;                                                                            \
        __asm__ volatile("mrs %0, " #name : "=r"(value));                                          \
        value;                                                                                     \
    })

__attribute__((noreturn)) void Exception_Panic(int kind, const ExceptionFrame *frame) {
    uint64_t esr = READ_SYSREG(esr_el1);
    uint64_t cpu = READ_SYSREG(mpidr_el1) & 0xff;

    log_crit(MODULE, "%s exception on CPU %lu", g_Kinds[kind & 15], cpu);
    log_crit(MODULE, "  esr=%lx (class %lx)  elr=%lx  far=%lx  spsr=%lx", esr, esr >> 26,
             READ_SYSREG(elr_el1), READ_SYSREG(far_el1), READ_SYSREG(spsr_el1));
    for (int i = 0; i < 28; i += 4)
        log_crit(MODULE, "  x%d=%lx  x%d=%lx  x%d=%lx  x%d=%lx", i, frame->x[i], i + 1,
                 frame->x[i + 1], i + 2, frame->x[i + 2], i + 3, frame->x[i + 3]);
    log_crit(MODULE, "  x28=%lx  x29=%lx  x30=%lx", frame->x[28], frame->x[29], frame->x[30]);
    log_crit(MODULE, "KERNEL PANIC!");
    Platform_Halt();
}

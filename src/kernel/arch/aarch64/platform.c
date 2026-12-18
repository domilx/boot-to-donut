#include <platform.h>
#include "gic.h"
#include "ramfb.h"
#include "uart.h"
#include <stddef.h>

#define PSCI_CPU_ON 0xC4000003
#define PSCI_SUCCESS 0
#define MAX_FRAMEBUFFER_PIXELS (1920 * 1080)
#define CNTKCTL_EVNTEN (1 << 2)
#define EVENT_STREAM_BIT 14

extern char secondary_entry[];

static uint32_t g_Framebuffer[MAX_FRAMEBUFFER_PIXELS] __attribute__((aligned(4096)));
static PlatformCpuEntry g_CpuEntry;
static int g_OnlineCpus;

#define READ_SYSREG(name)                                                                          \
    ({                                                                                             \
        uint64_t value;                                                                            \
        __asm__ volatile("mrs %0, " #name : "=r"(value));                                          \
        value;                                                                                     \
    })

static int64_t Psci_Call(uint64_t function, uint64_t arg0, uint64_t arg1, uint64_t arg2) {
    register uint64_t x0 __asm__("x0") = function;
    register uint64_t x1 __asm__("x1") = arg0;
    register uint64_t x2 __asm__("x2") = arg1;
    register uint64_t x3 __asm__("x3") = arg2;
    __asm__ volatile("hvc #0" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x3) : "memory");
    return (int64_t)x0;
}

static void EnableEventStream() {
    uint64_t control = READ_SYSREG(cntkctl_el1);
    control = (control & ~0xF0UL) | CNTKCTL_EVNTEN | (EVENT_STREAM_BIT << 4);
    __asm__ volatile("msr cntkctl_el1, %0\n\tisb" ::"r"(control));
}

static void InitializeCpu() {
    EnableEventStream();
    Gic_InitializeCpu();
}

void Platform_Initialize() {
    Gic_InitializeDistributor();
    InitializeCpu();
}

void Platform_DebugWrite(char c) { Uart_Write(c); }

uint64_t Platform_Ticks() {
    uint64_t value;
    __asm__ volatile("isb\n\tmrs %0, cntvct_el0" : "=r"(value));
    return value;
}

uint64_t Platform_TicksPerSecond() { return READ_SYSREG(cntfrq_el0); }

void Platform_SleepUntil(uint64_t ticks) {
    __asm__ volatile("msr cntv_cval_el0, %0\n\tmsr cntv_ctl_el0, %1\n\tisb" ::"r"(ticks), "r"(1UL));
    while (Platform_Ticks() < ticks)
        __asm__ volatile("wfi");
    __asm__ volatile("msr cntv_ctl_el0, %0\n\tisb" ::"r"(0UL));
}

uint32_t *Platform_SetVideoMode(int width, int height) {
    if (width <= 0 || height <= 0 || width * height > MAX_FRAMEBUFFER_PIXELS)
        return NULL;
    return Ramfb_Configure(g_Framebuffer, width, height) ? g_Framebuffer : NULL;
}

void Platform_SecondaryMain(int cpu) {
    InitializeCpu();
    __atomic_add_fetch(&g_OnlineCpus, 1, __ATOMIC_ACQ_REL);
    g_CpuEntry(cpu);
    Platform_Halt();
}

int Platform_StartCpus(PlatformCpuEntry entry) {
    g_CpuEntry = entry;
    __atomic_store_n(&g_OnlineCpus, 1, __ATOMIC_RELEASE);

    int started = 1;
    for (int cpu = 1; cpu < PLATFORM_MAX_CPUS; cpu++) {
        if (Psci_Call(PSCI_CPU_ON, cpu, (uintptr_t)secondary_entry, cpu) != PSCI_SUCCESS)
            break;
        started++;
    }

    uint64_t deadline = Platform_Ticks() + Platform_TicksPerSecond();
    while (__atomic_load_n(&g_OnlineCpus, __ATOMIC_ACQUIRE) < started &&
           Platform_Ticks() < deadline)
        Platform_WaitForEvent();
    return __atomic_load_n(&g_OnlineCpus, __ATOMIC_ACQUIRE);
}

void Platform_WaitForEvent() { __asm__ volatile("wfe"); }

void Platform_SignalEvent() { __asm__ volatile("dsb ish\n\tsev" ::: "memory"); }

void Platform_IdleUntilWoken() {
    __asm__ volatile("wfi");
    Gic_AcknowledgeAll();
}

void Platform_WakeOtherCpus() { Gic_SendWakeToOthers(); }

void Platform_Halt() {
    __asm__ volatile("msr daifset, #0xf");
    for (;;)
        __asm__ volatile("wfe");
}

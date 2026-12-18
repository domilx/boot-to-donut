#include <platform.h>
#include "bga.h"
#include "e9.h"
#include "gdt.h"
#include "idt.h"
#include "io.h"
#include "irq.h"
#include "isr.h"
#include "pit.h"

#define CALIBRATION_WRAPS 8

void Kernel_Main();

static uint64_t g_TicksPerSecond;

static inline uint64_t ReadTsc() {
    uint32_t lo, hi;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    return (uint64_t)hi << 32 | lo;
}

void start(void) { Kernel_Main(); }

void Platform_Initialize() {
    x86_64_GDT_Initialize();
    x86_64_IDT_Initialize();
    x86_64_ISR_Initialize();
    x86_64_IRQ_Initialize();

    x86_64_PIT_WaitWrap();
    uint64_t begin = ReadTsc();
    for (int i = 0; i < CALIBRATION_WRAPS; i++)
        x86_64_PIT_WaitWrap();
    uint64_t elapsed = ReadTsc() - begin;
    g_TicksPerSecond = elapsed * PIT_FREQUENCY / ((uint64_t)CALIBRATION_WRAPS * PIT_COUNTS_PER_WRAP);
}

void Platform_DebugWrite(char c) { e9_putc(c); }

uint64_t Platform_Ticks() { return ReadTsc(); }

uint64_t Platform_TicksPerSecond() { return g_TicksPerSecond; }

void Platform_SleepUntil(uint64_t ticks) {
    while (ReadTsc() < ticks)
        __asm__ volatile("pause");
}

uint32_t *Platform_SetVideoMode(int width, int height) {
    return x86_64_BGA_SetMode((uint16_t)width, (uint16_t)height);
}

int Platform_StartCpus(PlatformCpuEntry entry) {
    (void)entry;
    return 1;
}

void Platform_WaitForEvent() { __asm__ volatile("pause"); }

void Platform_SignalEvent() {}

void Platform_IdleUntilWoken() { __asm__ volatile("pause"); }

void Platform_WakeOtherCpus() {}

void Platform_Halt() { x86_64_Panic(); }

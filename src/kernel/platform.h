#pragma once
#include <stdint.h>
#include <stdbool.h>

#define PLATFORM_MAX_CPUS 8

typedef void (*PlatformCpuEntry)(int cpu);

void Platform_Initialize();

void Platform_DebugWrite(char c);

uint64_t Platform_Ticks();
uint64_t Platform_TicksPerSecond();
void Platform_SleepUntil(uint64_t ticks);

uint32_t *Platform_SetVideoMode(int width, int height);

int Platform_StartCpus(PlatformCpuEntry entry);
void Platform_WaitForEvent();
void Platform_SignalEvent();
void Platform_IdleUntilWoken();
void Platform_WakeOtherCpus();
__attribute__((noreturn)) void Platform_Halt();

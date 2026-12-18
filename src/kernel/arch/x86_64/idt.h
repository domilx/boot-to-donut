#pragma once
#include <stdint.h>

typedef enum {
    IDT_FLAG_GATE_INTERRUPT = 0xE,
    IDT_FLAG_PRESENT = 0x80,

} IDT_FLAGS;

void x86_64_IDT_Initialize();
void x86_64_IDT_EnableGate(int interrupt);
void x86_64_IDT_SetGate(int interrupt, void *base, uint16_t segmentDescriptor, uint8_t flags);

#include "idt.h"
#include <stdint.h>

typedef struct {
    uint16_t BaseLow;
    uint16_t SegmentSelector;
    uint8_t InterruptStackTable;
    uint8_t Flags;
    uint16_t BaseMiddle;
    uint32_t BaseHigh;
    uint32_t Reserved;
} __attribute__((packed)) IDTEntry;

typedef struct {
    uint16_t Limit;
    uint64_t Base;
} __attribute__((packed)) IDTDescriptor;

static IDTEntry g_IDT[256];

void x86_64_IDT_SetGate(int interrupt, void *base, uint16_t segmentDescriptor, uint8_t flags) {
    uint64_t address = (uint64_t)(uintptr_t)base;
    g_IDT[interrupt].BaseLow = address & 0xFFFF;
    g_IDT[interrupt].SegmentSelector = segmentDescriptor;
    g_IDT[interrupt].InterruptStackTable = 0;
    g_IDT[interrupt].Flags = flags;
    g_IDT[interrupt].BaseMiddle = (address >> 16) & 0xFFFF;
    g_IDT[interrupt].BaseHigh = address >> 32;
    g_IDT[interrupt].Reserved = 0;
}

void x86_64_IDT_EnableGate(int interrupt) { g_IDT[interrupt].Flags |= IDT_FLAG_PRESENT; }

void x86_64_IDT_Initialize() {
    IDTDescriptor descriptor = {sizeof(g_IDT) - 1, (uint64_t)(uintptr_t)g_IDT};
    __asm__ volatile("lidt %0" ::"m"(descriptor));
}

#pragma once
#include <stdint.h>

static inline void mmio_write16(uintptr_t address, uint16_t value) {
    *(volatile uint16_t *)address = value;
}

static inline void mmio_write32(uintptr_t address, uint32_t value) {
    *(volatile uint32_t *)address = value;
}

static inline void mmio_write64(uintptr_t address, uint64_t value) {
    *(volatile uint64_t *)address = value;
}

static inline uint8_t mmio_read8(uintptr_t address) { return *(volatile uint8_t *)address; }

static inline uint32_t mmio_read32(uintptr_t address) { return *(volatile uint32_t *)address; }

static inline void memory_barrier() { __asm__ volatile("dsb sy" ::: "memory"); }

#pragma once
#include <stdint.h>

#define MEMORY_USABLE 1

typedef struct {
    uint64_t begin, length;
    uint32_t type;
} MemoryRegion;

typedef struct {
    const MemoryRegion *regions;
    uint32_t count;
} MemoryInfo;

void Memory_Detect(MemoryInfo *info);

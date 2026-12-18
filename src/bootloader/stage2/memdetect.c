#include "x86.h"
#include "memdetect.h"

#define MAX_REGIONS 128
static MemoryRegion regions[MAX_REGIONS];

void Memory_Detect(MemoryInfo *info) {
    uint32_t continuation = 0;
    info->count = 0;
    info->regions = regions;
    for (unsigned attempts = 0; attempts < MAX_REGIONS; attempts++) {
        E820MemoryBlock block = {0};
        block.ACPI = 1;
        int bytes = x86_E820GetNextBlock(&block, &continuation);
        if (bytes < 20)
            break;
        if (block.Length && (bytes < 24 || (block.ACPI & 1))) {
            MemoryRegion *r = &regions[info->count++];
            r->begin = block.Base;
            r->length = block.Length;
            r->type = block.Type;
        }
        // the last call can still give us a region
        if (!continuation)
            break;
    }
}

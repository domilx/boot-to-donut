#include "gdt.h"
#include <stdint.h>

typedef struct {
    uint16_t LimitLow;    // limit (bits 0-15)
    uint16_t BaseLow;     // base (bits 0-15)
    uint8_t BaseMiddle;   // base (bits 16-23)
    uint8_t Access;       // access
    uint8_t FlagsLimitHi; // limit (bits 16-19) | flags
    uint8_t BaseHigh;     // base (bits 24-31)
} __attribute__((packed)) GDTEntry;

typedef struct {
    uint16_t Limit; // sizeof(gdt) - 1
    uint64_t Base;  // address of GDT
} __attribute__((packed)) GDTDescriptor;

typedef enum {
    GDT_ACCESS_CODE_READABLE = 0x02,
    GDT_ACCESS_DATA_WRITEABLE = 0x02,

    GDT_ACCESS_DATA_SEGMENT = 0x10,
    GDT_ACCESS_CODE_SEGMENT = 0x18,

    GDT_ACCESS_RING0 = 0x00,

    GDT_ACCESS_PRESENT = 0x80,

} GDT_ACCESS;

typedef enum {
    GDT_FLAG_64BIT = 0x20,
    GDT_FLAG_32BIT = 0x40,

    GDT_FLAG_GRANULARITY_4K = 0x80,
} GDT_FLAGS;

#define GDT_LIMIT_LOW(limit) (limit & 0xFFFF)
#define GDT_BASE_LOW(base) (base & 0xFFFF)
#define GDT_BASE_MIDDLE(base) ((base >> 16) & 0xFF)
#define GDT_FLAGS_LIMIT_HI(limit, flags) (((limit >> 16) & 0xF) | ((flags) & 0xF0))
#define GDT_BASE_HIGH(base) ((base >> 24) & 0xFF)

#define GDT_ENTRY(base, limit, access, flags)                                                      \
    {GDT_LIMIT_LOW(limit),                                                                         \
     GDT_BASE_LOW(base),                                                                           \
     GDT_BASE_MIDDLE(base),                                                                        \
     access,                                                                                       \
     GDT_FLAGS_LIMIT_HI(limit, flags),                                                             \
     GDT_BASE_HIGH(base)}

static const GDTEntry g_GDT[] = {
    // null descriptor
    GDT_ENTRY(0, 0, 0, 0),

    // kernel code
    GDT_ENTRY(0, 0xFFFFF,
              GDT_ACCESS_PRESENT | GDT_ACCESS_RING0 | GDT_ACCESS_CODE_SEGMENT |
                  GDT_ACCESS_CODE_READABLE,
              GDT_FLAG_64BIT | GDT_FLAG_GRANULARITY_4K),

    // kernel data
    GDT_ENTRY(0, 0xFFFFF,
              GDT_ACCESS_PRESENT | GDT_ACCESS_RING0 | GDT_ACCESS_DATA_SEGMENT |
                  GDT_ACCESS_DATA_WRITEABLE,
              GDT_FLAG_32BIT | GDT_FLAG_GRANULARITY_4K),
};

void x86_64_GDT_Load(const GDTDescriptor *descriptor, uint16_t codeSegment, uint16_t dataSegment);

void x86_64_GDT_Initialize() {
    GDTDescriptor descriptor = {sizeof(g_GDT) - 1, (uint64_t)(uintptr_t)g_GDT};
    x86_64_GDT_Load(&descriptor, x86_64_GDT_CODE_SEGMENT, x86_64_GDT_DATA_SEGMENT);
}

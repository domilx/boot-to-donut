#include "ramfb.h"
#include "mmio.h"
#include <stddef.h>

#define FWCFG_BASE 0x09020000UL
#define FWCFG_DATA (FWCFG_BASE + 0x00)
#define FWCFG_SELECTOR (FWCFG_BASE + 0x08)
#define FWCFG_DMA (FWCFG_BASE + 0x10)

#define FWCFG_ID 0x01
#define FWCFG_FILE_DIR 0x19
#define FWCFG_FEATURE_DMA (1 << 1)

#define FWCFG_DMA_ERROR 0x01
#define FWCFG_DMA_READ 0x02
#define FWCFG_DMA_SELECT 0x08
#define FWCFG_DMA_WRITE 0x10

#define DRM_FORMAT_XRGB8888 0x34325258

typedef struct {
    uint32_t control;
    uint32_t length;
    uint64_t address;
} __attribute__((packed, aligned(16))) FwCfgDmaAccess;

typedef struct {
    uint32_t size;
    uint16_t select;
    uint16_t reserved;
    char name[56];
} __attribute__((packed)) FwCfgFile;

typedef struct {
    uint64_t address;
    uint32_t fourcc;
    uint32_t flags;
    uint32_t width;
    uint32_t height;
    uint32_t stride;
} __attribute__((packed)) RamfbConfig;

static uint32_t FwCfg_ReadId() {
    mmio_write16(FWCFG_SELECTOR, __builtin_bswap16(FWCFG_ID));
    uint32_t id = 0;
    for (int i = 0; i < 4; i++)
        id |= (uint32_t)mmio_read8(FWCFG_DATA) << (8 * i);
    return id;
}

static bool FwCfg_Dma(uint32_t control, void *buffer, uint32_t length) {
    volatile FwCfgDmaAccess access = {
        .control = __builtin_bswap32(control),
        .length = __builtin_bswap32(length),
        .address = __builtin_bswap64((uintptr_t)buffer),
    };
    memory_barrier();
    mmio_write64(FWCFG_DMA, __builtin_bswap64((uintptr_t)&access));

    uint32_t status;
    do {
        memory_barrier();
        status = __builtin_bswap32(access.control);
    } while (status & ~FWCFG_DMA_ERROR);
    return !(status & FWCFG_DMA_ERROR);
}

static bool FwCfg_FindFile(const char *name, uint16_t *select) {
    uint32_t count;
    if (!FwCfg_Dma(FWCFG_FILE_DIR << 16 | FWCFG_DMA_SELECT | FWCFG_DMA_READ, &count, sizeof(count)))
        return false;
    count = __builtin_bswap32(count);

    for (uint32_t i = 0; i < count; i++) {
        FwCfgFile file;
        if (!FwCfg_Dma(FWCFG_DMA_READ, &file, sizeof(file)))
            return false;
        size_t length = 0;
        while (name[length] && name[length] == file.name[length])
            length++;
        if (!name[length] && !file.name[length]) {
            *select = __builtin_bswap16(file.select);
            return true;
        }
    }
    return false;
}

bool Ramfb_Configure(uint32_t *framebuffer, int width, int height) {
    if (!(FwCfg_ReadId() & FWCFG_FEATURE_DMA))
        return false;

    uint16_t select;
    if (!FwCfg_FindFile("etc/ramfb", &select))
        return false;

    RamfbConfig config = {
        .address = __builtin_bswap64((uintptr_t)framebuffer),
        .fourcc = __builtin_bswap32(DRM_FORMAT_XRGB8888),
        .flags = 0,
        .width = __builtin_bswap32((uint32_t)width),
        .height = __builtin_bswap32((uint32_t)height),
        .stride = __builtin_bswap32((uint32_t)width * sizeof(uint32_t)),
    };
    return FwCfg_Dma((uint32_t)select << 16 | FWCFG_DMA_SELECT | FWCFG_DMA_WRITE, &config,
                     sizeof(config));
}

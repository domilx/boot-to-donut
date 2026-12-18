#include "bga.h"
#include "io.h"
#include <stddef.h>

#define BGA_INDEX 0x01CE
#define BGA_DATA 0x01CF
#define BGA_REG_ID 0
#define BGA_REG_XRES 1
#define BGA_REG_YRES 2
#define BGA_REG_BPP 3
#define BGA_REG_ENABLE 4
#define BGA_ENABLED 0x01
#define BGA_LFB_ENABLED 0x40
#define BGA_FALLBACK_LFB 0xE0000000u

#define PCI_ADDRESS 0xCF8
#define PCI_DATA 0xCFC

static void BGA_Write(uint16_t reg, uint16_t value) {
    x86_64_outw(BGA_INDEX, reg);
    x86_64_outw(BGA_DATA, value);
}

static uint16_t BGA_Read(uint16_t reg) {
    x86_64_outw(BGA_INDEX, reg);
    return x86_64_inw(BGA_DATA);
}

static uint32_t PCI_Read(uint8_t bus, uint8_t device, uint8_t offset) {
    x86_64_outl(PCI_ADDRESS, 0x80000000u | (uint32_t)bus << 16 | (uint32_t)device << 11 | (offset & 0xFC));
    return x86_64_inl(PCI_DATA);
}

static uint32_t BGA_FindFramebuffer() {
    for (uint8_t device = 0; device < 32; device++) {
        uint32_t id = PCI_Read(0, device, 0x00);
        if (id == 0x11111234 || id == 0xBEEF80EE)
            return PCI_Read(0, device, 0x10) & 0xFFFFFFF0u;
    }
    return BGA_FALLBACK_LFB;
}

uint32_t *x86_64_BGA_SetMode(uint16_t width, uint16_t height) {
    uint16_t id = BGA_Read(BGA_REG_ID);
    if (id < 0xB0C0 || id > 0xB0CF)
        return NULL;

    BGA_Write(BGA_REG_ENABLE, 0);
    BGA_Write(BGA_REG_XRES, width);
    BGA_Write(BGA_REG_YRES, height);
    BGA_Write(BGA_REG_BPP, 32);
    BGA_Write(BGA_REG_ENABLE, BGA_ENABLED | BGA_LFB_ENABLED);
    return (uint32_t *)(uintptr_t)BGA_FindFramebuffer();
}

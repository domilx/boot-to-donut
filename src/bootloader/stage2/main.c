#include <stdint.h>
#include "stdio.h"
#include "disk/disk.h"
#include "fat/fat.h"
#include "disk/mbr.h"
#include "elf.h"
#include "memdetect.h"

typedef void (*KernelStart)(void);

static void halt(const char *message) {
    puts("BOOT ERROR: ");
    puts(message);
    puts("\n");
    for (;;)
        __asm__ volatile("cli; hlt");
}
void __attribute__((cdecl)) start(uint16_t bootDrive, void *partition) {
    puts("boot to donut loader: 32-bit protected mode\n");
    DISK disk;
    if (!DISK_Initialize(&disk, bootDrive))
        halt("disk initialization failed");
    Partition part;
    MBR_DetectPartition(&part, &disk, partition);
    if (!FAT_Initialize(&part))
        halt("invalid FAT filesystem");
    MemoryInfo memory;
    Memory_Detect(&memory);
    if (!memory.count)
        halt("BIOS memory map unavailable");
    void *entry;
    if (!ELF_Read(&part, "/boot/kernel.elf", &entry, &memory))
        halt("kernel ELF missing or invalid");
    puts("Kernel loaded. Transferring control...\n");
    ((KernelStart)entry)();
    halt("kernel returned unexpectedly");
}

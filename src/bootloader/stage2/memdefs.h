#pragma once

/* memory before paging. keep this in sync with linker.ld
 * 00000-004ff: BIOS interrupt vectors and data
 * 00500-06fff: stage 2 code, data, BSS (linker enforces this limit)
 * 07000-0ffff: stack used by C and the real-mode BIOS bridge
 * 20000-2ffff: FAT workspace (partition entry is copied here at startup)
 * 30000-3ffff: ELF program headers
 * 40000-4ffff: kernel loading buffer
 * a0000-fffff: video memory and firmware, never use as normal RAM
 * 100000+:    kernel, whose loadable ranges must be in usable E820 memory
 */
#define MEMORY_FAT_ADDR ((void *)0x20000)
#define MEMORY_FAT_SIZE 0x10000
#define MEMORY_ELF_ADDR ((void *)0x30000)
#define MEMORY_LOAD_KERNEL ((void *)0x40000)
#define MEMORY_LOAD_SIZE 0x10000

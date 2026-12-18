/* check every elf segment befor writing to kernel memory */
#include "elf.h"
#include "fat/fat.h"
#include "memdefs.h"
#include <common/memory.h>
#include <stddef.h>

#define ELF_MAGIC                                                                                  \
    ("\x7F"                                                                                        \
     "ELF")

typedef struct {
    uint8_t Magic[4];
    uint8_t Bitness;    // 1 = 32 bit, 2 = 64 bit
    uint8_t Endianness; // 1 = little endian, 2 = big endian
    uint8_t ELFHeaderVersion;
    uint8_t ABI;
    uint8_t _Padding[8];
    uint16_t Type; // 1 = relocatable, 2 = executable, 3 = shared, 4 = core
    uint16_t InstructionSet;
    uint32_t ELFVersion;
    uint64_t ProgramEntryPosition;
    uint64_t ProgramHeaderTablePosition;
    uint64_t SectionHeaderTablePosition;
    uint32_t Flags;
    uint16_t HeaderSize;
    uint16_t ProgramHeaderTableEntrySize;
    uint16_t ProgramHeaderTableEntryCount;
    uint16_t SectionHeaderTableEntrySize;
    uint16_t SectionHeaderTableEntryCount;
    uint16_t SectionNamesIndex;

} __attribute__((packed)) ELFHeader;

typedef struct {
    uint32_t Type;
    uint32_t Flags;
    uint64_t Offset;
    uint64_t VirtualAddress;
    uint64_t PhysicalAddress;
    uint64_t FileSize;
    uint64_t MemorySize;
    uint64_t Align;

} __attribute__((packed)) ELFProgramHeader;

enum {
    ELF_BITNESS_64BIT = 2,
    ELF_ENDIANNESS_LITTLE = 1,
    ELF_TYPE_EXECUTABLE = 2,
    ELF_INSTRUCTION_SET_X64 = 0x3e,
    ELF_PROGRAM_TYPE_LOAD = 1,
    ELF_PROGRAM_EXECUTABLE = 1,
};

#define MAX_PROGRAM_HEADERS 32
#define KERNEL_MIN 0x100000u
#define KERNEL_LIMIT 0x1000000u

static bool skip(Partition *part, FAT_File *file, uint32_t count) {
    while (count) {
        uint32_t n = count < MEMORY_LOAD_SIZE ? count : MEMORY_LOAD_SIZE;
        if (FAT_Read(part, file, n, MEMORY_LOAD_KERNEL) != n)
            return false;
        count -= n;
    }
    return true;
}
static bool usable(const MemoryInfo *memory, uint64_t start, uint64_t size) {
    uint64_t end = start + size;
    for (uint32_t i = 0; i < memory->count; i++) {
        const MemoryRegion *r = &memory->regions[i];
        if (r->type == MEMORY_USABLE && start >= r->begin && end >= start && r->begin + r->length >= r->begin &&
            end <= r->begin + r->length)
            return true;
    }
    return false;
}
bool ELF_Read(Partition *part, const char *path, void **entryPoint, const MemoryInfo *memory) {
    *entryPoint = NULL;
    ELFHeader header;
    ELFProgramHeader *table = MEMORY_ELF_ADDR;
    FAT_File *file = FAT_Open(part, path);
    if (!file)
        return false;
    uint32_t size = file->Size;
    bool ok = false, entryValid = false;
    if (FAT_Read(part, file, sizeof(header), &header) != sizeof(header))
        goto done;
    if (memcmp(header.Magic, ELF_MAGIC, 4) != 0 || header.Bitness != ELF_BITNESS_64BIT ||
        header.Endianness != ELF_ENDIANNESS_LITTLE || header.ELFHeaderVersion != 1 ||
        header.ELFVersion != 1 || header.Type != ELF_TYPE_EXECUTABLE ||
        header.InstructionSet != ELF_INSTRUCTION_SET_X64 || header.HeaderSize != sizeof(header) ||
        header.ProgramHeaderTableEntrySize != sizeof(*table) ||
        !header.ProgramHeaderTableEntryCount ||
        header.ProgramHeaderTableEntryCount > MAX_PROGRAM_HEADERS ||
        header.ProgramHeaderTablePosition < sizeof(header) ||
        header.ProgramHeaderTablePosition > size ||
        header.ProgramHeaderTableEntryCount >
            (size - header.ProgramHeaderTablePosition) / sizeof(*table))
        goto done;
    if (!skip(part, file, (uint32_t)header.ProgramHeaderTablePosition - sizeof(header)))
        goto done;
    uint32_t tableBytes = header.ProgramHeaderTableEntryCount * sizeof(*table);
    if (FAT_Read(part, file, tableBytes, table) != tableBytes)
        goto done;
    for (unsigned i = 0; i < header.ProgramHeaderTableEntryCount; i++) {
        const ELFProgramHeader *p = &table[i];
        if (p->Type != ELF_PROGRAM_TYPE_LOAD)
            continue;
        if (p->FileSize > p->MemorySize || p->Offset > size || p->FileSize > size - p->Offset ||
            p->VirtualAddress != p->PhysicalAddress || p->VirtualAddress < KERNEL_MIN ||
            p->VirtualAddress >= KERNEL_LIMIT || p->MemorySize > KERNEL_LIMIT - p->VirtualAddress ||
            !usable(memory, p->VirtualAddress, p->MemorySize))
            goto done;
        if (p->Align > 1 &&
            ((p->Align & (p->Align - 1)) || p->VirtualAddress % p->Align != p->Offset % p->Align))
            goto done;
        for (unsigned j = 0; j < i; j++) {
            const ELFProgramHeader *q = &table[j];
            if (q->Type == ELF_PROGRAM_TYPE_LOAD && p->MemorySize && q->MemorySize &&
                p->VirtualAddress < q->VirtualAddress + q->MemorySize &&
                q->VirtualAddress < p->VirtualAddress + p->MemorySize)
                goto done;
        }
        if ((p->Flags & ELF_PROGRAM_EXECUTABLE) && header.ProgramEntryPosition >= p->VirtualAddress &&
            header.ProgramEntryPosition - p->VirtualAddress < p->FileSize)
            entryValid = true;
    }
    if (!entryValid)
        goto done;
    FAT_Close(file);
    file = NULL;
    for (unsigned i = 0; i < header.ProgramHeaderTableEntryCount; i++) {
        const ELFProgramHeader *p = &table[i];
        if (p->Type != ELF_PROGRAM_TYPE_LOAD)
            continue;
        file = FAT_Open(part, path);
        if (!file || !skip(part, file, (uint32_t)p->Offset))
            goto done;
        uint8_t *destination = (uint8_t *)(uint32_t)p->VirtualAddress;
        uint32_t left = (uint32_t)p->FileSize;
        while (left) {
            uint32_t n = left < MEMORY_LOAD_SIZE ? left : MEMORY_LOAD_SIZE;
            if (FAT_Read(part, file, n, MEMORY_LOAD_KERNEL) != n)
                goto done;
            memcpy(destination, MEMORY_LOAD_KERNEL, n);
            destination += n;
            left -= n;
        }
        memset(destination, 0, (uint32_t)(p->MemorySize - p->FileSize));
        FAT_Close(file);
        file = NULL;
    }
    *entryPoint = (void *)(uint32_t)header.ProgramEntryPosition;
    ok = true;
done:
    FAT_Close(file);
    return ok;
}

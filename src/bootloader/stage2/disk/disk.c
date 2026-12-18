#include "disk.h"
#include "x86.h"
#include <stdint.h>

bool DISK_Initialize(DISK *disk, uint8_t drive) {
    uint8_t type;
    disk->id = drive;
    if (!x86_Disk_GetDriveParams(drive, &type, &disk->cylinders, &disk->sectors, &disk->heads))
        return false;
    return disk->sectors > 0 && disk->heads > 0;
}
static void lba_to_chs(DISK *disk, uint32_t lba, uint16_t *cylinder, uint16_t *sector, uint16_t *head) {
    *sector = lba % disk->sectors + 1;
    *cylinder = lba / disk->sectors / disk->heads;
    *head = lba / disk->sectors % disk->heads;
}
bool DISK_ReadSectors(DISK *disk, uint32_t lba, uint8_t count, void *output) {
    uintptr_t address = (uintptr_t)output;
    if (!count || address >= 0x100000 || (uint32_t)count * 512 > 0x100000 - address ||
        lba > UINT32_MAX - count)
        return false;
    // one sector at a time so the bios never has to read across tracks
    for (unsigned n = 0; n < count; n++) {
        bool ok = false;
        for (unsigned attempt = 0; attempt < 3 && !ok; attempt++) {
            if (disk->id >= 0x80)
                ok = x86_Disk_ReadLBA(disk->id, lba + n, (void *)(address + n * 512));
            else {
                uint16_t cylinder, sector, head;
                lba_to_chs(disk, lba + n, &cylinder, &sector, &head);
                if (cylinder >= 1024)
                    return false;
                ok =
                    x86_Disk_Read(disk->id, cylinder, sector, head, 1, (void *)(address + n * 512));
            }
            if (!ok)
                x86_Disk_Reset(disk->id);
        }
        if (!ok)
            return false;
    }
    return true;
}

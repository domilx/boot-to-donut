#pragma once
#include "disk/mbr.h"

typedef struct {
    bool IsDirectory;
    uint32_t Position;
    uint32_t Size;
} FAT_File;

bool FAT_Initialize(Partition *disk);
FAT_File *FAT_Open(Partition *disk, const char *path);
uint32_t FAT_Read(Partition *disk, FAT_File *file, uint32_t byteCount, void *dataOut);
void FAT_Close(FAT_File *file);

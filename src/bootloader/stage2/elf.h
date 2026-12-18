#pragma once
#include "disk/mbr.h"
#include "memdetect.h"

bool ELF_Read(Partition *part, const char *path, void **entryPoint, const MemoryInfo *memory);

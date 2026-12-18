/* 8.3 names only. dirs follow the cluster chain since theres no file size */
#include "fat.h"
#include <common/memory.h>
#include "memdefs.h"
#include <stddef.h>

#define SECTOR_SIZE 512u
#define MAX_HANDLES 10
#define INVALID_SECTOR 0xffffffffu
#define END_CLUSTER 0xffffffffu

typedef struct {
    uint8_t Name[11];
    uint8_t Attributes;
    uint8_t _Reserved;
    uint8_t CreatedTimeTenths;
    uint16_t CreatedTime;
    uint16_t CreatedDate;
    uint16_t AccessedDate;
    uint16_t FirstClusterHigh;
    uint16_t ModifiedTime;
    uint16_t ModifiedDate;
    uint16_t FirstClusterLow;
    uint32_t Size;
} __attribute__((packed)) FAT_DirectoryEntry;

#define FAT_ATTRIBUTE_VOLUME_ID 0x08
#define FAT_ATTRIBUTE_DIRECTORY 0x10

typedef struct {
    FAT_File Public;
    uint32_t FirstCluster, Cluster, LoadedFileSector, Hops;
    bool Opened, Failed, FixedRoot;
    uint8_t Buffer[SECTOR_SIZE];
} FileState;

typedef struct {
    FileState Root, Files[MAX_HANDLES];
    uint8_t Boot[SECTOR_SIZE], Cache[SECTOR_SIZE];
    uint32_t CacheSector, FatStart, FatSectors, DataStart, ClusterCount;
    uint32_t RootStart, RootEntries, RootCluster;
    uint8_t Type, SectorsPerCluster;
} FatState;

static FatState *const fs = MEMORY_FAT_ADDR;
_Static_assert(sizeof(FatState) <= MEMORY_FAT_SIZE, "FAT scratch area too small");

static uint16_t read16(const uint8_t *p) { return p[0] | ((uint16_t)p[1] << 8); }
static uint32_t read32(const uint8_t *p) { return read16(p) | ((uint32_t)read16(p + 2) << 16); }
static bool validCluster(uint32_t c) {
    uint32_t reserved = fs->Type == 12 ? 0xff0 : fs->Type == 16 ? 0xfff0 : 0x0ffffff0;
    return c >= 2 && c < fs->ClusterCount + 2 && c < reserved;
}
static uint32_t clusterLba(uint32_t c) { return fs->DataStart + (c - 2) * fs->SectorsPerCluster; }
static bool fatByte(Partition *part, uint32_t offset, uint8_t *out) {
    uint32_t sector = offset / SECTOR_SIZE;
    if (sector >= fs->FatSectors)
        return false;
    if (sector != fs->CacheSector) {
        if (!Partition_ReadSectors(part, fs->FatStart + sector, 1, fs->Cache))
            return false;
        fs->CacheSector = sector;
    }
    *out = fs->Cache[offset % SECTOR_SIZE];
    return true;
}
static bool nextCluster(Partition *part, uint32_t current, uint32_t *next) {
    uint32_t offset = fs->Type == 12 ? current * 3 / 2 : current * (fs->Type / 8);
    unsigned count = fs->Type == 32 ? 4 : 2;
    uint8_t b[4] = {0};
    if (!validCluster(current))
        return false;
    for (unsigned i = 0; i < count; i++)
        if (!fatByte(part, offset + i, &b[i]))
            return false;
    uint32_t value = read32(b);
    uint32_t end;
    if (fs->Type == 12) {
        value = current & 1 ? value >> 4 : value & 0xfff;
        end = 0xff8;
    } else if (fs->Type == 16) {
        value &= 0xffff;
        end = 0xfff8;
    } else {
        value &= 0x0fffffff;
        end = 0x0ffffff8;
    }
    if (value >= end) {
        *next = END_CLUSTER;
        return true;
    }
    if (!validCluster(value) || value == current)
        return false;
    *next = value;
    return true;
}
static void resetFile(FileState *f) {
    f->Public.Position = 0;
    f->Cluster = f->FirstCluster;
    f->LoadedFileSector = INVALID_SECTOR;
    f->Hops = 0;
    f->Failed = false;
    f->Opened = true;
}
static FileState *state(FAT_File *file) {
    if (!file)
        return NULL;
    if (file == &fs->Root.Public)
        return fs->Root.Opened ? &fs->Root : NULL;
    for (int i = 0; i < MAX_HANDLES; i++)
        if (file == &fs->Files[i].Public && fs->Files[i].Opened)
            return &fs->Files[i];
    return NULL;
}
bool FAT_Initialize(Partition *part) {
    memset(fs, 0, sizeof(*fs));
    fs->CacheSector = INVALID_SECTOR;
    if (!Partition_ReadSectors(part, 0, 1, fs->Boot))
        return false;
    const uint8_t *b = fs->Boot;
    uint32_t total = read16(b + 19);
    if (!total)
        total = read32(b + 32);
    fs->SectorsPerCluster = b[13];
    fs->FatStart = read16(b + 14);
    fs->FatSectors = read16(b + 22);
    if (!fs->FatSectors)
        fs->FatSectors = read32(b + 36);
    fs->RootEntries = read16(b + 17);
    if (read16(b + 11) != SECTOR_SIZE || read16(b + 510) != 0xaa55 || !fs->SectorsPerCluster ||
        fs->SectorsPerCluster > 128 || (fs->SectorsPerCluster & (fs->SectorsPerCluster - 1)) ||
        !fs->FatStart || !b[16] || !fs->FatSectors || total > part->partitionSize)
        return false;
    uint64_t root = (uint64_t)fs->FatStart + (uint64_t)b[16] * fs->FatSectors;
    uint64_t data = root + (fs->RootEntries * 32 + 511) / 512;
    if (data >= total)
        return false;
    fs->RootStart = root;
    fs->DataStart = data;
    fs->ClusterCount = (total - fs->DataStart) / fs->SectorsPerCluster;
    fs->Type = fs->ClusterCount < 4085 ? 12 : fs->ClusterCount < 65525 ? 16 : 32;
    uint64_t needed = ((uint64_t)(fs->ClusterCount + 2) * fs->Type + 7) / 8;
    if (!fs->ClusterCount || needed > (uint64_t)fs->FatSectors * 512)
        return false;
    if (fs->Type == 32) {
        if (read16(b + 22) != 0 || fs->RootEntries || read16(b + 42) != 0)
            return false;
        fs->RootCluster = read32(b + 44) & 0x0fffffff;
        if (!validCluster(fs->RootCluster))
            return false;
        uint16_t flags = read16(b + 40);
        if (flags & 0x80) {
            unsigned active = flags & 0xf;
            if (active >= b[16])
                return false;
            fs->FatStart += active * fs->FatSectors;
        }
    } else if (!fs->RootEntries || !read16(b + 22))
        return false;
    fs->Root.Public.IsDirectory = true;
    fs->Root.Public.Size = fs->Type == 32 ? 0 : fs->RootEntries * 32;
    fs->Root.FixedRoot = fs->Type != 32;
    fs->Root.FirstCluster = fs->RootCluster;
    resetFile(&fs->Root);
    return true;
}
uint32_t FAT_Read(Partition *part, FAT_File *file, uint32_t count, void *output) {
    FileState *f = state(file);
    if (!f || f->Failed || !output)
        return 0;
    if (!file->IsDirectory || f->FixedRoot) {
        if (file->Position >= file->Size)
            return 0;
        if (count > file->Size - file->Position)
            count = file->Size - file->Position;
    }
    uint8_t *out = output;
    uint32_t done = 0;
    while (done < count) {
        uint32_t sector = file->Position / 512;
        if (sector != f->LoadedFileSector) {
            uint32_t lba;
            if (f->FixedRoot)
                lba = fs->RootStart + sector;
            else {
                if (sector && sector % fs->SectorsPerCluster == 0) {
                    if (++f->Hops > fs->ClusterCount ||
                        !nextCluster(part, f->Cluster, &f->Cluster)) {
                        f->Failed = true;
                        break;
                    }
                }
                if (f->Cluster == END_CLUSTER)
                    break;
                if (!validCluster(f->Cluster)) {
                    f->Failed = true;
                    break;
                }
                lba = clusterLba(f->Cluster) + sector % fs->SectorsPerCluster;
            }
            if (!Partition_ReadSectors(part, lba, 1, f->Buffer)) {
                f->Failed = true;
                break;
            }
            f->LoadedFileSector = sector;
        }
        uint32_t n = 512 - file->Position % 512;
        if (n > count - done)
            n = count - done;
        memcpy(out + done, f->Buffer + file->Position % 512, n);
        done += n;
        file->Position += n;
    }
    return done;
}
static bool readEntry(Partition *p, FAT_File *f, FAT_DirectoryEntry *entry) {
    return FAT_Read(p, f, sizeof(*entry), entry) == sizeof(*entry);
}
void FAT_Close(FAT_File *file) {
    FileState *f = state(file);
    if (f)
        f->Opened = false;
}
static bool shortName(const char *text, size_t length, uint8_t out[11]) {
    memset(out, ' ', 11);
    size_t base = 0, ext = 0;
    bool dot = false;
    for (size_t i = 0; i < length; i++) {
        unsigned char c = text[i];
        if (c == '.' && !dot && base) {
            dot = true;
            continue;
        }
        if (c <= 32 || c >= 127 || c == '.' || c == '/' || c == '\\')
            return false;
        if (c >= 'a' && c <= 'z')
            c -= 'a' - 'A';
        if (!dot) {
            if (base == 8)
                return false;
            out[base++] = c;
        } else {
            if (ext == 3)
                return false;
            out[8 + ext++] = c;
        }
    }
    return base > 0 && (!dot || ext > 0);
}
static FAT_File *openEntry(const FAT_DirectoryEntry *e) {
    for (int i = 0; i < MAX_HANDLES; i++)
        if (!fs->Files[i].Opened) {
            FileState *f = &fs->Files[i];
            f->Public.IsDirectory = (e->Attributes & FAT_ATTRIBUTE_DIRECTORY) != 0;
            f->Public.Size = e->Size;
            f->FixedRoot = false;
            f->FirstCluster = e->FirstClusterLow;
            if (fs->Type == 32)
                f->FirstCluster |= (uint32_t)e->FirstClusterHigh << 16;
            f->FirstCluster &= 0x0fffffff;
            if ((f->Public.IsDirectory || f->Public.Size) && !validCluster(f->FirstCluster))
                return NULL;
            if ((uint64_t)f->Public.Size > (uint64_t)fs->ClusterCount * fs->SectorsPerCluster * 512)
                return NULL;
            resetFile(f);
            return &f->Public;
        }
    return NULL;
}
FAT_File *FAT_Open(Partition *part, const char *path) {
    if (!path)
        return NULL;
    resetFile(&fs->Root);
    FAT_File *current = &fs->Root.Public;
    while (*path == '/')
        path++;
    while (*path) {
        const char *begin = path;
        while (*path && *path != '/')
            path++;
        uint8_t name[11];
        if (!shortName(begin, (size_t)(path - begin), name)) {
            FAT_Close(current);
            return NULL;
        }
        while (*path == '/')
            path++;
        FAT_DirectoryEntry entry;
        bool found = false;
        while (readEntry(part, current, &entry)) {
            if (!entry.Name[0])
                break;
            if (entry.Name[0] == 0xe5 || (entry.Attributes & FAT_ATTRIBUTE_VOLUME_ID))
                continue;
            if (memcmp(entry.Name, name, 11) == 0) {
                found = true;
                break;
            }
        }
        FAT_Close(current);
        if (!found || (*path && !(entry.Attributes & FAT_ATTRIBUTE_DIRECTORY)))
            return NULL;
        current = openEntry(&entry);
        if (!current)
            return NULL;
    }
    return current;
}

#include <limits.h>

#include "resource_files.h"
#include "game_functions.h"

static sint32 resource_measure_file(const char *path, uint32 *size)
{
    FILE *file = xport_fopen(path, "rb");
    long len;
    sint32 result;

    if (!file)
        return 0;
    result = fseek(file, 0, SEEK_END) == 0;
    len = result ? ftell(file) : -1;
    if (fclose(file) != 0 || len <= 0 || (uint64)len > 0xFFFFFFFF)
        return 0;
    *size = len;
    return 1;
}

sint32 resource_files_init(void)
{
    uint32 bns_size;
    uint32 xas_size;

    if (!resource_measure_file("DATA/TEKKEN3/TEKKEN3.BNS", &bns_size) ||
        !resource_measure_file("DATA/TEKKEN3/TEKKEN3.XAS", &xas_size))
        return 0;
    if (bns_size % 2048 || xas_size % 2352)
        return 0;
    return 1;
}

static sint32 resource_series_probe(uint32 kind)
{
    uint32 size;
    uint32 track;
    char path[48];

    if (kind < 1 || kind > 3)
        return 0;
    if (kind == 1) {
        // original Tekken 1 PCM stream numbers cover tracks 2 through 27
        for (track = 2; track <= 27; ++track) {
            snprintf(path, sizeof(path), "DATA/TEKKEN1/TRACK_%02u.PCM", track);
            if (resource_measure_file(path, &size) && size % 2352 == 0)
                return 1;
        }
        return 0;
    }
    return resource_measure_file(kind == 2 ? "DATA/TEKKEN2/TEKKEN2.XAS" :
        "DATA/TEKKEN3/TEKKEN3.XAS", &size) && size % 2352 == 0;
}

sint32 resource_select_series(uint32 kind)
{
    if (!resource_series_probe(kind))
        return 0;
    media_set_series(kind);
    return 1;
}

sint32 resource_read_archive(uint32 sector, uint32 offset, void *dst, uint32 bytes, uint32 *transferred)
{
    FILE *file;
    uint64 pos;
    long len;
    sint32 result;

    *transferred = 0;
    if (!bytes)
        return 1;
    if (!dst)
        return 0;
    pos = (uint64)sector * 2048 + offset;
    if (pos > (uint64)LONG_MAX)
        return 0;
    file = xport_fopen("DATA/TEKKEN3/TEKKEN3.BNS", "rb");
    if (!file)
        return 0;
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return 0;
    }
    len = ftell(file);
    if (len < 0 || pos > (uint64)len || bytes > (uint64)len - pos) {
        fclose(file);
        return 0;
    }
    if (fseek(file, (long)pos, SEEK_SET) != 0) {
        fclose(file);
        return 0;
    }
    *transferred = (uint32)xport_fread(dst, 1, bytes, file);
    result = *transferred == bytes;
    if (fclose(file) != 0)
        result = 0;
    return result;
}

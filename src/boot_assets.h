#ifndef BOOT_ASSETS_H
#define BOOT_ASSETS_H

#include "xport.h"

typedef struct BOOT_RESOURCE
{
    const uint8 *data;
    uint32 size;
} BOOT_RESOURCE;

typedef struct BOOT_SOUND_BANK
{
    BOOT_RESOURCE header;
    BOOT_RESOURCE body;
} BOOT_SOUND_BANK;

extern const BOOT_RESOURCE boot_font_archive;
extern const BOOT_SOUND_BANK boot_sound_banks[2];

#endif

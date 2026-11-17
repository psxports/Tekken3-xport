#ifndef GALLERY_ASSETS_H
#define GALLERY_ASSETS_H

#include "xport.h"

typedef struct GALLERY_RESOURCE
{
    const uint8 *data;
    uint32 bytes;
} GALLERY_RESOURCE;

extern const GALLERY_RESOURCE gallery_tex_assets[8];
extern const GALLERY_RESOURCE credits_texs[3];
extern const GALLERY_RESOURCE gallery_tex_archive;
extern const GALLERY_RESOURCE credits_vab_header;
extern const GALLERY_RESOURCE credits_vab_body;

#endif

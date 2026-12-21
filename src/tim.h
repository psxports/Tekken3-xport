#ifndef TIM_H
#define TIM_H

#include "xport.h"
#include "psx.h"
#include "actor_resource.h"

enum
{
    TIM_DECOMPRESSED_LIMIT = 33344
};

typedef char TIM_RECT_LAYOUT[(sizeof(PSX_RECT) == 8) ? 1 : -1];

typedef struct TIM_PIXEL_SOURCE
{
    const uint8 *data;
    uint32 size;
    uint32 guest_address;
} TIM_PIXEL_SOURCE;

typedef struct TIM_RESOURCE_IMAGE
{
    uint32 mode;
    PSX_RECT *clut_rect;
    TIM_PIXEL_SOURCE pal_src;
    PSX_RECT *img_rect;
    TIM_PIXEL_SOURCE pix_src;
} TIM_RESOURCE_IMAGE;

typedef enum TIM_RECORD_WORD
{
    TIM_RECORD_MAGIC,
    TIM_RECORD_CLUT_SIZE,
    TIM_RECORD_IMAGE_SIZE
} TIM_RECORD_WORD;

uint32 tim_read_rec_word(ACTOR_RESOURCE_INPUT storage, uint32 origin, TIM_RECORD_WORD field, uint32 clut_size);

TIM_RESOURCE_IMAGE *tim_read(ACTOR_RESOURCE_INPUT input, TIM_RESOURCE_IMAGE *image);
void tim_upload(PSX_RECT *rect, TIM_PIXEL_SOURCE pix_src);
uint32 tim_upload_sequence(const uint8 *rec, uint32 size);
uint32 tim_upload_indexed_archive(const uint8 *archive, uint32 size);

uint32 tim_decompress(const uint8 *native_data, uint32 native_size, uint8 *native_output);
uint32 tim_load_compressed(const uint8 *native_data, uint32 native_size, uint8 *scratch, uint32 *initialized_bytes);
uint32 tim_load_compressed_at(uint32 clut_x, uint32 clut_y, uint32 image_x, uint32 image_y, const uint8 *native_data, uint32 native_size);
uint32 tim_load_archive_entry(const uint8 *compressed, uint32 bytes);
uint32 tim_load_archive(const uint8 *native_data, uint32 native_size, uint8 *scratch);

#endif

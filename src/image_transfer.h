#ifndef IMAGE_TRANSFER_H
#define IMAGE_TRANSFER_H

#include "xport.h"
#include "psx.h"

void image_transfer_initialize_state(void);

void image_transfer_reset(void);
uint32 image_transfer_enqueue_upload(const PSX_RECT *rect, const uint32 *pix);
uint32 image_transfer_enqueue_copy(const PSX_RECT *rect, sint32 x, sint32 y);
uint32 image_transfer_enqueue_clear(const sint16 *rect);
void image_transfer_submit(void);

#endif

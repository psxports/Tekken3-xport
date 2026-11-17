#ifndef SPRITES_H
#define SPRITES_H

#include "xport.h"

uint32 spr_draw_portrait_border(uint32 *ordering, uint32 packet, uint32 x, uint32 y, uint32 flags);
uint32 spr_draw_portrait(uint32 *order, uint32 packet, uint32 x, uint32 y, uint32 code, uint32 flags);
uint32 spr_draw_tex_rect(uint32 *ordering, uint32 packet, uint32 x, uint32 y, uint32 width, uint32 height, uint32 tex_x, uint32 tex_y, uint32 clut, uint32 mode);

#endif

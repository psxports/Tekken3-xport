#ifndef BALL_BACKGROUND_H
#define BALL_BACKGROUND_H

#include "xport.h"

enum {
    BALL_OVERLAY_RESOURCE_RANK = 8,
    BALL_BACKGROUND_HISTORY_FILE_OFFSET = 0x5F34,
    BALL_BACKGROUND_HISTORY_FILE_BYTES = 4
};

void ball_background_reset_history(void);
uint32 ball_background_load(uint32 stage, const uint8 *map, uint32 map_size, const uint8 *texs, uint32 tex_size);
uint32 ball_background_draw(void);

#endif

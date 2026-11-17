#ifndef MOVELIST_H
#define MOVELIST_H

#include "xport.h"
#include "resource_queue.h"

void movelist_initialize_state(void);

uint32 movelist_reset(void);
const uint8 *movelist_load(RESOURCE_ARCHIVE_SECTION src, uint32 idx);
void movelist_draw_training(uint32 mask, uint32 idx);
uint32 movelist_draw_pause(uint32 paused);

#endif

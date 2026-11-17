#ifndef MUSIC_VOLUME_H
#define MUSIC_VOLUME_H

#include "xport.h"
#include "psx.h"

void music_volume_initialize_state(void);
void music_volume_initialize_levels(void);
uint32 music_volume_is_silent(void);

uint32 music_volume_set_scale(uint32 volume);
uint32 music_volume_set_master(sint32 volume);
uint32 music_volume_update(void);
uint32 music_volume_fade(sint32 level, sint32 duration);

#endif

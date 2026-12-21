#ifndef GAME_SAVE_H
#define GAME_SAVE_H

#include "xport.h"

void game_save_reset(void);
void game_save_initialize(void);
uint32 game_save_mark_dirty(void);
void game_save_flush_autosave(void);
uint32 game_save_draw_notice(void);
uint32 game_save_store(void);
uint32 game_save_load(void);
uint32 game_save_load_boot(void);

#endif

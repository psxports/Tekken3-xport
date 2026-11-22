#ifndef MEDIA_H
#define MEDIA_H

#include "xport.h"

typedef struct MEDIA_STATE
{
    uint16 io_mode;
    uint16 io_error;
    uint16 series;
    uint16 status_ticks;
    uint32 start_sector;
    uint32 end_sector;
    uint32 cur_sector;
    uint16 play_state;
    uint16 loop;
    uint16 track;
    uint32 resume_sector;
    uint32 resume_track;
    uint32 initialized;
    uint32 render_hold;
} MEDIA_STATE;

extern MEDIA_STATE media_state;

uint32 media_set_io_mode(uint32 mode);
void media_init(void);
void media_set_series(uint32 mode);
uint32 music_is_stopped(void);
uint32 music_stop(uint32 flags);
uint32 media_poll_init(void);
uint32 music_play(uint32 mode, uint32 val);
uint32 music_play_selection(sint32 selection, uint32 prepare);
uint32 music_set_range(uint32 begin, uint32 end);
void music_update(void);
void music_stop_playback(void);
sint32 music_playback_status(uint32 *sector);
uint32 music_begin_fade(uint32 level);
uint32 media_is_render_held(void);
uint32 media_get_series(void);

#endif

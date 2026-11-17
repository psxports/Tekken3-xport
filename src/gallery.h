#ifndef GALLERY_H
#define GALLERY_H

#include "xport.h"
#include "tim.h"

enum {
    GALLERY_LABEL_BYTES = 216,
    GALLERY_BNS_SECTOR = 18217,
    GALLERY_PANEL_BANK_BYTES = 20480,
    CREDITS_GLYPH_BANK_BYTES = 30720
};

extern const uint8 gallery_label_format[];

typedef struct GALLERY_MOVIE_ENTRY
{
    sint16 primary_id, alternate_id, portrait;
    uint32 unlock_mask, unlock_kind;
    const uint8 *label, *detail_primary, *detail_secondary;
} GALLERY_MOVIE_ENTRY;

typedef struct GALLERY_MUSIC_ENTRY
{
    uint8 track;
    const uint8 *label;
} GALLERY_MUSIC_ENTRY;

typedef struct GALLERY_MOVIE_STATE
{
    uint32 kind, selection;
    uint16 disp_page;
    uint16 caption_frame;
    uint16 audio_continuation;
    uint16 completed;
    uint16 repeat;
    uint16 caption_bank;
    uint16 finish_mode;
    uint16 resume_audio;
    uint16 fade_level;
    uint16 clear_frames;
    uint16 restore_flags;
    uint16 result;
    uint16 phase;
    uint16 preroll_frames;
    uint16 caption_bottom_band;
    uint16 disp_width;
    uint16 disp_height;
    uint16 movie_width;
    uint16 movie_height;
    uint8 fade_curve[256];
} GALLERY_MOVIE_STATE;

typedef struct GALLERY_CAPTION_STATE
{
    uint16 sel, timeline_start;
    uint32 bitmap_offset;
    uint16 ox, row_y, left_x, width, height, pitch, pal_mode;
} GALLERY_CAPTION_STATE;

typedef struct GALLERY_STATE
{
    uint8 mode;
    uint8 series;
    uint8 movie_count;
    uint8 music_count;
    uint8 movie;
    uint8 track_selection;
    uint8 selection;
    uint8 scroll;
    uint16 selection_reset;
    uint16 action;
    uint16 all_movies_unlocked;
    uint16 idle_ticks;
    PSX_RECT clut_upload;
    PSX_RECT image_upload;
    GALLERY_MOVIE_STATE playback;
    GALLERY_CAPTION_STATE captions;
    uint8 label[GALLERY_LABEL_BYTES];
} GALLERY_STATE;

extern GALLERY_STATE gallery_state;

uint32 gallery_update(uint32 incoming_a2, uint32 incoming_s3);

#endif

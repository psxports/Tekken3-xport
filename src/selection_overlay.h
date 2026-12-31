#ifndef SELECTION_OVERLAY_H
#define SELECTION_OVERLAY_H

#include "xport.h"

typedef struct SELECTION_OVERLAY_LAYOUT
{
    uint32 reserved0;
    uint32 portrait_y;
    uint32 label_and_effect_y;
    uint32 content_bottom_y;
    uint32 icon_y;
    uint32 reserved1;
    uint32 cursor_height;
    uint32 cursor_y_offset;
    uint32 arrow_y_offset;
    uint32 timer_y;
    uint32 timer_style;
    uint32 join_label_style;
} SELECTION_OVERLAY_LAYOUT;

typedef struct SELECTION_OVERLAY_CONTROL
{
    uint32 mode;
    uint32 alternate_layout;
    uint32 frame;
    uint32 redraw_ticks;
    uint32 extra_fighter_prompt_ticks;
    uint32 selection_countdown;
    uint32 countdown_period;
    uint32 available_character_mask;
    uint32 available_character_count;
    uint32 background_scroll;
    SELECTION_OVERLAY_LAYOUT layout;
} SELECTION_OVERLAY_CONTROL;

extern SELECTION_OVERLAY_CONTROL selection_overlay_control;

void selection_overlay_dispatch(void);
#if USE_NET
sint32 selection_validate_snapshot(const uint8 *data);
#endif

#endif

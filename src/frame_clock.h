#ifndef FRAME_CLOCK_H
#define FRAME_CLOCK_H

#include "xport.h"

struct WORK_ORDERING_TABLE;

enum
{
    FRAME_REBUILD_NONE,
    FRAME_REBUILD_MATCH,
    FRAME_REBUILD_MAIN_MENU,
    FRAME_REBUILD_OPTIONS,
    FRAME_REBUILD_SELECTION,
    FRAME_REBUILD_GALLERY,
    FRAME_REBUILD_OPAQUE_BACKDROP
};

enum
{
    FRAME_RETAIN_UI_FULL = 1
};

typedef struct FRAME_CLOCK_STATE
{
    uint32 draw_hold;
    uint32 auto_submit;
    uint32 tick;
    uint32 elapsed;
    uint32 sampled_tick;
    uint32 catch_up_frame;
    uint32 draw_bank;
    uint32 rebuild_scene;
    sint32 retained_ui_y; // one plus the first row, negative when seeding the retained image
    uint32 i;
    struct WORK_ORDERING_TABLE *submitted_ordering;
} FRAME_CLOCK_STATE;

extern FRAME_CLOCK_STATE frame_clock;
extern const FRAME_CLOCK_STATE frame_clock_defaults;

uint32 frame_clock_query(sint32 mode);
uint32 frame_clock_is_manual(void);
uint32 frame_clock_adjust_draw_hold(uint32 inc);
uint32 frame_clock_set_manual(uint32 mode);
void frame_clock_init(void);
void frame_clock_step(sint32 capture);

#endif

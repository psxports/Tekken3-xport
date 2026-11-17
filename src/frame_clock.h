#ifndef FRAME_CLOCK_H
#define FRAME_CLOCK_H

#include "xport.h"

struct WORK_ORDERING_TABLE;

typedef struct FRAME_CLOCK_STATE
{
    uint32 timer_pending;
    uint32 draw_hold;
    uint32 auto_submit;
    uint32 timer_target;
    uint32 tick;
    uint32 elapsed;
    uint32 completed;
    uint32 sampled_tick;
    uint32 catch_up_frame;
    uint32 draw_bank;
    uint32 i;
    struct WORK_ORDERING_TABLE *submitted_ordering;
    uint32 timer_event;
} FRAME_CLOCK_STATE;

extern FRAME_CLOCK_STATE frame_clock;
extern const FRAME_CLOCK_STATE frame_clock_defaults;

uint32 frame_clock_query(sint32 mode);
uint32 frame_clock_is_manual(void);
uint32 frame_clock_adjust_draw_hold(uint32 inc);
uint32 frame_clock_set_manual(uint32 mode);
uint32 frame_clock_has_late_frame(void);
void frame_clock_init(void);
uint32 frame_clock_wait(void);

uint32 frame_clock_update_timer_target(void);

#endif

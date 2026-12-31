#ifndef PAD_H
#define PAD_H

#include "xport.h"

typedef struct PAD_STATE PAD_STATE;

typedef struct PAD_INPUT_STATE
{
    uint16 mapping[2][16];
    uint8 repeat_ticks[2][16];
    uint16 mapped_held[2];
    uint16 mapped_pressed[2];
    uint16 held[2];
    uint16 pressed[2];
    uint16 repeated[2];
} PAD_INPUT_STATE;

extern PAD_INPUT_STATE pad_input;
extern const PAD_INPUT_STATE pad_input_defaults;

uint32 pad_reset_rumble_events(void);
uint32 pad_queue_rumble_event(uint32 side, uint32 val);
void pad_update_rumble_events(void);

uint32 pad_collect_combat_rumble(void);
uint32 pad_queue_shake_rumble(uint32 idx);
uint32 pad_queue_animation_rumble(uint32 character, uint32 sound);

uint16 *pad_init(void);
PAD_STATE *pad_set_rumble_enabled(uint32 pad, uint32 enabled);
uint32 pad_get_kind(uint32 pad);
uint32 pad_is_connected(uint32 pad);
void pad_update(uint32 mode);
#if USE_NET
uint16 pad_sample_local(void);
#endif

uint32 pad_draw_start_prompt(void);

uint32 pad_any_start_pressed(void);

#endif

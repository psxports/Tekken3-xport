#ifndef HUD_H
#define HUD_H

#include "xport.h"
#include "match.h"
#include "actor.h"

enum
{
    HUD_SIDE_COUNT = 2
};

typedef struct HUD_PORTRAIT
{
    uint16 width;
    uint32 tex;
    uint16 tex_page;
    uint16 variant;
} HUD_PORTRAIT;

typedef struct HUD_HEALTH_BAR
{
    uint32 val;
    sint16 target;
    sint16 cur;
    sint16 trailing;
} HUD_HEALTH_BAR;

typedef struct HUD_STATE
{
    HUD_PORTRAIT portrait[HUD_SIDE_COUNT];
    HUD_HEALTH_BAR health_bar[HUD_SIDE_COUNT];
    uint8 prev_wins[HUD_SIDE_COUNT];
    uint32 streak_side;
    uint32 streak_wins;
} HUD_STATE;

typedef struct HUD_NATIVE_BAR
{
    float origin, y, boundary[4];
    uint32 forward;
} HUD_NATIVE_BAR;

void hud_capture_native_segment(uint32 kind, uint32 side, uint32 segment, const void *packet, uint32 *ordering, const HUD_NATIVE_BAR *before, const HUD_NATIVE_BAR *current, uint32 color, uint16 clut);

extern HUD_STATE hud_state;

void hud_prepare_portraits(uint32 first_character, uint32 first_variant, uint32 second_character, uint32 second_variant);
uint32 hud_update_round_disp(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second);
void hud_snapshot_round_wins(uint32 first, uint32 second);
void hud_update_streak(void);

uint32 hud_reset_health_bars(void);

void hud_reset_ball_power(void);
void hud_draw_ball_power(uint32 first, uint32 maximum, uint32 second, uint32 highlighted);

#endif

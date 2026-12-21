#ifndef EFFECTS_H
#define EFFECTS_H

#include "xport.h"
#include "actor_resource.h"
#include "actor_contact.h"

typedef enum EFFECT_SIDE
{
    EFFECT_SIDE_PRIMARY,
    EFFECT_SIDE_SECONDARY,
    EFFECT_SIDE_COUNT
} EFFECT_SIDE;

typedef struct EFFECT_BURST_SPAWN
{
    uint32 pos[3];
    uint16 angle[2];
} EFFECT_BURST_SPAWN;

uint32 effects_init_tex_state(void);

enum
{
    EFFECT_SLOT_COUNT = 80,
    EFFECT_STORAGE_BYTES = 160
};

typedef struct EFFECT_PARAMETERS
{
    union
    {
        struct
        {
            uint32 remaining;
        } cleanup;

        struct
        {
            uint32 age, duration, start_scale, end_scale;
        } burst;

        struct
        {
            uint32 bone, frame;
        } attached;

        struct
        {
            uint32 frame;
        } animation;

        struct
        {
            uint32 age, duration, frame, attached;
        } projectile;

        struct
        {
            uint32 age, duration, frame;
        } delayed;

        struct
        {
            uint32 frame, alternate;
        } spr;

        struct
        {
            uint32 remaining, age, row, bone;
        } tracked;

        struct
        {
            uint32 variant;
            uint16 u, v;
            uint32 frame, mode;
        } ball;

        struct
        {
            uint32 channel, packed, timer;
        } sound;

        struct
        {
            uint32 elapsed, idx;
        } emitter;

        struct
        {
            uint32 frame;
        } child;
    };
} EFFECT_PARAMETERS;

typedef struct EFFECT_SLOT
{
    struct EFFECT_SLOT *prev;
    struct EFFECT_SLOT *next;
    uint8 kind;
    uint8 flags;
    uint8 phase;
    uint16 angles[2];
    uint16 mag;
    uint32 velocity[3];
    uint32 *pos;
    uint32 *prev_pos;
    const SVECTOR *geometry;
    EFFECT_PARAMETERS parameters;
    POLY_FT4 *packets;
} EFFECT_SLOT;

typedef struct EFFECT_TEXTURE_STATE
{
    uint32 tex_page[2];
    uint32 pal[5];
    uint32 pal_ramp[2][17];
} EFFECT_TEXTURE_STATE;

typedef struct EFFECT_CONTROL_STATE
{
    EFFECT_TEXTURE_STATE texs;
    uint8 replay_reset_done;
    uint8 finish_reset_done;
    uint32 voice_sequence;
    uint32 actor_emission_mask[EFFECT_SIDE_COUNT];
    uint32 seg_count[EFFECT_SIDE_COUNT];
    ACTOR_CONTACT_SEGMENT seg[EFFECT_SIDE_COUNT][80];
    uint32 update_counter;
    uint8 light_pulse_phase;
    uint16 updated_count;
    uint8 replay_side_mask;
    EFFECT_SLOT free_list;
    EFFECT_SLOT active_list;
    EFFECT_SLOT slots[EFFECT_SLOT_COUNT];
} EFFECT_CONTROL_STATE;

extern EFFECT_CONTROL_STATE effect_control;

EFFECT_SLOT *effect_allocate(uint8 kind);
uint32 effects_update_and_draw(uint32 update);

const ACTOR_CONTACT_SEGMENT *effects_get_segs(uint32 side, uint32 idx);

uint32 effects_reset_pool(void);
uint32 effects_reset(void);
uint32 effects_emit_animation(const ACTOR_IDENTITY *actor, uint32 enabled);
uint32 effects_spawn_type11(uint32 mode);

uint32 effects_spawn_type1(const EFFECT_BURST_SPAWN *payload);
uint32 effects_spawn_type2(const EFFECT_BURST_SPAWN *payload);
uint32 effects_spawn_type12(const EFFECT_BURST_SPAWN *payload);
uint32 effects_spawn_type13(const EFFECT_BURST_SPAWN *payload);
uint32 effects_spawn_type16(void);
uint32 effects_spawn_type17(uint32 actor, uint32 sound);
uint32 effects_spawn_type18(uint32 actor, uint32 sound);
uint32 effects_spawn_ball_variant(uint32 variant, uint32 kind);
uint32 effects_spawn_ball_selector(uint32 selector);

uint32 effects_reserved_storage_size(void);

#endif

#ifndef WORK_MEMORY_H
#define WORK_MEMORY_H

#include "xport.h"
#include "actor_resource.h"
#include "model_resource.h"
#include "animation_resource.h"
#include "ball_control.h"
#include "effects.h"
#include "particles.h"

enum
{
    WORK_GRID_ZERO_CARRY_BYTES = 944,
    WORK_UNALLOCATED_CARRY_BYTES = EFFECT_SLOT_COUNT * EFFECT_STORAGE_BYTES
};

typedef union WORK_UNALLOCATED_CARRY
{
    uint8 bytes[WORK_UNALLOCATED_CARRY_BYTES];
    uint32 model_stream_words[5];
    uint16 reaction_words[21];
    PARTICLE_PROFILE particle_profile;
    BALL_EFFECT_RESOURCE_WIRE ball_effect;

    struct
    {
        uint8 prefix[BALL_PACKET_OFFSET];
        BALL_RENDER_PACKETS packets;
    } ball_render;
} WORK_UNALLOCATED_CARRY;

typedef char WORK_UNALLOCATED_CARRY_LAYOUT[(sizeof(WORK_UNALLOCATED_CARRY) == WORK_UNALLOCATED_CARRY_BYTES && WORK_UNALLOCATED_CARRY_BYTES <= 0x10000 && WORK_GRID_ZERO_CARRY_BYTES <= WORK_UNALLOCATED_CARRY_BYTES && offsetof(WORK_UNALLOCATED_CARRY, ball_render.packets) == BALL_PACKET_OFFSET && BALL_PACKET_OFFSET + sizeof(BALL_RENDER_PACKETS) <= WORK_UNALLOCATED_CARRY_BYTES) ? 1 : -1];

enum
{
    WORK_ORDERING_TAG_COUNT = 1024,
    WORK_ORDERING_TAG_BYTES = 4096,
    WORK_ORDERING_TAIL_OFFSET = 4092
};

typedef struct WORK_ORDERING_TABLE
{
    uint32 rank;
    ACTOR_RESOURCE_INPUT tags;
} WORK_ORDERING_TABLE;

typedef struct WORK_DRAW_BANK
{
    ACTOR_RESOURCE_INPUT primary[3];
    ACTOR_RESOURCE_INPUT auxiliary[3];
    ACTOR_RESOURCE_INPUT shared;
} WORK_DRAW_BANK;

typedef enum WORK_MODE_STORAGE
{
    WORK_MODE_STORAGE_NONE,
    WORK_MODE_STORAGE_BALL,
    WORK_MODE_STORAGE_FORCE_SCRIPT
} WORK_MODE_STORAGE;

typedef struct UI_PACKET_BANK
{
    uint32 *words;
    uint32 size;
} UI_PACKET_BANK;

typedef struct WORK_MEMORY_STATE
{
    ACTOR_RESOURCE_INPUT base;
    uint32 next;
    uint32 draw_packets;
    ACTOR_RESOURCE_INPUT replay;
    ACTOR_RESOURCE_INPUT attack_history;
    ACTOR_RESOURCE_INPUT effects;
    uint8 *grid_carry;
    uint32 mode_render;
    uint32 actor_render;
    ACTOR_MOTION_RESOURCE_SOURCE animation_banks;
    ACTOR_RESOURCE_INPUT mode_state;
    WORK_MODE_STORAGE mode_state_kind;
    ACTOR_MODEL_RESOURCE_SOURCE model_buffers[3];
    ACTOR_AUX_RESOURCE_SOURCE extra_buffers[3];
    ACTOR_MODEL_RESOURCE_SOURCE sel_models[3];
    WORK_DRAW_BANK draw_banks[2];
    ACTOR_PACKET_CURSOR actor_primary[3][2];
    ACTOR_RESOURCE_INPUT actor_auxiliary[3][2];
    ACTOR_PACKET_CURSOR special_actor_packets[2][2];
    uint32 packet_cursor;
    const UI_PACKET_BANK *ui_packet_bank;
    UI_PACKET_BANK default_ui_bank;
    uint32 ui_frame_words[2][118];
    WORK_ORDERING_TABLE *ordering_table;
    WORK_ORDERING_TABLE ordering_tables[2];
    uint32 ordering_tags[2][WORK_ORDERING_TAG_COUNT];
    ACTOR_RESOURCE_INPUT ui_ordering;
    ACTOR_RESOURCE_INPUT secondary_ui_ordering;
    uint32 prim_total;
    uint32 prim_kind_count[4];
} WORK_MEMORY_STATE;

extern WORK_MEMORY_STATE work_memory;
extern WORK_UNALLOCATED_CARRY work_unallocated_carry;

const void *ui_packet_read(uint32 cursor, uint32 size);
void *ui_packet_view(uint32 cursor, uint32 size);
uint32 ui_packet_link(uint32 cursor, const void *packet);

uint32 work_memory_configure(uint32 mode);

enum
{
    WORK_RESOURCE_STORAGE_BYTES = 0x14FAB8,
    WORK_SCENE_RESOURCE_OFFSET = 0x8810,
    WORK_SCENE_RESOURCE_BYTES = 2568,
    WORK_SELECTION_STATE_BYTES = 368,
    WORK_SELECTION_PACKET_STRIDE = 15360,
    WORK_RESULTS_BACKGROUND_OFFSET = 0x51B28
};

typedef struct WORK_SCENE_RESOURCE_VIEWS
{
    struct UI_TRANSITION_STATE *transition;
    struct SELECTION_SCENE_STATE *selection;
    UI_PACKET_BANK selection_packets[2];
} WORK_SCENE_RESOURCE_VIEWS;

typedef char WORK_SCENE_RESOURCE_VIEWS_LAYOUT[(sizeof(UI_PACKET_BANK) == 2 * sizeof(void *) && offsetof(WORK_SCENE_RESOURCE_VIEWS, selection) == sizeof(void *) && offsetof(WORK_SCENE_RESOURCE_VIEWS, selection_packets) == 2 * sizeof(void *) && sizeof(WORK_SCENE_RESOURCE_VIEWS) == 2 * sizeof(void *) + 2 * sizeof(UI_PACKET_BANK)) ? 1 : -1];

WORK_SCENE_RESOURCE_VIEWS work_resource_scene_views(void);
struct EXTRAS_BACKGROUND_STATE *work_resource_results_background(void);

ACTOR_RESOURCE_INPUT work_resource_storage_input(void);
sint32 work_resource_register_packets(void);
ACTOR_RESOURCE_INPUT work_memory_get_base(void);
ACTOR_AUX_RESOURCE_SOURCE work_memory_actor_extra_buffer(uint32 idx);
uint32 work_memory_bind_actor_models(void);
uint32 work_memory_select_actor_model(uint32 side, uint32 resource);
ACTOR_MODEL_RESOURCE_SOURCE work_memory_get_actor_model(uint32 idx);
uint32 draw_packets_reset_actor(uint32 idx);
uint32 draw_packets_copy_actor_cursors(uint32 actor, ACTOR_PACKET_CURSOR *first_output, ACTOR_PACKET_CURSOR *second_output);
uint32 draw_packets_set_actor_cursors(uint32 actor, ACTOR_PACKET_CURSOR first, ACTOR_PACKET_CURSOR second);

void draw_packets_set_work_base(ACTOR_RESOURCE_INPUT work_base);

#endif

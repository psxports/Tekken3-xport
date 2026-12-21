#include <stdlib.h>
#include <string.h>

#include "frontend_assets.h"
#include "force.h"
#include "game_functions.h"
#include "hd.h"
#include "hud.h"

static uint32 force_play_menu_sound(uint32 side);
static uint32 force_is_reward_character_unlocked(void);
static uint32 force_get_completion_count(void);
static uint32 force_inc_completion_count(void);

static const uint8 force_loading_format[] = "%f%c%H%VNOW LOADING...";
static const uint8 force_timer_format[] = "%f%c%H%V%2D\"%02D";
static const uint8 force_stage_bonus_format[] = "%f%c%H%VSTAGE BONUS : %5D";
static const uint8 force_clear_bonus_format[] = "%f%c%H%VCLEAR BONUS : %5D";
static const uint8 force_clear_time_format[] = "%f%c%H%VCLEAR TIME : %02d'%02d\"%02d";
static const uint8 force_bonus_time_format[] = "%f%c%H%VBONUS TIME : %02d'%02d\"%02d";
static const uint8 force_key_award_format[] = "%f%c%H%VYOU GOT A KEY!!";
static const uint8 force_final_stage_format[] = "%f%c%H%VFINAL STAGE CHALLENGE!!";
static const uint8 force_time_gain_plus_format[] = "%f%c%H%V+";
static const uint8 force_time_gain_val_format[] = "%f%V%d";
static const uint8 force_time_gain_seconds_format[] = "%f%c%VSEC";

typedef struct FORCE_BOSS_SELECTION
{
    uint16 character;
    sint16 costume;
} FORCE_BOSS_SELECTION;

typedef struct FORCE_ENEMY_PROFILE
{
    uint16 gauge_width;
    uint16 defeat_time_bonus;
} FORCE_ENEMY_PROFILE;

static const FORCE_ENEMY_PROFILE force_enemy_profiles[5] = {
    {31,  2},
    {62,  4},
    {93,  6},
    {124, 8},
    {156, 0},
};

typedef struct FORCE_STAGE_PROFILE
{
    uint32 enemy_health[5];
    uint32 boss_time_limit;
    uint32 clear_bonus;
} FORCE_STAGE_PROFILE;

static const FORCE_STAGE_PROFILE force_stage_profiles[5] = {
    {{0x000F0000, 0x00140000, 0x00190000, 0x001E0000, 0x00820000}, 2400, 5000 },
    {{0x00140000, 0x00190000, 0x001E0000, 0x00280000, 0x00960000}, 3000, 10000},
    {{0x00140000, 0x00190000, 0x001E0000, 0x00280000, 0x00AA0000}, 3600, 15000},
    {{0x00140000, 0x00190000, 0x001E0000, 0x00280000, 0x00FA0000}, 0,    20000},
    {{0x00140000, 0x00190000, 0x001E0000, 0x00230000, 0x00FA0000}, 0,    0    },
};

static uint16 force_enemy_gauge_width(uint32 kind)
{
    return force_enemy_profiles[kind].gauge_width;
}

static uint16 force_enemy_defeat_time_bonus(uint32 kind)
{
    return force_enemy_profiles[kind].defeat_time_bonus;
}

static uint32 force_stage_enemy_health(uint32 stage, uint32 kind)
{
    return force_stage_profiles[stage].enemy_health[kind];
}

static uint32 force_stage_boss_time_limit(uint32 stage)
{
    return force_stage_profiles[stage].boss_time_limit;
}

static uint32 force_stage_clear_bonus(uint32 stage)
{
    return force_stage_profiles[stage].clear_bonus;
}

static const FORCE_BOSS_SELECTION force_boss_selections[23][4] = {
    {{0, -1},  {5, -1},  {6, -1},  {13, -1}},
    {{1, -1},  {11, 0},  {9, -1},  {13, -1}},
    {{0, -1},  {6, -1},  {8, -1},  {13, -1}},
    {{5, -1},  {6, -1},  {12, -1}, {13, -1}},
    {{2, -1},  {0, -1},  {5, -1},  {13, -1}},
    {{9, -1},  {18, -1}, {18, -1}, {13, -1}},
    {{4, -1},  {15, -1}, {12, -1}, {13, -1}},
    {{2, -1},  {11, 0},  {9, 2},   {13, -1}},
    {{8, -1},  {1, -1},  {9, -1},  {13, -1}},
    {{10, -1}, {16, -1}, {8, 2},   {13, -1}},
    {{8, 0},   {8, 1},   {8, 2},   {13, -1}},
    {{11, 1},  {7, -1},  {0, -1},  {13, -1}},
    {{11, 0},  {7, 2},   {9, 2},   {13, -1}},
    {{3, -1},  {8, -1},  {9, -1},  {13, -1}},
    {{16, -1}, {4, -1},  {12, -1}, {13, -1}},
    {{15, -1}, {15, -1}, {15, -1}, {15, -1}},
    {{2, -1},  {16, -1}, {4, -1},  {13, -1}},
    {{8, -1},  {10, -1}, {9, -1},  {13, -1}},
    {{3, -1},  {6, -1},  {9, -1},  {13, -1}},
    {{4, -1},  {16, -1}, {5, -1},  {13, -1}},
    {{11, 0},  {11, 1},  {15, -1}, {13, -1}},
    {{5, -1},  {18, -1}, {12, -1}, {13, -1}},
    {{13, -1}, {13, -1}, {13, -1}, {13, -1}},
};

static const FORCE_BOSS_SELECTION *const force_boss_rosters[92] = {
    force_boss_selections[1],  force_boss_selections[1],  force_boss_selections[1],  force_boss_selections[1],  force_boss_selections[2],  force_boss_selections[2],  force_boss_selections[2],  force_boss_selections[2],  force_boss_selections[3],  force_boss_selections[3],  force_boss_selections[3],  force_boss_selections[3],  force_boss_selections[4],  force_boss_selections[4],  force_boss_selections[4],  force_boss_selections[4],  force_boss_selections[6],  force_boss_selections[6],  force_boss_selections[6],  force_boss_selections[6],  force_boss_selections[5],  force_boss_selections[5],  force_boss_selections[5],  force_boss_selections[5],  force_boss_selections[8],  force_boss_selections[8],  force_boss_selections[8],  force_boss_selections[8],  force_boss_selections[7],  force_boss_selections[7],  force_boss_selections[7],
    force_boss_selections[7],  force_boss_selections[9],  force_boss_selections[9],  force_boss_selections[10], force_boss_selections[10], force_boss_selections[0],  force_boss_selections[0],  force_boss_selections[0],  force_boss_selections[0],  force_boss_selections[13], force_boss_selections[13], force_boss_selections[13], force_boss_selections[13], force_boss_selections[11], force_boss_selections[12], force_boss_selections[11], force_boss_selections[12], force_boss_selections[16], force_boss_selections[16], force_boss_selections[16], force_boss_selections[16], force_boss_selections[17], force_boss_selections[17], force_boss_selections[17], force_boss_selections[17], force_boss_selections[18], force_boss_selections[18], force_boss_selections[18], force_boss_selections[18], force_boss_selections[15], force_boss_selections[15],
    force_boss_selections[15], force_boss_selections[15], force_boss_selections[14], force_boss_selections[14], force_boss_selections[14], force_boss_selections[14], force_boss_selections[20], force_boss_selections[20], force_boss_selections[20], force_boss_selections[20], force_boss_selections[19], force_boss_selections[19], force_boss_selections[19], force_boss_selections[19], force_boss_selections[21], force_boss_selections[21], force_boss_selections[21], force_boss_selections[21], force_boss_selections[18], force_boss_selections[18], force_boss_selections[18], force_boss_selections[18], force_boss_selections[22], force_boss_selections[22], force_boss_selections[22], force_boss_selections[22], force_boss_selections[22], force_boss_selections[22], force_boss_selections[22], force_boss_selections[22],
};

static const uint8 force_enemy_costumes[4][2] = {
    {0, 1},
    {0, 2},
    {1, 2},
    {2, 3},
};
#include "psx_gpu.h"

FORCE_SCRIPT_STATE force_script;
FORCE_PLAYER_STATE force_player;
FORCE_RUN_STATE force_run;
FORCE_BALL_STATE force_ball;
FORCE_COURT_STATE force_court;
FORCE_PRESENTATION_STATE force_presentation;
FORCE_ENEMY force_enemies[2];
FORCE_PICKUP force_pickups[2];

typedef struct FORCE_POPUP_PRESENTATION
{
    HD_UI_ANCHOR anchor;
    float previous_y;
    uint16 origin_q4;
    uint8 valid;
} FORCE_POPUP_PRESENTATION;

static FORCE_POPUP_PRESENTATION force_pickup_popups[2], force_enemy_popups[2];

static void force_popup_store(FORCE_POPUP_PRESENTATION *popup, uint32 x, uint32 y, uint32 z, sint32 centering, uint16 origin_q4)
{
    hd_ui_anchor_project(&popup->anchor, &camera_state.matrix.data, &(VECTOR){(sint32)x, (sint32)y, (sint32)z});
    popup->anchor.x -= (float)centering;
    popup->origin_q4 = origin_q4;
    popup->valid = 0;
}

static void force_popup_begin(FORCE_POPUP_PRESENTATION *popup, sint16 x, uint16 y_q4)
{
    float y = popup->anchor.y + (float)(sint16)(y_q4 - popup->origin_q4) / 16.0f;
    float motion = popup->valid && !round_state.pause.sim_owner ? popup->previous_y - y : 0.0f;

    hd_ui_text_offset(popup->anchor.x - x, y - (float)((sint16)y_q4 >> 4), motion);
    popup->previous_y = y;
    popup->valid = 1;
}

static const uint8 force_caption_life_format[16] = {'%', 'f', '%', 'c', '%', 'H', '%', 'V', ' ', '+', 'L', 'I', 'F', 'E', '!', 0};
static const uint8 force_caption_underground[12] = {'U', 'N', 'D', 'E', 'R', 'G', 'R', 'O', 'U', 'N', 'D', 0};
static const uint8 force_caption_fortress[13] = {' ', ' ', ' ', ' ', 'F', 'O', 'R', 'T', 'R', 'E', 'S', 'S', 0};
static const uint8 force_caption_mishima[13] = {'M', 'I', 'S', 'H', 'I', 'M', 'A', ' ', ' ', ' ', ' ', ' ', 0};
static const uint8 force_caption_darkness[9] = {'D', 'A', 'R', 'K', 'N', 'E', 'S', 'S', 0};
static const uint8 force_caption_badlands[9] = {'B', 'A', 'D', 'L', 'A', 'N', 'D', 'S', 0};
static const uint8 force_caption_empty[1] = {0};
static const uint8 force_caption_backstreets[12] = {'B', 'A', 'C', 'K', 'S', 'T', 'R', 'E', 'E', 'T', 'S', 0};

static const FORCE_STAGE_CAPTION force_stage_captions[5][2] = {
    {{force_caption_backstreets, 0x800B0AA4}, {force_caption_empty, 0x800B0AA0}   },
    {{force_caption_badlands, 0x800B0A94},    {force_caption_empty, 0x800B0AA0}   },
    {{force_caption_darkness, 0x800B0A88},    {force_caption_empty, 0x800B0AA0}   },
    {{force_caption_mishima, 0x800B0A78},     {force_caption_fortress, 0x800B0A68}},
    {{force_caption_underground, 0x800B0A5C}, {force_caption_empty, 0x800B0AA0}   },
};

void force_reset_hud_presentation(void)
{
    force_presentation.gauges[0] = (FORCE_HEALTH_GAUGE){0, 0, 0, 0, 0, 10, 40};
    force_presentation.gauges[1] = (FORCE_HEALTH_GAUGE){0, 0, 0, 0, 0, 202, 40};
    force_presentation.gauges[2] = (FORCE_HEALTH_GAUGE){0, 0, 0, 0, 0, 202, 88};
    force_presentation.hud_colors[0] = (CVECTOR){0, 64, 128, 0};
    force_presentation.hud_colors[1] = (CVECTOR){0, 128, 32, 0};
    force_presentation.hud_colors[2] = (CVECTOR){128, 128, 0, 0};
    force_presentation.hud_colors[3] = (CVECTOR){128, 16, 0, 0};
    force_presentation.first_visible = 0;
    force_presentation.second_visible = 0;
    force_presentation.camera_override = 0;
    force_presentation.camera_buttons = 0;
    force_presentation.camera_choice = 0;
    force_presentation.camera_cooldown = 0;
    force_presentation.portrait_rect = (PSX_RECT){12, 212, -160, 0};
}

void force_reset_stage_title(void)
{
    static const uint8 colors[8] = {0, 4, 5, 2, 1, 0, 0, 0};

    force_presentation.name_rect = (PSX_RECT){149, 390, -368, 0};
    force_presentation.stage_pos = 0x00780164;
    force_presentation.stage_size = 368;
    memcpy(force_presentation.stage_captions, force_stage_captions, sizeof(force_stage_captions));
    memcpy(force_presentation.stage_colors, colors, sizeof(colors));
}

uint32 force_reset_health_gauges(void)
{
    uint32 idx;
    FORCE_HEALTH_GAUGE *rec = force_presentation.gauges;
    FUNCTION_MARKER(0x800B2BF8, "SLUS_004.02-BNS-logical-02");
    for (idx = 0; idx < 3; ++idx)
    {
        rec->cached_health = (0);
        rec->target = (uint16)0;
        rec->disp = (uint16)0;
        rec->trailing = (uint16)0;
        ++rec;
    }
    return 0;
}

static uint32 force_init_court(void)
{
    FUNCTION_MARKER(0x800B2AB4, "SLUS_004.02-BNS-logical-02");
    if (stage_selection.stage == 18)
    {
        force_court.edge_scale[0] = (uint32)-375;
        force_court.edge_bias[0] = (uint32)-2445;
        force_court.edge_scale[1] = (333);
        force_court.edge_bias[1] = (2175);
    }
    else
    {
        force_court.edge_scale[0] = (uint32)-323;
        force_court.edge_bias[0] = (uint32)-2553;
        force_court.edge_scale[1] = (329);
        force_court.edge_bias[1] = (1971);
    }
    force_court.floor_scale = ((uint32)-259);
    force_court.floor_bias = ((uint32)-2285);
    return 0xFFFFF713;
}

uint32 force_court_edge(uint32 side, uint32 val)
{
    uint32 sel = side & 1;
    sint32 product;
    uint32 bias;
    FUNCTION_MARKER(0x800B2B3C, "SLUS_004.02-BNS-logical-02");
    product = (force_court.edge_scale[sel] * val);
    bias = force_court.edge_bias[sel];
    return (uint32)(product / 1000) + bias;
}

uint32 force_court_floor(uint32 val)
{
    sint32 product;
    uint32 bias;
    FUNCTION_MARKER(0x800B2BB8, "SLUS_004.02-BNS-logical-02");
    product = (force_court.floor_scale * val);
    bias = force_court.floor_bias;
    return (uint32)(product / 1000) + bias;
}

static uint32 force_bind_actor_roles(void)
{
    FUNCTION_MARKER(0x800B292C, "SLUS_004.02-BNS-logical-02");
    if (!actor_combat[0].ai_enabled)
    {
        force_player.actor = &actor_identity[0];
        force_player.opponents[0] = &actor_identity[1];
    }
    else
    {
        force_player.actor = &actor_identity[1];
        force_player.opponents[0] = &actor_identity[0];
    }
    force_player.opponents[1] = &actor_identity[2];
    return 0x800AC340;
}

const ACTOR_IDENTITY *force_primary_actor(void)
{
    FUNCTION_MARKER(0x800B297C, "SLUS_004.02-BNS-logical-02");
    return force_player.actor;
}

const ACTOR_IDENTITY *force_opponent_actor(uint32 idx)
{
    FUNCTION_MARKER(0x800B298C, "SLUS_004.02-BNS-logical-02");
    return force_player.opponents[idx & 1];
}

static FORCE_COMMAND force_commands[128];

static const FORCE_SPAWN_ENTRY force_spawn_entries[49] = {
    {0,  0},
    {0,  0},
    {1,  1},
    {0,  0},
    {1,  1},
    {1,  1},
    {0,  0},
    {0,  0},
    {1,  2},
    {0,  1},
    {0,  1},
    {1,  1},
    {0,  0},
    {0,  0},
    {1,  2},
    {1,  1},
    {0,  0},
    {0,  0},
    {1,  1},
    {0,  0},
    {1,  1},
    {1,  1},
    {0,  0},
    {0,  0},
    {1,  2},
    {0,  1},
    {0,  1},
    {1,  1},
    {0,  0},
    {0,  0},
    {1,  2},
    {1,  1},
    {0,  0},
    {0,  0},
    {0,  0},
    {0,  0},
    {0,  0},
    {0,  0},
    {0,  0},
    {0,  0},
    {0,  0},
    {0,  0},
    {0,  0},
    {0,  0},
    {0,  0},
    {0,  0},
    {0,  0},
    {0,  0},
    {99, 0},
};

static POLY_FT4 force_pickup_packets[2][2][2];

typedef struct FORCE_HUD_PACKETS
{
    POLY_FT4 stages[2][5];
    LINE_G2 divisions[2][5];
    LINE_F2 cursor[2];
    POLY_G3 arrows[2];
    DR_TPAGE key_mode[2];
    SPRT keys[2][3];
} FORCE_HUD_PACKETS;

typedef struct FORCE_HUD_STATE
{
    uint32 pulse_phase;
    uint32 bar_complete;
} FORCE_HUD_STATE;

static FORCE_HUD_PACKETS force_hud_packets;
static FORCE_HUD_STATE force_hud;

typedef struct FORCE_PORTRAIT_COLORS
{
    uint16 tex;
    uint16 pal;
} FORCE_PORTRAIT_COLORS;

typedef char FORCE_PORTRAIT_COLORS_LAYOUT[(sizeof(FORCE_PORTRAIT_COLORS) == 4) ? 1 : -1];

static const uint16 force_portrait_pos[3][2] = {
    {14,  66 },
    {354, 66 },
    {354, 114},
};

static const FORCE_PORTRAIT_COLORS force_portrait_colors[4] = {
    {0x7F10, 0x7F11},
    {0x7F12, 0x7F13},
    {0x7F14, 0x7F15},
    {0x7F16, 0x7F17},
};

static const FORCE_PORTRAIT_COLORS *force_portrait_color(uint32 costume)
{
    XASSERT(costume < sizeof(force_portrait_colors) / sizeof(force_portrait_colors[0]));
    return &force_portrait_colors[costume];
}

uint32 force_init_portraits(uint32 side, uint32 character, uint32 variant)
{
    uint32 idx;
    const ACTOR_IDENTITY *actor;
    uint32 flags;
    uint32 tex;
    uint32 pal;
    uint32 resource_character;
    uint32 resource_variant;
    const ACTOR_CHARACTER_RECORD *desc;
    uint32 sel_y;
    uint32 other_y;
    uint32 y;

    FUNCTION_MARKER(0x800B2FCC, "SLUS_004.02-BNS-logical-02");
    side &= 1;
    sel_y = side ? 23 : 7;
    other_y = side ? 7 : 23;
    for (idx = 0; idx < 3; ++idx)
    {
        if (!idx)
        {
            flags = 0x40;
            resource_character = character;
            resource_variant = variant;
            y = sel_y;
            const FORCE_PORTRAIT_COLORS *colors = force_portrait_color(variant);
            tex = colors->tex;
            pal = colors->pal;
            force_ball.portrait[0].pal = ((uint16)pal);
        }
        else
        {
            actor = force_opponent_actor(idx - 1);
            resource_character = 21;
            resource_variant = actor->variant_key & 3;
            y = other_y;
            flags = resource_variant << 12;
            if (side)
                flags &= 0xF000;
            flags |= 0x40;
            tex = force_portrait_colors[0].tex;
            pal = force_portrait_colors[0].pal;
            force_ball.portrait[idx].pal = ((uint16)pal);
        }
        desc = actor_get_character_rec(resource_character, resource_variant);
        *(idx == 2 ? &force_ball.third_width : &force_ball.shared.width[idx]) = (desc->width);
        force_ball.portrait[idx].tex = (flags | (tex << 16));
        force_ball.portrait[idx].page = ((uint16)y);
    }
    return 0;
}

static uint32 force_set_portrait(uint32 side, uint32 character, uint32 costume)
{
    const ACTOR_IDENTITY *primary;
    uint32 uv;
    const FORCE_PORTRAIT_COLORS *colors;
    uint32 pal;
    uint32 val;
    uint32 page;
    const ACTOR_CHARACTER_RECORD *resource;
    FUNCTION_MARKER(0x800B3148, "SLUS_004.02-BNS-logical-02");
    side = ((sint32)side % 3);
    primary = force_primary_actor();
    uv = ((uint32)(primary - actor_identity)) ? 0 : 0x100;
    if (character == 21)
    {
        uv += costume << 4;
        colors = &force_portrait_colors[0];
    }
    else
    {
        colors = force_portrait_color(costume);
    }
    pal = colors->tex;
    val = colors->pal;
    force_ball.portrait[side].pal = (uint16)val;
    page = ((uv & 0x100) >> 4) | 7;
    uv = 0x40 | ((uv & 0xFF) << 8);
    resource = actor_get_character_rec(character, costume);
    val = resource->width;
    *(side == 2 ? &force_ball.third_width : &force_ball.shared.width[side]) = (sint16)val;
    force_ball.portrait[side].tex = (uv | (pal << 16));
    force_ball.portrait[side].page = (uint16)page;
    return 0x800B663C;
}

uint32 force_draw_portraits(void)
{
    uint32 packet;
    uint32 *ordering;
    uint32 idx;
    FUNCTION_MARKER(0x800B32AC, "SLUS_004.02-BNS-logical-02");
    packet = work_memory.packet_cursor;
    ordering = graphics_ui_ordering_entry(0);
    for (idx = 0; idx < 3; ++idx)
    {
        uint32 x;
        uint32 y;
        uint32 tex;
        uint32 width;
        uint32 page;
        uint32 left;
        uint32 right;
        uint32 top;
        uint32 bottom;
        uint32 pal;
        if (idx > 0)
        {
            const ACTOR_IDENTITY *actor = force_opponent_actor(idx - 1);
            if (actor_combat[((uint32)(actor - actor_identity))].col_disabled)
                continue;
            if (!round_state.phase)
                continue;
        }
        x = force_portrait_pos[idx][0];
        y = force_portrait_pos[idx][1];
        tex = force_ball.portrait[idx].tex;
        width = ((*(idx == 2 ? &force_ball.third_width : &force_ball.shared.width[idx])));
        if (idx)
            x -= width;
        packet = graphics_append_native_four_word_packet(ordering, packet, 0x65000000, (x & 0xFFFF) | (y << 16), (width & 0xFFFF) | 0x100000, tex);
        page = force_ball.portrait[idx].page;
        packet = graphics_append_native_draw_mode(ordering, packet, page);
        top = (y + 9) << 16;
        right = (x + width + 4) & 0xFFFF;
        left = (x - 4) & 0xFFFF;
        bottom = (y + 19) << 16;
        pal = force_ball.portrait[idx].pal;
        packet = graphics_append_native_textured_quad(ordering, packet, 0x2D000000, left | top, right | top, left | bottom, right | bottom, (pal << 16) | 0xA8DC, 0xDA8DE, 0xB2DEB2DC);
    }
    work_memory.packet_cursor = packet;
    return 0x800B0000;
}

static uint32 force_init_stage_hud(void)
{
    PSX_RECT rect;
    uint32 pal[8];
    uint32 buffer;
    uint32 idx;
    uint32 color;
    POLY_FT4 *stage_packet;
    LINE_G2 *divider;
    LINE_F2 *cursor;
    POLY_G3 *arrow;
    uint32 x;
    const CVECTOR *src;

    FUNCTION_MARKER(0x800B3488, "SLUS_004.02-BNS-logical-02");
    if (!gpu_register_packet_range(&force_hud_packets, (uint32)sizeof(force_hud_packets)))
        abort();
    rect.x = 0;
    rect.y = 486;
    rect.w = 16;
    rect.h = 1;
    for (buffer = 0; buffer < 4; ++buffer)
    {
        src = &force_presentation.hud_colors[buffer];
        for (idx = 0; idx < 16; ++idx)
        {
            color = src->r >> 3;
            color += (src->g >> 3) << 5;
            color += (src->b >> 3) << 10;
            color |= 0x8000;
            if (idx & 1)
                pal[idx / 2] |= color << 16;
            else
                pal[idx / 2] = color;
        }
        LoadImagePSX(&rect, pal);
        DrawSync(0);
        rect.x += 16;
    }
    for (buffer = 0; buffer < 2; ++buffer)
    {
        x = 64;
        for (idx = 0; idx < 4; ++idx)
        {
            stage_packet = &force_hud_packets.stages[buffer][idx];
            setPolyFT4(stage_packet);
            color = ((sint32)force_script.stage_idx) < (sint32)idx ? 0 : 128;
            stage_packet->rgbc.r = (uint8)color;
            stage_packet->rgbc.g = (uint8)color;
            stage_packet->rgbc.b = (uint8)color;
            stage_packet->p[1].attr = (uint16)(idx == force_script.stage_idx ? 40 : 8);
            stage_packet->p[0].attr = (uint16)((idx & 63) | 0x7980);
            stage_packet->p[0].uv.u = (uint8)0;
            stage_packet->p[0].uv.v = (uint8)0;
            stage_packet->p[1].uv.u = (uint8)1;
            stage_packet->p[1].uv.v = (uint8)0;
            stage_packet->p[2].uv.u = (uint8)0;
            stage_packet->p[2].uv.v = (uint8)1;
            stage_packet->p[3].uv.u = (uint8)1;
            stage_packet->p[3].uv.v = (uint8)1;
            setSemiTrans(stage_packet, 1);
            stage_packet->p[0].xy.x = (sint16)x;
            stage_packet->p[2].xy.x = (sint16)x;
            x += 60;
            stage_packet->p[0].xy.y = (sint16)436;
            stage_packet->p[1].xy.x = (sint16)x;
            stage_packet->p[1].xy.y = (sint16)436;
            stage_packet->p[2].xy.y = (sint16)452;
            stage_packet->p[3].xy.x = (sint16)x;
            stage_packet->p[3].xy.y = (sint16)452;
        }
        stage_packet = &force_hud_packets.stages[buffer][4];
        setPolyFT4(stage_packet);
        stage_packet->p[0].attr = (uint16)0x7983;
        stage_packet->p[0].uv.u = (uint8)0;
        stage_packet->p[0].uv.v = (uint8)0;
        stage_packet->p[1].uv.u = (uint8)1;
        stage_packet->p[1].uv.v = (uint8)0;
        stage_packet->p[2].uv.u = (uint8)0;
        stage_packet->p[2].uv.v = (uint8)1;
        stage_packet->p[3].uv.u = (uint8)1;
        stage_packet->p[3].uv.v = (uint8)1;
        setSemiTrans(stage_packet, 1);
        if (((sint32)force_script.stage_idx) < 4)
        {
            stage_packet->p[1].attr = (uint16)8;
            stage_packet->rgbc.r = (uint8)0;
            stage_packet->rgbc.g = (uint8)0;
            stage_packet->rgbc.b = (uint8)0;
        }
        else
        {
            stage_packet->p[1].attr = (uint16)40;
            stage_packet->rgbc.r = (uint8)128;
            stage_packet->rgbc.g = (uint8)128;
            stage_packet->rgbc.b = (uint8)128;
            stage_packet->p[0].xy.x = (sint16)x;
            stage_packet->p[0].xy.y = (sint16)436;
            stage_packet->p[1].xy.x = (sint16)(x + 12);
            stage_packet->p[1].xy.y = (sint16)436;
            stage_packet->p[2].xy.x = (sint16)x;
            stage_packet->p[2].xy.y = (sint16)452;
            stage_packet->p[3].xy.x = (sint16)(x + 12);
            stage_packet->p[3].xy.y = (sint16)452;
        }
        for (idx = 0; idx < 5; ++idx)
        {
            divider = &force_hud_packets.divisions[buffer][idx];
            setLineG2(divider);
            divider->p[0].xy.x = (sint16)(63 + idx * 60);
            divider->p[1].xy.x = (sint16)(63 + idx * 60);
            divider->p[0].xy.y = (sint16)436;
            divider->p[0].rgbc.r = (uint8)255;
            divider->p[0].rgbc.g = (uint8)255;
            divider->p[0].rgbc.b = (uint8)255;
            divider->p[1].rgbc.r = (uint8)128;
            divider->p[1].rgbc.g = (uint8)128;
            divider->p[1].rgbc.b = (uint8)128;
            divider->p[1].xy.y = (sint16)452;
        }
        cursor = &force_hud_packets.cursor[buffer];
        setLineF2(cursor);
        cursor->rgbc.r = (uint8)255;
        cursor->rgbc.g = (uint8)255;
        cursor->rgbc.b = (uint8)255;
        arrow = &force_hud_packets.arrows[buffer];
        setPolyG3(arrow);
        arrow->p[0].rgbc.r = (uint8)0;
        arrow->p[0].rgbc.g = (uint8)128;
        arrow->p[0].rgbc.b = (uint8)255;
        arrow->p[1].rgbc.r = (uint8)0;
        arrow->p[1].rgbc.g = (uint8)128;
        arrow->p[1].rgbc.b = (uint8)255;
        arrow->p[2].rgbc.r = (uint8)255;
        arrow->p[2].rgbc.g = (uint8)255;
        arrow->p[2].rgbc.b = (uint8)255;
    }
    force_hud.pulse_phase = (0);
    force_hud.bar_complete = (0);
    return 0x800B0000;
}

static uint32 force_init_key_hud(void)
{
    uint32 buffer;
    uint32 idx;
    DR_TPAGE *command;
    SPRT *spr;
    uint32 image_y;
    uint32 pal_x;

    FUNCTION_MARKER(0x800B425C, "SLUS_004.02-BNS-logical-02");
    for (buffer = 0; buffer < 2; ++buffer)
    {
        command = &force_hud_packets.key_mode[buffer];
        setlen(command, 1);
        command->code[0] = (0xE100021A);
        for (idx = 0; idx < 3; ++idx)
        {
            spr = &force_hud_packets.keys[buffer][idx];
            setSprt(spr);
            spr->w = (sint16)20;
            spr->h = (sint16)36;
            spr->rgbc.r = (uint8)128;
            spr->rgbc.g = (uint8)128;
            spr->rgbc.b = (uint8)128;
            setShadeTex(spr, 0);
            image_y = 320 + idx * 36;
            pal_x = 128 + idx * 16;
            spr->p[0].attr = (uint16)((486 << 6) | ((pal_x >> 4) & 63));
            spr->p[0].xy.x = (sint16)(idx * 20);
            spr->p[0].uv.v = (uint8)(image_y % 256);
            spr->p[0].uv.u = (uint8)((688 % 64) * 4);
            spr->p[0].xy.y = (sint16)420;
        }
    }
    return 0;
}

static uint32 force_draw_stage_hud(void)
{
    WORK_ORDERING_TABLE *owner_header;
    uint32 suppressed;
    uint32 buffer;
    POLY_FT4 *stage_packet;
    LINE_G2 *divider;
    LINE_F2 *cursor;
    POLY_G3 *arrow;
    uint32 *ordering;
    uint32 idx;
    uint32 mode;
    uint32 offset;
    uint32 left;
    uint32 right;
    POLY_FT4 *sel;
    uint32 phase;
    uint32 scaled;
    sint32 wave;
    sint32 shade;
    sint32 quotient;
    sint32 half;
    FUNCTION_MARKER(0x800B3850, "SLUS_004.02-BNS-logical-02");
    if (!round_state.pause.sim_owner)
    {
        phase = force_hud.pulse_phase;
        force_hud.pulse_phase = (phase + 64);
    }
    suppressed = frame_clock.catch_up_frame;
    if (suppressed)
        return suppressed;
    buffer = frame_clock.draw_bank;
    divider = force_hud_packets.divisions[buffer];
    for (idx = 0; idx < 5; ++idx)
    {
        owner_header = work_memory.ordering_table;
        ordering = graphics_game_ordering_entry(owner_header, 3);
        AddPrim(ordering, divider);
        divider++;
    }
    mode = force_script.stage_idx;
    offset = mode * 60;
    left = offset + 64;
    if (!force_hud.bar_complete)
    {
        uint32 elapsed = (camera_state.transform.data.pos.x);
        uint32 start = force_camera.ox;
        scaled = (elapsed - start) * 60;
        right = left + (uint32)((sint32)scaled / 32768);
        if ((sint32)(offset + 124) < (sint32)right)
            right = offset + 124;
        if (force_script.end_active)
            force_hud.bar_complete = (1);
    }
    else
    {
        right = offset + 124;
    }
    if (force_script.stage_idx == 4)
        right = left + 12;
    buffer = frame_clock.draw_bank;
    sel = force_hud_packets.stages[buffer];
    for (idx = 0; idx < 4; ++idx)
    {
        if (idx == force_script.stage_idx)
        {
            phase = force_hud.pulse_phase;
            wave = rsin((phase & 0xFFF));
            shade = (wave + 4096) / 64 + 128;
            if (shade >= 256)
                shade = 255;
            sel->rgbc.r = (uint8)shade;
            sel->rgbc.g = (uint8)shade;
            sel->rgbc.b = (uint8)shade;
            buffer = frame_clock.draw_bank;
            sel->p[0].xy.x = (sint16)left;
            sel->p[0].xy.y = (sint16)436;
            sel->p[1].xy.x = (sint16)right;
            sel->p[1].xy.y = (sint16)436;
            sel->p[2].xy.x = (sint16)left;
            sel->p[2].xy.y = (sint16)452;
            sel->p[3].xy.x = (sint16)right;
            sel->p[3].xy.y = (sint16)452;
            stage_packet = &force_hud_packets.stages[buffer][4];
            owner_header = work_memory.ordering_table;
            stage_packet->p[0].xy.x = (sint16)right;
            stage_packet->p[0].xy.y = (sint16)436;
            stage_packet->p[1].xy.x = (sint16)(left + 60);
            stage_packet->p[1].xy.y = (sint16)436;
            stage_packet->p[2].xy.x = (sint16)right;
            stage_packet->p[2].xy.y = (sint16)452;
            stage_packet->p[3].xy.x = (sint16)(left + 60);
            stage_packet->p[3].xy.y = (sint16)452;
            ordering = graphics_game_ordering_entry(owner_header, 3);
            AddPrim(ordering, stage_packet);
        }
        owner_header = work_memory.ordering_table;
        ordering = graphics_game_ordering_entry(owner_header, 3);
        AddPrim(ordering, sel);
        ++sel;
    }
    if (force_script.stage_idx == 4)
    {
        buffer = frame_clock.draw_bank;
        phase = force_hud.pulse_phase;
        wave = rsin((phase & 0xFFF));
        stage_packet = &force_hud_packets.stages[buffer][4];
        shade = (wave + 4096) / 64 + 128;
        if (shade >= 256)
            shade = 255;
        stage_packet->rgbc.r = (uint8)shade;
        stage_packet->rgbc.g = (uint8)shade;
        stage_packet->rgbc.b = (uint8)shade;
        owner_header = work_memory.ordering_table;
        ordering = graphics_game_ordering_entry(owner_header, 3);
        AddPrim(ordering, stage_packet);
    }
    buffer = frame_clock.draw_bank;
    owner_header = work_memory.ordering_table;
    cursor = &force_hud_packets.cursor[buffer];
    cursor->p[0].x = (sint16)right;
    cursor->p[0].y = (sint16)436;
    cursor->p[1].x = (sint16)right;
    cursor->p[1].y = (sint16)452;
    ordering = graphics_game_ordering_entry(owner_header, 2);
    AddPrim(ordering, cursor);
    phase = force_hud.pulse_phase;
    wave = rsin((phase & 0xFFF));
    scaled = (uint32)wave * 12;
    if ((sint32)scaled < 0)
        scaled += 4095;
    quotient = (sint32)scaled >> 12;
    buffer = frame_clock.draw_bank;
    arrow = &force_hud_packets.arrows[buffer];
    half = (sint32)((uint32)quotient + (scaled >> 31)) >> 1;
    arrow->p[0].xy.x = (sint16)(right - (uint32)half);
    owner_header = work_memory.ordering_table;
    arrow->p[0].xy.y = (sint16)424;
    arrow->p[1].xy.x = (sint16)(right + (uint32)half);
    arrow->p[1].xy.y = (sint16)424;
    arrow->p[2].xy.x = (sint16)right;
    arrow->p[2].xy.y = (sint16)436;
    ordering = graphics_game_ordering_entry(owner_header, 3);
    AddPrim(ordering, arrow);
    return *ordering;
}

static uint32 force_draw_key_hud(void)
{
    uint32 buffer;
    SPRT *packet;
    DR_TPAGE *command;
    ACTOR_RESOURCE_INPUT ordering;
    sint32 count;
    FUNCTION_MARKER(0x800B4440, "SLUS_004.02-BNS-logical-02");
    buffer = frame_clock.draw_bank;
    packet = force_hud_packets.keys[buffer];
    if (frame_clock.catch_up_frame)
        return 0x800B6A8C;
    command = &force_hud_packets.key_mode[buffer];
    count = (force_run.key_count);
    if (count > 0)
    {
        ordering = work_memory.ui_ordering;
        AddPrim(graphics_ordering_tag(ordering, 28), packet);
        ++packet;
        count = (force_run.key_count);
    }
    if (count >= 2)
    {
        ordering = work_memory.ui_ordering;
        AddPrim(graphics_ordering_tag(ordering, 28), packet);
        ++packet;
    }
    count = (force_run.key_count);
    if (count >= 3)
    {
        ordering = work_memory.ui_ordering;
        AddPrim(graphics_ordering_tag(ordering, 28), packet);
    }
    ordering = work_memory.ui_ordering;
    AddPrim(graphics_ordering_tag(ordering, 28), command);
    return *graphics_ordering_tag(ordering, 28);
}

static uint32 force_init_pickups(void)
{
    uint32 pickup;
    uint32 bank;
    POLY_FT4 *packet;

    FUNCTION_MARKER(0x800B3CB4, "SLUS_004.02-BNS-logical-02");
    if (!gpu_register_packet_range(force_pickup_packets, (uint32)sizeof(force_pickup_packets)))
        abort();
    for (pickup = 0; pickup < 2; ++pickup)
    {
        for (bank = 0; bank < 2; ++bank)
        {
            packet = &force_pickup_packets[pickup][0][bank];
            setPolyFT4(packet);
            packet->p[0].attr = (uint16)0x7801;
            packet->p[1].attr = (uint16)8;
            packet->rgbc.r = (uint8)128;
            packet->rgbc.g = (uint8)128;
            packet->rgbc.b = (uint8)128;
            packet->p[0].uv.u = (uint8)0;
            packet->p[0].uv.v = (uint8)64;
            packet->p[1].uv.u = (uint8)63;
            packet->p[1].uv.v = (uint8)64;
            packet->p[2].uv.u = (uint8)0;
            packet->p[2].uv.v = (uint8)191;
            packet->p[3].uv.u = (uint8)63;
            packet->p[3].uv.v = (uint8)191;
            setSemiTrans(packet, 0);
            setShadeTex(packet, 0);
            packet = &force_pickup_packets[pickup][1][bank];
            setPolyFT4(packet);
            packet->rgbc.r = (uint8)32;
            packet->rgbc.g = (uint8)32;
            packet->rgbc.b = (uint8)32;
            packet->p[1].attr = (uint16)8;
            packet->p[0].attr = (uint16)0x7800;
            packet->p[0].uv.u = (uint8)0;
            packet->p[0].uv.v = (uint8)0;
            packet->p[1].uv.u = (uint8)63;
            packet->p[1].uv.v = (uint8)0;
            packet->p[2].uv.u = (uint8)0;
            packet->p[2].uv.v = (uint8)63;
            packet->p[3].uv.u = (uint8)63;
            packet->p[3].uv.v = (uint8)63;
            setSemiTrans(packet, 1);
            setShadeTex(packet, 0);
        }
        force_pickups[pickup].state = (0);
        force_pickups[pickup].x = (0);
        force_pickups[pickup].y = (1056);
        force_pickups[pickup].z = (0);
        force_pickups[pickup].popup_deadline = (0);
    }
    return 0;
}

static uint32 force_spawn_pickup(uint32 first, uint32 second)
{
    uint32 idx;
    FORCE_PICKUP *slot = force_pickups;
    FUNCTION_MARKER(0x800B3E44, "SLUS_004.02-BNS-logical-02");
    for (idx = 0; idx < 2; ++idx)
    {
        if (!slot->state)
        {
            slot->x = (sint32)first;
            slot->z = (sint32)second;
            slot->state = (1);
            for (uint32 layer = 0; layer < 2; ++layer)
                hd_restart_special_quad(HD_SPECIAL_RIBBONS + HD_SPECIAL_FLOORS + (uint32)(slot - force_pickups) * 2 + layer);
            return 0;
        }
        ++slot;
    }
    return 0;
}

FORCE_ENEMY *force_get_enemy(uint32 side)
{
    FUNCTION_MARKER(0x800B29AC, "SLUS_004.02-BNS-logical-02");
    return &force_enemies[side & 1];
}

static FORCE_ENEMY *force_find_idle_enemy(void)
{
    uint32 idx;
    FORCE_ENEMY *rec = force_enemies;
    FUNCTION_MARKER(0x800B29CC, "SLUS_004.02-BNS-logical-02");
    for (idx = 0; idx < 2; ++idx)
    {
        if ((sint16)rec->phase == 1)
            return rec;
        ++rec;
    }
    return 0;
}

static uint32 force_disable_enemy(FORCE_ENEMY *rec)
{
    const ACTOR_IDENTITY *actor;
    FUNCTION_MARKER(0x800B2A4C, "SLUS_004.02-BNS-logical-02");
    actor = rec->actor;
    actor_health[((uint32)(actor - actor_identity))].cur = (0);
    actor_combat[((uint32)(actor - actor_identity))].active = (uint8)0;
    actor_combat[((uint32)(actor - actor_identity))].col_disabled = (uint8)1;
    rec->phase = (uint16)1;
    return 1;
}

uint32 force_draw_health(const ACTOR_IDENTITY *primary, const FORCE_ENEMY *second_rec, const FORCE_ENEMY *third_rec)
{
    uint32 packet;
    uint32 *ordering;
    uint32 idx;
    FUNCTION_MARKER(0x800B2C34, "SLUS_004.02-BNS-logical-02");
    const ACTOR_HEALTH_STATE *health_state;
    packet = work_memory.packet_cursor;
    ordering = graphics_ui_ordering_entry(0);
    for (idx = 0; idx < 3; ++idx)
    {
        FORCE_HEALTH_GAUGE *row = &force_presentation.gauges[idx];
        const ACTOR_IDENTITY *actor;
        uint32 width;
        uint32 target;
        uint32 disp;
        uint32 trailing;
        sint32 old_disp = (sint16)row->disp, old_trailing = (sint16)row->trailing;
        uint32 health;
        uint32 cached;
        uint32 maximum;
        uint32 limit;
        uint32 segs[3];
        uint32 x;
        uint32 y;
        uint32 right;
        uint32 top;
        uint32 bottom;
        uint32 cursor;
        uint32 part;
        if (idx == 0)
        {
            actor = primary;
            width = 156;
        }
        else
        {
            const FORCE_ENEMY *rec = idx == 1 ? second_rec : third_rec;
            uint32 type = (sint16)rec->enemy_kind;
            actor = rec->actor;
            width = force_enemy_gauge_width(type);
        }
        if (idx > 0)
        {
            if (actor_combat[((uint32)(actor - actor_identity))].col_disabled)
                continue;
            if (!round_state.phase)
                continue;
        }
        target = ((sint16)row->target);
        disp = ((sint16)row->disp);
        trailing = ((sint16)row->trailing);
        health_state = &actor_health[((uint32)(actor - actor_identity))];
        health = health_state->cur;
        cached = row->cached_health;
        maximum = health_state->max;
        limit = width - 4;
        if (cached != health)
        {
            uint32 step;
            uint32 numerator;
            if (!limit)
                step = (sint32)maximum < 0 ? 1 : 0xFFFFFFFF;
            else
                step = ((sint64)(sint32)maximum / (sint32)limit);
            row->cached_health = (health);
            numerator = health - 1 + step;
            if (!step)
                target = (sint32)numerator < 0 ? 1 : 0xFFFFFFFF;
            else
                target = ((sint64)(sint32)numerator / (sint32)step);
        }
        if ((sint32)limit < (sint32)target)
            target = limit;
        if ((sint32)disp < (sint32)trailing)
        {
            uint32 decay = ((sint32)(trailing - disp + 15) >> 4);
            trailing -= decay;
        }
        else
        {
            trailing = disp;
        }
        if ((sint32)disp < (sint32)target)
        {
            disp += 3;
            if ((sint32)target < (sint32)disp)
                disp = target;
        }
        else
        {
            disp = target;
        }
        if ((sint32)trailing < (sint32)disp)
            trailing = disp;
        row->target = (uint16)target;
        row->disp = (uint16)disp;
        row->trailing = (uint16)trailing;
        segs[0] = disp;
        segs[1] = trailing - disp;
        segs[2] = limit - trailing;
        x = row->x;
        if (idx > 0)
            x -= width - 156;
        right = x + width - 6;
        y = row->y << 16;
        packet = graphics_append_native_four_word_packet(ordering, packet, 0x65000000, (x & 0xFFFF) | y, 0x180006, 0x7EDEA8E0);
        packet = graphics_append_native_four_word_packet(ordering, packet, 0x65000000, (right & 0xFFFF) | y, 0x180006, 0x7EDEA8EA);
        x = row->x;
        y = row->y;
        cursor = x - (width - 156) + limit + 2;
        top = y << 16;
        bottom = (y + 24) << 16;
        HUD_NATIVE_BAR before = {
            (float)cursor, (float)y, {0, (float)old_disp, (float)old_trailing, (float)limit},
              row->dir == 1
        };
        HUD_NATIVE_BAR current = {
            (float)cursor, (float)y, {0, (float)(sint32)disp, (float)(sint32)trailing, (float)limit},
              row->dir == 1
        };
        for (part = 0; part < 3; ++part)
        {
            uint32 len = segs[part];
            uint32 start;
            uint32 end;
            uint32 pal;
            if (!len)
            {
                hud_capture_native_segment(2, idx, part, NULL, ordering, &before, &current, 0x2D000000, (uint16)(part == 0 ? 0x7EDC : part == 1 ? 0x7EDD : 0x7EDE));
                continue;
            }
            start = cursor - len;
            if (row->dir == 1)
            {
                start = cursor;
                cursor = start + len;
            }
            else
            {
                cursor = start;
                len = segs[part];
            }
            if (!len)
                continue;
            pal = part == 0 ? 0x7EDC : (part == 1 ? 0x7EDD : 0x7EDE);
            end = start + len;
            packet = graphics_append_native_textured_quad(ordering, packet, 0x2D000000, (start & 0xFFFF) | top, (end & 0xFFFF) | top, (start & 0xFFFF) | bottom, (end & 0xFFFF) | bottom, (pal << 16) | 0xA8E8, 0xDA8E9, 0xC0E9C0E8);
            hud_capture_native_segment(2, idx, part, ui_packet_read(packet - sizeof(POLY_FT4), sizeof(POLY_FT4)), ordering, &before, &current, 0x2D000000, (uint16)pal);
        }
    }
    work_memory.packet_cursor = packet;
    return 0x800B0000;
}

static void force_set_actor_pos(const ACTOR_IDENTITY *actor, uint32 x, uint32 z)
{
    FUNCTION_MARKER(0x800B2A6C, "SLUS_004.02-BNS-logical-02");
    ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(actor - actor_identity)];
    actor_pose_root[(uint32)(actor - actor_identity)].word[5] = (x);
    transform_actor->pos[0] = (x);
    actor_pose_root[(uint32)(actor - actor_identity)].word[7] = (z);
    transform_actor->pos[2] = (z);
}

void force_prepare_boss(void)
{
    const ACTOR_IDENTITY *primary;
    FORCE_ENEMY *slot;
    const FORCE_BOSS_SELECTION *choice;
    uint32 actor_slot;
    uint32 prev_x;
    uint32 prev_z;
    uint32 idx;
    uint32 column;
    const ACTOR_CHARACTER_RECORD *rec;
    uint32 character;
    uint32 costume;
    uint32 selection;
    uint32 cur;
    uint32 val;
    uint32 stage;
    uint32 primary_model;
    uint32 actor_model;
    uint32 identity;
    ACTOR_MODEL_RESOURCE_SOURCE model;
    ACTOR_AUX_RESOURCE_SOURCE packets;
    FUNCTION_MARKER(0x800B2658, "SLUS_004.02-BNS-logical-02");
    ACTOR_HEALTH_STATE *health_state;
    primary = force_primary_actor();
    slot = force_get_enemy(0);
    idx = (sint16)primary->variant_key;
    column = force_script.stage_idx;
    actor_slot = (uint32)(slot->actor - actor_identity);
    prev_x = actor_transform[((uint32)(primary - actor_identity))].pos[0];
    prev_z = actor_transform[((uint32)(primary - actor_identity))].pos[2];
    choice = &force_boss_rosters[idx][column & 3];
    costume = choice->costume;
    selection = primary->variant_key;
    character = choice->character;
    if (costume == 0xFFFFFFFF)
    {
        cur = (sint16)primary->character;
        selection &= 3;
        costume = cur == character ? selection == 0 : selection != 0;
    }
    actor_set_character(&actor_identity[actor_slot], character, costume);
    val = actor_normalize_motion_character(((sint16)actor_identity[actor_slot].motion_character));
    actor_identity[actor_slot].motion_character = (uint16)val;
    force_set_portrait(1, character, costume);
    column = force_script.stage_idx;
    match_control.session.variant.force.sel[column & 3] = (uint8)((character << 2) + costume);
    particles_init(primary, &actor_identity[actor_slot]);
    if ((sint16)actor_identity[actor_slot].character == 15)
        actor_choose_random_motion_character(&actor_identity[actor_slot]);
    stage = stage_selection.stage;
    primary_model = (sint16)primary->model;
    actor_model = (sint16)actor_identity[actor_slot].model;
    resource_cache_set_requested(stage, primary_model, actor_model);
    actor_motion_prepare(0);
    actor_motion_load_pending();
    actor_motion_bind_characters();
    camera_init_stage_shear(stage_selection.stage);
    work_memory_bind_actor_models();
    sound_prepare_actor_banks();
    identity = ((uint32)(primary - actor_identity));
    actor_load_resources(&actor_identity[actor_slot], &model, &packets);
    actor_setup_noop();
    actor_render_init(&actor_identity[actor_slot], model.recs, packets.resource);
    model = actor_render_get_model_src(identity);
    packets = actor_render_get_auxiliary_src(identity);
    actor_render_init(primary, model.recs, packets.resource);
    resource_cache_changed(1, 1);
    resource_cache_changed(2, 1);
    rec = actor_get_character_rec(character, costume);
    val = rec->music;
    stage_selection.music = (uint16)val;
    music_play(stage_selection.music, 0);
    slot->enemy_kind = (uint16)4;
    slot->phase = (uint16)1;
    slot->reset_word = (uint16)0;
    actor_motion_begin_pose(&actor_identity[actor_slot], 3);
    force_set_actor_pos(&actor_identity[actor_slot], (uint32)camera_state.transform.data.pos.x + 0x1000, 0);
    actor_combat[actor_slot].active = (uint8)1;
    column = force_script.stage_idx;
    idx = (sint16)slot->enemy_kind;
    val = force_stage_enemy_health(column, idx);
    actor_combat[actor_slot].col_disabled = (uint8)0;
    actor_transform[actor_slot].pos[1] = (0);
    actor_motion.control[actor_slot].velocity_active = (uint16)0;
    actor_motion.control[actor_slot].pos_change_kind = (uint8)0;
    health_state = &actor_health[actor_slot];
    health_state->max = (val);
    health_state->cur = (val);
    actor_contact_init_hit_radii(&actor_identity[actor_slot]);
    force_set_actor_pos(primary, prev_x, prev_z);
}

void force_load_commands(const uint8 *data, uint32 size)
{
    uint32 idx;
    if (size != 128 * 20)
        abort();
    for (idx = 0; idx < 128; ++idx)
    {
        const uint8 *entry = data + idx * 20;
        FORCE_COMMAND *command = &force_commands[idx];
        command->pos = (sint32)((uint32)entry[0] | ((uint32)entry[1] << 8) | ((uint32)entry[2] << 16) | ((uint32)entry[3] << 24));
        command->kind = (sint16)((uint16)entry[4] | ((uint16)entry[5] << 8));
        command->x = (sint16)((uint16)entry[6] | ((uint16)entry[7] << 8));
        command->z = (sint16)((uint16)entry[10] | ((uint16)entry[11] << 8));
        command->argument = (sint16)((uint16)entry[14] | ((uint16)entry[15] << 8));
        command->parameter = (sint16)((uint16)entry[16] | ((uint16)entry[17] << 8));
    }
}

uint32 force_init_stage(void)
{
    uint32 idx;
    FORCE_ENEMY *rec;
    const ACTOR_IDENTITY *actor;
    uint32 resource;
    uint32 setting;

    FUNCTION_MARKER(0x800B1108, "SLUS_004.02-BNS-logical-02");
    force_bind_actor_roles();
    for (idx = 0; idx < 2; ++idx)
    {
        rec = &force_enemies[idx];
        rec->phase = (uint16)0;
        rec->reset_word = (uint16)0;
        rec->phase_deadline = 0;
        actor = force_opponent_actor(idx);
        rec->actor = actor;
        rec->popup_active = 0;
        rec->enemy_kind = (uint16)0;
        rec->model = (uint16)idx;
        actor_combat[((uint32)(actor - actor_identity))].active = (uint8)0;
        actor_health[((uint32)(actor - actor_identity))].cur = (0);
        actor_combat[((uint32)(actor - actor_identity))].col_disabled = (uint8)1;
    }
    force_script.simulation_ticks = (0);
    force_script.phase = (0);
    force_camera_set_mode(0);
    force_script.end_active = (0);
    resource = work_memory.mode_state.address;
    setting = match_control.session.progress.data.battle_idx;
    force_script.stage_idx = (setting);
    force_script.cursor = force_commands;
    force_script.key_reward = (0);
    force_script.bonus_stage_unlocked = (0);
    round_state.result_skip_gate = (0);
    force_script.defeated_count = (0);
    force_script.wait_count = (0);
    force_script.spawn_pending = (0);
    force_script.spawn_limit = (0);
    force_script.spawn_cursor = NULL;
    force_script.result_start_time = (0);
    force_script.result_elapsed_time = (0);
    force_script.result_remaining_time = (0);
    force_script.actor_swap_ticks = (0);
    force_init_stage_hud();
    force_init_pickups();
    force_init_key_hud();
    force_init_court();
    setting = match_control.session.progress.data.battle_idx;
    force_script.boss_stage = (0);
    if (setting >= 4)
    {
        force_script.boss_stage = (1);
        force_script.phase = (8);
        round_state.time_left = (3600);
        return 0;
    }
    return work_memory.mode_state.address;
}

static uint32 force_update_pickups(void)
{
    WORK_ORDERING_TABLE *owner_header;
    const ACTOR_IDENTITY *actor;
    uint32 idx;
    FUNCTION_MARKER(0x800B3E90, "SLUS_004.02-BNS-logical-02");
    ACTOR_HEALTH_STATE *health_state;
    actor = force_primary_actor();
    health_state = &actor_health[((uint32)(actor - actor_identity))];
    for (idx = 0; idx < 2; ++idx)
    {
        FORCE_PICKUP *slot = &force_pickups[idx];
        uint32 buffer = frame_clock.draw_bank;
        POLY_FT4 *first_packet = &force_pickup_packets[idx][0][buffer];
        POLY_FT4 *second_packet = &force_pickup_packets[idx][1][buffer];
        uint32 state = slot->state;
        if (state == 1)
        {
            uint32 now = (camera_state.transform.data.pos.x);
            uint32 pos = slot->x;
            uint32 actor_x;
            uint32 actor_z;
            uint32 item_x;
            uint32 item_z;
            uint32 distance_x;
            uint32 distance_z;
            uint32 health;
            if ((sint32)pos < (sint32)(now - 5000))
            {
                slot->state = (0);
                continue;
            }
            if (!frame_clock.catch_up_frame)
            {
                SVECTOR origin = {0};
                uint32 scr;
                uint32 x = slot->x;
                uint32 y = slot->y;
                uint32 z = slot->z;
                uint32 depth;
                uint32 bucket;
                uint32 width;
                uint32 height;
                uint32 left;
                uint32 right;
                uint32 top;
                uint32 bottom;
                uint32 *ordering;
                camera_apply_gte_origin(x, y, z);
                depth = geometry_project_point_quarter_depth(&origin, &scr);
                bucket = (((depth & 0x3FFF) >> 3) - 1) << 2;
                if (!depth)
                    depth = 1;
                width = ((sint64)89600 / (sint32)depth);
                height = ((sint64)179200 / (sint32)depth);
                left = (scr & 0xFFFF) - (uint32)((sint32)width / 2);
                bottom = (uint32)((sint32)scr >> 16) - height;
                top = bottom - height;
                owner_header = work_memory.ordering_table;
                right = left + width;
                first_packet->p[0].xy.x = (sint16)left;
                first_packet->p[0].xy.y = (sint16)top;
                first_packet->p[1].xy.x = (sint16)right;
                first_packet->p[1].xy.y = (sint16)top;
                first_packet->p[2].xy.x = (sint16)left;
                first_packet->p[2].xy.y = (sint16)bottom;
                first_packet->p[3].xy.x = (sint16)right;
                first_packet->p[3].xy.y = (sint16)bottom;
                XASSERT(bucket < WORK_ORDERING_TAG_BYTES);
                if (bucket < WORK_ORDERING_TAG_BYTES)
                {
                    ordering = graphics_game_ordering_entry(owner_header, bucket >> 2);
                    AddPrim(ordering, first_packet);
                    HD_SPECIAL_QUAD native = {
                        .relative = {(float)(sint32)x, (float)(sint32)y, (float)(sint32)z},
                          .packet = first_packet, .mode = 2, .overlay = 1, .command = first_packet->rgbc.code, .page = first_packet->p[1].attr, .clut = first_packet->p[0].attr
                    };

                    hd_camera_transform(&native.camera, 0);
                    IdentityMatrixf(&native.model);
                    for (uint32 corner = 0; corner < 4; ++corner)
                    {
                        native.geometry[corner] = (SVECTOR){(corner & 1) ? 1 : -1, (corner & 2) ? 1 : -1, 0, 0};
                        native.colors[corner] = first_packet->rgbc.rgbc;
                        native.uv[corner] = first_packet->p[corner].uv.uv;
                    }
                    hd_capture_special_quad(HD_SPECIAL_RIBBONS + HD_SPECIAL_FLOORS + idx * 2 + 0, &native, NULL, buffer);
                }
                owner_header = work_memory.ordering_table;
                top = bottom - width;
                second_packet->p[0].xy.x = (sint16)left;
                second_packet->p[0].xy.y = (sint16)top;
                second_packet->p[1].xy.x = (sint16)right;
                second_packet->p[1].xy.y = (sint16)top;
                second_packet->p[2].xy.x = (sint16)left;
                second_packet->p[2].xy.y = (sint16)bottom;
                second_packet->p[3].xy.x = (sint16)right;
                second_packet->p[3].xy.y = (sint16)bottom;
                XASSERT(bucket + 4 < WORK_ORDERING_TAG_BYTES);
                if (bucket + 4 < WORK_ORDERING_TAG_BYTES)
                {
                    ordering = graphics_game_ordering_entry(owner_header, (bucket + 4) >> 2);
                    AddPrim(ordering, second_packet);
                    HD_SPECIAL_QUAD native = {
                        .relative = {(float)(sint32)x, (float)(sint32)y, (float)(sint32)z},
                          .packet = second_packet, .mode = 2, .overlay = 1, .command = second_packet->rgbc.code, .page = second_packet->p[1].attr, .clut = second_packet->p[0].attr
                    };

                    hd_camera_transform(&native.camera, 0);
                    IdentityMatrixf(&native.model);
                    for (uint32 corner = 0; corner < 4; ++corner)
                    {
                        native.geometry[corner] = (SVECTOR){(corner & 1) ? 1 : -1, (corner & 2) ? 0 : 2, 1, 0};
                        native.colors[corner] = second_packet->rgbc.rgbc;
                        native.uv[corner] = second_packet->p[corner].uv.uv;
                    }
                    hd_capture_special_quad(HD_SPECIAL_RIBBONS + HD_SPECIAL_FLOORS + idx * 2 + 1, &native, NULL, buffer);
                }
            }
            actor_x = actor_pose_root[((uint32)(actor - actor_identity))].word[5];
            item_x = slot->x;
            distance_x = actor_x - item_x;
            if ((sint32)distance_x < 0)
                distance_x = item_x - actor_x;
            actor_z = actor_pose_root[((uint32)(actor - actor_identity))].word[7];
            item_z = slot->z;
            distance_z = actor_z - item_z;
            if ((sint32)distance_z < 0)
                distance_z = item_z - actor_z;
            if ((sint32)distance_x >= 501 || (sint32)distance_z >= 501)
                continue;
            health = health_state->cur;
            if ((sint32)health <= 0)
                continue;
            if (actor_combat[((uint32)(actor - actor_identity))].airborne)
                continue;
            health_state->cur = (health + 0x320000);
            sound_play_effect(0, 0x4E6A, 0);
            {
                uint32 x = actor_pose_hierarchy[((uint32)(actor - actor_identity))].node[2].world.word[5];
                uint32 y = actor_pose_hierarchy[((uint32)(actor - actor_identity))].node[2].world.word[6];
                uint32 z = actor_pose_hierarchy[((uint32)(actor - actor_identity))].node[2].world.word[7];
                SVECTOR origin = {0};
                uint32 scr;
                uint32 timer;
                uint32 scr_x;
                uint32 scr_y;
                uint32 val;
                camera_apply_gte_origin(x, y - 300, z);
                geometry_project_point_quarter_depth(&origin, &scr);
                scr_x = scr & 0xFFFF;
                scr_y = ((sint32)scr >> 16);
                timer = force_script.simulation_ticks;
                slot->state = (2);
                slot->popup_x = (uint16)scr_x;
                slot->popup_y_q4 = (uint16)scr_y;
                slot->popup_deadline = (timer + 60);
                val = (sint16)slot->popup_y_q4;
                slot->popup_x = (uint16)(scr_x - 36);
                slot->popup_y_q4 = (uint16)(val << 4);
                force_popup_store(&force_pickup_popups[idx], x, y - 300, z, 36, slot->popup_y_q4);
                actor_render_mark_hit_flash(actor);
            }
        }
        else if (state == 2)
        {
            uint32 color = (force_script.simulation_ticks & 2) ? 2 : 5;
            uint32 y;
            uint32 x;
            uint32 end;
            uint32 now;
            if (!round_state.pause.sim_owner)
            {
                y = slot->popup_y_q4;
                slot->popup_y_q4 = (uint16)(y - 8);
            }
            y = slot->popup_y_q4;
            x = (sint16)slot->popup_x;
            force_popup_begin(&force_pickup_popups[idx], (sint16)x, (uint16)y);
            text_render_native(force_caption_life_format, (uint32)0, color, x, (uint32)((sint32)(y << 16) >> 20));
            hd_ui_text_offset(0.0f, 0.0f, 0.0f);
            end = slot->popup_deadline;
            now = force_script.simulation_ticks;
            if (now == end - 15)
            {
                sound_play_effect(0, 0x87C0, 0);
                now = force_script.simulation_ticks;
            }
            end = slot->popup_deadline;
            if ((sint32)end < (sint32)now)
                slot->state = (0);
        }
    }
    return 0;
}

uint32 force_update(void)
{
    const ACTOR_IDENTITY *primary;
    uint32 elapsed;
    uint32 result;
    uint32 val;
    uint32 other;
    uint32 stage;
    uint32 phase;
    FORCE_ENEMY *rec;
    const FORCE_COMMAND *script;
    const FORCE_SPAWN_ENTRY *spawn;
    uint32 actor_slot;
    uint32 character;
    uint32 costume;
    ACTOR_MODEL_RESOURCE_SOURCE model;
    ACTOR_AUX_RESOURCE_SOURCE packets;
    uint32 stop;
    uint32 idx;
    uint32 timer;
    uint32 x;
    uint32 y;
    uint32 z;
    uint32 proj;
    uint32 spent;
    uint32 remaining;
    uint32 minutes;
    uint32 seconds;
    uint32 hundredths;
    uint32 spent_hundredths;
    uint32 color;
    uint32 scr_y;
    FUNCTION_MARKER(0x800B1294, "SLUS_004.02-BNS-logical-02");
    ACTOR_HEALTH_STATE *health_state;
    primary = force_primary_actor();
    val = (camera_state.transform.data.pos.x);
    other = force_camera.ox;
    phase = round_state.pause.sim_owner;
    result = 0;
    elapsed = val - other;
    if (!phase)
        force_script.simulation_ticks = (force_script.simulation_ticks + 1);
    if (!frame_clock.catch_up_frame)
        force_script.actor_swap_ticks = (force_script.actor_swap_ticks + 1);
    phase = force_script.phase;
    switch (phase)
    {
        case 0:
            if (round_state.phase != 1)
                break;
            script = force_script.cursor;
            if ((sint32)elapsed < script->pos)
                break;
            stop = 0;
            for (;;)
            {
                if (stop)
                    break;
                script = force_script.cursor;
                switch (script->kind)
                {
                    case 0:
                        script = force_script.cursor;
                        val = script->argument;
                        force_camera_set_mode(val);
                        break;
                    case 1:
                        rec = force_find_idle_enemy();
                        if (rec)
                        {
                            script = force_script.cursor;
                            val = (sint16)rec->model;
                            other = script->argument;
                            actor_slot = (uint32)(rec->actor - actor_identity);
                            health_state = &actor_health[actor_slot];
                            health_state = &actor_health[actor_slot];
                            if (val == other)
                            {
                                rec->phase = (uint16)4;
                            }
                            else
                            {
                                rec->phase = (uint16)2;
                                rec->requested_model = (((uint16)script->argument));
                            }
                            script = force_script.cursor;
                            val = ((sint32)script->parameter % 5);
                            rec->enemy_kind = (uint16)val;
                            val = script->x;
                            other = (camera_state.transform.data.pos.x);
                            z = script->z;
                            force_set_actor_pos(&actor_identity[actor_slot], other + val, z);
                        }
                        break;
                    case 2:
                        val = force_script.spawn_pending;
                        script = force_script.cursor;
                        force_script.spawn_pending = (val + 1);
                        val = ((uint16)script->parameter);
                        other = ((uint16)script->argument);
                        force_script.spawn_limit = (val);
                        if (other < 49)
                            force_script.spawn_cursor = &force_spawn_entries[other];
                        break;
                    case 3:
                        stop = 1;
                        script = force_script.cursor;
                        force_script.defeated_count = (0);
                        force_script.phase = (stop);
                        val = script->argument;
                        force_script.wait_count = (val);
                        break;
                    case 4:
                        script = force_script.cursor;
                        val = (camera_state.transform.data.pos.x);
                        other = script->x;
                        z = script->z;
                        force_spawn_pickup(val + other, z);
                        break;
                    case 6:
                        rec = force_enemies;
                        for (idx = 0; idx < 2; ++idx, ++rec)
                            force_disable_enemy(rec);
                        music_volume_fade(0, 30);
                        stop = 1;
                        match_control.session.options.data.pause_enabled = (uint8)0;
                        force_script.spawn_pending = (0);
                        force_script.phase = (3);
                        val = force_script.simulation_ticks + 60;
                        force_script.phase_timer = (val);
                        break;
                    default:
                        break;
                }
                script = force_script.cursor;
                val = (script[1].pos);
                force_script.cursor = script + 1;
                if ((sint32)elapsed < (sint32)val)
                    break;
            }
            break;
        case 1:
            val = force_script.wait_count;
            if ((sint32)val < 0)
            {
                if ((sint16)force_enemies[0].phase == 1 && (sint16)force_enemies[1].phase == 1)
                    force_script.phase = (0);
            }
            else if ((sint32)force_script.defeated_count >= (sint32)val)
            {
                force_script.phase = (0);
            }
            break;
        case 3:
            val = force_script.simulation_ticks;
            other = force_script.phase_timer;
            if ((sint32)other < (sint32)val && !round_state.pause.sim_owner)
            {
                force_script.phase_timer = (val + 2);
                force_script.phase = (4);
            }
            break;
        case 4:
            text_render_native(force_loading_format, (uint32)0, (uint32)6, (uint32)242, (uint32)422);
            val = force_script.simulation_ticks;
            other = force_script.phase_timer;
            if ((sint32)other < (sint32)val && !round_state.pause.sim_owner)
            {
                result = 1;
                force_script.phase = (5);
            }
            break;
        case 5:
            force_script.end_active = (1);
            match_control.session.options.data.pause_enabled = (uint8)1;
            force_script.phase = (6);
            val = round_state.time_left;
            force_script.result_start_time = (val);
            break;
        case 6:
            actor_slot = (uint32)(force_opponent_actor(0) - actor_identity);
            health_state = &actor_health[actor_slot];
            val = force_script.result_start_time;
            other = round_state.time_left;
            spent = val - other;
            stage = force_script.stage_idx;
            remaining = force_stage_boss_time_limit(stage) - spent;
            force_script.result_elapsed_time = (spent);
            force_script.result_remaining_time = (remaining);
            if ((sint32)spent < 0)
                force_script.result_elapsed_time = (0);
            if ((sint32)remaining < 0)
                force_script.result_remaining_time = (0);
            if ((sint32)force_script.result_remaining_time > 0 && (sint32)health_state->cur > 0)
            {
                SVECTOR origin = {0, 0, 0, 0};
                x = actor_pose_hierarchy[actor_slot].node[2].world.word[5];
                y = actor_pose_hierarchy[actor_slot].node[2].world.word[6] - 500;
                z = actor_pose_hierarchy[actor_slot].node[2].world.word[7];
                camera_apply_gte_origin(x, y, z);
                geometry_project_point_quarter_depth(&origin, &proj);
                val = force_script.result_remaining_time;
                seconds = (((sint32)val / 60) % 60);
                other = val * 100;
                hundredths = (((sint32)other / 60) % 100);
                HD_UI_ANCHOR anchor;

                hd_ui_anchor_project(&anchor, &camera_state.matrix.data, &(VECTOR){(sint32)x, (sint32)y, (sint32)z});
                hd_ui_text_offset(anchor.x - (sint16)proj, anchor.y - (sint16)(proj >> 16), 0.0f);
                text_render_native(force_timer_format, (uint32)0, (uint32)5, (proj & 0xFFFF) - 22, (uint32)((sint32)proj >> 16), seconds, hundredths);
                hd_ui_text_offset(0.0f, 0.0f, 0.0f);
            }
            if (round_state.phase == 8)
            {
                val = actor_health[0].cur;
                val = (uint32)((sint32)val / 65536) * 100;
                force_script.health_bonus = (val);
                if (force_script.stage_idx == 3)
                {
                    if (((sint32)force_run.key_count) < 3 && !force_is_reward_character_unlocked())
                    {
                        force_script.key_reward = (1);
                        force_inc_completion_count();
                        val = force_run.key_count;
                        if (val == 1)
                            match_control.session.variant.result.totals.byte[0] = (uint8)(match_control.session.variant.result.totals.byte[0] | 3);
                        else if ((sint32)val < 2)
                        {
                            if (!val)
                                match_control.session.variant.result.totals.byte[0] = (uint8)(match_control.session.variant.result.totals.byte[0] | 1);
                        }
                        else if (val == 2)
                        {
                            match_control.session.variant.result.totals.byte[0] = (uint8)(match_control.session.variant.result.totals.byte[0] | 7);
                        }
                    }
                    else if (force_run.key_count == 3 && !force_is_reward_character_unlocked())
                    {
                        force_script.bonus_stage_unlocked = (1);
                    }
                }
                force_script.phase_timer = (0);
                force_script.phase = (7);
            }
            break;
        case 7:
            val = force_script.phase_timer + 1;
            force_script.phase_timer = (val);
            scr_y = 180;
            if ((sint32)val >= 30)
            {
                if (val == 30)
                {
                    stage = force_script.stage_idx;
                    val = force_run.score;
                    other = force_stage_clear_bonus(stage);
                    force_run.score = (val + other);
                    force_play_menu_sound(0);
                }
                stage = force_script.stage_idx;
                val = force_stage_clear_bonus(stage);
                text_render_native(force_stage_bonus_format, (uint32)1, (uint32)4, (uint32)47, scr_y, val);
            }
            val = force_script.phase_timer;
            scr_y += 52;
            if ((sint32)val >= 60)
            {
                if (val == 60)
                {
                    val = force_run.score;
                    other = force_script.health_bonus;
                    force_run.score = (val + other);
                    force_play_menu_sound(0);
                }
                val = force_script.health_bonus;
                text_render_native(force_clear_bonus_format, (uint32)1, (uint32)1, (uint32)47, scr_y, val);
            }
            val = force_script.phase_timer;
            scr_y += 52;
            if ((sint32)val >= 90)
            {
                if (val == 90)
                    force_play_menu_sound(0);
                val = force_script.result_elapsed_time;
                minutes = ((sint32)val / 3600);
                seconds = (uint32)((sint32)val / 60) - minutes * 60;
                minutes = ((sint32)minutes % 60);
                other = val * 100;
                spent_hundredths = (((sint32)other / 60) % 100);
                text_render_native(force_clear_time_format, (uint32)1, (uint32)5, (uint32)47, scr_y, minutes, seconds, spent_hundredths);
            }
            val = force_script.phase_timer;
            scr_y += 52;
            if ((sint32)val >= 120)
            {
                stage = force_script.stage_idx;
                round_state.result_skip_gate = (1);
                if ((sint32)stage < 3 && (val = force_script.result_remaining_time) != 0)
                {
                    minutes = ((sint32)val / 3600);
                    seconds = (uint32)((sint32)val / 60) - minutes * 60;
                    minutes = ((sint32)minutes % 60);
                    other = val * 100;
                    hundredths = (((sint32)other / 60) % 100);
                    if ((sint32)(spent_hundredths + hundredths) < 100)
                        hundredths = 100 - spent_hundredths;
                    text_render_native(force_bonus_time_format, (uint32)1, (uint32)6, (uint32)47, scr_y, minutes, seconds, hundredths);
                    if (force_script.phase_timer == 120)
                    {
                        val = round_state.time_left;
                        other = force_script.result_remaining_time;
                        round_state.time_left = (val + other);
                        force_play_menu_sound(0);
                    }
                }
                else if (force_script.key_reward)
                {
                    color = (force_script.phase_timer & 2) ? 6 : 2;
                    text_render_native(force_key_award_format, (uint32)1, color, (uint32)86, scr_y);
                    if (force_script.phase_timer == 120)
                    {
                        force_run.key_count = (force_run.key_count + 1);
                        force_play_menu_sound(1);
                    }
                }
                else if (force_script.bonus_stage_unlocked)
                {
                    color = (force_script.phase_timer & 4) ? 6 : 2;
                    text_render_native(force_final_stage_format, (uint32)1, color, (uint32)34, scr_y);
                    if (force_script.phase_timer == 120)
                        force_play_menu_sound(1);
                }
            }
            break;
        case 8:
            rec = force_get_enemy(0);
            actor_slot = (uint32)(rec->actor - actor_identity);
            health_state = &actor_health[actor_slot];
            rec->enemy_kind = (uint16)4;
            rec->phase = (uint16)1;
            rec->reset_word = (uint16)0;
            actor_motion_begin_pose(&actor_identity[actor_slot], 3);
            actor_combat[actor_slot].active = (uint8)1;
            stage = force_script.stage_idx;
            val = (sint16)rec->enemy_kind;
            val = force_stage_enemy_health(stage, val);
            actor_combat[actor_slot].col_disabled = (uint8)0;
            actor_transform[actor_slot].pos[1] = (0);
            actor_motion.control[actor_slot].velocity_active = (uint16)0;
            actor_motion.control[actor_slot].pos_change_kind = (uint8)0;
            health_state->max = (val);
            health_state->cur = (val);
            force_set_portrait(1, 19, 0);
            force_camera_set_mode(2);
            force_script.end_active = (1);
            force_script.phase = (9);
            val = round_state.time_left;
            force_script.result_start_time = (val);
            break;
        case 9:
            val = force_script.result_start_time;
            other = round_state.time_left;
            val -= other;
            force_script.result_elapsed_time = (val);
            if ((sint32)val < 0)
                force_script.result_elapsed_time = (0);
            if (round_state.phase == 8)
            {
                force_script.phase_timer = (0);
                val = match_control.session.variant.result.totals.byte[0];
                force_script.phase = (10);
                match_control.session.variant.result.totals.byte[0] = (uint8)(val | 8);
            }
            break;
        case 10:
            val = force_script.phase_timer;
            force_script.phase_timer = (val + 1);
            if ((sint32)val >= 181)
                round_state.result_skip_gate = (1);
            break;
        default:
            break;
    }
    val = force_script.spawn_pending;
    if (val && val == 1)
    {
        if ((sint32)elapsed < (sint32)force_script.spawn_limit)
        {
            spawn = force_script.spawn_cursor;
            if (spawn->model != 99)
            {
                rec = force_find_idle_enemy();
                if (rec)
                {
                    spawn = force_script.spawn_cursor;
                    val = (sint16)rec->model;
                    other = spawn->model;
                    actor_slot = (uint32)(rec->actor - actor_identity);
                    health_state = &actor_health[actor_slot];
                    health_state = &actor_health[actor_slot];
                    if (val == other)
                    {
                        rec->phase = (uint16)4;
                    }
                    else
                    {
                        rec->phase = (uint16)2;
                        rec->requested_model = (spawn->model);
                    }
                    spawn = force_script.spawn_cursor;
                    val = ((sint32)spawn->enemy_kind % 5);
                    rec->enemy_kind = (uint16)val;
                    val = (camera_state.transform.data.pos.x);
                    force_set_actor_pos(&actor_identity[actor_slot], val + 5000, 0);
                    ++force_script.spawn_cursor;
                }
            }
        }
        else
        {
            force_script.spawn_pending = (0);
        }
    }
    for (idx = 0, rec = force_enemies; idx < 2; ++idx, ++rec)
    {
        phase = (sint16)rec->phase;
        actor_slot = (uint32)(rec->actor - actor_identity);
        health_state = &actor_health[actor_slot];
        switch (phase)
        {
            case 0:
                actor_combat[actor_slot].active = (uint8)0;
                health_state->cur = (0);
                actor_combat[actor_slot].col_disabled = (uint8)1;
                rec->phase = (uint16)1;
                break;
            case 2:
                actor_combat[actor_slot].active = (uint8)0;
                val = (uint16)force_script.actor_swap_ticks;
                rec->phase = (uint16)3;
                rec->phase_deadline = val + 2;
                break;
            case 3:
                val = rec->phase_deadline;
                other = force_script.actor_swap_ticks;
                if ((sint32)val < (sint32)other && !frame_clock.catch_up_frame)
                {
                    val = rec->requested_model;
                    stage = force_script.stage_idx;
                    rec->model = (uint16)val;
                    costume = force_enemy_costume(stage, ((sint32)(sint16)val));
                    ACTOR_IDENTITY *model_actor = &actor_identity[actor_slot];
                    model_actor->variant_key = (uint16)(costume + 84);
                    model_actor->model = (uint16)actor_model_for_variant(model_actor->variant_key);
                    character = actor_slot;
                    val = (uint32)(sint16)rec->model + 1;
                    work_memory_select_actor_model(character, val);
                    model = actor_render_get_model_src(character);
                    packets = actor_render_get_auxiliary_src(character);
                    actor_render_init(&actor_identity[actor_slot], model.recs, packets.resource);
                    force_set_portrait(character, 21, costume);
                    rec->phase = (uint16)4;
                }
                break;
            case 4:
                actor_combat[actor_slot].active = (uint8)1;
                stage = force_script.stage_idx;
                val = (sint16)rec->enemy_kind;
                val = force_stage_enemy_health(stage, val);
                actor_combat[actor_slot].col_disabled = (uint8)0;
                health_state->max = (val);
                health_state->cur = (val);
                rec->phase = (uint16)5;
                actor_motion_begin_pose(&actor_identity[actor_slot], 3);
                actor_transform[actor_slot].pos[1] = (0);
                actor_motion.control[actor_slot].velocity_active = (uint16)0;
                actor_motion.control[actor_slot].pos_change_kind = (uint8)0;
                break;
            case 5:
                if ((sint32)health_state->cur <= 0)
                {
                    val = (uint16)force_script.simulation_ticks;
                    rec->popup_active = 0;
                    rec->phase = (uint16)6;
                    rec->phase_deadline = val + 60;
                    val = actor_routing[actor_slot].reaction_peer;
                    other = ((uint32)(primary - actor_identity));
                    if (val == other || actor_combat[actor_slot].received_special_hit)
                    {
                        SVECTOR origin = {0, 0, 0, 0};
                        timer = round_state.time_left;
                        x = actor_pose_hierarchy[actor_slot].node[2].world.word[5];
                        z = actor_pose_hierarchy[actor_slot].node[2].world.word[7];
                        y = actor_pose_hierarchy[actor_slot].node[2].world.word[6] - 300;
                        val = (sint16)rec->enemy_kind;
                        other = force_enemy_defeat_time_bonus(val);
                        val = timer - (uint32)((sint32)timer % 60) + 59 + other * 60;
                        round_state.time_left = (val);
                        camera_apply_gte_origin(x, y, z);
                        geometry_project_point_quarter_depth(&origin, &proj);
                        val = (uint16)force_script.simulation_ticks;
                        rec->popup_x = (uint16)((proj & 0xFFFF) - 27);
                        rec->popup_y_q4 = (uint16)(((uint32)((sint32)proj >> 16)) << 4);
                        rec->popup_deadline = (uint16)(val + 60);
                        rec->popup_active = 1;
                        force_popup_store(&force_enemy_popups[rec - force_enemies], x, y, z, 27, rec->popup_y_q4);
                        match_control.session.variant.result.player[1].half[0] = (uint16)(match_control.session.variant.result.player[1].half[0] + 1);
                    }
                }
                break;
            case 6:
                val = (sint16)rec->popup_deadline;
                other = force_script.simulation_ticks;
                if (rec->popup_active && (sint32)other < (sint32)val)
                {
                    x = (sint16)rec->popup_x;
                    y = ((sint32)((uint32)rec->popup_y_q4 << 16) >> 20);
                    val = (sint16)rec->enemy_kind;
                    other = force_enemy_defeat_time_bonus(val);
                    force_popup_begin(&force_enemy_popups[rec - force_enemies], (sint16)x, rec->popup_y_q4);
                    text_render_native(force_time_gain_plus_format, (uint32)0, (uint32)5, x, y + 4);
                    text_render_native(force_time_gain_val_format, (uint32)1, y, other);
                    text_render_native(force_time_gain_seconds_format, (uint32)0, (uint32)6, y + 6);
                    hd_ui_text_offset(0.0f, 0.0f, 0.0f);
                    if (!round_state.pause.sim_owner)
                        rec->popup_y_q4 = (uint16)(rec->popup_y_q4 - 8);
                }
                val = rec->phase_deadline;
                other = force_script.simulation_ticks;
                if ((sint32)val < (sint32)other && !actor_combat[actor_slot].flagged)
                {
                    val = (uint16)force_script.simulation_ticks;
                    rec->phase = (uint16)7;
                    rec->phase_deadline = val + 40;
                    actor_combat[actor_slot].col_disabled = (uint8)1;
                }
                else if (actor_combat[actor_slot].contact_pending)
                {
                    val = actor_routing[actor_slot].reaction_peer;
                    other = ((uint32)(primary - actor_identity));
                    if (val == other)
                        rec->phase_deadline = (uint16)force_script.simulation_ticks + 60;
                }
                break;
            case 7:
                actor_combat[actor_slot].active = (uint8)((uint8)force_script.simulation_ticks & 1);
                val = rec->phase_deadline;
                other = force_script.simulation_ticks;
                if ((sint32)val < (sint32)other)
                {
                    force_script.defeated_count = (force_script.defeated_count + 1);
                    actor_combat[actor_slot].active = (uint8)0;
                    rec->phase = (uint16)1;
                }
                break;
            default:
                break;
        }
    }
    force_draw_stage_hud();
    force_update_pickups();
    force_draw_key_hud();
    if (force_run.score > 99999990)
        force_run.score = (99999990);
    val = force_run.score;
    other = force_run.rec_score;
    if (other < val)
    {
        match_control.session.variant.result.player[1].byte[3] = (uint8)1;
        force_run.rec_score = (val);
    }
    if ((sint32)round_state.time_left >= 5941)
        round_state.time_left = (5940);
    if (!round_state.pause.sim_owner && round_state.phase == 1)
    {
        val = round_state.time_left;
        switch (val)
        {
            case 300:
                sound_play_effect(0, sound_event_code(9), 0);
                break;
            case 240:
                sound_play_effect(0, sound_event_code(8), 0);
                break;
            case 180:
                sound_play_effect(0, sound_event_code(7), 0);
                break;
            case 120:
                sound_play_effect(0, sound_event_code(6), 0);
                break;
            case 60:
                sound_play_effect(0, sound_event_code(5), 0);
                break;
            default:
                break;
        }
    }
    return result;
}

static uint32 force_begin_run(void)
{
    uint32 idx;
    GpuTimImage image;

    FUNCTION_MARKER(0x800B1024, "SLUS_004.02-BNS-logical-02");
    force_run.key_count = force_get_completion_count();
    force_run.score = 0;
    force_run.rec_score = force_get_rec_score();
    frame_clock_adjust_draw_hold(1);
    for (idx = 0; idx < sizeof(force_hud_texs) / sizeof(force_hud_texs[0]); ++idx)
    {
        const FRONTEND_RESOURCE *tex = &force_hud_texs[idx];
        uint32 image_offset;
        uint32 clut_offset;

        if (!gpu_read_tim_body(tex->data + 4, tex->bytes - 4, &image) || !image.clut_data)
            abort();
        image_offset = (uint32)(image.pixel_data - tex->data);
        clut_offset = (uint32)(image.clut_data - tex->data);
        hd_texture_image(&image.pixels, image.mode);
        tim_upload(&image.pixels, (TIM_PIXEL_SOURCE){image.pixel_data, tex->bytes - image_offset, 0});
        DrawSync(0);
        tim_upload(&image.clut, (TIM_PIXEL_SOURCE){image.clut_data, tex->bytes - clut_offset, 0});
        DrawSync(0);
    }
    return frame_clock_adjust_draw_hold(0);
}

uint32 force_configure_match(MATCH_SESSION *control)
{
    uint32 state;
    uint32 effect;
    uint32 offset;
    uint32 val;
    FUNCTION_MARKER(0x800B5C2C, "SLUS_004.02-BNS-logical-02");
    state = control->progress.data.battle_idx;
    switch (state)
    {
        case 1:
            effect = 3;
            break;
        case 2:
            effect = 4;
            break;
        case 3:
        case 4:
            effect = 5;
            break;
        default:
            effect = 0;
            break;
    }
    match_control.ai_level = (uint8)effect;
    offset = control->cpu_side << 1;
    match_control.sel_character[offset >> 1] = (uint16)21;
    match_control.sel_costume[offset >> 1] = (uint16)0;
    match_control.ai_enabled[offset >> 1] = 1;
    val = control->human_side;
    force_player.human_pad = (val);
    val = control->human_side;
    control->variant.result.player[1].byte[2] = (uint8)val;
    return val;
}

uint32 force_enemy_costume(uint32 stage, uint32 side)
{
    FUNCTION_MARKER(0x800B2A80, "SLUS_004.02-BNS-logical-02");
    return force_enemy_costumes[stage & 3][side & 1];
}

static uint32 force_play_menu_sound(uint32 side)
{
    FUNCTION_MARKER(0x800B4538, "SLUS_004.02-BNS-logical-02");
    return sound_play_effect(0, (side & 1) ? 0x4CEB : 0x4C6C, 0);
}

uint32 force_reset_camera_override(void)
{
    FUNCTION_MARKER(0x800B5418, "SLUS_004.02-BNS-logical-02");
    force_presentation.camera_buttons = (0);
    force_presentation.camera_override = (0);
    return 0x800B0000;
}

uint32 force_update_camera_override(uint32 side)
{
    uint32 buttons;
    uint32 val;
    FUNCTION_MARKER(0x800B542C, "SLUS_004.02-BNS-logical-02");
    buttons = pad_input.held[((side << 1)) >> 1];
    if ((buttons & 0xF0) != 0xF0)
        return buttons & 4;
    if (buttons & 4)
        val = 4;
    else if (buttons & 1)
        val = 1;
    else if (buttons & 8)
        val = 8;
    else if (buttons & 2)
        val = 2;
    else
        val = 1;
    force_presentation.camera_buttons = (val);
    force_presentation.camera_override = (1);
    return 1;
}

static uint32 force_is_reward_character_unlocked(void)
{
    FUNCTION_MARKER(0x800B5E74, "SLUS_004.02-BNS-logical-02");
    return (game_settings.character_unlocks >> 19) & 1;
}

static uint32 force_unlock_reward_character(void)
{
    FUNCTION_MARKER(0x800B5E8C, "SLUS_004.02-BNS-logical-02");
    if ((game_settings.character_unlocks >> 19) & 1)
        return 1;
    game_settings_unlock_character(19);
    return 0;
}

static uint32 force_get_completion_count(void)
{
    FUNCTION_MARKER(0x800B5ECC, "SLUS_004.02-BNS-logical-02");
    return game_settings.force_completions;
}

static uint32 force_inc_completion_count(void)
{
    uint32 val;
    FUNCTION_MARKER(0x800B5EDC, "SLUS_004.02-BNS-logical-02");
    val = game_settings.force_completions + 1;
    if (val >= 256)
        val = 255;
    game_settings.force_completions = (uint8)val;
    return game_save_mark_dirty();
}

uint32 force_get_rec_score(void)
{
    FUNCTION_MARKER(0x800B5F20, "SLUS_004.02-BNS-logical-02");
    return game_settings.force_rec;
}

static uint32 force_store_rec_score(uint32 val)
{
    FUNCTION_MARKER(0x800B5F30, "SLUS_004.02-BNS-logical-02");
    game_settings.force_rec = (val);
    return game_save_mark_dirty();
}

uint32 force_init_match(MATCH_SESSION *control)
{
    sint32 idx;
    FUNCTION_MARKER(0x800B5BC0, "SLUS_004.02-BNS-logical-02");
    force_begin_run();
    control->variant.result.player[0].word = (0);
    control->variant.result.player[1].byte[3] = (uint8)0;
    control->variant.result.player[1].half[0] = (uint16)0;
    control->variant.result.totals.byte[0] = (uint8)0;
    if (force_is_reward_character_unlocked())
        control->variant.result.totals.byte[0] = (uint8)(control->variant.result.totals.byte[0] | 0x10);
    for (idx = 3; idx >= 0; --idx)
        control->variant.force.sel[(uint32)idx] = (uint8)0x58;
    return 0xFFFFFFFF;
}

uint32 force_finish_match(MATCH_SESSION *control)
{
    const ACTOR_IDENTITY *actor;
    uint32 round;
    uint32 saved;
    uint32 val;
    uint32 first_id;
    uint32 cur_id;
    FUNCTION_MARKER(0x800B5CF0, "SLUS_004.02-BNS-logical-02");
    actor = force_primary_actor();
    if (force_script.end_active)
    {
        first_id = control->winner;
        cur_id = control->human_side;
        if (first_id == cur_id)
        {
            round = control->progress.data.battle_idx + 1;
            control->progress.data.battle_idx = (round);
            if (round < 4)
            {
                game_flow.phase = (uint16)2;
                return 2;
            }
            if (round == 4)
            {
                if (force_script.bonus_stage_unlocked)
                {
                    game_flow.phase = (uint16)2;
                    return 2;
                }
                score_rec_played(((sint16)actor->character));
                saved = force_run.rec_score;
                match_control.human_enabled[1] = (uint16)0;
                match_control.human_enabled[0] = (uint16)0;
                match_control.selection_retained[1] = (uint16)0;
                match_control.selection_retained[0] = (uint16)0;
                match_control.hud_enabled = (uint16)0;
            }
            else
            {
                score_rec_played(((sint16)actor->character));
                match_control.human_enabled[1] = (uint16)0;
                match_control.human_enabled[0] = (uint16)0;
                match_control.selection_retained[1] = (uint16)0;
                match_control.selection_retained[0] = (uint16)0;
                match_control.hud_enabled = (uint16)0;
                force_unlock_reward_character();
                saved = force_run.rec_score;
            }
            force_store_rec_score(saved);
            val = force_run.score;
            control->variant.result.player[0].word = (val);
            return game_flow_open_extra(15);
        }
    }
    match_control.human_enabled[1] = (uint16)0;
    match_control.human_enabled[0] = (uint16)0;
    match_control.selection_retained[1] = (uint16)0;
    match_control.selection_retained[0] = (uint16)0;
    score_rec_played(((sint16)actor->character));
    saved = force_run.rec_score;
    force_store_rec_score(saved);
    game_flow.phase = (uint16)11;
    return 11;
}

uint32 force_draw_selection_shading(uint32 *ordering, uint32 packet)
{
    FUNCTION_MARKER(0x800B5F54, "SLUS_004.02-BNS-logical-02");
    packet = graphics_append_native_gouraud_quad(ordering, packet, 0x3A000000, 0x00282828, 0, 0x00808080, 0x01400050, 0x01400094, 0x01B00050, 0x01B00094);
    packet = graphics_append_native_gouraud_quad(ordering, packet, 0x3A282828, 0, 0x00808080, 0, 0x014000DC, 0x01400120, 0x01B000DC, 0x01B00120);
    return graphics_append_native_draw_mode(ordering, packet, 64);
}

static const ACTOR_IDENTITY *force_choose_frame_opponent(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second)
{
    const ACTOR_IDENTITY *sel = first;
    uint32 cooldown;
    uint32 first_distance;
    uint32 second_distance;
    uint32 difference;
    uint32 mag;
    FUNCTION_MARKER(0x800B54A8, "SLUS_004.02-BNS-logical-02");
    ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(actor - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_second = &actor_combat[(uint32)(second - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_first = &actor_combat[(uint32)(first - actor_identity)];
    cooldown = force_presentation.camera_cooldown;
    if ((sint32)cooldown > 0)
        force_presentation.camera_cooldown = (cooldown - 1);
    cooldown = force_presentation.camera_cooldown;
    if ((sint32)cooldown < 0)
        force_presentation.camera_cooldown = (0);
    if (combat_first->col_disabled)
    {
        if (!combat_second->col_disabled)
            sel = second;
        goto finish;
    }
    if (combat_second->col_disabled)
        goto finish;
    if (!force_presentation.first_visible)
        goto secondary_check;
    if (!force_presentation.second_visible)
        goto availability_recheck;
    if (force_presentation.camera_cooldown)
        goto availability_recheck;
    first_distance = actor_contact_distance(actor, first);
    second_distance = actor_contact_distance(actor, second);
    difference = first_distance - second_distance;
    if ((sint32)first_distance < 2500 || (sint32)second_distance < 2500)
    {
        mag = difference;
        if ((sint32)mag < 0)
            mag = 0 - mag;
        if ((sint32)mag >= 400)
        {
            sel = (sint32)difference > 0 ? second : first;
        }
        else
        {
            uint16 saved[12];
            uint16 first_state[12];
            uint16 second_state[12];
            uint32 idx;
            sint32 first_category;
            sint32 second_category;
            for (idx = 0; idx < 12; ++idx)
                saved[idx] = transform_actor->facing[0].v[idx % 6];
            actor_update_facing(actor, first);
            for (idx = 0; idx < 12; ++idx)
                first_state[idx] = transform_actor->facing[0].v[idx % 6];
            actor_update_facing(actor, second);
            for (idx = 0; idx < 12; ++idx)
                second_state[idx] = transform_actor->facing[0].v[idx % 6];
            first_category = (sint16)first_state[4];
            second_category = (sint16)second_state[4];
            if (first_category == second_category)
            {
                sint32 threshold = first_category == 0 ? 0x1000 : (first_category == 2 ? 0x2000 : 0x3000);
                sint32 first_angle = (sint16)first_state[3];
                sint32 second_angle = (sint16)second_state[3];
                sint32 angle_difference = first_angle - second_angle;
                if (angle_difference < 0)
                    angle_difference = -angle_difference;
                if (angle_difference >= threshold)
                    sel = first_angle < second_angle ? first : second;
            }
            else
            {
                static const sint32 priority[4] = {2, 0, 1, 0};
                sint32 first_priority = priority[first_category];
                sint32 second_priority = priority[second_category];
                sel = second_priority < first_priority ? first : second;
            }
            for (idx = 0; idx < 6; ++idx)
                transform_actor->facing[0].v[idx] = saved[idx];
            for (idx = 0; idx < 6; ++idx)
                transform_actor->facing[1].v[idx] = saved[idx];
        }
    }
    if (force_presentation.camera_override)
    {
        uint32 buttons;
        uint32 mask;
        uint32 toggle;
        if (!match_control.ai_enabled[0])
            buttons = pad_input.pressed[0];
        else
            buttons = pad_input.pressed[1];
        mask = force_presentation.camera_buttons;
        if ((uint32)(sint32)(sint16)buttons & mask)
        {
            toggle = force_presentation.camera_choice;
            force_presentation.camera_choice = ((toggle + 1) & 1);
        }
        toggle = force_presentation.camera_choice;
        sel = toggle ? second : first;
    }
    if (first != sel)
        force_presentation.camera_cooldown = (120);
    goto finish;
availability_recheck:
    if (force_presentation.first_visible)
    {
        sel = first;
        goto finish;
    }
secondary_check:
    if (force_presentation.second_visible)
        sel = second;
finish:
    if (force_presentation.camera_override)
        force_presentation.camera_choice = (sel != first);
    return sel;
}

uint32 force_prepare_frame_actors(const ACTOR_IDENTITY **output_primary, const ACTOR_IDENTITY **output_sel, const ACTOR_IDENTITY **output_other)
{
    const ACTOR_IDENTITY *primary;
    const ACTOR_IDENTITY *first;
    const ACTOR_IDENTITY *second;
    const ACTOR_IDENTITY *sel;
    const ACTOR_IDENTITY *src;
    const ACTOR_IDENTITY *dst;
    uint32 val;
    FUNCTION_MARKER(0x800B59DC, "SLUS_004.02-BNS-logical-02");
    if (actor_combat[0].ai_enabled == 0)
    {
        primary = &actor_identity[0];
        first = &actor_identity[1];
        second = &actor_identity[2];
    }
    else
    {
        primary = &actor_identity[1];
        first = &actor_identity[0];
        second = &actor_identity[2];
    }
    if (match_control.session.mode == 8)
    {
        if ((uint32)(primary - actor_identity) == 0)
        {
            if (actor_routing[(uint32)(primary - actor_identity)].default_peer == 1)
            {
                first = &actor_identity[1];
                second = &actor_identity[2];
            }
            else
            {
                first = &actor_identity[2];
                second = &actor_identity[1];
            }
        }
        else
        {
            if (actor_routing[(uint32)(primary - actor_identity)].default_peer == 0)
            {
                first = &actor_identity[0];
                second = &actor_identity[1];
            }
            else
            {
                first = &actor_identity[1];
                second = &actor_identity[0];
            }
        }
    }
    force_presentation.first_visible = ((actor_render_state.actor[(uint32)(first - actor_identity)].scr.x - (uint32)1) < 399);
    force_presentation.second_visible = ((actor_render_state.actor[(uint32)(second - actor_identity)].scr.x - (uint32)1) < 399);
    *output_primary = primary;
    sel = force_choose_frame_opponent(primary, first, second);
    *output_sel = sel;
    *output_other = sel == first ? second : first;
    val = 0;
    if (actor_combat[(uint32)(first - actor_identity)].col_disabled && actor_combat[(uint32)(second - actor_identity)].col_disabled)
        val = 1;
    actor_combat[(uint32)(primary - actor_identity)].force_input_orientation = (uint8)val;
    actor_combat[(uint32)(primary - actor_identity)].forced_input_flip = (uint8)0;
    src = *output_sel;
    dst = *output_primary;
    val = (uint32)(src - actor_identity);
    actor_routing[(uint32)(dst - actor_identity)].default_peer = (uint8)val;
    src = *output_primary;
    dst = *output_sel;
    val = (uint32)(src - actor_identity);
    actor_routing[(uint32)(dst - actor_identity)].default_peer = (uint8)val;
    src = *output_primary;
    dst = *output_other;
    val = (uint32)(src - actor_identity);
    actor_routing[(uint32)(dst - actor_identity)].default_peer = (uint8)val;
    first = *output_primary;
    second = *output_sel;
    primary = *output_other;
    val = actor_select_peer_slot(first);
    actor_identity[(uint32)(first - actor_identity)].opponent_slot = (uint8)val;
    val = actor_select_peer_slot(second);
    actor_identity[(uint32)(second - actor_identity)].opponent_slot = (uint8)val;
    val = actor_select_peer_slot(primary);
    actor_identity[(uint32)(primary - actor_identity)].opponent_slot = (uint8)val;
    return val;
}

#include <stdlib.h>
#include <string.h>

#include "render_scratch.h"
#include "game_functions.h"
#include "hd.h"
#include "frontend_assets.h"
#include "psx_gpu.h"

static uint32 selection_scr_draw_standard_shading(uint32 *ordering, uint32 packet);
static uint32 selection_scr_draw_versus_shading(uint32 *ordering, uint32 packet);
static uint32 selection_scr_draw_versus_scores(MATCH_SESSION *context);
static uint32 selection_scr_draw_result_setting(uint32 *ordering, uint32 packet, uint32 position, uint32 y, uint32 side, uint32 type, uint32 selected);

static const uint32 SELECTION_OVERLAY_BASE = 0x800B8D58u;

static const uint16 selection_label_cluts[4] = {0x7F11, 0x7F13, 0x7F15, 0x7F17};

typedef struct SELECTION_OVERLAY_PLAYER_TEXTURE
{
    uint16 portrait_x;
    uint16 label_x;
    uint16 image_x;
    uint16 image_y;
    uint16 clut;
    uint16 page;
    uint16 flip;
    uint16 reserved;
    uint32 cursor_tex[2];
    uint32 arrow_tex[2];
    uint32 reserved_word;
    uint16 default_navigation;
    uint16 arrow_x;
} SELECTION_OVERLAY_PLAYER_TEXTURE;

typedef struct SELECTION_OVERLAY_PLAYER
{
    uint32 phase;
    uint32 navigation_idx;
    uint32 cursor_style;
    uint32 label_kind;
    uint32 portrait_flip;
    uint32 cached_character;
    uint32 cached_costume;
    uint16 character;
    uint16 costume;
    uint32 confirm_ticks;
    uint32 name_tex;
    uint32 name_width;
    uint32 portrait_reveal_ticks;
    uint16 saved_character;
    uint16 saved_costume;
    MATCH_COSTUME_CHOICE choice;
    SELECTION_OVERLAY_PLAYER_TEXTURE tex;
} SELECTION_OVERLAY_PLAYER;

static const uint8 selection_overlay_costume_rules[8][2] = {
    {0, 0},
    {0, 1},
    {0, 1},
    {0, 1},
    {0, 0},
    {0, 0},
    {1, 1},
    {1, 1},
};

static const uint8 selection_overlay_cursor_rules[8][2] = {
    {0, 2},
    {1, 1},
    {0, 3},
    {3, 1},
    {0, 2},
    {0, 3},
    {2, 1},
    {4, 1},
};

static const uint32 selection_overlay_icon_uv[22] = {
    0x78200000, 0x78600020, 0x78A00040, 0x78E00060, 0x79204400, 0x79604420, 0x79A04440, 0x79E04460, 0x7A208800, 0x7A608820, 0x00000000, 0x02300056, 0x00000000, 0x0234004E, 0x00000000, 0x02000022, 0x00170000, 0x0200001F, 0x00000000, 0x0200003E, 0x00180000, 0x02060008,
};

static const uint16 selection_overlay_icon_pages[22] = {
    138, 138, 138, 138, 138, 138, 138, 138, 138, 138, 0, 0, 244, 0, 322, 171, 320, 0, 340, 31, 356, 47,
};

static const uint8 selection_overlay_label_empty[1] = {0};

static const uint8 selection_overlay_label_format[11] = "%c%f%H%V%s";

static uint32 selection_overlay_draw_roster(void);

static SELECTION_OVERLAY_PLAYER selection_overlay_players[2];

static const uint32 selection_overlay_portrait_flip_defaults[2] = {0x00000BFC, 0x000004FC};

static const SELECTION_OVERLAY_PLAYER_TEXTURE selection_overlay_player_texs[2] = {
    {33,  97,  769, 256, 32144, 156, 0, 0, {0x7CA08000, 0x7CA08078}, {0x7F1E00D8, 0x7ED200C4}, 0x00008080, 0, 0 },
    {209, 271, 833, 256, 32208, 157, 1, 0, {0x7CA18028, 0x7CA180A0}, {0x7F1F00EC, 0x7ED200C4}, 0x00004080, 9, 20},
};

static uint32 selection_overlay_restore_player(SELECTION_OVERLAY_PLAYER *player, uint32 side);
static uint32 selection_overlay_accept_buttons(SELECTION_OVERLAY_PLAYER *player, uint32 buttons);
static uint32 selection_overlay_update_player(uint32 side);
static uint32 selection_overlay_publish(MATCH_SESSION *state);
static void selection_overlay_update_portrait(void);
static uint32 selection_overlay_draw_labels(void);
static uint32 selection_overlay_draw_cursors(void);
static uint32 selection_overlay_draw_portrait_backgrounds(void);
static uint32 selection_overlay_draw_extra_prompt(void);

SELECTION_OVERLAY_CONTROL selection_overlay_control;

static uint32 selection_overlay_packets[2][17920 / sizeof(uint32)];

static const SELECTION_OVERLAY_LAYOUT selection_overlay_layouts[2] = {
    {0x0000000A, 0x00000030, 0x00000142, 0x00000154, 0x00000171, 0xFFFFFFBC, 0x0000004C, 0xFFFFFFFA, 0xFFFFFFFA, 0x000000F8, 0x00007CA6, 0x0000000B},
    {0x00000014, 0x0000000E, 0x00000120, 0x00000132, 0x00000150, 0x0000003E, 0x0000003E, 0xFFFFFFFE, 0xFFFFFFF8, 0x000000C8, 0x00007CA7, 0x0000000A},
};

static const uint8 selection_versus_format[] = "%c%f%H%VVS";
static const uint8 selection_marquee_format[] = "%p%c%f%H%V%s";
static const uint8 selection_marquee_text[] = "   THE KING OF IRON FIST TOURNAMENT 3";

static const uint8 selection_text_8002292c[9] = "NO ENTRY";
static const uint8 selection_text_80022938[9] = "SELECTED";
static const uint8 selection_text_80022944[8] = "PLAYER ";
static const uint8 selection_text_8002294c[8] = "PLAYERS";
static const uint8 selection_text_80022954[24] = {37, 99, 37, 102, 37, 72, 37, 86, 37, 49, 120, 32, 37, 115, 10, 32, 79, 78, 32, 84, 69, 65, 77, 0};
static const uint8 selection_text_8002296c[13] = "TIME ATTACK!";
static const uint8 selection_text_8002297c[10] = "SURVIVAL!";
static const uint8 selection_text_80022988[10] = "PRACTICE!";
static const uint8 selection_text_80022994[14] = "TEKKEN FORCE!";

static const uint8 *const selection_overlay_mode_labels[9] = {
    selection_overlay_label_empty,
    selection_overlay_label_empty,
    selection_overlay_label_empty,
    selection_text_8002296c,
    selection_text_8002297c,
    selection_text_80022988,
    selection_overlay_label_empty,
    selection_overlay_label_empty,
    selection_text_80022994,
};

static const uint8 selection_text_800229a4[13] = "PLEASE WAIT!";
static const uint8 selection_text_800229b4[11] = "%c%f%H%V%s";
static const uint8 selection_text_800b06cc[5] = "LIFE";
static const uint8 selection_text_800b06c4[6] = " 70%%";
static const uint8 selection_text_800b06bc[6] = " 80%%";
static const uint8 selection_text_800b06b4[6] = " 90%%";
static const uint8 selection_text_800b06ac[6] = "100%%";
static const uint8 selection_text_800b06a4[6] = "110%%";
static const uint8 selection_text_800b069c[6] = "120%%";
static const uint8 selection_text_800b0694[6] = "130%%";
static const uint8 selection_text_800b068c[6] = "140%%";
static const uint8 *const selection_result_names[8] = {selection_text_800b06c4, selection_text_800b06bc, selection_text_800b06b4, selection_text_800b06ac, selection_text_800b06a4, selection_text_800b069c, selection_text_800b0694, selection_text_800b068c};

typedef struct SELECTION_FLOW
{
    uint32 mode;
    uint32 idle_ticks;
    uint32 fade_mode;
    uint32 fade_level;
    uint32 background_scroll;
    uint32 label_scroll;
} SELECTION_FLOW;

static const uint8 selection_help_text[142] = {0x54, 0x45, 0x4B, 0x4B, 0x45, 0x4E, 0x20, 0x46, 0x4F, 0x52, 0x43, 0x45, 0x20, 0x53, 0x45, 0x4C, 0x45, 0x43, 0x54, 0x00, 0x54, 0x45, 0x4B, 0x4B, 0x45, 0x4E, 0x20, 0x42, 0x41, 0x4C, 0x4C, 0x20, 0x53, 0x45, 0x4C, 0x45, 0x43, 0x54, 0x00, 0x00, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x50, 0x55, 0x53, 0x48, 0x20, 0x25, 0x63, 0x53, 0x54, 0x41, 0x52, 0x54, 0x25, 0x63, 0x2B, 0x25, 0x63, 0x53, 0x45, 0x4C, 0x45, 0x43, 0x54, 0x20, 0x25, 0x63, 0x54, 0x4F, 0x20, 0x25, 0x63, 0x45, 0x58, 0x49, 0x54, 0x00, 0x00, 0x00, 0x54, 0x45, 0x41, 0x4D, 0x20, 0x42, 0x41, 0x54, 0x54, 0x4C, 0x45, 0x20, 0x53, 0x45, 0x4C, 0x45, 0x43, 0x54, 0x00, 0x00, 0x56, 0x53, 0x20, 0x42, 0x41, 0x54, 0x54, 0x4C, 0x45, 0x20, 0x53, 0x45, 0x4C, 0x45, 0x43, 0x54, 0x00, 0x00, 0x00, 0x00, 0x50, 0x4C, 0x41, 0x59, 0x45, 0x52, 0x20, 0x53, 0x45, 0x4C, 0x45, 0x43, 0x54, 0x00};

static const uint8 *const selection_help_titles[9] = {selection_help_text + 128, selection_help_text + 108, selection_help_text + 88, selection_help_text + 128, selection_help_text + 128, selection_help_text + 128, selection_help_text + 40, selection_help_text + 20, selection_help_text + 0};

static const uint32 selection_theme_colors[9][2] = {
    {0x00F84838, 0x000000C0},
    {0x000000F8, 0x00980028},
    {0x001830F0, 0x00D00000},
    {0x00C0C0C0, 0x000000C0},
    {0x00A0C000, 0x00980028},
    {0x00C0C000, 0x000080C0},
    {0x00F84020, 0x00980028},
    {0x006038F8, 0x00980028},
    {0x00F87090, 0x000000C0},
};

static const uint16 selection_grid_pos[21][2] = {
    {57,  67 },
    {93,  67 },
    {129, 67 },
    {165, 67 },
    {201, 67 },
    {237, 67 },
    {273, 67 },
    {57,  130},
    {93,  130},
    {129, 130},
    {165, 130},
    {201, 130},
    {237, 130},
    {273, 130},
    {57,  193},
    {93,  193},
    {129, 193},
    {165, 193},
    {201, 193},
    {237, 193},
    {273, 193},
};

static const uint8 selection_grid_characters[21] = {4, 56, 44, 60, 40, 80, 0, 28, 16, 20, 52, 12, 8, 36, 24, 76, 48, 68, 64, 72, 32};

static const uint8 selection_costume_rules[16][2] = {
    {0, 0},
    {0, 1},
    {0, 1},
    {0, 1},
    {1, 1},
    {1, 1},
    {0, 1},
    {0, 1},
    {0, 0},
    {0, 0},
    {0, 0},
    {1, 1},
    {1, 1},
    {1, 1},
    {1, 1},
    {1, 1},
};

static const uint8 selection_phase_styles[16][3] = {
    {0, 4, 0},
    {0, 1, 1},
    {1, 2, 2},
    {1, 2, 3},
    {2, 3, 0},
    {0, 0, 0},
    {0, 5, 0},
    {3, 2, 3},
    {0, 4, 0},
    {0, 4, 0},
    {0, 5, 0},
    {2, 3, 0},
    {2, 3, 0},
    {4, 3, 0},
    {2, 3, 0},
    {2, 3, 0},
};

typedef struct SELECTION_LAYOUT
{
    uint32 cursor_flags;
    uint32 cursor_uv;
    uint32 confirmed_uv;
    uint32 default_packed_character;
    uint16 cursor_x_offset;
    uint16 confirmed_cursor_x_offset;
    uint16 label_x;
    uint16 label_y;
    uint16 single_team_x;
    uint16 single_team_y;
    uint16 result_team_x;
    uint16 result_team_y;
    uint16 reverse_setting;
    uint16 active_setting_x;
    uint16 idle_setting_x;
    uint16 setting_panel_y;
    uint16 setting_prefix_x;
    uint16 setting_prefix_y;
    uint16 setting_name_x;
    uint16 setting_name_y;
    uint16 team_mode_x;
    uint16 team_mode_y;
} SELECTION_LAYOUT;

static const uint32 selection_layout_words[2][4] = {
    {0x00000082, 0x7F1E00D8, 0x7ED200C4, 0x0000001C},
    {0x00000081, 0x7F1F00EC, 0x7ED200C4, 0x00000024},
};

static const uint16 selection_layout_coords[2][18] = {
    {0x0001, 0x0000, 0x0056, 0x0112, 0x0044, 0x0150, 0x0044, 0x0143, 0x0000, 0x0095, 0x0000, 0x019E, 0xFF81, 0x0178, 0xFF93, 0x018C, 0x000D, 0x0136},
    {0x0012, 0x0012, 0x011A, 0x0112, 0x0108, 0x0150, 0x0108, 0x0143, 0x0001, 0x00DB, 0x0170, 0x019E, 0x005B, 0x0178, 0x0049, 0x018C, 0x00D4, 0x0136},
};

static void selection_scr_load_layout(uint32 side);

typedef struct SELECTION_PLAYER_STATE
{
    uint32 phase;
    uint32 side;
    uint32 column;
    uint32 row;
    uint32 team_x;
    uint32 team_y;
    uint32 cursor_style;
    uint32 label_style;
    uint32 team_style;
    uint32 available_mask;
    uint32 team_size;
    uint32 sel_count;
    uint32 single_selection;
    uint32 team_costume;
    uint32 fighters[8];
    uint32 result_setting;
    uint32 result_target_x;
    uint32 result_cur_x;
    uint32 last_packed_character;
    MATCH_COSTUME_CHOICE costume;
    SELECTION_LAYOUT layout;
} SELECTION_PLAYER_STATE;

typedef struct SELECTION_SCENE_STATE
{
    SELECTION_FLOW flow;
    SELECTION_PLAYER_STATE players[2];
} SELECTION_SCENE_STATE;

#if USE_NET
sint32 selection_validate_snapshot(const uint8 *data)
{
    SELECTION_SCENE_STATE scene;
    memcpy(&scene, data, sizeof(scene));
    if (scene.flow.mode != 1)
        return 0;
    for (uint32 i = 0; i < 2; ++i)
    {
        const SELECTION_PLAYER_STATE *p = &scene.players[i];
        if (p->side != i || p->column >= 7 || p->row >= 3 || p->phase > 15 || p->sel_count > 8 || p->team_size > 8 || p->result_setting > 10)
            return 0;
    }
    return 1;
}
#endif

typedef char SELECTION_SCENE_LAYOUT_CHECK[(offsetof(SELECTION_FLOW, mode) == 0 && offsetof(SELECTION_FLOW, idle_ticks) == 4 && offsetof(SELECTION_FLOW, fade_mode) == 8 && offsetof(SELECTION_FLOW, fade_level) == 12 && offsetof(SELECTION_FLOW, background_scroll) == 16 && offsetof(SELECTION_FLOW, label_scroll) == 20 && offsetof(SELECTION_PLAYER_STATE, phase) == 0 && offsetof(SELECTION_PLAYER_STATE, side) == 4 && offsetof(SELECTION_PLAYER_STATE, column) == 8 && offsetof(SELECTION_PLAYER_STATE, row) == 12 && offsetof(SELECTION_PLAYER_STATE, team_x) == 16 && offsetof(SELECTION_PLAYER_STATE, team_y) == 20 && offsetof(SELECTION_PLAYER_STATE, cursor_style) == 24 && offsetof(SELECTION_PLAYER_STATE, label_style) == 28 && offsetof(SELECTION_PLAYER_STATE, team_style) == 32 && offsetof(SELECTION_PLAYER_STATE, available_mask) == 36 && offsetof(SELECTION_PLAYER_STATE, team_size) == 40 && offsetof(SELECTION_PLAYER_STATE, sel_count) == 44 && offsetof(SELECTION_PLAYER_STATE, single_selection) == 48 &&
                                           offsetof(SELECTION_PLAYER_STATE, team_costume) == 52 && sizeof(SELECTION_FLOW) == 24 && offsetof(SELECTION_PLAYER_STATE, fighters) == 56 && offsetof(SELECTION_PLAYER_STATE, result_setting) == 88 && offsetof(SELECTION_PLAYER_STATE, result_target_x) == 92 && offsetof(SELECTION_PLAYER_STATE, result_cur_x) == 96 && offsetof(SELECTION_PLAYER_STATE, last_packed_character) == 100 && sizeof(MATCH_COSTUME_CHOICE) == 16 && offsetof(SELECTION_LAYOUT, cursor_x_offset) == 16 && sizeof(SELECTION_LAYOUT) == 52 && offsetof(SELECTION_PLAYER_STATE, costume) == 104 && offsetof(SELECTION_PLAYER_STATE, layout) == 120 && sizeof(SELECTION_PLAYER_STATE) == 172 && offsetof(SELECTION_SCENE_STATE, players) == 24 && sizeof(SELECTION_SCENE_STATE) == WORK_SELECTION_STATE_BYTES && sizeof(SELECTION_SCENE_STATE) <= WORK_SCENE_RESOURCE_BYTES)
                                              ? 1
                                              : -1];

void selection_scr_restore_component(uint32 component)
{
    static const struct
    {
        uint32 fade_mode;
        uint32 first_column, first_row;
        uint32 second_column, second_row;
    } defaults[6] = {
        {0x009C7D90u, 0x00008080u, 0x00000000u, 0x7C2500ABu, 0x00170000u},
        {0x39314026u, 0x204F434Du, 0x2E44544Cu, 0x800DB320u, 0x800DB33Cu},
        {0x00229FE7u, 0x0000C1ECu, 0x001E1E1Eu, 0x00004CDEu, 0x005EC5EBu},
        {0x39314026u, 0x204F434Du, 0x2E44544Cu, 0x800D33B0u, 0x800D33E0u},
        {0x00000001u, 0x0001EF8Cu, 0x0001FCFDu, 0x800B8EC8u, 0x0002D97Du},
        {0x00000006u, 0x00000000u, 0x800B8DF0u, 0x00000007u, 0x800B8E30u},
    };

    SELECTION_SCENE_STATE *scene = work_resource_scene_views().selection;
    uint32 idx = component - 4;

    XASSERT(idx < 6);
    if (idx >= 6)
        abort();
    // retain only fields read before the selection entry initializes its players
    scene->flow.fade_mode = defaults[idx].fade_mode;
    scene->players[0].column = defaults[idx].first_column;
    scene->players[0].row = defaults[idx].first_row;
    scene->players[1].column = defaults[idx].second_column;
    scene->players[1].row = defaults[idx].second_row;
}

static uint32 selection_scr_draw_result_options(void);
static uint32 selection_scr_draw_team_panels(uint32 *ordering, uint32 packet);
static uint32 selection_scr_set_ball_layout(uint32 side);

typedef struct SELECTION_BORDER_QUAD
{
    uint32 packed_xy[4];
    uint32 colors[4];
} SELECTION_BORDER_QUAD;

static const SELECTION_BORDER_QUAD selection_opaque_border[4] = {
    {{0x00180000, 0x0018008C, 0x00380000, 0x0038008C}, {0xFFFFFFFF, 0x00000000, 0xFFFFFFFF, 0x00000000}},
    {{0x001800E4, 0x00180170, 0x003800E4, 0x00380170}, {0x00000000, 0xFFFFFFFF, 0x00000000, 0xFFFFFFFF}},
    {{0x01150000, 0x01150170, 0x01950000, 0x01950170}, {0x00000000, 0x00000000, 0xFFFFFFFF, 0xFFFFFFFF}},
    {{0x01950000, 0x01950170, 0x01E00000, 0x01E00170}, {0xFFFFFFFF, 0xFFFFFFFF, 0x00F8F8F8, 0x00F8F8F8}},
};

static const SELECTION_BORDER_QUAD selection_translucent_border[2] = {
    {{0x00430019, 0x00430039, 0x01010019, 0x01010039}, {0x00000000, 0xFFFFFFFF, 0x00000000, 0xFFFFFFFF}},
    {{0x00430135, 0x00430155, 0x01010135, 0x01010155}, {0xFFFFFFFF, 0x00000000, 0xFFFFFFFF, 0x00000000}},
};

static const uint32 selection_background_tiles[7] = {0x7E9A5048, 0x7E9A0060, 0x7E9A2830, 0x7E9A2830, 0x7E9A0060, 0x7E9A2878, 0x7E9AA000};

uint32 selection_scr_draw_border(uint32 *ordering_entry, uint32 packet, uint32 translucent, uint32 replacement_color)
{
    const SELECTION_BORDER_QUAD *quad;
    uint32 count, opcode, row, i, colors[4], xy0, xy1, xy2, xy3;
    FUNCTION_MARKER(0x80054F14, "SLUS_004.02");
    quad = translucent ? selection_translucent_border : selection_opaque_border;
    count = translucent ? 2 : 4;
    opcode = translucent ? 0x3A000000 : 0x38000000;
    for (row = 0; row < count; ++row, ++quad)
    {
        colors[0] = quad->colors[0];
        colors[1] = quad->colors[1];
        colors[2] = quad->colors[2];
        colors[3] = quad->colors[3];
        for (i = 0; i < 4; ++i)
            if (colors[i] == 0xFFFFFFFF)
                colors[i] = replacement_color;
        colors[0] |= opcode;
        xy0 = quad->packed_xy[0];
        xy1 = quad->packed_xy[1];
        xy2 = quad->packed_xy[2];
        xy3 = quad->packed_xy[3];
        packet = graphics_append_native_gouraud_quad(ordering_entry, packet, colors[0], colors[1], colors[2], colors[3], xy0, xy1, xy2, xy3);
    }
    return packet;
}

static uint32 selection_scr_accept_buttons(uint32 side, uint32 buttons)
{
    SELECTION_SCENE_STATE *scene = work_resource_scene_views().selection;
    MATCH_COSTUME_CHOICE *choice;
    MATCH_COSTUME_INPUT input;
    SELECTION_PLAYER_STATE *rec_control;
    SELECTION_PLAYER_STATE *selection_control;
    uint32 row, column, code, mask, flags, extra, chosen, slot, idx, val, low, phase, count, limit;
    FUNCTION_MARKER(0x80052DE4, "SLUS_004.02");
    selection_control = &scene->players[side];
    row = selection_control->row;
    column = selection_control->column;
    code = selection_grid_characters[column + row * 7];
    flags = selection_control->available_mask;
    mask = 1u << ((code >> 2) & 31);
    if ((flags & mask) == 0)
        code = game_settings.character_unlocks & mask ? 89 : 88;
    flags = game_settings.costume_unlocks;
    extra = flags & (1u << ((code >> 2) & 31)) ? 0x810 : 0;
    if (((extra | 0xF0) & buttons) == 0)
        return 1;
    chosen = code + ((extra & buttons) ? 2 : (buttons & 0x60) != 0);
    if ((sint32)code < 88)
    {
        slot = selection_control->sel_count;
        scene->players[side].fighters[slot] = chosen;
        if (scene->flow.mode != 2)
        {
            for (idx = 0; idx < 2; ++idx)
            {
                choice = &scene->players[idx].costume;
                rec_control = &scene->players[idx];
                val = scene->players[idx].fighters[0];
                choice->character = val >> 2;
                choice->costume = val & 3;
                phase = rec_control->phase;
                val = selection_costume_rules[phase][0];
                choice->enabled = val;
                val = selection_costume_rules[phase][1];
                choice->priority = val;
            }
            input = (MATCH_COSTUME_INPUT){
                {&scene->players[side].costume, &scene->players[side ^ 1].costume}
            };
            match_resolve_duplicate_costumes(&input);
            for (idx = 0; idx < 2; ++idx)
            {
                choice = &scene->players[idx].costume;
                val = choice->character;
                low = choice->costume;
                scene->players[idx].fighters[0] = (val << 2) | (low & 3);
            }
            chosen = scene->players[side].fighters[slot];
        }
        mask = ~(1u << (((sint32)chosen >> 2) & 31));
        flags = selection_control->available_mask;
        selection_control->last_packed_character = (chosen);
        count = selection_control->sel_count;
        selection_control->sel_count = (count + 1);
        selection_control->available_mask = (flags & mask);
        sound_play_effect(0, 0x50F4, 0);
    }
    count = selection_control->sel_count;
    limit = selection_control->team_size;
    return count < limit;
}

static uint32 selection_scr_update_player(MATCH_SESSION *context, uint32 side)
{
    SELECTION_SCENE_STATE *scene = work_resource_scene_views().selection;
    SELECTION_LAYOUT *layout;
    SELECTION_PLAYER_STATE *peer_control;
    SELECTION_PLAYER_STATE *selection_control;
    uint32 opposite = (side + 1) & 1;
    uint32 complete = 0;
    uint32 mode;
    uint32 phase;
    uint32 val;
    uint32 code;
    uint32 column;
    uint32 row;
    uint32 held;
    uint32 buttons;
    uint32 delta;
    uint32 candidate;
    uint32 count;
    uint32 *slot;
    uint32 mask;
    uint32 first;
    uint32 second;
    uint32 third;
    uint32 fourth;
    FUNCTION_MARKER(0x80053000, "SLUS_004.02");
    selection_control = &scene->players[side];
    layout = &scene->players[side].layout;
    peer_control = &scene->players[opposite];
    phase = selection_control->phase;
    switch (phase)
    {
        case 0:
            selection_scr_load_layout(side);
            val = game_settings.character_unlocks;
            selection_control->available_mask = (val);
            mode = scene->flow.mode;
            switch (mode)
            {
                case 0:
                case 6:
                    val = match_selection_status(side);
                    if (val == 2)
                        selection_control->phase = (3);
                    else if (val == 3)
                        selection_control->phase = (11);
                    else if ((sint32)val >= 0 && (sint32)val < 3)
                        selection_control->phase = (8);
                    goto initialize_single;
                case 1:
                    selection_control->phase = (3);
                    goto initialize_single;
                case 2:
                    val = match_control.human_enabled[(side * 2) >> 1];
                    selection_control->phase = (val ? 1 : 9);
                    selection_control->sel_count = (0);
                    selection_control->team_size = (4);
                    selection_control->single_selection = (0);
                    selection_control->team_costume = (0);
                    count = 8;
                    do
                    {
                        --count;
                        scene->players[side].fighters[count] = 88;
                    } while (count);
                    code = scene->players[side].fighters[0];
                    val = context->variant.team.team[side].total;
                    selection_control->team_size = (val);
                    goto find_initial_character;
                case 3:
                case 4:
                case 8:
                    val = match_control.human_enabled[(side * 2) >> 1];
                    selection_control->phase = (val ? 3 : 10);
                    goto initialize_single;
                case 5:
                    val = match_control.human_enabled[(side * 2) >> 1];
                    selection_control->phase = (val ? 3 : 6);
                    goto initialize_single;
                case 7:
                    val = match_selection_status(side);
                    if (val == 2)
                        selection_control->phase = (3);
                    else if (val == 3)
                        selection_control->phase = (14);
                    else if ((sint32)val >= 0 && (sint32)val < 3)
                        selection_control->phase = (8);
                    goto initialize_single;
                default:
                    goto publish_selection;
            }
        initialize_single:
            selection_control->sel_count = (0);
            selection_control->team_size = (1);
            selection_control->single_selection = (1);
            if (match_control.selection_retained[(side * 2) >> 1])
            {
                selection_control->sel_count = (1);
                first = match_control.sel_character[(side * 2) >> 1];
                second = match_control.sel_costume[(side * 2) >> 1];
                code = first * 4 + second;
                scene->players[side].fighters[0] = code;
            }
            else
            {
                code = selection_control->last_packed_character;
                scene->players[side].fighters[0] = 88;
            }
        find_initial_character:
            if ((sint32)code < 88)
                code &= 0xFFFFFFFC;
            else
                code = layout->default_packed_character;
            for (row = 0; row < 3; ++row)
            {
                for (column = 0; column < 7; ++column)
                {
                    if (code == selection_grid_characters[column + row * 7])
                    {
                        selection_control->column = (column);
                        selection_control->row = (row);
                        goto initial_character_found;
                    }
                }
            }
            if (selection_control->column >= 7 || selection_control->row >= 3)
            {
                for (row = 0; row < 3; ++row)
                {
                    for (column = 0; column < 7; ++column)
                    {
                        if (layout->default_packed_character == selection_grid_characters[column + row * 7])
                        {
                            selection_control->column = column;
                            selection_control->row = row;
                            goto initial_character_found;
                        }
                    }
                }
            }
        initial_character_found:
            if (mode == 2)
            {
                first = layout->team_mode_x;
                second = layout->team_mode_y;
                selection_control->team_x = (first);
                selection_control->team_y = (second);
            }
            else if (mode == 1)
            {
                first = layout->single_team_x;
                second = layout->single_team_y;
                third = layout->result_team_x;
                selection_control->team_x = (first);
                selection_control->team_y = (second);
                fourth = context->variant.result.player[side].half[1];
                first = layout->result_team_y;
                second = layout->idle_setting_x;
                selection_control->team_x = (third);
                selection_control->team_y = (first);
                selection_control->result_target_x = (second);
                selection_control->result_cur_x = (second);
                selection_control->result_setting = (fourth);
            }
            else if (mode == 7)
            {
                first = layout->single_team_x;
                second = layout->single_team_y;
                third = layout->idle_setting_x;
                selection_control->team_x = (first);
                selection_control->team_y = (second);
                fourth = context->variant.result.player[side].half[1];
                first = layout->result_team_x;
                second = layout->result_team_y;
                selection_control->result_target_x = (third);
                selection_control->result_cur_x = (third);
                selection_control->team_x = (first);
                selection_control->team_y = (second);
                selection_control->result_setting = (fourth);
                selection_scr_set_ball_layout(side);
            }
            else
            {
                first = layout->single_team_x;
                second = layout->single_team_y;
                selection_control->team_x = (first);
                selection_control->team_y = (second);
            }
            break;
        case 1:
            held = pad_input.repeated[(side * 2) >> 1];
            val = selection_control->team_size;
            delta = ((held >> 13) & 1) - (held >> 15);
            candidate = val + delta;
            if (delta && candidate < 9)
                val = candidate;
            if (val >= 9)
                val = 8;
            if (!val)
                val = 1;
            if (selection_control->team_size != val)
                sound_play_effect(0, 0x55F5, 0);
            selection_control->team_size = (val);
            buttons = pad_input.pressed[(side * 2) >> 1];
            if (buttons & 0x8F0)
            {
                selection_control->team_costume = ((buttons & 0x60) != 0);
                sound_play_effect(0, 0x50F4, 0);
                selection_control->phase = (2);
            }
            break;
        case 2:
        case 3:
            column = selection_control->column;
            held = pad_input.repeated[(side * 2) >> 1];
            row = selection_control->row;
            if (column >= 7)
                column = 0;
            if (row >= 3)
                row = 0;
            delta = ((held >> 13) & 1) - (held >> 15);
            candidate = column + delta;
            if (delta)
                column = candidate < 7 ? candidate : 6 - column;
            else
            {
                candidate = row + ((held >> 14) & 1) - ((held >> 12) & 1);
                if (candidate < 3)
                    row = candidate;
            }
            if (selection_control->column != column || selection_control->row != row)
                sound_play_effect(0, 0x55F5, 0);
            phase = selection_control->phase;
            selection_control->column = (column);
            selection_control->row = (row);
            if (phase == 2)
            {
                buttons = pad_input.pressed[(side * 2) >> 1];
                if (buttons & 0x800)
                {
                    sound_play_effect(0, 0x50F4, 0);
                    goto character_confirmed;
                }
                if (buttons & 0x100)
                {
                    count = selection_control->sel_count;
                    if ((sint32)count <= 0)
                    {
                        selection_control->phase = (1);
                        break;
                    }
                    --count;
                    slot = &scene->players[side].fighters[count];
                    code = *slot;
                    selection_control->last_packed_character = (code);
                    *slot = 88;
                    mask = selection_control->available_mask;
                    selection_control->sel_count = (count);
                    selection_control->available_mask = (mask | ((uint32)1 << (((sint32)code >> 2) & 31)));
                    sound_play_effect(0, 0x50F4, 0);
                }
            }
            buttons = pad_input.pressed[(side * 2) >> 1];
            if (selection_scr_accept_buttons(side, buttons))
                break;
        character_confirmed:
            switch (scene->flow.mode)
            {
                case 0:
                case 3:
                case 4:
                case 5:
                case 6:
                case 8:
                    selection_control->phase = (11);
                    break;
                case 1:
                    selection_control->phase = (4);
                    break;
                case 2:
                    selection_control->phase = (10);
                    break;
                case 7:
                    if (match_control.session.variant.result.totals.byte[3])
                        selection_control->phase = (14);
                    else
                    {
                        match_control.session.variant.result.totals.byte[3] = (uint8)((uint32)1 << (side & 31));
                        match_control.session.variant.result.totals.byte[0] = (uint8)side;
                        selection_control->phase = (15);
                    }
                    break;
                default:
                    break;
            }
            break;
        case 4:
            val = layout->active_setting_x;
            selection_control->result_target_x = (val);
            held = pad_input.repeated[(side * 2) >> 1];
            val = selection_control->result_setting;
            delta = ((held >> 13) & 1) - (held >> 15);
            if (match_control.session.mode == 7)
                delta <<= 1;
            if (delta)
            {
                if (!layout->reverse_setting)
                    delta = 0 - delta;
                candidate = val + delta;
                if (candidate < 8)
                    val = candidate;
            }
            if (selection_control->result_setting != val)
                sound_play_effect(0, 0x55F5, 0);
            selection_control->result_setting = (val);
            buttons = pad_input.pressed[(side * 2) >> 1];
            if (buttons & 0x100)
            {
                val = layout->idle_setting_x;
                count = selection_control->sel_count;
                selection_control->result_target_x = (val);
                if ((sint32)count > 0)
                {
                    --count;
                    slot = &scene->players[side].fighters[count];
                    code = *slot;
                    selection_control->last_packed_character = (code);
                    *slot = 88;
                    mask = selection_control->available_mask;
                    selection_control->sel_count = (count);
                    selection_control->available_mask = (mask | ((uint32)1 << (((sint32)code >> 2) & 31)));
                    sound_play_effect(0, 0x50F4, 0);
                }
                selection_control->phase = (3);
            }
            else if (buttons & 0xF0)
            {
                sound_play_effect(0, 0x50F4, 0);
                selection_control->phase = (12);
            }
            break;
        case 6:
            if (peer_control->phase == 11)
            {
                val = peer_control->column;
                selection_control->column = (val);
                val = peer_control->row;
                selection_control->phase = (7);
                selection_control->row = (val);
            }
            break;
        case 7:
            column = selection_control->column;
            held = pad_input.repeated[(opposite * 2) >> 1];
            row = selection_control->row;
            if (column >= 7)
                column = 0;
            if (row >= 3)
                row = 0;
            delta = ((held >> 13) & 1) - (held >> 15);
            candidate = column + delta;
            if (delta)
                column = candidate < 7 ? candidate : 6 - column;
            else
            {
                candidate = row + ((held >> 14) & 1) - ((held >> 12) & 1);
                if (candidate < 3)
                    row = candidate;
            }
            if (selection_control->column != column || selection_control->row != row)
                sound_play_effect(0, 0x55F5, 0);
            selection_control->column = (column);
            selection_control->row = (row);
            buttons = pad_input.pressed[(opposite * 2) >> 1];
            if (buttons & 0x100)
            {
                count = peer_control->sel_count;
                if ((sint32)count > 0)
                {
                    --count;
                    slot = &scene->players[opposite].fighters[count];
                    code = *slot;
                    peer_control->last_packed_character = (code);
                    *slot = 88;
                    mask = peer_control->available_mask;
                    peer_control->sel_count = (count);
                    peer_control->available_mask = (mask | ((uint32)1 << (((sint32)code >> 2) & 31)));
                    sound_play_effect(0, 0x50F4, 0);
                }
                selection_control->phase = (6);
                val = selection_phase_styles[3][0];
                peer_control->phase = (3);
                peer_control->cursor_style = (val);
                val = selection_phase_styles[3][1];
                peer_control->label_style = (val);
                val = selection_phase_styles[3][2];
                peer_control->team_style = (val);
            }
            else
            {
                buttons = pad_input.pressed[(opposite * 2) >> 1];
                if (!selection_scr_accept_buttons(side, buttons))
                    selection_control->phase = (13);
            }
            break;
        case 9:
            val = peer_control->team_size;
            selection_control->team_size = (val);
            goto check_join;
        case 8:
        check_join:
            if (match_control.session.options.data.join_enabled && match_accept_challenger(side))
            {
                selection_control->phase = (0);
                sound_play_effect(0, 0x49A1, 0);
            }
            else
                complete = 1;
            break;
        case 10:
        case 11:
        case 12:
        case 13:
            complete = 1;
            break;
        case 14:
            if (pad_input.pressed[(side * 2) >> 1] & 0x100)
            {
                count = selection_control->sel_count;
                if ((sint32)count > 0)
                {
                    --count;
                    slot = &scene->players[side].fighters[count];
                    code = *slot;
                    selection_control->last_packed_character = (code);
                    *slot = 88;
                    mask = selection_control->available_mask;
                    selection_control->sel_count = (count);
                    selection_control->available_mask = (mask | ((uint32)1 << (((sint32)code >> 2) & 31)));
                    sound_play_effect(0, 0x50F4, 0);
                }
                selection_control->phase = (3);
                val = match_control.session.variant.result.totals.byte[3];
                if (val == ((uint32)1 << (side & 31)))
                    match_control.session.variant.result.totals.byte[3] = (uint8)0;
            }
            else
                complete = 1;
            break;
        case 15:
            val = ball_update_selection();
            if (val == 1)
                selection_control->phase = (14);
            else if (val == 0xFFFFFFFF)
            {
                count = selection_control->sel_count;
                if ((sint32)count > 0)
                {
                    --count;
                    slot = &scene->players[side].fighters[count];
                    code = *slot;
                    selection_control->last_packed_character = (code);
                    *slot = 88;
                    mask = selection_control->available_mask;
                    selection_control->sel_count = (count);
                    selection_control->available_mask = (mask | ((uint32)1 << (((sint32)code >> 2) & 31)));
                    sound_play_effect(0, 0x50F4, 0);
                }
                selection_control->phase = (3);
                match_control.session.variant.result.totals.byte[3] = (uint8)0;
            }
            break;
        default:
            break;
    }
publish_selection:
    phase = selection_control->phase;
    val = selection_phase_styles[phase][0];
    selection_control->cursor_style = (val);
    val = selection_phase_styles[phase][1];
    selection_control->label_style = (val);
    val = selection_phase_styles[phase][2];
    selection_control->team_style = (val);
    return complete;
}

static uint32 selection_scr_publish(MATCH_SESSION *dst)
{
    SELECTION_SCENE_STATE *scene = work_resource_scene_views().selection;
    SELECTION_PLAYER_STATE *rec_control;
    uint32 side, offset, mode, val, idx;
    MATCH_TEAM *output;
    FUNCTION_MARKER(0x80053FAC, "SLUS_004.02");
    for (side = 0; side < 2; ++side)
    {
        offset = side * 2;
        rec_control = &scene->players[side];
        output = &dst->variant.team.team[side];
        if (dst->mode != 5 || match_control.human_enabled[offset >> 1])
            game_settings.cursor[side] = ((uint8)rec_control->last_packed_character);
        mode = scene->flow.mode;
        if (mode > 8)
            continue;
        if (mode == 5)
        {
            val = scene->players[side].fighters[0];
            match_control.sel_character[offset >> 1] = (uint16)((uint32)((sint32)val >> 2));
            match_control.sel_costume[offset >> 1] = (uint16)(val & 3);
            match_control.ai_enabled[offset >> 1] = 0;
            match_control.selection_retained[offset >> 1] = (uint16)1;
        }
        else if (mode == 2)
        {
            output->next_slot = (uint8)0;
            output->sel_count = ((uint8)rec_control->sel_count);
            output->total = ((uint8)rec_control->team_size);
            output->costume = ((uint8)rec_control->team_costume);
            for (idx = 0; idx < 8; ++idx)
                output->fighter[idx] = (uint8)scene->players[side].fighters[idx];
            if (match_control.human_enabled[offset >> 1])
            {
                match_control.selection_retained[offset >> 1] = (uint16)1;
                match_control.ai_enabled[offset >> 1] = 0;
            }
            else
                match_control.ai_enabled[offset >> 1] = 1;
        }
        else
        {
            if (mode == 1)
                dst->variant.result.player[side].half[1] = ((uint16)rec_control->result_setting);
            if (match_control.human_enabled[offset >> 1])
            {
                val = scene->players[side].fighters[0];
                match_control.sel_character[offset >> 1] = (uint16)((uint32)((sint32)val >> 2));
                match_control.sel_costume[offset >> 1] = (uint16)(val & 3);
                match_control.selection_retained[offset >> 1] = (uint16)1;
                match_control.ai_enabled[offset >> 1] = 0;
            }
        }
    }
    return 0;
}

static uint32 selection_scr_draw_teams(void)
{
    SELECTION_SCENE_STATE *scene = work_resource_scene_views().selection;
    SELECTION_PLAYER_STATE *rec_control;
    uint32 *ordering_entry;
    uint32 packet, side, idx, x, y, code, mode, flags, row, column, mask;
    sint32 count;
    FUNCTION_MARKER(0x80054194, "SLUS_004.02");
    ordering_entry = graphics_ui_ordering_entry(0);
    packet = work_memory.packet_cursor;
    ordering_entry += 1;
    for (side = 0; side < 2; ++side)
    {
        rec_control = &scene->players[side];
        count = rec_control->team_size;
        x = rec_control->team_x;
        y = rec_control->team_y;
        for (idx = 0; (sint32)idx < count; ++idx)
        {
            code = scene->players[side].fighters[idx];
            if ((sint32)code >= 88)
                code = 88;
            flags = 0;
            mode = rec_control->team_style;
            if (mode == 1)
                flags = 132;
            else if (mode == 2)
            {
                if (idx == rec_control->sel_count)
                    flags = 16;
            }
            else if (mode == 3)
            {
                if (idx == rec_control->sel_count)
                {
                    row = rec_control->row;
                    column = rec_control->column;
                    code = selection_grid_characters[column + row * 7];
                    mask = 1u << ((code >> 2) & 31);
                    if ((rec_control->available_mask & mask) == 0)
                        code = game_settings.character_unlocks & mask ? 89 : 88;
                    if ((sint32)code >= 88)
                        code = 88;
                }
            }
            packet = spr_draw_portrait(ordering_entry, packet, x + (idx & 3) * 36, y + (idx >> 2) * 64, code, flags);
        }
    }
    work_memory.packet_cursor = packet;
    return 0x800B0000;
}

static uint32 selection_scr_draw_cursors(void)
{
    SELECTION_SCENE_STATE *scene = work_resource_scene_views().selection;
    SELECTION_LAYOUT *layout;
    SELECTION_PLAYER_STATE *selection_control;
    uint32 *ordering;
    uint32 packet;
    uint32 idx;
    uint32 side;
    uint32 row;
    uint32 column;
    uint32 cell;
    uint32 style;
    uint32 x;
    uint32 y;
    uint32 flags;
    uint32 color;
    uint32 ordering_grp;
    uint32 pulse;
    uint32 code;
    uint32 mask;
    uint32 offset;
    uint32 uv;
    uint32 xy;
    uint32 *entry;
    PSX_RECT rect;

    FUNCTION_MARKER(0x80054380, "SLUS_004.02");
    ordering = graphics_ui_ordering_entry(12);
    packet = work_memory.packet_cursor;
    for (idx = 0; idx < 4; ++idx)
        packet = graphics_append_native_draw_area(ordering + idx, packet, &render_viewport);
    pulse = graphics_triangle_wave(frame_clock.sampled_tick << 4);
    for (side = 0; side < 2; ++side)
    {
        selection_control = &scene->players[side];
        layout = &scene->players[side].layout;
        row = selection_control->row;
        column = selection_control->column;
        cell = column + row * 7;
        style = selection_control->cursor_style;
        x = selection_grid_pos[cell][0];
        y = selection_grid_pos[cell][1];
        /* The caller supplies styles 0 through 4 from the phase table */
        switch (style)
        {
            case 0:
                continue;
            case 1:
                flags = layout->cursor_flags | 0x10;
                goto pulse_cursor;
            case 3:
                flags = 0x93;
            pulse_cursor:
                color = graphics_scale_rgb(0xFFFFFF, pulse);
                row = selection_control->row;
                column = selection_control->column;
                cell = column + row * 7;
                code = selection_grid_characters[cell];
                ordering_grp = 2;
                mask = selection_control->available_mask;
                mask &= (uint32)1 << ((code >> 2) & 31);
                if (!mask)
                {
                    mask = game_settings.character_unlocks;
                    code = mask & ((uint32)1 << ((code >> 2) & 31)) ? 89 : 88;
                }
                if ((sint32)code >= 88)
                    flags = 0x90;
                break;
            case 2:
                flags = layout->cursor_flags;
                color = 0x808080;
                ordering_grp = 0;
                break;
            case 4:
                flags = 0x83;
                color = 0x808080;
                ordering_grp = 0;
                break;
        }
        style = selection_control->cursor_style;
        if (style - 3 < 2)
        {
            offset = layout->confirmed_cursor_x_offset;
            uv = layout->confirmed_uv;
        }
        else
        {
            offset = layout->cursor_x_offset;
            uv = layout->cursor_uv;
        }
        xy = ((x + offset) & 0xFFFF) | ((y - 4) << 16);
        packet = graphics_append_native_four_word_packet(ordering + 4, packet, color | 0x64000000, xy, 0x00100014, uv);
        packet = graphics_append_native_draw_mode(ordering + 4, packet, 14);
        rect.x = (sint16)x;
        rect.y = (sint16)y;
        rect.w = 18;
        rect.h = 64;
        for (idx = 0; idx < 2; ++idx)
        {
            entry = ordering + ordering_grp;
            if (idx == side)
                entry += 1;
            packet = spr_draw_portrait_border(entry, packet, x, y, flags);
            packet = graphics_append_native_draw_area(entry, packet, &rect);
            rect.x = (sint16)((uint16)rect.x + 18);
        }
    }
    work_memory.packet_cursor = packet;
    return 0x800B0000;
}

static uint32 selection_scr_append_label_backdrop(uint32 *ordering, uint32 packet, uint32 x, uint32 y, uint32 width, uint32 pal)
{
    uint32 top, bottom, right, left, tex;
    FUNCTION_MARKER(0x8004E704, "SLUS_004.02");
    top = y << 16;
    bottom = (y + 10) << 16;
    tex = (selection_label_cluts[pal] << 16) | 0xA8DC;
    right = (x + width) & 0xFFFF;
    left = x & 0xFFFF;
    return graphics_append_native_textured_quad(ordering, packet, 0x2D000000, left | top, right | top, left | bottom, right | bottom, tex, 0xDA8DE, 0xB2DEB2DC);
}

static uint32 selection_scr_draw_player_labels(void)
{
    SELECTION_SCENE_STATE *scene = work_resource_scene_views().selection;
    SELECTION_LAYOUT *layout;
    SELECTION_PLAYER_STATE *selection_control;
    uint32 side;
    uint32 x;
    uint32 y;
    uint32 base_y;
    uint32 style;
    uint32 idx;
    uint32 sel;
    uint32 count;
    uint8 *tail;
    uint8 *text_buffer = render_workspace.text_buffer;
    uint32 color;
    uint32 packet;
    uint32 *ordering;
    uint32 frame;
    uint32 code;
    uint32 row;
    uint32 column;
    uint32 mask;
    uint32 has_character;
    uint32 width;
    uint32 right;
    uint32 mode;
    const uint8 *native_text = NULL;

    FUNCTION_MARKER(0x80054694, "SLUS_004.02");
    for (side = 0; side < 2; ++side)
    {
        selection_control = &scene->players[side];
        layout = &scene->players[side].layout;
        x = layout->label_x;
        style = selection_control->label_style;
        y = layout->label_y;
        switch (style)
        {
            case 1:
                x = selection_control->team_x + 8;
                base_y = selection_control->team_y;
                sel = selection_control->team_size - 1;
                y = base_y + 24;
                tail = text_copy_to_buffer(text_buffer, text_format_prefix);
                tail[1] = 0;
                for (idx = 0; idx < 8; ++idx)
                {
                    color = 10;
                    if (sel == idx)
                    {
                        packet = work_memory.packet_cursor;
                        ordering = graphics_ui_ordering_entry(28);
                        packet = graphics_append_native_three_word_packet(ordering, packet, 0x600000FF, ((x - 2) & 0xFFFF) | ((base_y + 52) << 16), 0x00040011);
                        frame = frame_clock.sampled_tick;
                        work_memory.packet_cursor = packet;
                        color = frame & 2 ? 1 : 6;
                    }
                    tail[0] = (idx + '1');
                    text_render_native(text_buffer, color, 1, x, y);
                    x += 16;
                }
                x = selection_control->team_x;
                base_y = selection_control->team_y;
                count = selection_control->team_size;
                native_text = count < 2 ? selection_text_80022944 : selection_text_8002294c;
                count = selection_control->team_size;
                text_render_native_strings(selection_text_80022954, 5, 1, x + 12, base_y + 72, count, native_text);
                break;
            case 2:
                row = selection_control->row;
                column = selection_control->column;
                code = selection_grid_characters[column + row * 7];
                mask = (uint32)1 << ((code >> 2) & 31);
                if (!(selection_control->available_mask & mask))
                    code = game_settings.character_unlocks & mask ? 89 : 88;
                goto draw_character_name;
            case 3:
                sel = selection_control->sel_count;
                count = selection_control->team_size;
                if (sel < count)
                {
                    if ((sint32)sel > 0)
                        --sel;
                }
                else
                    sel = count - 1;
                code = scene->players[side].fighters[sel];
            draw_character_name:
                tail = text_copy_to_buffer(text_buffer, text_format_prefix);
                if ((sint32)code < 88)
                {
                    has_character = 1;
                    native_text = actor_get_character_rec_by_key(code)->name.native;
                    color = 6;
                }
                else if (code == 88)
                {
                    has_character = 0;
                    native_text = selection_text_8002292c;
                    color = 9;
                }
                else
                {
                    has_character = 0;
                    native_text = selection_text_80022938;
                    color = 5;
                }
                text_copy_to_buffer(tail, native_text);
                width = (uint32)strlen((const char *)tail) * 13;
                x -= (uint32)((sint32)width >> 1);
                text_render_native(text_buffer, color, 1, x, y);
                if (has_character)
                {
                    ordering = graphics_ui_ordering_entry(0);
                    packet = work_memory.packet_cursor;
                    packet = selection_scr_append_label_backdrop(ordering, packet, x - 4, y + 18, width + 10, code & 3);
                    work_memory.packet_cursor = packet;
                }
                break;
            case 4:
                scr_draw_pad_prompt(side, x, y + 4, 10);
                break;
            case 5:
                mode = scene->flow.mode;
                /* The selection constructor supplies game modes 0 through 8 */
                switch (mode)
                {
                    case 0:
                    case 1:
                    case 2:
                    case 6:
                    case 7:
                        native_text = selection_text_800229a4;
                        break;
                    case 3:
                        native_text = selection_text_8002296c;
                        break;
                    case 4:
                        native_text = selection_text_8002297c;
                        break;
                    case 5:
                        native_text = selection_text_80022988;
                        break;
                    case 8:
                        native_text = selection_text_80022994;
                        break;
                }
                width = (uint32)strlen((const char *)native_text) * 13;
                x -= (uint32)((sint32)width >> 1);
                right = x + width;
                if ((sint32)x < 8)
                {
                    x = 8;
                    right = x + width;
                }
                if ((sint32)right >= 361)
                    x = 360 - width;
                text_render_native_strings(selection_text_800229b4, 5, 1, x, y, native_text);
                break;
            default:
                break;
        }
    }
    return 0;
}

static uint32 selection_scr_draw_help(void)
{
    SELECTION_SCENE_STATE *scene = work_resource_scene_views().selection;
    const uint8 *src;
    uint32 first, second, idle, elapsed, right, center, movement, len, width, x;
    uint8 *text;
    uint8 *text_buffer = render_workspace.text_buffer;
    FUNCTION_MARKER(0x80054B48, "SLUS_004.02");
    first = pad_input.held[0];
    second = pad_input.held[1];
    if (first | second)
        scene->flow.idle_ticks = 0;
    else
        scene->flow.idle_ticks = scene->flow.idle_ticks + 1;
    idle = scene->flow.idle_ticks;
    elapsed = (sint32)idle < 480 ? 0 : idle - 480;
    right = elapsed & 0x100;
    center = right ? 552 : 184;
    if ((elapsed & 0xE0) == 0xE0)
    {
        movement = ((elapsed & 31) * 368) >> 5;
        center = right ? center - movement : center + movement;
    }
    text = text_copy_to_buffer(text_buffer, text_format_prefix);
    src = selection_help_titles[scene->flow.mode];
    text_copy_to_buffer(text, src);
    len = (uint32)strlen((const char *)text);
    width = len * 13;
    x = center - (uint32)((sint32)width >> 1);
    text_render_native(text_buffer, 6, 1, x, 28);
    src = selection_help_titles[6];
    text_copy_to_buffer(text, src);
    len = (uint32)strlen((const char *)text);
    width = len * 9;
    x = center - (uint32)((sint32)width >> 1) - 368;
    return text_render_native(text_buffer, 6, 0, x, 32, 5, 6, 5, 6, 5);
}

static uint32 selection_scr_draw_roster(void)
{
    SELECTION_SCENE_STATE *scene = work_resource_scene_views().selection;
    SELECTION_PLAYER_STATE *rec_control;
    uint32 *ordering_entry;
    uint32 sel[2], resolved[2], packet, side, row, column, code, mask, first, second, idx, x, y, flags;
    FUNCTION_MARKER(0x80054D00, "SLUS_004.02");
    ordering_entry = graphics_ui_ordering_entry(0);
    packet = work_memory.packet_cursor;
    ordering_entry += 1;
    for (side = 0; side < 2; ++side)
    {
        sel[side] = 89;
        resolved[side] = 89;
        rec_control = &scene->players[side];
        if (rec_control->cursor_style != 1)
            continue;
        row = rec_control->row;
        column = rec_control->column;
        sel[side] = selection_grid_characters[column + row * 7];
        row = rec_control->row;
        column = rec_control->column;
        code = selection_grid_characters[column + row * 7];
        mask = 1u << ((code >> 2) & 31);
        if ((rec_control->available_mask & mask) == 0)
            code = game_settings.character_unlocks & mask ? 89 : 88;
        resolved[side] = code;
    }
    if (sel[0] == sel[1] && (resolved[0] != 89 || resolved[1] != 89))
    {
        sel[1] = 89;
        sel[0] = 89;
    }
    first = resolved[0] == 89 ? sel[0] : 89;
    second = resolved[1] == 89 ? sel[1] : 89;
    for (idx = 0; idx < 21; ++idx)
    {
        code = selection_grid_characters[idx];
        x = selection_grid_pos[idx][0];
        y = selection_grid_pos[idx][1];
        flags = code == first || code == second ? 32 : 0;
        mask = 1u << ((code >> 2) & 31);
        if ((game_settings.character_unlocks & mask) == 0)
            code = 89;
        packet = spr_draw_portrait(ordering_entry, packet, x, y, code, flags);
    }
    work_memory.packet_cursor = packet;
    return 0x800B0000;
}

static uint32 selection_scr_draw_background(void)
{
    SELECTION_SCENE_STATE *scene = work_resource_scene_views().selection;
    uint32 *ordering;
    uint32 packet;
    uint32 mode;
    uint32 color;
    uint32 colors[4];
    const SELECTION_BORDER_QUAD *quad;
    uint32 idx;
    uint32 corner;
    uint32 xy0;
    uint32 xy1;
    uint32 xy2;
    uint32 xy3;
    uint32 val;
    uint32 scroll;
    uint32 start;
    uint32 x;
    uint32 tex;
    uint32 u;
    uint32 v;
    uint32 right_u;
    uint32 top_v;
    uint32 bottom_v;
    uint32 right_x;

    FUNCTION_MARKER(0x80055080, "SLUS_004.02");
    ordering = graphics_ui_ordering_entry(0);
    packet = work_memory.packet_cursor;
    mode = scene->flow.mode;
    color = selection_theme_colors[mode][1];
    for (idx = 0; idx < 2; ++idx)
    {
        quad = &selection_translucent_border[idx];
        for (corner = 0; corner < 4; ++corner)
            colors[corner] = quad->colors[corner];
        for (corner = 0; corner < 4; ++corner)
        {
            if (colors[corner] == 0xFFFFFFFF)
                colors[corner] = color;
        }
        colors[0] |= 0x3A000000;
        xy0 = quad->packed_xy[0];
        xy1 = quad->packed_xy[1];
        xy2 = quad->packed_xy[2];
        xy3 = quad->packed_xy[3];
        packet = graphics_append_native_gouraud_quad(ordering, packet, colors[0], colors[1], colors[2], colors[3], xy0, xy1, xy2, xy3);
    }
    packet = graphics_append_native_draw_mode(ordering, packet, 32);
    val = scene->flow.background_scroll + 383;
    scroll = ((sint32)val % 384);
    start = scroll - 384;
    scene->flow.background_scroll = scroll;
    hd_ui_translate(0.0f, 0.0f, 1.0f, 0.0f);
    for (idx = 0; idx < 7; ++idx)
    {
        x = start;
        tex = selection_background_tiles[idx];
        v = (tex >> 8) & 0xFF;
        if ((sint32)start < 368)
        {
            u = tex & 0xFF;
            top_v = v << 8;
            right_u = (u + 24) & 0xFF;
            do
            {
                if ((sint32)x >= -47)
                {
                    right_x = (x + 48) & 0xFFFF;
                    bottom_v = ((v + 40) & 0xFF) << 8;
                    hd_ui_backdrop_region((uint16)(u | top_v), 24, 40, 0);
                    packet = graphics_append_native_textured_quad(ordering, packet, 0x2D000000, (x & 0xFFFF) | 0x005F0000, right_x | 0x005F0000, (x & 0xFFFF) | 0x00AF0000, right_x | 0x00AF0000, u | top_v | (tex & 0xFFFF0000), right_u | top_v | 0x006E0000, u | bottom_v | ((right_u | bottom_v) << 16));
                }
                x += 384;
            } while ((sint32)x < 368);
        }
        start += 48;
    }
    hd_ui_backdrop_end();
    val = scene->flow.label_scroll + 834;
    work_memory.packet_cursor = packet;
    scroll = val % 836;
    x = scroll - 836;
    scene->flow.label_scroll = scroll;
    hd_ui_translate(0.0f, 0.0f, 2.0f, 0.0f);
    while ((sint32)x < 368)
    {
        text_render_native_strings(selection_marquee_format, (uint32)0, (uint32)6, (uint32)2, x, (uint32)203, selection_marquee_text);
        x += 836;
    }
    hd_ui_translate(0.0f, 0.0f, 0.0f, 0.0f);
    mode = scene->flow.mode;
    packet = work_memory.packet_cursor;
    color = selection_theme_colors[mode][0];
    switch (mode)
    {
        case 0:
        case 3:
        case 4:
        case 6:
            packet = selection_scr_draw_standard_shading(ordering, packet);
            break;
        case 1:
            packet = selection_scr_draw_versus_shading(ordering, packet);
            break;
        case 2:
            packet = selection_scr_draw_team_panels(ordering, packet);
            break;
        case 5:
            packet = training_draw_selection_shading(ordering, packet);
            break;
        case 7:
            packet = ball_draw_selection_panel(ordering, packet);
            break;
        case 8:
            packet = force_draw_selection_shading(ordering, packet);
            break;
        default:
            break;
    }
    for (idx = 0; idx < 4; ++idx)
    {
        quad = &selection_opaque_border[idx];
        for (corner = 0; corner < 4; ++corner)
            colors[corner] = quad->colors[corner];
        for (corner = 0; corner < 4; ++corner)
        {
            if (colors[corner] == 0xFFFFFFFF)
                colors[corner] = color;
        }
        colors[0] |= 0x38000000;
        xy0 = quad->packed_xy[0];
        xy1 = quad->packed_xy[1];
        xy2 = quad->packed_xy[2];
        xy3 = quad->packed_xy[3];
        packet = graphics_append_native_gouraud_quad(ordering, packet, colors[0], colors[1], colors[2], colors[3], xy0, xy1, xy2, xy3);
    }
    packet = scr_append_opaque_backdrop(ordering, packet, 0);
    work_memory.packet_cursor = packet;
    return packet;
}

uint32 selection_scr_update(void)
{
    SELECTION_SCENE_STATE *scene = work_resource_scene_views().selection;
    UI_PACKET_BANK packet_bank;
    const UI_PACKET_BANK *saved_bank;
    SELECTION_PLAYER_STATE *selection_control;
    MATCH_SESSION *context = &match_control.session;
    uint32 mode;
    uint32 side;
    uint32 val;
    uint32 first;
    uint32 second;
    uint32 bank;
    uint32 saved_packet;
    uint32 packet;
    uint32 *ordering;
    uint32 fade;
    sint32 phase;

    FUNCTION_MARKER(0x80055590, "SLUS_004.02");
    phase = (sint16)game_flow.phase;
    if (phase && !scene->flow.fade_mode && game_flow_poll_frontend_reset())
    {
        return 1;
    }
    phase = (sint16)game_flow.phase;
    switch (phase)
    {
        case 0:
            val = frame_clock_set_manual(0);
            game_flow.phase = (uint16)1;
            return val;
        case 1:
            mode = context->mode;
            scene->flow.fade_mode = 1;
            scene->flow.fade_level = 0;
            scene->flow.idle_ticks = 0;
            scene->flow.background_scroll = 0;
            scene->flow.label_scroll = 0;
            scene->flow.mode = mode;
            for (side = 0; side < 2; ++side)
            {
                selection_control = &scene->players[side];
                selection_control->phase = (0);
                selection_control->side = (side);
                val = game_settings.cursor[side];
                selection_control->last_packed_character = (val);
                selection_scr_update_player(context, side);
            }
            if (context->mode == 7)
                ball_init_selection_view();
            music_play(1, 0);
            sound_stop_unreserved_voices(0);
            game_flow.phase = (uint16)2;
            break;
        case 2:
            first = selection_scr_update_player(context, 0);
            second = selection_scr_update_player(context, 1);
            if (first & second)
                game_flow.phase = (uint16)3;
            break;
        case 3:
            selection_scr_publish(context);
            first = context->selection_layout;
            second = context->selection_phase;
            game_flow.scr = (uint16)first;
            game_flow.phase = (uint16)second;
            break;
        default:
            break;
    }
    bank = frame_clock.draw_bank;
    saved_packet = work_memory.packet_cursor;
    saved_bank = work_memory.ui_packet_bank;
    val = scene->flow.fade_mode;
    packet_bank = work_resource_scene_views().selection_packets[bank];
    work_memory.ui_packet_bank = &packet_bank;
    packet = 0;
    work_memory.packet_cursor = 0;
    if (val == 1)
    {
        ordering = graphics_ui_ordering_entry(0);
        fade = scene->flow.fade_level;
        packet = scr_append_fade(ordering + 7, packet, fade);
        fade += 16;
        work_memory.packet_cursor = packet;
        if ((sint32)fade >= 257)
            scene->flow.fade_mode = 0;
        scene->flow.fade_level = fade;
    }
    mode = scene->flow.mode;
    switch (mode)
    {
        case 0:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        case 8:
            text_render_native(selection_versus_format, (uint32)7, (uint32)2, (uint32)161, (uint32)348);
            break;
        case 1:
            selection_scr_draw_result_options();
            selection_scr_draw_versus_scores(context);
            break;
        case 7:
            ball_draw_selection();
            break;
        default:
            break;
    }
    selection_scr_draw_teams();
    selection_scr_draw_cursors();
    selection_scr_draw_player_labels();
    selection_scr_draw_help();
    selection_scr_draw_roster();
    selection_scr_draw_background();
    work_memory.ui_packet_bank = saved_bank;
    work_memory.packet_cursor = saved_packet;
    return 0x800B0000;
}

static uint32 selection_scr_draw_result_options(void)
{
    SELECTION_SCENE_STATE *scene = work_resource_scene_views().selection;
    SELECTION_LAYOUT *rec_layout;
    SELECTION_PLAYER_STATE *rec_control;
    uint32 *ordering;
    uint32 packet;
    uint32 side;
    uint32 pos;
    uint32 target;
    uint32 y;
    uint32 type;
    uint32 x;
    uint32 sel;
    uint8 *suffix;
    uint8 *text_buffer = render_workspace.text_buffer;
    const uint8 *text;

    FUNCTION_MARKER(0x800B2D3C, "SLUS_004.02-BNS-logical-00");
    ordering = graphics_ui_ordering_entry(28);
    packet = work_memory.packet_cursor;
    for (side = 0; side < 2; ++side)
    {
        rec_control = &scene->players[side];
        rec_layout = &scene->players[side].layout;
        pos = rec_control->result_cur_x;
        target = rec_control->result_target_x;
        if (pos != target)
        {
            if ((sint32)target < (sint32)pos)
            {
                if ((sint32)(pos - target) < 24)
                    pos = target;
                else
                    pos -= 24;
            }
            else
            {
                if ((sint32)(target - pos) < 24)
                    pos = target;
                else
                    pos += 24;
            }
        }
        y = rec_layout->setting_panel_y;
        type = rec_control->result_setting;
        x = rec_layout->reverse_setting;
        rec_control->result_cur_x = (pos);
        sel = scene->players[side].phase == 4;
        packet = selection_scr_draw_result_setting(ordering, packet, pos, y, x, type, sel);
    }
    work_memory.packet_cursor = packet;
    suffix = text_copy_to_buffer(text_buffer, text_format_prefix);
    for (side = 0; side < 2; ++side)
    {
        rec_control = &scene->players[side];
        rec_layout = &scene->players[side].layout;
        x = (sint16)rec_layout->setting_prefix_x;
        pos = rec_control->result_cur_x;
        y = (sint16)rec_layout->setting_prefix_y;
        x += pos;
        text_copy_to_buffer(suffix, selection_text_800b06cc);
        text_render_native(text_buffer, (uint32)5, (uint32)0, x, y);
        y = (sint16)rec_layout->setting_name_y;
        type = rec_control->result_setting;
        x = (sint16)rec_layout->setting_name_x;
        pos = rec_control->result_cur_x;
        text = selection_result_names[type];
        x += pos;
        text_copy_to_buffer(suffix, text);
        text_render_native(text_buffer, (uint32)6, (uint32)0, x, y);
    }
    return 0;
}

static uint32 selection_scr_draw_team_panels(uint32 *ordering, uint32 packet)
{
    SELECTION_SCENE_STATE *scene = work_resource_scene_views().selection;
    uint32 side;
    uint32 x;
    uint32 y;

    FUNCTION_MARKER(0x800B31B4, "SLUS_004.02-BNS-logical-00");
    for (side = 0; side < 2; ++side)
    {
        y = scene->players[side].team_y;
        x = (uint16)scene->players[side].team_x;
        packet = graphics_append_native_three_word_packet(ordering, packet, 0x62000000, x | (y << 16), 0x00800090);
    }
    return graphics_append_native_draw_mode(ordering, packet, 0);
}

static uint32 selection_scr_set_ball_layout(uint32 side)
{
    SELECTION_SCENE_STATE *scene = work_resource_scene_views().selection;
    SELECTION_LAYOUT *layout;
    SELECTION_PLAYER_STATE *selection_control;
    uint32 x;
    uint32 y;
    uint32 extent;
    uint32 offset;

    FUNCTION_MARKER(0x800B5788, "SLUS_004.02-BNS-logical-03");
    selection_control = &scene->players[side];
    layout = &scene->players[side].layout;
    x = layout->result_team_x;
    y = layout->result_team_y;
    extent = layout->idle_setting_x;
    selection_control->result_setting = (6);
    offset = layout->active_setting_x;
    selection_control->team_x = (x);
    selection_control->team_y = (y);
    selection_control->result_target_x = (extent);
    selection_control->result_cur_x = (extent);
    offset += side ? 40 : (uint32)-40;
    layout->active_setting_x = (uint16)offset;
    return offset;
}

static void selection_scr_load_layout(uint32 side)
{
    SELECTION_SCENE_STATE *scene = work_resource_scene_views().selection;
    SELECTION_LAYOUT *layout = &scene->players[side].layout;
    uint32 field;
    uint32 *words[4] = {&layout->cursor_flags, &layout->cursor_uv, &layout->confirmed_uv, &layout->default_packed_character};
    uint16 *coords[18] = {&layout->cursor_x_offset, &layout->confirmed_cursor_x_offset, &layout->label_x, &layout->label_y, &layout->single_team_x, &layout->single_team_y, &layout->result_team_x, &layout->result_team_y, &layout->reverse_setting, &layout->active_setting_x, &layout->idle_setting_x, &layout->setting_panel_y, &layout->setting_prefix_x, &layout->setting_prefix_y, &layout->setting_name_x, &layout->setting_name_y, &layout->team_mode_x, &layout->team_mode_y};
    FUNCTION_MARKER(0x8004CCF4, "SLUS_004.02");
    for (field = 0; field < 4; ++field)
        *words[field] = selection_layout_words[side][field];
    for (field = 0; field < 18; ++field)
        *coords[field] = selection_layout_coords[side][field];
}

static const uint32 selection_overlay_portrait_sections[4][3] = {
    {0x0000001E, 0x000000A2, 0x0000003C},
    {0x0000001E, 0x000000B0, 0x0000002E},
    {0x00000000, 0x000000C0, 0x0000003C},
    {0x00000000, 0x000000CE, 0x0000002E},
};

static const uint32 selection_overlay_portrait_shades[4] = {
    0x00000008,
    0x00000100,
    0x00000100,
    0x00000010,
};

static const uint8 selection_overlay_background_rows[8][8] = {
    {1, 1, 1, 1, 1, 1, 1, 1},
    {1, 1, 1, 1, 1, 1, 1, 1},
    {0, 4, 5, 5, 5, 5, 5, 5},
    {8, 8, 8, 0, 2, 3, 3, 3},
    {6, 6, 6, 6, 6, 6, 6, 6},
    {7, 7, 7, 7, 7, 7, 7, 7},
    {7, 7, 7, 7, 7, 7, 7, 7},
    {0, 0, 0, 0, 0, 0, 0, 0},
};

static const uint32 selection_overlay_background_texs[10] = {
    0x7CE00000,
    0x7CE10030,
    0x7CE20060,
    0x7CE30090,
    0x7CE400C0,
    0x7CE54000,
    0x7CE64030,
    0x7CE74060,
    0x7CE84090,
    0x7CE940C0,
};

typedef struct SELECTION_DECORATION
{
    uint16 mode;
    uint16 x;
    uint16 y;
    uint16 width;
    uint16 height;
    uint16 u;
    uint16 v;
    uint16 clut;
} SELECTION_DECORATION;

static const SELECTION_DECORATION selection_overlay_decorations[2][17] = {
    {
     {0, 0, 0, 12, 86, 560, 0, 31776},
     {0, 0, 244, 6, 78, 564, 0, 31776},
     {0, 0, 322, 184, 34, 512, 171, 31781},
     {0, 23, 320, 144, 31, 512, 0, 31778},
     {0, 0, 340, 24, 62, 512, 31, 31779},
     {0, 24, 356, 160, 8, 518, 47, 31779},
     {0, 0, 404, 12, 76, 512, 95, 31780},
     {0, 12, 440, 172, 40, 515, 131, 31780},
     {0, 356, 0, 12, 86, 624, 0, 31776},
     {0, 362, 244, 6, 78, 628, 0, 31776},
     {0, 184, 322, 184, 34, 576, 171, 31845},
     {0, 199, 320, 144, 31, 576, 0, 31842},
     {0, 344, 340, 24, 62, 616, 31, 31843},
     {0, 184, 356, 160, 8, 576, 47, 31843},
     {0, 356, 404, 12, 76, 619, 95, 31844},
     {0, 184, 440, 172, 40, 576, 131, 31844},
     {65535, 0, 0, 0, 0, 0, 0, 0},
     },
    {
     {0, 0, 0, 12, 86, 568, 0, 31777},
     {0, 0, 210, 6, 78, 572, 0, 31777},
     {0, 0, 288, 184, 34, 512, 205, 31782},
     {0, 23, 286, 144, 31, 512, 0, 31778},
     {0, 0, 306, 24, 62, 512, 31, 31779},
     {0, 24, 322, 160, 8, 518, 47, 31779},
     {0, 0, 424, 12, 76, 512, 95, 31780},
     {0, 12, 460, 172, 40, 515, 131, 31780},
     {0, 356, 0, 12, 86, 632, 0, 31777},
     {0, 362, 210, 6, 78, 636, 0, 31777},
     {0, 184, 288, 184, 34, 576, 205, 31846},
     {0, 199, 286, 144, 31, 576, 0, 31842},
     {0, 344, 306, 24, 62, 616, 31, 31843},
     {0, 184, 322, 160, 8, 576, 47, 31843},
     {0, 356, 424, 12, 76, 619, 95, 31844},
     {0, 184, 460, 172, 40, 576, 131, 31844},
     {65535, 0, 0, 0, 0, 0, 0, 0},
     },
};

static uint32 selection_overlay_draw_portrait_seg(uint32 *ordering, uint32 packet, uint32 top_shade, uint32 bottom_shade, uint32 x, uint32 y, uint32 width, uint32 height, uint32 u, uint32 v, uint32 tex_width, uint32 tex_height, uint32 clut, uint32 page)
{
    uint32 top_color;
    uint32 bottom_color;
    uint32 xy[4];
    uint32 uv_top;
    uint32 uv_right;
    uint32 uv_bottom;
    uint32 right;
    uint32 bottom;
    FUNCTION_MARKER(0x8010ED6C, "SLUS_004.02-BNS-logical-04");
    top_color = graphics_scale_rgb(0x7F7F7F, top_shade);
    bottom_color = graphics_scale_rgb(0x7F7F7F, bottom_shade);
    if (top_shade == bottom_shade && top_shade == 0)
        return packet;
    right = (x + width) & 0xFFFF;
    bottom = (y + height) << 16;
    xy[0] = (x & 0xFFFF) | (y << 16);
    xy[1] = right | (y << 16);
    xy[2] = (x & 0xFFFF) | bottom;
    xy[3] = right | bottom;
    uv_top = (u & 255) | ((v & 255) << 8);
    uv_right = ((u + tex_width) & 255) | ((v & 255) << 8);
    bottom = ((v + tex_height) & 255) << 8;
    uv_bottom = (u & 255) | bottom | ((((u + tex_width) & 255) | bottom) << 16);
    if (top_shade == bottom_shade)
    {
        if ((sint32)top_shade >= 256)
            return graphics_append_native_textured_quad(ordering, packet, 0x2D000000, xy[0], xy[1], xy[2], xy[3], uv_top | (clut << 16), uv_right | (page << 16), uv_bottom);
        packet = graphics_append_native_textured_quad(ordering, packet, top_color | 0x2E000000, xy[0], xy[1], xy[2], xy[3], uv_top | (clut << 16), uv_right | ((page | 0x20) << 16), uv_bottom);
        return graphics_append_native_textured_quad(ordering, packet, top_color | 0x2E000000, xy[0], xy[1], xy[2], xy[3], uv_top | 0x7FD00000, uv_right | ((page | 0x40) << 16), uv_bottom);
    }
    packet = graphics_append_gouraud_textured_quad(ordering, packet, top_color | 0x3E000000, top_color, bottom_color, bottom_color, xy[0], xy[1], xy[2], xy[3], uv_top | (clut << 16), uv_right | ((page | 0x20) << 16), uv_bottom);
    return graphics_append_gouraud_textured_quad(ordering, packet, top_color | 0x3E000000, top_color, bottom_color, bottom_color, xy[0], xy[1], xy[2], xy[3], uv_top | 0x7FD00000, uv_right | ((page | 0x40) << 16), uv_bottom);
}

static uint32 selection_overlay_draw_portraits(void)
{
    uint32 packet;
    uint32 *ordering;
    uint32 side;
    SELECTION_OVERLAY_PLAYER *player;
    uint32 x;
    uint32 y;
    uint32 u;
    uint32 v;
    uint32 width;
    uint32 timer;
    uint32 scale;
    uint32 clut;
    uint32 character;
    uint32 costume;
    uint32 page;
    uint32 portrait_style;
    uint32 prev;
    uint32 next;
    const uint32 *section_heights;
    uint32 section;
    uint32 remaining;
    uint32 top_shade;
    uint32 bottom_shade;
    uint32 boundary;
    uint32 consumed;
    uint32 step;
    uint32 clut_step;
    uint32 top_color;
    uint32 bottom_color;
    uint32 xy[4];
    uint32 uv[3];
    uint32 bottom;
    FUNCTION_MARKER(0x8010F140, "SLUS_004.02-BNS-logical-04");
    packet = work_memory.packet_cursor;
    ordering = graphics_ui_ordering_entry(0);
    for (side = 0; side < 2; ++side)
    {
        player = &selection_overlay_players[side];
        x = player->tex.portrait_x;
        y = selection_overlay_control.layout.portrait_y;
        u = player->tex.image_x;
        v = player->tex.image_y;
        u = (u << 1) & 127;
        width = 126;
        if (player->portrait_flip == 1)
        {
            x += 126;
            width = -126;
        }
        timer = player->portrait_reveal_ticks;
        scale = 32;
        if (timer != 0)
        {
            scale -= timer;
            player->portrait_reveal_ticks = (timer - 1);
        }
        boundary = 64;
        consumed = 0;
        clut = player->tex.clut;
        character = player->cached_character;
        costume = player->cached_costume;
        page = player->tex.page;
        portrait_style = ui_portrait_style(character, (sint32)costume);
        prev = selection_overlay_portrait_shades[0];
        section_heights = selection_overlay_portrait_sections[(uint8)portrait_style >> 6];
        for (section = 0; section < 3; ++section)
        {
            top_shade = prev * scale;
            next = selection_overlay_portrait_shades[section + 1];
            bottom_shade = next * scale;
            prev = next;
            top_shade = ((sint32)top_shade >> 5);
            remaining = section_heights[section];
            bottom_shade = ((sint32)bottom_shade >> 5);
            while (remaining != 0)
            {
                clut_step = 0;
                step = remaining;
                if (boundary < consumed + remaining)
                {
                    clut_step = 4;
                    step = boundary - consumed;
                    boundary += 64;
                }
                if (step != 0)
                {
                    if ((uint8)portrait_style == 21)
                    {
                        top_color = graphics_scale_rgb(0x7F7F7F, top_shade);
                        bottom_color = graphics_scale_rgb(0x7F7F7F, bottom_shade);
                        xy[0] = (x & 0xFFFF) | (y << 16);
                        xy[1] = ((x + width) & 0xFFFF) | (y << 16);
                        xy[2] = (x & 0xFFFF) | ((y + step) << 16);
                        xy[3] = ((x + width) & 0xFFFF) | ((y + step) << 16);
                        uv[0] = u | ((v & 255) << 8) | (clut << 16);
                        uv[1] = (u + 125) | ((v & 255) << 8) | ((page | 0x40) << 16);
                        bottom = ((v + step) & 255) << 8;
                        uv[2] = u | bottom | (((u + 125) | bottom) << 16);
                        if (top_shade != bottom_shade)
                            packet = graphics_append_gouraud_textured_quad(ordering, packet, top_color | 0x3E000000, top_color, bottom_color, bottom_color, xy[0], xy[1], xy[2], xy[3], uv[0], uv[1], uv[2]);
                        else if (bottom_shade != 0)
                            packet = graphics_append_native_textured_quad(ordering, packet, top_color | 0x2E000000, xy[0], xy[1], xy[2], xy[3], uv[0], uv[1], uv[2]);
                    }
                    else
                        packet = selection_overlay_draw_portrait_seg(ordering, packet, top_shade, bottom_shade, x, y, width, step, u, v, 125, step, clut, page);
                }
                y += step;
                v += step;
                remaining -= step;
                clut += clut_step;
                consumed += step;
            }
        }
    }
    work_memory.packet_cursor = packet;
    return 0x800B0000;
}

static uint32 selection_overlay_draw_background(void)
{
    uint32 first;
    uint32 second;
    uint32 *ordering;
    uint32 packet;
    uint32 frame;
    uint32 y;
    uint32 scroll;
    uint32 shift;
    uint32 crop;
    uint32 height;
    uint32 tile_row;
    const uint8 *table;
    uint32 x;
    uint32 width;
    uint32 inset;
    uint32 idx;
    uint32 tex;
    PSX_RECT rect;
    FUNCTION_MARKER(0x8010FC80, "SLUS_004.02-BNS-logical-04");
    first = ((uint32)(uint16)render_viewport.x | ((uint32)(uint16)render_viewport.y << 16));
    second = ((uint32)(uint16)render_viewport.w | ((uint32)(uint16)render_viewport.h << 16));
    rect.x = (sint16)first;
    rect.y = (sint16)(first >> 16);
    rect.w = (sint16)second;
    rect.h = (sint16)(second >> 16);
    ordering = graphics_ui_ordering_entry(0);
    packet = work_memory.packet_cursor;
    packet = graphics_append_native_draw_area(ordering, packet, &rect);
    frame = frame_clock.sampled_tick;
    y = render_viewport.y;
    scroll = 0u - (frame << 7);
    shift = ((sint32)scroll >> 4);
    crop = (64 - shift) & 63;
    height = 64 - crop;
    tile_row = 7 - (uint32)((sint32)(shift - 1) >> 6);
    selection_overlay_control.background_scroll = (scroll);
    hd_ui_translate(0.0f, 0.0f, 0.0f, 8.0f);
    while ((sint32)y < 341)
    {
        table = selection_overlay_background_rows[tile_row & 7];
        x = 0;
        inset = 8;
        width = 40;
        for (idx = 0; idx < 8; ++idx)
        {
            tex = *table++;
            tex = selection_overlay_background_texs[tex];
            uint32 native_tex = tex + inset;
            const void *native_packet = ui_packet_read(packet, sizeof(SPRT));

            hd_ui_backdrop_region((uint16)tex, 48, 64, 0);
            if (inset != 0)
                tex += inset;
            if (crop != 0)
                tex += crop << 8;
            packet = graphics_append_native_four_word_packet(ordering, packet, 0x65000000, (x & 0xFFFF) | (y << 16), width | (height << 16), tex);
            hd_capture_ui_rectangle(native_packet, sizeof(SPRT), 0x65000000, (x & 0xffff) | ((y - crop) << 16), width | (64 << 16), native_tex, 0, 1);
            x += width;
            width = 48;
            inset = 0;
        }
        y += height;
        height = 64;
        crop = 0;
        ++tile_row;
    }
    hd_ui_backdrop_end();
    hd_ui_translate(0.0f, 0.0f, 0.0f, 0.0f);
    packet = graphics_append_native_draw_mode(ordering, packet, 24);
    first = ((uint16)render_viewport.y);
    second = (uint16)selection_overlay_control.layout.content_bottom_y;
    rect.h = (sint16)(second - first);
    packet = graphics_append_native_draw_area(ordering, packet, &rect);
    packet = spr_draw_tex_rect(ordering, packet, 128, 58, 110, 32, 0x24D, 0x112, 0x7CA4, 0);
    packet = spr_draw_tex_rect(ordering, packet, 84, 98, 198, 14, 0x242, 0x13A, 0x7CA4, 0);
    packet = spr_draw_tex_rect(ordering, packet, 128, 120, 112, 30, 0x24D, 0x150, 0x7CA4, 0);
    y = selection_overlay_control.layout.content_bottom_y;
    packet = graphics_append_native_three_word_packet(ordering, packet, 0x60000000, 0, (y << 16) | 368);
    work_memory.packet_cursor = packet;
    return packet;
}

static uint32 selection_overlay_draw_decorations(void)
{
    uint32 packet;
    uint32 alternate;
    uint32 *ordering;
    const SELECTION_DECORATION *decoration;
    uint32 y;
    uint32 color;
    FUNCTION_MARKER(0x8010FB34, "SLUS_004.02-BNS-logical-04");
    packet = work_memory.packet_cursor;
    alternate = selection_overlay_control.alternate_layout;
    ordering = graphics_ui_ordering_entry(0);
    decoration = selection_overlay_decorations[alternate != 0];
    while (decoration->mode != 0xFFFF)
    {
        packet = spr_draw_tex_rect(ordering, packet, decoration->x, decoration->y, decoration->width, decoration->height, decoration->u, decoration->v, decoration->clut, decoration->mode);
        ++decoration;
    }
    y = selection_overlay_control.layout.content_bottom_y;
    alternate = selection_overlay_control.alternate_layout;
    y = (y + 16) << 16;
    color = alternate != 0 ? 208 : 0;
    packet = graphics_append_native_gouraud_quad(ordering, packet, 0x38000000, 0, color, color, y, y | 368, 0x01E00000, 0x01E00170);
    work_memory.packet_cursor = packet;
    return packet;
}

typedef struct SELECTION_OVERLAY_EFFECT
{
    uint16 active;
    uint16 phase;
    uint16 x;
    uint16 y;
    uint16 oy;
    uint16 start_tick;
    uint32 level;
    uint32 speed;
} SELECTION_OVERLAY_EFFECT;

static SELECTION_OVERLAY_EFFECT selection_overlay_effects[64];

static uint32 selection_overlay_draw_effect(uint32 *ordering, uint32 packet, SELECTION_OVERLAY_EFFECT *effect)
{
    uint32 phase;
    uint32 frame;
    uint32 level;
    uint32 speed;
    uint32 elapsed;
    uint32 y;
    uint32 x;
    uint32 color;
    uint32 high;
    uint32 points[4];
    FUNCTION_MARKER(0x8010EA00, "SLUS_004.02-BNS-logical-04");
    phase = effect->phase;
    if (phase == 0)
    {
        frame = (uint16)frame_clock.sampled_tick;
        phase = effect->phase;
        effect->level = (96);
        effect->start_tick = ((uint16)frame);
        effect->phase = ((uint16)(phase + 1));
        effect->speed = ((random_next_effect() & 3) + 4);
    }
    else if (phase != 1)
        return packet;
    level = effect->level;
    speed = effect->speed;
    frame = (uint16)frame_clock.sampled_tick;
    elapsed = frame - effect->start_tick;
    effect->level = (level - speed);
    y = effect->oy - (elapsed << 4);
    effect->y = ((uint16)y);
    if ((sint16)y + 160 < 0)
    {
        effect->active = (uint16)0;
        return packet;
    }
    level = effect->level;
    if ((sint32)level <= 0)
    {
        effect->active = (uint16)0;
        return packet;
    }
    level &= 255;
    high = level << 16;
    y = (sint16)effect->y;
    x = effect->x;
    points[0] = x | (y << 16);
    x = (sint16)effect->x;
    y = (sint16)effect->y;
    points[1] = ((x + 1) & 0xFFFF) | (y << 16);
    y = (sint16)effect->y;
    x = effect->x;
    points[2] = x | ((y + 160) << 16);
    color = level | (level << 8) | high;
    x = (sint16)effect->x;
    y = (sint16)effect->y;
    points[3] = ((x + 1) & 0xFFFF) | ((y + 160) << 16);
    packet = graphics_append_native_gouraud_quad(ordering, packet, color | 0x3A000000, color, high, high, points[0], points[1], points[2], points[3]);
    return graphics_append_native_draw_mode(ordering, packet, 32);
}

static uint32 selection_overlay_draw_effects(void)
{
    uint32 packet;
    uint32 frame;
    uint32 *ordering;
    uint32 quadrant;
    SELECTION_OVERLAY_PLAYER *player;
    SELECTION_OVERLAY_EFFECT *effect;
    SELECTION_OVERLAY_EFFECT *candidate;
    uint32 idx;
    uint32 val;
    uint32 x;
    uint32 y;
    uint32 first;
    uint32 second;
    PSX_RECT rect;
    FUNCTION_MARKER(0x8010EB94, "SLUS_004.02-BNS-logical-04");
    packet = work_memory.packet_cursor;
    frame = selection_overlay_control.frame;
    ordering = graphics_ui_ordering_entry(0);
    if ((frame & 3) == 0)
    {
        quadrant = (frame >> 3) & 3;
        quadrant = ((quadrant << 1) | (quadrant >> 1)) & 3;
        player = &selection_overlay_players[(frame >> 2) & 1];
        effect = 0;
        for (idx = 0; idx < 64; ++idx)
        {
            candidate = &selection_overlay_effects[idx];
            if (candidate->active == 0)
            {
                candidate->phase = 0;
                effect = candidate;
                break;
            }
        }
        if (effect != 0)
        {
            val = random_next_effect();
            val = (quadrant << 10) | ((val >> 2) & 1023);
            effect->active = 1;
            x = player->tex.portrait_x;
            effect->x = (uint16)(x + ((val * 126) >> 12));
            y = (uint16)selection_overlay_control.layout.label_and_effect_y;
            effect->oy = (uint16)y;
            effect->y = (uint16)y;
        }
    }
    first = ((uint32)(uint16)render_viewport.x | ((uint32)(uint16)render_viewport.y << 16));
    second = ((uint32)(uint16)render_viewport.w | ((uint32)(uint16)render_viewport.h << 16));
    rect.x = (sint16)first;
    rect.y = (sint16)(first >> 16);
    rect.w = (sint16)second;
    rect.h = (sint16)(second >> 16);
    packet = graphics_append_native_draw_area(ordering, packet, &rect);
    for (idx = 0; idx < 64; ++idx)
    {
        effect = &selection_overlay_effects[idx];
        val = effect->active;
        if (val == 1)
            packet = selection_overlay_draw_effect(ordering, packet, effect);
    }
    y = (uint16)selection_overlay_control.layout.content_bottom_y;
    val = ((uint16)render_viewport.y);
    rect.h = (sint16)(y - 18 - val);
    packet = graphics_append_native_draw_area(ordering, packet, &rect);
    work_memory.packet_cursor = packet;
    return packet;
}

static uint32 selection_overlay_update(void)
{
    sint32 phase;
    uint32 val;
    uint32 other;
    uint32 side;
    uint32 offset;
    uint32 words[4];
    uint32 saved_packet;
    const UI_PACKET_BANK *saved_bank;
    UI_PACKET_BANK bank;
    uint32 frame;
    uint32 *ordering;
    uint32 packet;
    uint32 numerator;
    uint32 denominator;
    uint32 quotient;
    PSX_RECT rect;
    FUNCTION_MARKER(0x8010FF4C, "SLUS_004.02-BNS-logical-04");
    if ((sint16)game_flow.phase > 0 && (sint32)selection_overlay_control.frame >= 3 && game_flow_poll_frontend_reset() != 0)
        return 1;
    phase = (sint16)game_flow.phase;
    if (phase == 0)
    {
        resource_cache_invalidate(20);
        actor_motion_invalidate(1);
        tim_load_archive(selection_texs.data, selection_texs.bytes, NULL);
        selection_overlay_control.background_scroll = 0;
        selection_overlay_control.mode = (match_control.session.mode);
        selection_navigation_build();
        sound_stop_unreserved_voices(0);
        music_play(1, 0);
        selection_overlay_control.layout = selection_overlay_layouts[selection_overlay_control.alternate_layout];
        selection_overlay_control.frame = (0);
        selection_overlay_control.redraw_ticks = (2);
        for (side = 0; side < 2; ++side)
        {
            selection_overlay_players[side].portrait_flip = selection_overlay_portrait_flip_defaults[side];
            selection_overlay_players[side].phase = 0;
            val = game_settings.cursor[side];
            selection_overlay_players[side].saved_character = (val >> 2);
            selection_overlay_players[side].saved_costume = (val & 3);
            selection_overlay_update_player(side);
        }
        for (offset = 0; offset < 64; ++offset)
        {
            selection_overlay_effects[offset].active = 0;
            selection_overlay_effects[offset].phase = 0;
        }
        game_flow.phase = (uint16)1;
    }
    else if (phase == 1)
    {
        val = selection_overlay_control.selection_countdown;
        if ((sint32)val > 0)
            selection_overlay_control.selection_countdown = (val - 1);
        val = selection_overlay_update_player(0) != 0;
        other = selection_overlay_update_player(1);
        if (val != 0 && other != 0)
            game_flow.phase = (uint16)2;
    }
    else if (phase == 2)
    {
        selection_overlay_publish(&match_control.session);
        val = match_control.session.selection_layout;
        other = match_control.session.selection_phase;
        game_flow.scr = ((uint16)val);
        game_flow.phase = ((uint16)other);
    }
    selection_overlay_update_portrait();
    frame = frame_clock.draw_bank;
    saved_packet = work_memory.packet_cursor;
    saved_bank = work_memory.ui_packet_bank;
    val = selection_overlay_control.frame;
    if ((sint32)val >= 3)
    {
        if (!gpu_register_packet_range(selection_overlay_packets, sizeof(selection_overlay_packets)))
            abort();
        bank.words = selection_overlay_packets[frame];
        bank.size = sizeof(selection_overlay_packets[0]);
        work_memory.ui_packet_bank = &bank;
        work_memory.packet_cursor = 0;
        selection_overlay_draw_effects();
        selection_overlay_draw_portraits();
        selection_overlay_draw_extra_prompt();
        numerator = selection_overlay_control.selection_countdown;
        denominator = selection_overlay_control.countdown_period;
        numerator += denominator - 1;
        if (denominator == 0)
            quotient = (sint32)numerator < 0 ? 1 : 0xFFFFFFFF;
        else if (numerator == 0x80000000 && denominator == 0xFFFFFFFF)
            quotient = numerator;
        else
            quotient = ((sint32)numerator / (sint32)denominator);
        val = selection_overlay_control.layout.timer_y;
        other = selection_overlay_control.layout.timer_style;
        text_draw_two_digit_number(quotient, 184, val, other);
        selection_overlay_draw_labels();
        selection_overlay_draw_cursors();
        selection_overlay_draw_roster();
        selection_overlay_draw_decorations();
        val = selection_overlay_control.redraw_ticks;
        if ((sint32)val > 0)
        {
            if (val == 1 && phase == 1)
                frame_clock.retained_ui_y = -((sint32)selection_overlay_control.layout.content_bottom_y + 1);
            selection_overlay_control.redraw_ticks = (val - 1);
        }
        else
        {
            words[0] = ((uint32)(uint16)render_viewport.x | ((uint32)(uint16)render_viewport.y << 16));
            words[1] = ((uint32)(uint16)render_viewport.w | ((uint32)(uint16)render_viewport.h << 16));
            rect.x = (sint16)words[0];
            rect.y = (sint16)(words[0] >> 16);
            rect.w = (sint16)words[1];
            rect.h = (sint16)(words[1] >> 16);
            ordering = graphics_ui_ordering_entry(0);
            val = (uint16)selection_overlay_control.layout.content_bottom_y;
            other = ((uint16)render_viewport.y);
            packet = work_memory.packet_cursor;
            rect.h = (sint16)(val - other);
            packet = graphics_append_native_draw_area(ordering, packet, &rect);
            work_memory.packet_cursor = packet;
            // both initial draw banks have seeded the area below the content
            if (phase == 1)
            {
                frame_clock.rebuild_scene = FRAME_REBUILD_SELECTION;
                frame_clock.retained_ui_y = val + 1;
            }
        }
        selection_overlay_draw_portrait_backgrounds();
        selection_overlay_draw_background();
    }
    work_memory.ui_packet_bank = saved_bank;
    work_memory.packet_cursor = saved_packet;
    return 0;
}

static uint32 selection_overlay_restore_player(SELECTION_OVERLAY_PLAYER *player, uint32 side)
{
    uint32 mode;
    uint32 character;
    uint32 costume;
    uint32 idx;
    uint32 found;
    FUNCTION_MARKER(0x8010D900, "SLUS_004.02-BNS-logical-04");
    mode = match_selection_status(side);
    if (mode == 0)
    {
        character = 22;
        costume = 0;
    }
    else if (mode == 1)
    {
        character = match_control.sel_character[(side * 2) >> 1];
        costume = match_control.sel_costume[(side * 2) >> 1];
    }
    else
    {
        if (mode == 2)
        {
            character = player->saved_character;
            costume = player->saved_costume;
        }
        else
        {
            /* The reviewed controller getter returns only zero through three */
            character = match_control.sel_character[(side * 2) >> 1];
            costume = match_control.sel_costume[(side * 2) >> 1];
        }
        found = 0;
        if ((sint32)character < 22)
        {
            for (idx = 0; idx < 22; ++idx)
            {
                if (character == (uint32)selection_navigation[idx].character)
                {
                    player->navigation_idx = (idx);
                    found = 1;
                    break;
                }
            }
        }
        if (found == 0)
        {
            idx = player->tex.default_navigation;
            player->navigation_idx = (idx);
            character = selection_navigation[idx].character;
        }
    }
    player->cached_character = (22);
    player->character = (character);
    player->costume = (costume);
    player->cached_costume = (1);
    return 1;
}

static uint32 selection_overlay_accept_buttons(SELECTION_OVERLAY_PLAYER *player, uint32 buttons)
{
    MATCH_COSTUME_INPUT input;
    uint32 character;
    uint32 mask;
    uint32 extra = 0;
    uint32 costume;
    uint32 side;
    uint32 first;
    uint32 second;
    SELECTION_OVERLAY_PLAYER *other;
    FUNCTION_MARKER(0x8010DAB8, "SLUS_004.02-BNS-logical-04");
    character = player->character;
    mask = game_settings.costume_unlocks;
    if ((mask & ((uint32)1 << (character & 31))) != 0)
        extra = 0x810;
    if (((extra | 0xF0) & buttons) == 0 && selection_overlay_control.selection_countdown != 0)
        return 1;
    costume = (extra & buttons) != 0 ? 2 : ((buttons & 0x60) != 0);
    character = player->character;
    if ((sint32)character < 23)
    {
        player->costume = (costume);
        for (side = 0; side < 2; ++side)
        {
            first = selection_overlay_players[side].character;
            second = selection_overlay_players[side].costume;
            selection_overlay_players[side].choice.character = (first);
            selection_overlay_players[side].choice.costume = (second);
            first = selection_overlay_costume_rules[selection_overlay_players[side].phase][0];
            selection_overlay_players[side].choice.enabled = (first);
            second = selection_overlay_costume_rules[selection_overlay_players[side].phase][1];
            selection_overlay_players[side].choice.priority = (second);
        }
        other = &selection_overlay_players[0];
        if (other == player)
            other = &selection_overlay_players[1];
        input = (MATCH_COSTUME_INPUT){
            {&player->choice, &other->choice}
        };
        match_resolve_duplicate_costumes(&input);
        for (side = 0; side < 2; ++side)
        {
            first = selection_overlay_players[side].choice.character;
            second = selection_overlay_players[side].choice.costume;
            selection_overlay_players[side].character = (first);
            selection_overlay_players[side].costume = (second);
        }
        first = player->character;
        second = player->costume;
        player->saved_character = (first);
        player->saved_costume = (second);
        sound_play_effect(0, 0x50F4, 0);
    }
    return (sint32)character >= 22;
}

static uint32 selection_overlay_update_player(uint32 side)
{
    uint32 other_side = (side + 1) & 1;
    SELECTION_OVERLAY_PLAYER *player = &selection_overlay_players[side];
    SELECTION_OVERLAY_PLAYER *other = &selection_overlay_players[other_side];
    uint32 phase;
    uint32 val;
    uint32 pad;
    uint32 held;
    uint32 pressed;
    uint32 dir;
    uint32 idx;
    uint32 target;
    uint32 finished = 0;
    FUNCTION_MARKER(0x8010DC30, "SLUS_004.02-BNS-logical-04");
    phase = player->phase;
    switch (phase)
    {
        case 0:
            player->tex = selection_overlay_player_texs[side];
            player->name_width = (0);
            player->name_tex = (0);
            val = selection_overlay_control.available_character_count;
            val = (sint32)val >= 11 ? (val - 10) * 3 + 60 : 60;
            selection_overlay_control.countdown_period = (val);
            selection_overlay_control.selection_countdown = (val * 20);
            player->confirm_ticks = (0);
            player->portrait_reveal_ticks = (0);
            if (match_control.selection_retained[(side * 2) >> 1] != 0)
            {
                player->confirm_ticks = (90);
                player->portrait_reveal_ticks = (28);
            }
            selection_overlay_restore_player(player, side);
            val = selection_overlay_control.mode;
            if (val == 3 || val == 4 || val == 8)
                player->phase = (match_control.human_enabled[(side * 2) >> 1] != 0 ? 1 : 5);
            else if (val == 5)
                player->phase = (match_control.human_enabled[(side * 2) >> 1] != 0 ? 1 : 2);
            else
            {
                val = match_selection_status(side);
                if (val == 2)
                    player->phase = (1);
                else if (val == 3)
                    player->phase = (6);
                else
                    player->phase = (4);
            }
            break;
        case 1:
        case 3:
            pad = phase == 1 ? side : other_side;
            idx = player->navigation_idx;
            held = pad_input.repeated[(pad * 2) >> 1];
            pressed = pad_input.pressed[(pad * 2) >> 1];
            dir = (held & 0xAFFF) | (pressed & 0x5000);
            if ((dir & 0xA000) != 0)
                dir &= 0xA000;
            target = 22;
            if (dir == 0x2000)
                target = selection_navigation[idx].neighbor[3];
            else if (dir == 0x1000)
                target = selection_navigation[idx].neighbor[0];
            else if (dir == 0x4000)
                target = selection_navigation[idx].neighbor[1];
            else if (dir == 0x8000)
                target = selection_navigation[idx].neighbor[2];
            if (target != 22)
            {
                player->navigation_idx = (target);
                player->costume = (uint32)0;
                selection_overlay_control.redraw_ticks = (2);
                sound_play_effect(0, 0x55F5, 0);
            }
            idx = player->navigation_idx;
            val = selection_navigation[idx].character;
            player->character = (val);
            if (phase == 3)
            {
                pressed = pad_input.pressed[(pad * 2) >> 1];
                if ((pressed & 0x100) != 0)
                {
                    other->phase = (1);
                    player->phase = (2);
                    selection_overlay_control.redraw_ticks = (2);
                    player->character = (uint32)22;
                    player->costume = (uint32)0;
                    sound_play_effect(0, 0x50F4, 0);
                    break;
                }
            }
            pressed = pad_input.pressed[(pad * 2) >> 1];
            if (selection_overlay_accept_buttons(player, pressed) == 0)
            {
                player->confirm_ticks = (90);
                player->portrait_reveal_ticks = (28);
                player->phase = (phase == 1 ? 6 : 7);
            }
            break;
        case 2:
            if (other->phase == 6)
            {
                val = other->navigation_idx;
                player->phase = (3);
                player->navigation_idx = (val);
            }
            break;
        case 4:
            if (match_control.session.options.data.join_enabled != 0 && match_accept_challenger(side) != 0)
            {
                player->phase = (0);
                sound_play_effect(0, 0x49A1, 0);
            }
            else
                finished = 1;
            break;
        case 5:
            finished = 1;
            break;
        case 6:
        case 7:
            pad = phase == 6 ? side : other_side;
            if ((pad_input.pressed[(pad * 2) >> 1] & 0x800) != 0)
                player->confirm_ticks = (0);
            val = player->confirm_ticks;
            if ((sint32)val > 0)
                player->confirm_ticks = (val - 1);
            else
                finished = 1;
            break;
    }
    val = selection_overlay_cursor_rules[player->phase][0];
    player->cursor_style = (val);
    val = selection_overlay_cursor_rules[player->phase][1];
    player->label_kind = (val);
    return finished;
}

static uint32 selection_overlay_publish(MATCH_SESSION *state)
{
    uint32 side;
    SELECTION_OVERLAY_PLAYER *rec;
    uint32 character;
    uint32 costume;
    uint32 mode;
    uint32 copy;
    FUNCTION_MARKER(0x8010E328, "SLUS_004.02-BNS-logical-04");
    for (side = 0; side < 2; ++side)
    {
        rec = &selection_overlay_players[side];
        character = rec->saved_character;
        costume = rec->saved_costume;
        mode = state->mode;
        if (mode != 5 || match_control.human_enabled[(side * 2) >> 1] != 0)
        {
            game_settings.cursor[side] = (uint8)((character << 2) | (costume & 3));
            copy = match_control.human_enabled[(side * 2) >> 1] != 0;
        }
        else
            copy = 0;
        if (copy == 0)
            copy = selection_overlay_control.mode == 5;
        if (copy != 0)
        {
            match_control.sel_character[(side * 2) >> 1] = ((uint16)rec->saved_character);
            match_control.sel_costume[(side * 2) >> 1] = ((uint16)rec->saved_costume);
            match_control.selection_retained[(side * 2) >> 1] = (uint16)1;
            match_control.ai_enabled[(side * 2) >> 1] = 0;
        }
    }
    return 0;
}

static uint32 selection_portrait_scratch[TIM_DECOMPRESSED_LIMIT / sizeof(uint32)];

static void selection_overlay_update_portrait(void)
{
    uint32 frame;
    uint32 side;
    SELECTION_OVERLAY_PLAYER *player;
    uint32 prev;
    uint32 character;
    uint32 costume;
    uint32 desc;
    const ACTOR_CHARACTER_RECORD *rec;
    uint32 flags;
    uint32 first;
    uint32 flip;
    uint32 portrait;
    uint32 packed;
    uint32 clut_x;
    uint32 clut_y;
    uint32 image_x;
    uint32 image_y;
    uint32 bytes;
    uint32 size;
    const uint8 *compressed;
    uint8 *scratch = (uint8 *)selection_portrait_scratch;
    GpuTimImage image;
    FUNCTION_MARKER(0x8010E40C, "SLUS_004.02-BNS-logical-04");
    frame = selection_overlay_control.frame + 1;
    side = frame & 1;
    selection_overlay_control.frame = (frame);
    player = &selection_overlay_players[side];
    prev = player->cached_character;
    character = player->character;
    if (prev == character)
    {
        prev = player->cached_costume;
        costume = player->costume;
        if (prev == costume)
            return;
    }
    prev = player->character;
    costume = player->costume;
    player->cached_character = (character);
    player->cached_costume = (costume);
    desc = ui_portrait_style(prev, (sint32)costume);
    character = player->character;
    costume = player->costume;
    flags = (uint8)desc;
    rec = actor_get_character_rec(character, costume);
    first = rec->width;
    player->name_width = (first);
    first = rec->name_tex;
    flip = player->tex.flip;
    player->name_tex = (first);
    if (((flags & 0x20) != 0) != (flip == 1))
        player->portrait_flip = (player->cached_character != 22);
    else
        player->portrait_flip = (0);
    portrait = flags & 31;
    packed = player->tex.clut;
    clut_x = (packed & 63) << 4;
    clut_y = packed >> 6;
    ui_transition_cache_portrait(side, portrait);
    image_x = player->tex.image_x;
    image_y = player->tex.image_y;
    if (portrait >= sizeof(selection_portrait_assets) / sizeof(selection_portrait_assets[0]))
        return;
    bytes = selection_portrait_assets[portrait].bytes;
    compressed = selection_portrait_assets[portrait].data;
    size = tim_decompress(compressed, bytes, scratch);
    if (size < 8 || scratch[0] != 16 || scratch[1] || scratch[2] || scratch[3] || !gpu_decode_tim_body(scratch + 4, size - 4, &image) || !image.clut_data)
        abort();
    image.pixels.x = ((uint16)image_x);
    image.pixels.y = ((uint16)image_y);
    image.clut.x = ((uint16)clut_x);
    image.clut.y = ((uint16)clut_y);
    if (image.pixels.x || image.pixels.y)
        image_transfer_enqueue_upload(&image.pixels, (const uint32 *)image.pixel_data);
    if (image.clut.x || image.clut.y)
        image_transfer_enqueue_upload(&image.clut, (const uint32 *)image.clut_data);
}

static uint32 selection_overlay_draw_labels(void)
{
    uint32 *ordering;
    uint32 side;
    SELECTION_OVERLAY_PLAYER *control;
    uint32 x;
    uint32 kind;
    uint32 y;
    uint32 width;
    uint32 color;
    uint32 packet;
    uint32 tex;
    uint32 mode;
    const uint8 *native_label;
    uint32 end;
    FUNCTION_MARKER(0x8010E7DC, "SLUS_004.02-BNS-logical-04");
    ordering = graphics_ui_ordering_entry(0);
    for (side = 0; side < 2; ++side)
    {
        control = &selection_overlay_players[side];
        x = control->tex.label_x;
        kind = control->label_kind;
        y = selection_overlay_control.layout.label_and_effect_y;
        if (kind == 1 || kind == 2)
        {
            if (kind == 2)
            {
                color = selection_overlay_control.layout.join_label_style;
                scr_draw_pad_prompt(side, x, 34, color);
            }
            width = control->name_width;
            if (width != 0)
            {
                packet = work_memory.packet_cursor;
                tex = control->name_tex;
                tex = ((tex << 3) & 0x80) | ((tex & 15) << 12) | 0x7CA50000;
                packet = graphics_append_native_four_word_packet(ordering, packet, 0x65000000, ((x - (width >> 1)) & 0xFFFF) | (y << 16), (width & 0xFFFF) | 0x100000, tex);
                work_memory.packet_cursor = packet;
                packet = graphics_append_native_draw_mode(ordering, packet, 11);
                work_memory.packet_cursor = packet;
            }
        }
        else if (kind == 3)
        {
            mode = selection_overlay_control.mode;
            native_label = selection_overlay_mode_labels[mode];
            width = (uint32)strlen((const char *)native_label) * 13;
            x -= (uint32)((sint32)width >> 1);
            end = x + width;
            if ((sint32)x < 8)
            {
                x = 8;
                end = x + width;
            }
            if ((sint32)end >= 361)
                x = 360 - width;
            text_render_native_strings(selection_overlay_label_format, (uint32)5, (uint32)1, x, y - 30, native_label);
        }
    }
    return 0;
}

static uint32 selection_overlay_draw_cursors(void)
{
    uint32 *ordering;
    uint32 packet;
    uint32 side;
    SELECTION_OVERLAY_PLAYER *control;
    uint32 phase;
    uint32 layer;
    uint32 shade;
    const SELECTION_NAV_ROW *row;
    uint32 x;
    uint32 y;
    uint32 offset;
    uint32 color;
    uint32 tex;
    uint32 idx;
    uint32 *entry;
    uint32 xy;
    uint32 dimensions;
    FUNCTION_MARKER(0x8010F880, "SLUS_004.02-BNS-logical-04");
    ordering = graphics_ui_ordering_entry(4);
    packet = work_memory.packet_cursor;
    for (side = 0; side < 2; ++side)
    {
        control = &selection_overlay_players[side];
        phase = control->cursor_style;
        if (phase == 0)
            continue;
        if (phase == 1 || phase == 3)
        {
            layer = 2;
            shade = graphics_triangle_wave(frame_clock.sampled_tick << 4);
        }
        else
        {
            layer = 0;
            shade = 128;
        }
        row = &selection_navigation[control->navigation_idx];
        if (row->visible == 0)
            continue;
        x = row->x;
        y = row->y;
        offset = selection_overlay_control.layout.icon_y;
        x -= 2;
        y += offset;
        color = graphics_scale_rgb(0xFFFFFF, shade);
        phase = control->cursor_style;
        tex = control->tex.arrow_tex[(phase - 3) < 2];
        xy = control->tex.arrow_x;
        offset = selection_overlay_control.layout.arrow_y_offset;
        xy = ((x + xy) & 0xFFFF) | ((y + offset) << 16);
        packet = graphics_append_native_four_word_packet(ordering + 3, packet, color | 0x64000000, xy, 0x100014, tex);
        packet = graphics_append_native_draw_mode(ordering + 3, packet, 14);
        phase = selection_overlay_control.alternate_layout;
        tex = control->tex.cursor_tex[phase != 0];
        phase = control->cursor_style;
        if (phase - 3 < 2)
            tex = (tex & 0xFFFF) | 0x7CA90000;
        y += selection_overlay_control.layout.cursor_y_offset;
        for (idx = 0; idx < 2; ++idx)
        {
            entry = ordering + layer;
            if (idx == side)
                entry += 1;
            xy = (x & 0xFFFF) | (y << 16);
            dimensions = (selection_overlay_control.layout.cursor_height << 16) | 18;
            x += 18;
            packet = graphics_append_native_four_word_packet(entry, packet, color | 0x64000000, xy, dimensions, tex);
            packet = graphics_append_native_draw_mode(entry, packet, 25);
            tex = (tex & 0xFFFFFF00) | ((tex + 18) & 255);
        }
    }
    work_memory.packet_cursor = packet;
    return 0x800B0000;
}

static uint32 selection_overlay_draw_portrait_backgrounds(void)
{
    uint32 packet;
    uint32 *ordering;
    uint32 side;
    SELECTION_OVERLAY_PLAYER *player;
    uint32 character;
    uint32 costume;
    uint32 portrait_style;
    uint32 x;
    uint32 right;
    uint32 color;
    uint32 y;
    uint32 top;
    uint32 middle;
    uint32 bottom;
    FUNCTION_MARKER(0x8010F5DC, "SLUS_004.02-BNS-logical-04");
    packet = work_memory.packet_cursor;
    ordering = graphics_ui_ordering_entry(0);
    for (side = 0; side < 2; ++side)
    {
        player = &selection_overlay_players[side];
        character = player->cached_character;
        costume = player->cached_costume;
        portrait_style = ui_portrait_style(character, (sint32)costume);
        x = player->tex.portrait_x;
        color = portrait_style >> 8;
        right = (x + 126) & 0xFFFF;
        y = selection_overlay_control.layout.portrait_y;
        top = (y - 20) << 16;
        middle = (y + 208) << 16;
        packet = graphics_append_native_gouraud_quad(ordering, packet, 0x3A000000, 0, color, color, x | top, right | top, x | middle, right | middle);
        bottom = (y + 280) << 16;
        packet = graphics_append_native_gouraud_quad(ordering, packet, color | 0x3A000000, color, 0xC0C0C0, 0xC0C0C0, x | middle, right | middle, x | bottom, right | bottom);
        packet = graphics_append_native_draw_mode(ordering, packet, 32);
    }
    work_memory.packet_cursor = packet;
    return 0x800B0000;
}

static uint32 selection_overlay_draw_extra_prompt(void)
{
    uint32 packet;
    uint32 timer;
    uint32 *ordering;
    uint32 y;
    uint32 frame;
    uint32 shade;
    uint32 motion;
    uint32 color;
    FUNCTION_MARKER(0x8010E67C, "SLUS_004.02-BNS-logical-04");
    packet = work_memory.packet_cursor;
    timer = selection_overlay_control.extra_fighter_prompt_ticks;
    ordering = graphics_ui_ordering_entry(0);
    if (timer != 0)
    {
        y = selection_overlay_control.layout.content_bottom_y;
        selection_overlay_control.extra_fighter_prompt_ticks = (timer - 1);
        y = (y - 160) << 16;
        if ((sint32)selection_overlay_players[0].phase < 4 || (sint32)selection_overlay_players[1].phase < 4)
        {
            frame = frame_clock.sampled_tick;
            shade = (frame << 4) & 511;
            motion = frame & 31;
            if (shade >= 256)
                shade = 511 - shade;
            color = shade | (shade << 8) | (shade << 16) | 0x64000000;
            if (motion >= 17)
                motion = 31 - motion;
            float native_motion = (float)motion * 0.5f;
            uint32 previous = (frame - 1) & 31;
            if (previous >= 17)
                previous = 31 - previous;
            float native_previous = (float)previous * 0.5f;
            motion >>= 1;
            hd_ui_translate((float)motion - native_motion, 0, native_motion - native_previous, 0);
            packet = graphics_append_native_four_word_packet(ordering, packet, color, ((12 - motion) & 0xFFFF) | y, 0x10000A, 0x7E1500E0);
            hd_ui_translate(native_motion - (float)motion, 0, native_previous - native_motion, 0);
            packet = graphics_append_native_four_word_packet(ordering, packet, color, ((motion + 346) & 0xFFFF) | y, 0x10000A, 0x7E1500EA);
            hd_ui_translate(0, 0, 0, 0);
            packet = graphics_append_native_draw_mode(ordering, packet, 25);
        }
    }
    work_memory.packet_cursor = packet;
    return 0x800B0000;
}

static uint32 selection_overlay_draw_roster(void)
{
    uint32 packet;
    uint32 *ordering;
    uint32 y_offset;
    uint32 alternate;
    uint32 idx;
    const SELECTION_NAV_ROW *row;
    uint32 character;
    uint32 y;
    uint32 x;
    uint32 tex;
    uint32 page;
    FUNCTION_MARKER(0x8010F744, "SLUS_004.02-BNS-logical-04");
    packet = work_memory.packet_cursor;
    ordering = graphics_ui_ordering_entry(0);
    y_offset = selection_overlay_control.layout.icon_y;
    alternate = selection_overlay_control.alternate_layout;
    for (idx = 0; idx < 22; ++idx)
    {
        row = &selection_navigation[idx];
        if (row->visible == 0)
            continue;
        character = row->character;
        if ((sint32)character >= 22)
            continue;
        y = row->y;
        x = row->x;
        y += y_offset;
        if (alternate != 0)
            packet = spr_draw_portrait(ordering, packet, x, y, character << 2, 8);
        else
        {
            tex = selection_overlay_icon_uv[character];
            page = selection_overlay_icon_pages[character];
            packet = graphics_append_native_four_word_packet(ordering, packet, 0x65000000, (x & 0xFFFF) | (y << 16), 0x440020, tex);
            packet = graphics_append_native_draw_mode(ordering, packet, page);
        }
    }
    work_memory.packet_cursor = packet;
    return 0x800B0000;
}

typedef struct SELECTION_SETTING_SEGMENT
{
    uint8 width;
    uint16 sel_clut;
    uint16 unselected_clut;
} SELECTION_SETTING_SEGMENT;

static const uint8 selection_score_format[] = "%c%f%H%V%02d";

static const uint8 selection_score_separator[] = "%c%f%H%V-";

static const uint8 selection_score_draw_label[] = "%c%f%H%VDRAW";

static const uint8 selection_player_score_colors[4] = {2, 7, 4, 1};

static const uint8 selection_total_score_colors[4] = {1, 8, 9, 6};

static const SELECTION_SETTING_SEGMENT selection_setting_segs[8] = {
    {62, 0x7EDC, 0x7EDC},
    {9,  0x7EDC, 0x7EDE},
    {9,  0x7EDC, 0x7EDE},
    {9,  0x7EDC, 0x7EDE},
    {9,  0x7EDD, 0x7EDF},
    {9,  0x7EDD, 0x7EDF},
    {9,  0x7EDD, 0x7EDF},
    {9,  0x7EDD, 0x7EDF},
};

static uint32 selection_scr_draw_standard_shading(uint32 *ordering, uint32 packet)
{
    FUNCTION_MARKER(0x800B2F04, "SLUS_004.02-BNS-logical-00");
    packet = graphics_append_native_gouraud_quad(ordering, packet, 0x3A000000, 0x00282828, 0, 0x00808080, 0x01400050, 0x01400094, 0x01B00050, 0x01B00094);
    packet = graphics_append_native_gouraud_quad(ordering, packet, 0x3A282828, 0, 0x00808080, 0, 0x014000DC, 0x01400120, 0x01B000DC, 0x01B00120);
    return graphics_append_native_draw_mode(ordering, packet, 64);
}

static uint32 selection_scr_draw_versus_shading(uint32 *ordering, uint32 packet)
{
    FUNCTION_MARKER(0x800B2FE0, "SLUS_004.02-BNS-logical-00");
    packet = graphics_append_native_three_word_packet(ordering, packet, 0x62404040, 0x013B0058, 0x005000C0);
    packet = graphics_append_native_gouraud_quad(ordering, packet, 0x3A000000, 0x00404040, 0, 0x00404040, 0x013B0030, 0x013B0058, 0x018B0030, 0x018B0058);
    packet = graphics_append_native_gouraud_quad(ordering, packet, 0x3A404040, 0, 0x00404040, 0, 0x013B0118, 0x013B0140, 0x018B0118, 0x018B0140);
    packet = graphics_append_native_three_word_packet(ordering, packet, 0x62404040, 0x018B00A8, 0x00160020);
    packet = graphics_append_native_gouraud_quad(ordering, packet, 0x3A404040, 0x00404040, 0x00404040, 0x00404040, 0x018B009A, 0x018B00A8, 0x01A100A6, 0x01A100A8);
    packet = graphics_append_native_gouraud_quad(ordering, packet, 0x3A404040, 0x00404040, 0x00404040, 0x00404040, 0x018B00C8, 0x018B00D6, 0x01A100C8, 0x01A100CA);
    return graphics_append_native_draw_mode(ordering, packet, 64);
}

static uint32 selection_scr_draw_versus_scores(MATCH_SESSION *context)
{
    uint32 val;
    uint32 pal;

    FUNCTION_MARKER(0x800B287C, "SLUS_004.02-BNS-logical-00");
    val = context->variant.result.player[0].half[0];
    pal = selection_player_score_colors[(val / 100) & 3];
    text_render_native(selection_score_format, pal, (uint32)2, (uint32)120, (uint32)334, val % 100);
    val = context->variant.result.player[1].half[0];
    pal = selection_player_score_colors[(val / 100) & 3];
    text_render_native(selection_score_format, pal, (uint32)2, (uint32)204, (uint32)334, val % 100);
    val = context->variant.result.totals.half[0];
    pal = selection_total_score_colors[(val / 100) & 3];
    text_render_native(selection_score_format, pal, (uint32)1, (uint32)171, (uint32)385, val % 100);
    text_render_native(selection_score_separator, (uint32)7, (uint32)2, (uint32)173, (uint32)334);
    return text_render_native(selection_score_draw_label, (uint32)7, (uint32)0, (uint32)166, (uint32)365);
}

static uint32 selection_scr_draw_result_setting(uint32 *ordering, uint32 packet, uint32 pos, uint32 y, uint32 side, uint32 type, uint32 sel)
{
    uint32 pulse;
    uint32 color;
    uint32 x;
    uint32 cursor;
    uint32 idx;
    uint32 width;
    uint32 left;
    uint32 right;
    uint32 uv;
    uint32 top;
    uint32 bottom;

    FUNCTION_MARKER(0x800B2A18, "SLUS_004.02-BNS-logical-00");
    pulse = graphics_triangle_wave(frame_clock.sampled_tick << 4);
    if (sel == 1)
        color = graphics_scale_rgb(0x00FFFFFF, pulse);
    else
        color = 0x00808080;
    x = side ? pos + 87 : pos - 95;
    packet = graphics_append_native_four_word_packet(ordering, packet, 0x65000000, (x & 0xFFFF) | (y << 16), 0x000A0008, 0x7E55B6D6);
    cursor = side == 1 ? pos + 2 : pos - 1;
    top = (y + 4) << 16;
    bottom = (y + 20) << 16;
    for (idx = 0; idx < 8; ++idx)
    {
        const SELECTION_SETTING_SEGMENT *seg = &selection_setting_segs[idx];
        if (idx == 0 && match_control.session.mode == 7)
            width = 62;
        else
            width = seg->width;
        left = cursor - width;
        if (side == 1)
        {
            left = cursor;
            cursor += width;
        }
        else
        {
            cursor = left;
        }
        if ((sint32)type < (sint32)idx)
            uv = seg->unselected_clut;
        else
            uv = seg->sel_clut;
        right = (left + width - 1) & 0xFFFF;
        left &= 0xFFFF;
        packet = graphics_append_native_textured_quad(ordering, packet, 0x2D000000, left | top, right | top, left | bottom, right | bottom, (uv << 16) | 0xACE8, 0x000DACE9, 0xBCE9BCE8);
    }
    if (side == 0)
        pos -= 128;
    packet = graphics_append_native_three_word_packet(ordering, packet, 0x60000000, ((pos + 2) & 0xFFFF) | ((y + 4) << 16), 0x0010007C);
    top = y << 16;
    packet = graphics_append_native_four_word_packet(ordering, packet, color | 0x64000000, (pos & 0xFFFF) | top, 0x00180008, 0x7EDCA8E0);
    packet = graphics_append_native_four_word_packet(ordering, packet, color | 0x64000000, ((pos + 120) & 0xFFFF) | top, 0x00180008, 0x7EDCA8E8);
    left = (pos + 8) & 0xFFFF;
    right = (pos + 120) & 0xFFFF;
    bottom = (y + 24) << 16;
    return graphics_append_native_textured_quad(ordering, packet, color | 0x2C000000, left | top, right | top, left | bottom, right | bottom, 0x7EDCA8E6, 0x000DA8EA, 0xC0EAC0E6);
}

void selection_overlay_dispatch(void)
{
    selection_overlay_update();
}

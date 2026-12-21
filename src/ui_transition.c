#include <string.h>
#include <stdlib.h>

#include "ui_transition.h"
#include "psx_gpu.h"
#include "game_functions.h"
#include "hd.h"

static uint32 ui_transition_queue_text(const UI_TRANSITION_FORMAT *text, uint32 palette, uint32 font, uint32 x, uint32 y, uint32 value);
static uint32 ui_transition_queue_background(uint32 background, uint32 style);
static uint32 ui_transition_before_slide;
static uint8 ui_transition_motion_ready;

static void ui_transition_native_position(const UI_TRANSITION_SLOT *object, uint32 x, uint32 y, uint32 current, uint32 previous)
{
    float dx = (float)object->rect.w / 8.0f, dy = (float)object->rect.h / 8.0f;
    float native_x = object->rect.x + current * dx, native_y = object->rect.y + current * dy;

    hd_ui_translate(native_x - (sint16)x, native_y - (sint16)y, ((float)previous - current) * dx, ((float)previous - current) * dy);
}

static UI_TRANSITION_SLOT *ui_transition_find_free(void);
static uint32 ui_transition_skip_portrait(uint32 side);
static uint32 ui_transition_draw_portrait(const UI_TRANSITION_SLOT *object);
static void ui_transition_draw_text(const UI_TRANSITION_SLOT *object);
static uint32 ui_transition_draw_panel(const UI_TRANSITION_SLOT *object);
static uint32 ui_transition_draw_team_background(void);
static uint32 ui_transition_draw_team_portrait(const UI_TRANSITION_SLOT *state);
static uint32 ui_transition_draw_team_frame(const UI_TRANSITION_SLOT *state);
static uint32 text_queue_portrait(uint32 side, uint32 resource, const PSX_RECT *source);
static uint32 text_queue_character_name(uint32 character_key, const PSX_RECT *source);
static uint32 ui_transition_draw_background(void);
static uint32 ui_transition_render_portrait(const UI_TRANSITION_SLOT *object, uint32 x, uint32 y);

static const uint32 ui_portrait_style_words[24] = {
    0x1C00D940, 0x19DCF3E1, 0x8A7A0282, 0xA6BA0CC3, 0x404F0A84, 0xFD6185E5, 0xFD4740E6, 0x6B33E647, 0x1CC28CC8, 0x1C40E689, 0x027DFA0A, 0x0073990B, 0x0073990B, 0xC29473CC, 0x5C544C8D, 0xC000612E, 0x053DF36F, 0x0707AE30, 0x08B838B1, 0x3042CFB2, 0x937D9EF3, 0xC0006114, 0xB3B3B315, 0x00000015,
};

static const uint32 *const ui_portrait_styles[92] = {
    ui_portrait_style_words + 0,  ui_portrait_style_words + 0,  ui_portrait_style_words + 0,  ui_portrait_style_words + 0,  ui_portrait_style_words + 1,  ui_portrait_style_words + 1,  ui_portrait_style_words + 1,  ui_portrait_style_words + 1,  ui_portrait_style_words + 2,  ui_portrait_style_words + 2,  ui_portrait_style_words + 2,  ui_portrait_style_words + 2,  ui_portrait_style_words + 3,  ui_portrait_style_words + 3,  ui_portrait_style_words + 3,  ui_portrait_style_words + 3,  ui_portrait_style_words + 4,  ui_portrait_style_words + 4,  ui_portrait_style_words + 4,  ui_portrait_style_words + 4,  ui_portrait_style_words + 5,  ui_portrait_style_words + 5,  ui_portrait_style_words + 19, ui_portrait_style_words + 19, ui_portrait_style_words + 6,  ui_portrait_style_words + 6,  ui_portrait_style_words + 6,  ui_portrait_style_words + 6,  ui_portrait_style_words + 7,  ui_portrait_style_words + 7,  ui_portrait_style_words + 7,
    ui_portrait_style_words + 7,  ui_portrait_style_words + 8,  ui_portrait_style_words + 8,  ui_portrait_style_words + 8,  ui_portrait_style_words + 8,  ui_portrait_style_words + 9,  ui_portrait_style_words + 9,  ui_portrait_style_words + 9,  ui_portrait_style_words + 9,  ui_portrait_style_words + 10, ui_portrait_style_words + 10, ui_portrait_style_words + 10, ui_portrait_style_words + 10, ui_portrait_style_words + 11, ui_portrait_style_words + 12, ui_portrait_style_words + 11, ui_portrait_style_words + 12, ui_portrait_style_words + 13, ui_portrait_style_words + 13, ui_portrait_style_words + 13, ui_portrait_style_words + 13, ui_portrait_style_words + 14, ui_portrait_style_words + 14, ui_portrait_style_words + 14, ui_portrait_style_words + 14, ui_portrait_style_words + 15, ui_portrait_style_words + 15, ui_portrait_style_words + 15, ui_portrait_style_words + 15, ui_portrait_style_words + 16, ui_portrait_style_words + 16,
    ui_portrait_style_words + 16, ui_portrait_style_words + 16, ui_portrait_style_words + 17, ui_portrait_style_words + 17, ui_portrait_style_words + 17, ui_portrait_style_words + 17, ui_portrait_style_words + 18, ui_portrait_style_words + 18, ui_portrait_style_words + 18, ui_portrait_style_words + 18, ui_portrait_style_words + 19, ui_portrait_style_words + 19, ui_portrait_style_words + 19, ui_portrait_style_words + 19, ui_portrait_style_words + 20, ui_portrait_style_words + 20, ui_portrait_style_words + 20, ui_portrait_style_words + 20, ui_portrait_style_words + 21, ui_portrait_style_words + 21, ui_portrait_style_words + 21, ui_portrait_style_words + 21, ui_portrait_style_words + 22, ui_portrait_style_words + 22, ui_portrait_style_words + 22, ui_portrait_style_words + 22, ui_portrait_style_words + 22, ui_portrait_style_words + 23, ui_portrait_style_words + 22, ui_portrait_style_words + 23,
};

uint32 ui_portrait_style(sint32 character, sint32 variant)
{
    FUNCTION_MARKER(0x8004B790, "SLUS_004.02");
    if (character >= 22 || variant >= 4)
    {
        character = 22;
        variant = 0;
    }
    return *ui_portrait_styles[(uint32)character * 4 + (uint32)variant];
}

static const uint16 ui_background_column_xy[7] = {0, 69, 137, 206, 274, 343, 411};

static const uint32 ui_background_row_xy[8] = {0x00140000, 0x00540000, 0x00940000, 0x00D40000, 0x01140000, 0x01540000, 0x01940000, 0x01D40000};

static const uint32 ui_panel_tex_pages[2] = {0x00000020, 0x00000040};

static const uint16 ui_background_files[2] = {10, 11};

static const uint32 ui_panel_colors[7] = {0x00800068, 0x000800D8, 0x001830F0, 0x00A0C000, 0x00C0C000, 0x006038F8, 0x00F87090};

static const uint16 ui_panel_widths[7] = {216, 216, 216, 216, 248, 216, 232};

static const PSX_RECT ui_portrait_borders[4] = {
    {0,   0,   130, 6  },
    {0,   218, 130, 6  },
    {0,   6,   2,   212},
    {128, 6,   2,   212},
};

typedef struct UI_PORTRAIT_TEXTURE
{
    uint16 u;
    uint16 v;
    uint16 page;
    uint16 clut;
} UI_PORTRAIT_TEXTURE;

static const UI_PORTRAIT_TEXTURE ui_portrait_texs[2] = {
    {769, 256, 32144, 156},
    {833, 256, 32208, 157},
};

const PSX_RECT ui_portrait_pos[2] = {
    {12,  100, -160, 0},
    {226, 210, 160,  0},
};

const PSX_RECT ui_name_pos[2] = {
    {149,  106, -368, 0},
    {-219, 390, 368,  0},
};

const PSX_RECT ui_team_portrait_pos[2] = {
    {12,  96,  -160, 0},
    {226, 214, 160,  0},
};

const PSX_RECT ui_team_name_pos[2] = {
    {149,  166, 368,  0},
    {-219, 328, -368, 0},
};

UI_IMAGE_CACHE ui_image_cache;
const UI_IMAGE_CACHE ui_image_cache_defaults = {
    65535,
    {255, 255}
};

static const uint8 ui_text_character_name[11] = "%c%f%H%V%s";

const UI_TRANSITION_FORMAT ui_format_character_name = {ui_text_character_name, 0x800226E0};

static const uint8 ui_text_arcade_versus[11] = "%c%f%H%VVS";

static const UI_TRANSITION_FORMAT ui_format_arcade_versus = {ui_text_arcade_versus, 0x800B06E4};

static const uint8 ui_text_arcade_stage[17] = "%c%f%H%VSTAGE %d";

static const UI_TRANSITION_FORMAT ui_format_arcade_stage = {ui_text_arcade_stage, 0x800B06F0};

static const uint8 ui_text_arcade_fight[17] = "%c%f%H%VFIGHT %d";

static const UI_TRANSITION_FORMAT ui_format_arcade_fight = {ui_text_arcade_fight, 0x800B0704};

static const uint8 ui_text_arcade_first_stage[16] = "%c%f%H%VSTAGE 1";

static const UI_TRANSITION_FORMAT ui_format_arcade_first_stage = {ui_text_arcade_first_stage, 0x800B0718};

static const uint8 ui_text_practice_versus[11] = "%c%f%H%VVS";

static const UI_TRANSITION_FORMAT ui_format_practice_versus = {ui_text_practice_versus, 0x800B09D0};

static const uint8 ui_text_practice_title[22] = "%c%f%H%VPRACTICE MODE";

static const UI_TRANSITION_FORMAT ui_format_practice_title = {ui_text_practice_title, 0x800B09DC};

static const uint8 ui_text_force_name[11] = "%c%f%H%V%s";

const UI_TRANSITION_FORMAT ui_format_force_name = {ui_text_force_name, 0x800B0AB0};

static const uint8 ui_text_force_title[21] = "%c%f%H%VTEKKEN FORCE";

static const UI_TRANSITION_FORMAT ui_format_force_title = {ui_text_force_title, 0x800B0ABC};

static const uint8 ui_text_force_stage[17] = "%c%f%H%VSTAGE %d";

static const UI_TRANSITION_FORMAT ui_format_force_stage = {ui_text_force_stage, 0x800B0AD4};

static const uint8 ui_text_force_final_stage[20] = "%c%f%H%VFINAL STAGE";

static const UI_TRANSITION_FORMAT ui_format_force_final_stage = {ui_text_force_final_stage, 0x800B0AE8};

static const uint8 ui_text_ball_versus[11] = "%c%f%H%VVS";

static const UI_TRANSITION_FORMAT ui_format_ball_versus = {ui_text_ball_versus, 0x800B05DC};

static const uint8 ui_text_ball_title[20] = "%c%f%H%VTEKKEN BALL";

static const UI_TRANSITION_FORMAT ui_format_ball_title = {ui_text_ball_title, 0x800B05E8};

static uint32 ui_transition_packets[2][0x3C00 / sizeof(uint32)];

typedef struct UI_TRANSITION_TEXT_BINDING
{
    const UI_TRANSITION_FORMAT *format;
    const uint8 *name;
} UI_TRANSITION_TEXT_BINDING;

static UI_TRANSITION_TEXT_BINDING ui_transition_text_bindings[UI_TRANSITION_CAPACITY];

void ui_transition_reset_text_bindings(void)
{
    memset(ui_transition_text_bindings, 0, sizeof(ui_transition_text_bindings));
}

static UI_TRANSITION_TEXT_BINDING *ui_transition_text_binding(const UI_TRANSITION_SLOT *slot)
{
    const UI_TRANSITION_STATE *transition = work_resource_scene_views().transition;

    return &ui_transition_text_bindings[slot - transition->slots];
}

static const uint16 selection_team_pos[2][4] = {
    {0x008E, 0x0066, 0x0021, 0x007D},
    {0x00C2, 0x0176, 0xFFDF, 0x00D3},
};

static uint32 ui_transition_queue_team(uint32 side, MATCH_TEAM *team)
{
    const uint16 *pos;
    uint32 count, x, y, step, width, frame_x, frame_y, frame_width;
    uint32 visible, sel, idx, character, pal, cur;
    UI_TRANSITION_SLOT *slot;
    FUNCTION_MARKER(0x800B3460, "SLUS_004.02-BNS-logical-00");
    count = team->total;
    if (count >= 8)
        count = 8;
    pos = selection_team_pos[side];
    x = pos[0];
    y = pos[1];
    step = pos[2];
    if (count == 8)
        x = pos[3];
    width = (step << 3) & 0xFFFF;
    frame_width = ((count - 1) * 33 + 1) & 0xFFFF;
    frame_x = x - 1;
    frame_y = (y - 2) & 0xFFFF;
    if (side)
        frame_x += (count - 2) * step;
    frame_x &= 0xFFFF;
    visible = team->sel_count;
    sel = team->next_slot;
    if (sel >= visible)
        visible = sel + 1;
    for (idx = sel; idx < count; ++idx)
    {
        character = team->fighter[idx];
        if (character >= 88)
            character = 88;
        pal = 8;
        if (idx >= visible)
        {
            character = 88;
        }
        else
        {
            cur = team->next_slot;
            if (idx < cur)
                pal = 104;
            else if (idx == cur)
                continue;
        }
        slot = ui_transition_find_free();
        if (slot)
        {
            slot->kind = (uint16)5;
            slot->val = (character);
            slot->style_flags = (pal);
            slot->rect.x = (sint16)x;
            slot->rect.y = (sint16)y;
            slot->rect.w = (sint16)width;
            slot->rect.h = (sint16)0;
        }
        x = (x + step) & 0xFFFF;
    }
    sel = team->next_slot;
    for (idx = 0; idx < sel && idx < count; ++idx)
    {
        character = team->fighter[idx];
        if (character >= 88)
            character = 88;
        pal = 8;
        if (idx >= visible)
        {
            character = 88;
        }
        else
        {
            cur = team->next_slot;
            if (idx < cur)
                pal = 104;
            else if (idx == cur)
                continue;
        }
        slot = ui_transition_find_free();
        if (slot)
        {
            slot->kind = (uint16)5;
            slot->val = (character);
            slot->style_flags = (pal);
            slot->rect.x = (sint16)x;
            slot->rect.y = (sint16)y;
            slot->rect.w = (sint16)width;
            slot->rect.h = (sint16)0;
        }
        x = (x + step) & 0xFFFF;
    }
    if (count < 2)
        return 1;
    slot = ui_transition_find_free();
    if (!slot)
        return 6;
    slot->kind = (uint16)6;
    slot->rect.x = (sint16)frame_x;
    slot->rect.y = (sint16)frame_y;
    slot->rect.w = (sint16)frame_width;
    slot->rect.h = (sint16)62;
    return 62;
}

static uint32 ui_transition_build_arcade(uint32 *selection)
{
    uint32 idx, resource, round, background;
    FUNCTION_MARKER(0x800B37A8, "SLUS_004.02-BNS-logical-00");
    for (idx = 0; idx < 2; ++idx)
    {
        resource = selection[idx];
        text_queue_portrait(idx, resource, &ui_portrait_pos[idx]);
        resource = selection[idx + 2];
        text_queue_character_name(resource, &ui_name_pos[idx]);
    }
    ui_transition_queue_text(&ui_format_arcade_versus, 0, 2, 162, 250, 0);
    round = match_control.session.progress.data.battle_idx;
    ui_transition_queue_text(&ui_format_arcade_stage, 6, 1, 28, 42, round + 1);
    background = selection[4];
    return ui_transition_queue_background(background, background);
}

static uint32 ui_transition_build_versus(uint32 *selection)
{
    uint32 idx, resource, round;
    FUNCTION_MARKER(0x800B38A8, "SLUS_004.02-BNS-logical-00");
    for (idx = 0; idx < 2; ++idx)
    {
        resource = selection[idx];
        text_queue_portrait(idx, resource, &ui_portrait_pos[idx]);
        resource = selection[idx + 2];
        text_queue_character_name(resource, &ui_name_pos[idx]);
    }
    ui_transition_queue_text(&ui_format_arcade_versus, 0, 2, 162, 250, 0);
    round = match_control.session.progress.data.match_count;
    ui_transition_queue_text(&ui_format_arcade_fight, 6, 1, 28, 42, round + 1);
    return ui_transition_queue_background(1, 1);
}

static uint32 ui_transition_build_team(uint32 *selection)
{
    uint32 idx, resource, round, background;
    UI_TRANSITION_SLOT *slot;
    FUNCTION_MARKER(0x800B399C, "SLUS_004.02-BNS-logical-00");
    for (idx = 0; idx < 2; ++idx)
    {
        ui_transition_queue_team(idx, &match_control.session.variant.team.team[idx]);
        resource = selection[idx];
        text_queue_portrait(idx, resource, &ui_team_portrait_pos[idx]);
        resource = selection[idx + 2];
        text_queue_character_name(resource, &ui_team_name_pos[idx]);
    }
    ui_transition_queue_text(&ui_format_arcade_versus, 0, 2, 162, 250, 0);
    round = match_control.session.variant.team.history_count;
    ui_transition_queue_text(&ui_format_arcade_fight, 6, 1, 28, 42, round + 1);
    slot = ui_transition_find_free();
    if (slot)
        slot->kind = (uint16)2;
    background = selection[4];
    return ui_transition_queue_background(background, 2);
}

static uint32 ui_transition_build_time_attack(uint32 *selection)
{
    uint32 idx, resource, round;
    FUNCTION_MARKER(0x800B3AD0, "SLUS_004.02-BNS-logical-00");
    for (idx = 0; idx < 2; ++idx)
    {
        resource = selection[idx];
        text_queue_portrait(idx, resource, &ui_portrait_pos[idx]);
        resource = selection[idx + 2];
        text_queue_character_name(resource, &ui_name_pos[idx]);
    }
    ui_transition_queue_text(&ui_format_arcade_versus, 0, 2, 162, 250, 0);
    round = match_control.session.variant.result.stage_key.word;
    ui_transition_queue_text(&ui_format_arcade_fight, 6, 1, 28, 42, round + 1);
    return ui_transition_queue_background(0, 3);
}

static uint32 ui_transition_build_survival(uint32 *selection)
{
    uint32 idx, resource;
    FUNCTION_MARKER(0x800B3BC4, "SLUS_004.02-BNS-logical-00");
    for (idx = 0; idx < 2; ++idx)
    {
        resource = selection[idx];
        text_queue_portrait(idx, resource, &ui_portrait_pos[idx]);
        resource = selection[idx + 2];
        text_queue_character_name(resource, &ui_name_pos[idx]);
    }
    ui_transition_queue_text(&ui_format_arcade_versus, 0, 2, 162, 250, 0);
    ui_transition_queue_text(&ui_format_arcade_first_stage, 6, 1, 28, 42, 0);
    return ui_transition_queue_background(1, 1);
}

static uint32 ui_transition_build_training(uint32 *selection)
{
    uint32 idx, resource;
    FUNCTION_MARKER(0x800B6B00, "SLUS_004.02-BNS-logical-01");
    selection[5] = 0;
    for (idx = 0; idx < 2; ++idx)
    {
        resource = selection[idx];
        text_queue_portrait(idx, resource, &ui_portrait_pos[idx]);
        resource = selection[idx + 2];
        text_queue_character_name(resource, &ui_name_pos[idx]);
    }
    ui_transition_queue_text(&ui_format_practice_versus, 0, 2, 162, 250, 0);
    ui_transition_queue_text(&ui_format_practice_title, 6, 1, 28, 42, 0);
    return ui_transition_queue_background(0, 4);
}

static uint32 ui_transition_build_ball(uint32 *selection)
{
    uint32 idx, resource, background;
    FUNCTION_MARKER(0x800B50F0, "SLUS_004.02-BNS-logical-03");
    for (idx = 0; idx < 2; ++idx)
    {
        resource = selection[idx];
        text_queue_portrait(idx, resource, &ui_portrait_pos[idx]);
        resource = selection[idx + 2];
        text_queue_character_name(resource, &ui_name_pos[idx]);
    }
    ui_transition_queue_text(&ui_format_ball_versus, 0, 2, 162, 250, 0);
    ui_transition_queue_text(&ui_format_ball_title, 6, 1, 28, 42, 0);
    background = selection[4];
    return ui_transition_queue_background(background, 5);
}

static uint32 ui_transition_build_force(uint32 *selection)
{
    uint32 round, side, resource, packed_xy, packed_size, x, y, width, height;
    uint32 idx, pal, len;
    const FORCE_STAGE_CAPTION *name;
    UI_TRANSITION_SLOT *slot;
    FUNCTION_MARKER(0x800B6164, "SLUS_004.02-BNS-logical-02");
    round = match_control.session.progress.data.battle_idx;
    selection[5] = round + 1;
    side = match_control.session.variant.result.player[1].byte[2] != 0;
    resource = selection[side];
    text_queue_portrait(side, resource, &force_presentation.portrait_rect);
    ui_transition_skip_portrait(side ^ 1);
    resource = selection[side + 2];
    text_queue_character_name(resource, &force_presentation.name_rect);
    ui_transition_queue_text(&ui_format_force_title, 6, 1, 28, 42, 0);
    round = match_control.session.progress.data.battle_idx;
    if ((sint32)round < 4)
        ui_transition_queue_text(&ui_format_force_stage, 6, 1, 32, 84, round + 1);
    else
        ui_transition_queue_text(&ui_format_force_final_stage, 6, 1, 32, 84, 0);
    /* Each original aligned ULW pair reads its source word twice */
    (void)force_presentation.stage_pos;
    packed_xy = force_presentation.stage_pos;
    (void)force_presentation.stage_size;
    packed_size = force_presentation.stage_size;
    x = packed_xy & 0xFFFF;
    y = packed_xy >> 16;
    width = packed_size & 0xFFFF;
    height = packed_size >> 16;
    for (idx = 0; idx < 2; ++idx)
    {
        slot = ui_transition_find_free();
        if (!slot)
            break;
        slot->kind = (uint16)8;
        ui_transition_text_binding(slot)->format = &ui_format_force_name;
        slot->text_code = ui_format_force_name.legacy_address;
        pal = force_presentation.stage_colors[round];
        slot->font_or_clut = (uint16)3;
        slot->pal_or_page = (uint16)pal;
        slot->rect.x = (sint16)x;
        slot->rect.y = (sint16)y;
        slot->rect.w = (sint16)width;
        slot->rect.h = (sint16)height;
        name = &force_presentation.stage_captions[round][idx];
        slot->val = name->encoded;
        ui_transition_text_binding(slot)->name = name->text;
        len = (uint32)strlen((const char *)ui_transition_text_binding(slot)->name);
        slot->rect.x = (sint16)(((uint16)slot->rect.x) - len * 21);
        y = (y + 46) & 0xFFFF;
    }
    return ui_transition_queue_background(0, 6);
}

uint32 ui_transition_update(void)
{
    UI_TRANSITION_STATE *transition = work_resource_scene_views().transition;
    uint32 draw_objects = 0;
    sint32 phase;
    uint32 result = 0;
    uint32 idx;
    FUNCTION_MARKER(0x80052520, "SLUS_004.02");
    phase = (sint16)game_flow.phase;
    switch (phase)
    {
        case 0:
            frame_clock_set_manual(0);
            result = 1;
            game_flow.phase = (uint16)1;
            break;
        case 1:
        {
            uint32 selection[6];
            uint32 first;
            uint32 second;
            uint32 mode;
            uint32 resource;
            uint32 cached;
            for (idx = 0; idx < UI_TRANSITION_CAPACITY; ++idx)
            {
                ui_transition_text_bindings[idx].name = NULL;
                transition->slots[idx].kind = (uint16)0;
            }
            selection[4] = match_control.session.human_count != 1;
            first = match_control.sel_character[0];
            second = match_control.sel_costume[0];
            selection[0] = (first << 2) | second;
            first = match_control.sel_character[1];
            second = match_control.sel_costume[1];
            selection[1] = (first << 2) | second;
            selection[2] = selection[0];
            selection[3] = selection[1];
            mode = match_control.session.mode;
            switch (mode)
            {
                case 1:
                    ui_transition_build_versus(selection);
                    break;
                case 2:
                    ui_transition_build_team(selection);
                    break;
                case 4:
                    ui_transition_build_time_attack(selection);
                    break;
                case 5:
                    ui_transition_build_training(selection);
                    break;
                case 6:
                    ui_transition_build_survival(selection);
                    break;
                case 7:
                    ui_transition_build_ball(selection);
                    break;
                case 8:
                    ui_transition_build_force(selection);
                    break;
                default:
                    ui_transition_build_arcade(selection);
                    break;
            }
            frame_clock_adjust_draw_hold(1);
            resource = transition->background_file;
            cached = ui_image_cache.background_file;
            if (resource != cached)
            {
                uint32 src_size = 0;
                uint8 *src = NULL;
                ui_image_cache.background_file = (uint16)resource;
                if (resource == ui_background_files[0] || resource == ui_background_files[1])
                {
                    src_size = resource_file_size(resource);
                    src = malloc(src_size);
                }
                resource_load_wait_to((ACTOR_RESOURCE_INPUT){NULL, src ? 0 : 0x800C19A0, 0}, resource, src, src_size);
                tim_load_archive(src, src_size, NULL);
                free(src);
            }
            for (idx = 0; idx < 2; ++idx)
            {
                uint32 variant = transition->portrait_variant[idx];
                uint32 prev = ui_image_cache.portrait_variant[idx];
                if (variant != prev)
                {
                    uint32 image_x;
                    uint32 packed_clut;
                    uint32 image_y;
                    uint32 clut_x;
                    uint32 clut_y;
                    uint32 file = variant + 12;
                    uint32 src_size = 0;
                    uint8 *src = NULL;
                    ui_image_cache.portrait_variant[idx] = (uint8)variant;
                    image_x = (sint16)ui_portrait_texs[idx].u;
                    packed_clut = (sint16)ui_portrait_texs[idx].page;
                    image_y = (sint16)ui_portrait_texs[idx].v;
                    clut_x = (packed_clut & 63) << 4;
                    clut_y = packed_clut >> 6;
                    if (variant < 22)
                    {
                        src_size = resource_file_size(file);
                        src = malloc(src_size);
                    }
                    resource_load_wait_to((ACTOR_RESOURCE_INPUT){NULL, src ? 0 : 0x800C19A0, 0}, file, src, src_size);
                    tim_load_compressed_at(clut_x, clut_y, image_x, image_y, src, src_size);
                    free(src);
                }
            }
            frame_clock_adjust_draw_hold(0);
            transition->slide_ticks = (8);
            ui_transition_before_slide = 8;
            ui_transition_motion_ready = 0;
            result = 2;
            game_flow.phase = (uint16)2;
            break;
        }
        case 2:
        {
            uint32 timer = transition->slide_ticks - 1;
            draw_objects = 1;
            ui_transition_before_slide = ui_transition_motion_ready ? transition->slide_ticks : timer;
            ui_transition_motion_ready = 1;
            transition->slide_ticks = (timer);
            if ((sint32)timer <= 0)
                game_flow.phase = (uint16)3;
            break;
        }
        case 3:
            ui_transition_before_slide = transition->slide_ticks;
            draw_objects = 1;
            frame_clock.retained_ui_y = -FRAME_RETAIN_UI_FULL;
            game_flow.phase = (uint16)4;
            break;
        case 4:
            frame_clock.retained_ui_y = FRAME_RETAIN_UI_FULL;
            game_flow.scr = (match_control.session.selection_layout);
            game_flow.phase = (match_control.session.selection_phase);
            result = 0x800B0000;
            break;
    }
    if (draw_objects)
    {
        uint32 active_buffer = frame_clock.draw_bank;
        uint32 saved_packet = work_memory.packet_cursor;
        const UI_PACKET_BANK *saved_bank = work_memory.ui_packet_bank;
        UI_PACKET_BANK bank = {ui_transition_packets[active_buffer], sizeof(ui_transition_packets[0])};
        if (!gpu_register_packet_range(ui_transition_packets, sizeof(ui_transition_packets)))
            abort();
        work_memory.ui_packet_bank = &bank;
        work_memory.packet_cursor = 0;
        for (idx = 0; idx < UI_TRANSITION_CAPACITY; ++idx)
        {
            UI_TRANSITION_SLOT *object = &transition->slots[idx];
            uint32 kind = object->kind;
            switch (kind)
            {
                case 1:
                    ui_transition_draw_background();
                    break;
                case 2:
                    ui_transition_draw_team_background();
                    break;
                case 3:
                    ui_transition_draw_panel(object);
                    break;
                case 4:
                    ui_transition_draw_portrait(object);
                    break;
                case 5:
                    ui_transition_draw_team_portrait(object);
                    break;
                case 6:
                    ui_transition_draw_team_frame(object);
                    break;
                case 7:
                case 8:
                    ui_transition_draw_text(object);
                    break;
            }
        }
        work_memory.ui_packet_bank = saved_bank;
        work_memory.packet_cursor = saved_packet;
        result = 0x800B0000;
    }
    return result;
}

static uint32 ui_transition_queue_text(const UI_TRANSITION_FORMAT *text, uint32 pal, uint32 font, uint32 x, uint32 y, uint32 val)
{
    UI_TRANSITION_STATE *transition = work_resource_scene_views().transition;
    uint32 idx;
    UI_TRANSITION_SLOT *slot = 0;
    FUNCTION_MARKER(0x800522F4, "SLUS_004.02");
    for (idx = 0; idx < UI_TRANSITION_CAPACITY; ++idx)
    {
        UI_TRANSITION_SLOT *candidate = &transition->slots[idx];
        if (!candidate->kind)
        {
            slot = candidate;
            break;
        }
    }
    if (!slot)
        return 0;
    ui_transition_text_binding(slot)->format = text;
    slot->text_code = text->legacy_address;
    slot->pal_or_page = (uint16)(pal);
    slot->font_or_clut = (uint16)(font);
    slot->rect.x = (sint16)(x);
    slot->rect.w = (sint16)(0);
    slot->rect.h = (sint16)(0);
    slot->rect.y = (sint16)(y);
    slot->kind = (uint16)(7);
    slot->val = (uint32)(val);
    return val;
}

static uint32 ui_transition_queue_background(uint32 background, uint32 style)
{
    UI_TRANSITION_STATE *transition = work_resource_scene_views().transition;
    uint32 idx, val;
    UI_TRANSITION_SLOT *slot = 0;
    FUNCTION_MARKER(0x80051CDC, "SLUS_004.02");
    for (idx = 0; idx < UI_TRANSITION_CAPACITY; ++idx)
    {
        UI_TRANSITION_SLOT *candidate = &transition->slots[idx];
        if (!candidate->kind)
        {
            slot = candidate;
            break;
        }
    }
    if (!slot)
        return 3;
    slot->kind = (uint16)(3);
    val = ui_panel_colors[style];
    slot->rect.y = (sint16)(36);
    slot->rect.x = (sint16)(0);
    slot->color = (uint32)(val);
    val = ui_panel_widths[style];
    slot->rect.w = (sint16)(val);
    slot = 0;
    for (idx = 0; idx < UI_TRANSITION_CAPACITY; ++idx)
    {
        UI_TRANSITION_SLOT *candidate = &transition->slots[idx];
        if (!candidate->kind)
        {
            slot = candidate;
            break;
        }
    }
    if (!slot)
        return 1;
    slot->kind = (uint16)(1);
    val = ui_background_files[background];
    transition->background_file = (uint16)(val);
    return val;
}

static UI_TRANSITION_SLOT *ui_transition_find_free(void)
{
    UI_TRANSITION_STATE *transition = work_resource_scene_views().transition;
    uint32 idx;
    FUNCTION_MARKER(0x8005197C, "SLUS_004.02");
    for (idx = 0; idx < UI_TRANSITION_CAPACITY; ++idx)
    {
        UI_TRANSITION_SLOT *slot = &transition->slots[idx];
        if (!slot->kind)
            return slot;
    }
    return 0;
}

static uint32 ui_transition_skip_portrait(uint32 side)
{
    UI_TRANSITION_STATE *transition = work_resource_scene_views().transition;
    FUNCTION_MARKER(0x800524AC, "SLUS_004.02");
    ui_image_cache.portrait_variant[side] = 38;
    transition->portrait_variant[side] = (uint8)(38);
    return 0x800B8D58;
}

static uint32 ui_transition_draw_portrait(const UI_TRANSITION_SLOT *object)
{
    UI_TRANSITION_STATE *transition = work_resource_scene_views().transition;
    uint32 x;
    uint32 y;
    uint32 scale;
    FUNCTION_MARKER(0x800520AC, "SLUS_004.02");
    x = (object->rect.x);
    scale = transition->slide_ticks;
    y = (object->rect.y);
    if (scale)
    {
        uint32 delta_x = scale * (uint32)(object->rect.w);
        uint32 delta_y = scale * (uint32)(object->rect.h);
        x += (uint32)((sint32)delta_x >> 3);
        y += (uint32)((sint32)delta_y >> 3);
    }
    ui_transition_native_position(object, x, y, scale, ui_transition_before_slide);
    uint32 result = ui_transition_render_portrait(object, x, y);

    hd_ui_translate(0.0f, 0.0f, 0.0f, 0.0f);
    return result;
}

static void ui_transition_draw_text(const UI_TRANSITION_SLOT *object)
{
    UI_TRANSITION_STATE *transition = work_resource_scene_views().transition;
    uint32 x;
    uint32 y;
    uint32 scale;
    const UI_TRANSITION_FORMAT *format;
    uint32 first;
    uint32 second;
    uint32 third;
    uint32 fourth;
    uint32 kind;
    FUNCTION_MARKER(0x80052250, "SLUS_004.02");
    x = (object->rect.x);
    scale = transition->slide_ticks;
    y = (object->rect.y);
    if (scale)
    {
        uint32 delta_x = scale * (uint32)(object->rect.w);
        uint32 delta_y = scale * (uint32)(object->rect.h);
        x += (uint32)((sint32)delta_x >> 3);
        y += (uint32)((sint32)delta_y >> 3);
    }
    format = ui_transition_text_binding(object)->format;
    first = object->pal_or_page;
    second = object->font_or_clut;
    third = object->val;
    kind = object->kind;
    fourth = object->style_flags;
    ui_transition_native_position(object, x, y, scale, kind == 8 ? ui_transition_before_slide : scale);
    if (kind == 8)
        text_render_native_strings(format->text, first, second, x, y, ui_transition_text_binding(object)->name, fourth);
    else if (!scale)
        text_render_native(format->text, first, second, x, y, third, fourth);
    hd_ui_translate(0.0f, 0.0f, 0.0f, 0.0f);
}

static uint32 ui_transition_draw_panel(const UI_TRANSITION_SLOT *object)
{
    UI_TRANSITION_STATE *transition = work_resource_scene_views().transition;
    uint32 packet;
    uint32 scale;
    uint32 *ordering_entry;
    uint32 x;
    uint32 y;
    uint32 extent;
    uint32 color;
    uint32 top;
    uint32 bottom;
    uint32 left;
    uint32 right;
    uint32 idx;
    FUNCTION_MARKER(0x80051B8C, "SLUS_004.02");
    packet = work_memory.packet_cursor;
    scale = transition->slide_ticks;
    ordering_entry = graphics_ui_ordering_entry(0);
    if (!scale)
    {
        x = (object->rect.x);
        color = object->color;
        y = (object->rect.y);
        extent = (uint32)(object->rect.w) - 110;
        top = y << 16;
        packet = graphics_append_native_three_word_packet(ordering_entry, packet, color | 0x60000000, (x & 0xFFFF) | top, (extent & 0xFFFF) | 0x00240000);
        x += extent;
        right = (x + 110) & 0xFFFF;
        left = x & 0xFFFF;
        bottom = (y + 36) << 16;
        for (idx = 0; idx < 2; ++idx)
        {
            uint32 tex_page;
            packet = graphics_append_native_gouraud_quad(ordering_entry, packet, color | 0x3A000000, 0, color, 0, left | top, right | top, left | bottom, right | bottom);
            tex_page = ui_panel_tex_pages[idx];
            packet = graphics_append_native_draw_mode(ordering_entry, packet, tex_page);
        }
    }
    work_memory.packet_cursor = packet;
    return 0x800B0000;
}

static const UI_TRANSITION_STATE *ui_transition_control(void)
{
    FUNCTION_MARKER(0x80051970, "SLUS_004.02");
    return work_resource_scene_views().transition;
}

static uint32 ui_transition_draw_team_background(void)
{
    uint32 packet;
    uint32 *ordering;
    const UI_TRANSITION_STATE *control;
    uint32 val;
    FUNCTION_MARKER(0x800B3240, "SLUS_004.02-BNS-logical-00");
    packet = work_memory.packet_cursor;
    ordering = graphics_ui_ordering_entry(0);
    control = ui_transition_control();
    val = control->slide_ticks;
    if (val)
        return val;
    packet = graphics_append_native_gouraud_quad(ordering, packet, 0x3AE0E0E0, 0, 0x707070, 0, 0x60008E, 0x600170, 0xB8008E, 0xB80170);
    packet = graphics_append_native_gouraud_quad(ordering, packet, 0x3A000000, 0x707070, 0, 0xE0E0E0, 0x15E0000, 0x15E00E2, 0x1B60000, 0x1B600E2);
    packet = graphics_append_native_draw_mode(ordering, packet, 32);
    work_memory.packet_cursor = packet;
    return packet;
}

static uint32 ui_transition_draw_team_portrait(const UI_TRANSITION_SLOT *state)
{
    const UI_TRANSITION_STATE *control;
    uint32 x;
    uint32 y;
    uint32 code;
    uint32 motion;
    uint32 flags;
    uint32 product_x;
    uint32 product_y;
    uint32 *ordering;
    uint32 packet;
    FUNCTION_MARKER(0x800B3350, "SLUS_004.02-BNS-logical-00");
    control = ui_transition_control();
    x = (state->rect.x);
    y = (state->rect.y);
    code = state->val;
    motion = control->slide_ticks;
    flags = state->style_flags;
    if (motion)
    {
        product_x = motion * (uint32)(state->rect.w);
        product_y = motion * (uint32)(state->rect.h);
        x += (sint32)product_x >> 3;
        y += (sint32)product_y >> 3;
    }
    ordering = graphics_ui_ordering_entry(0);
    packet = work_memory.packet_cursor;
    ui_transition_native_position(state, x, y, motion, ui_transition_before_slide);
    packet = spr_draw_portrait(ordering, packet, x, y, code, flags);
    hd_ui_translate(0.0f, 0.0f, 0.0f, 0.0f);
    work_memory.packet_cursor = packet;
    return packet;
}

static uint32 ui_transition_draw_team_frame(const UI_TRANSITION_SLOT *state)
{
    const UI_TRANSITION_STATE *control;
    uint32 val;
    uint32 height;
    uint32 y;
    uint32 width;
    uint32 x;
    uint32 packet;
    uint32 *ordering;
    FUNCTION_MARKER(0x800B33E8, "SLUS_004.02-BNS-logical-00");
    control = ui_transition_control();
    val = control->slide_ticks;
    if (val)
        return val;
    height = (state->rect.h);
    y = (state->rect.y);
    width = ((uint16)state->rect.w);
    x = ((uint16)state->rect.x);
    packet = work_memory.packet_cursor;
    ordering = graphics_ui_ordering_entry(0);
    packet = graphics_append_native_three_word_packet(ordering, packet, 0x60E0E0E0, x | (y << 16), width | (height << 16));
    work_memory.packet_cursor = packet;
    return packet;
}

static uint32 text_queue_portrait(uint32 side, uint32 resource, const PSX_RECT *src)
{
    UI_TRANSITION_STATE *transition = work_resource_scene_views().transition;
    UI_TRANSITION_SLOT *slot = 0;
    uint32 idx;
    uint32 style;
    uint32 flags;
    uint32 result;
    const UI_PORTRAIT_TEXTURE *tex;
    FUNCTION_MARKER(0x80052114, "SLUS_004.02");
    for (idx = 0; idx < UI_TRANSITION_CAPACITY; ++idx)
    {
        UI_TRANSITION_SLOT *candidate = &transition->slots[idx];
        if (!candidate->kind)
        {
            slot = candidate;
            break;
        }
    }
    if (!slot)
        return 4;
    slot->kind = (uint16)4;
    style = ui_portrait_style((resource >> 2), resource & 3);
    slot->color = (style >> 8);
    flags = (uint8)style;
    result = flags >> 5;
    if (side)
        result ^= 1;
    slot->flip = ((uint16)(result & 1));
    tex = &ui_portrait_texs[side];
    transition->portrait_variant[side] = ((uint8)(flags & 31));
    slot->u = (tex->u);
    slot->v = (tex->v);
    slot->pal_or_page = (tex->page);
    slot->font_or_clut = (tex->clut);
    slot->rect.x = (((uint16)src->x));
    slot->rect.y = (((uint16)src->y));
    slot->rect.w = (((uint16)src->w));
    result = ((uint16)src->h);
    slot->rect.h = ((uint16)result);
    return result;
}

static uint32 text_queue_character_name(uint32 character_key, const PSX_RECT *src)
{
    UI_TRANSITION_STATE *transition = work_resource_scene_views().transition;
    UI_TRANSITION_SLOT *slot = 0;
    uint32 idx;
    ACTOR_CHARACTER_NAME name;
    uint32 tail;
    uint32 width;
    uint32 x;
    uint32 right;
    uint32 result;
    sint32 dir;
    FUNCTION_MARKER(0x80052368, "SLUS_004.02");
    for (idx = 0; idx < UI_TRANSITION_CAPACITY; ++idx)
    {
        UI_TRANSITION_SLOT *candidate = &transition->slots[idx];
        if (!candidate->kind)
        {
            slot = candidate;
            break;
        }
    }
    if (!slot)
        return 0;
    slot->kind = (uint16)8;
    name = actor_get_character_rec_by_key(character_key)->name;
    slot->val = name.encoded;
    ui_transition_text_binding(slot)->name = name.native;
    slot->rect.x = (((uint16)src->x));
    slot->rect.y = (((uint16)src->y));
    slot->rect.w = (((uint16)src->w));
    tail = ((uint16)src->h);
    ui_transition_text_binding(slot)->format = &ui_format_character_name;
    slot->text_code = ui_format_character_name.legacy_address;
    slot->pal_or_page = (uint16)8;
    slot->font_or_clut = (uint16)3;
    slot->rect.h = ((uint16)tail);
    width = (uint32)strlen((const char *)name.native) * 21;
    x = (slot->rect.x);
    if ((sint32)x < 0)
    {
        right = 0 - x;
        x = right - width;
    }
    else
        right = x + width;
    if ((sint32)x < 12)
        x = 12;
    if ((sint32)right >= 357)
        x = x + 356 - right;
    dir = (slot->rect.w);
    slot->rect.x = ((uint16)x);
    result = dir;
    if (dir)
    {
        result = dir > 0 ? 368 - x : 0 - (x + width);
        slot->rect.w = ((uint16)result);
    }
    return result;
}

static uint32 ui_transition_draw_background(void)
{
    UI_TRANSITION_STATE *transition = work_resource_scene_views().transition;
    uint32 packet;
    uint32 scale;
    uint32 *ordering;
    FUNCTION_MARKER(0x800519B4, "SLUS_004.02");
    packet = work_memory.packet_cursor;
    scale = transition->slide_ticks;
    ordering = graphics_ui_ordering_entry(0);
    if (!scale)
    {
        uint32 shade = 0;
        uint32 top_color = ui_background_row_xy[0];
        uint32 row;
        for (row = 1; row < 8; ++row)
        {
            uint32 bottom_color = ui_background_row_xy[row];
            uint32 cur = ui_background_column_xy[0];
            uint32 top_y = ((row - 1) * 32 & 255) << 8;
            uint32 bottom_y = ((row * 32 - 1) & 255) << 8;
            uint32 column;
            for (column = 1; column < 7; ++column)
            {
                uint32 next = ui_background_column_xy[column];
                uint32 left_x = ((column - 1) * 32) & 255;
                uint32 right_x = (column * 32 - 1) & 255;
                uint32 tex = (((shade & 48) << 2) | 0x7D00 | (shade & 15)) << 16;
                uint32 first_xy = left_x | top_y | tex;
                uint32 second_xy = right_x | top_y | 0x000D0000;
                uint32 split = left_x | bottom_y | ((right_x | bottom_y) << 16);
                ++shade;
                hd_ui_backdrop_region((uint16)(left_x | top_y), 32, 32, 0);
                packet = graphics_append_native_textured_quad(ordering, packet, 0x2D000000, cur | top_color, next | top_color, cur | bottom_color, next | bottom_color, first_xy, second_xy, split);
                cur = next;
            }
            top_color = bottom_color;
        }
    }
    else
        packet = scr_append_opaque_backdrop(ordering, packet, 0);
    hd_ui_backdrop_end();
    work_memory.packet_cursor = packet;
    return 0x800B0000;
}

static uint32 ui_transition_render_portrait(const UI_TRANSITION_SLOT *object, uint32 x, uint32 y)
{
    uint32 packet;
    uint32 *ordering;
    uint32 tex_y;
    uint32 tex_x;
    uint32 left;
    uint32 right;
    uint32 scr_y = y + 6;
    uint32 clut;
    uint32 page;
    uint32 remaining = 212;
    uint32 progress = 20;
    uint32 boundary = 64;
    uint32 idx;
    uint32 color;
    uint32 top;
    uint32 middle;
    uint32 bottom;
    uint32 middle_left;
    uint32 middle_right;
    FUNCTION_MARKER(0x80051DB8, "SLUS_004.02");
    packet = work_memory.packet_cursor;
    tex_y = (object->v + 20) & 255;
    tex_x = (object->u * 2) & 127;
    ordering = graphics_ui_ordering_entry(0);
    if (object->flip)
    {
        left = (x + 128) & 0xFFFF;
        right = (x + 2) & 0xFFFF;
    }
    else
    {
        left = (x + 2) & 0xFFFF;
        right = (x + 128) & 0xFFFF;
    }
    clut = object->font_or_clut;
    page = object->pal_or_page;
    do
    {
        uint32 size;
        uint32 first_y = scr_y << 16;
        uint32 second_y;
        uint32 first_uv_y = (tex_y & 255) << 8;
        uint32 second_uv_y;
        if (boundary < progress + remaining)
        {
            size = boundary - progress;
            boundary += 64;
        }
        else
            size = remaining;
        scr_y += size;
        second_y = scr_y << 16;
        tex_y += size;
        second_uv_y = (tex_y & 255) << 8;
        packet = graphics_append_native_textured_quad(ordering, packet, 0x2D000000, left | first_y, right | first_y, left | second_y, right | second_y, tex_x | first_uv_y | (page << 16), (tex_x + 125) | first_uv_y | (clut << 16), tex_x | second_uv_y | (((tex_x + 125) | second_uv_y) << 16));
        page += 4;
        remaining -= size;
        progress += size;
    } while (remaining);
    for (idx = 0; idx < 4; ++idx)
    {
        const PSX_RECT *border = &ui_portrait_borders[idx];
        uint32 offset_x = border->x;
        uint32 offset_y = border->y;
        uint32 height = border->h;
        uint32 width = (uint16)border->w;
        uint32 xy = ((offset_x + x) & 0xFFFF) | ((offset_y + y) << 16);
        packet = graphics_append_native_three_word_packet(ordering, packet, 0x60E8E8E8, xy, width | (height << 16));
    }
    left = (x + 2) & 0xFFFF;
    top = (y + 6) << 16;
    color = object->color;
    right = (x + 128) & 0xFFFF;
    middle = (y + 112) << 16;
    middle_left = left | middle;
    middle_right = right | middle;
    packet = graphics_append_native_gouraud_quad(ordering, packet, 0x3A000000, 0, color, color, left | top, right | top, middle_left, middle_right);
    bottom = (y + 218) << 16;
    packet = graphics_append_native_gouraud_quad(ordering, packet, color | 0x3A000000, color, 0xC0C0C0, 0xC0C0C0, middle_left, middle_right, left | bottom, right | bottom);
    packet = graphics_append_native_draw_mode(ordering, packet, 32);
    work_memory.packet_cursor = packet;
    return packet;
}

uint32 ui_transition_cache_portrait(uint32 side, uint32 portrait)
{
    FUNCTION_MARKER(0x800524D4, "SLUS_004.02");
    ui_image_cache.portrait_variant[side] = (uint8)(portrait & 31);
    return 0x80098104;
}

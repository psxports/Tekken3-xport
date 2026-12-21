#include <stdlib.h>
#include <string.h>

#include "render_scratch.h"
#include "hud.h"
#include "game_functions.h"
#include "hd.h"
#include "psx_gpu.h"

static uint32 hud_draw_match_wins(uint32 wins, uint32 x, uint32 y);
static void hud_draw_survival_place(uint32 count, uint32 x, uint32 y);
static uint32 hud_draw_arcade_stage_clock(uint32 round, uint32 elapsed, uint32 x, uint32 y);

static const uint16 hud_portrait_cluts[4] = {0x7F10, 0x7F12, 0x7F14, 0x7F16};

static const uint16 hud_label_cluts[4] = {0x7F11, 0x7F13, 0x7F15, 0x7F17};

typedef struct HUD_PORTRAIT_LAYOUT
{
    uint16 x;
    uint16 y;
    uint32 tex;
} HUD_PORTRAIT_LAYOUT;

static const HUD_PORTRAIT_LAYOUT hud_portrait_layouts[HUD_SIDE_COUNT] = {
    {14,  66, 0x00000040},
    {354, 66, 0x00000040},
};

static const uint32 hud_round_win_texs[2] = {0x7F18A8F0, 0x7F19A8F0};

static const uint8 hud_mode_text_800b0624[5] = " 1ST";
static const uint8 hud_mode_text_800b061c[5] = " 2ND";
static const uint8 hud_mode_text_800b0614[5] = " 3RD";
static const uint8 hud_mode_text_800b060c[5] = " 4TH";
static const uint8 hud_mode_text_800b0604[5] = " 5TH";
static const uint8 hud_mode_text_800b05fc[5] = " 6TH";
static const uint8 hud_mode_text_800b05f4[5] = " 7TH";
static const uint8 hud_mode_text_800b05ec[5] = " 8TH";
static const uint8 hud_mode_text_800b05e4[5] = " 9TH";
static const uint8 hud_mode_text_800b05dc[5] = "10TH";
static const uint8 *const hud_survival_places[10] = {hud_mode_text_800b0624, hud_mode_text_800b061c, hud_mode_text_800b0614, hud_mode_text_800b060c, hud_mode_text_800b0604, hud_mode_text_800b05fc, hud_mode_text_800b05f4, hud_mode_text_800b05ec, hud_mode_text_800b05e4, hud_mode_text_800b05dc};

typedef struct HUD_STREAK_LAYOUT
{
    const uint8 *format;
    uint16 x[2];
} HUD_STREAK_LAYOUT;

static const uint8 hud_streak_format_0[17] = "%f%c%H%VWIN:%01d";

static const uint8 hud_streak_format_1[18] = "%f%c%H%VWINS:%01d";

static const uint8 hud_streak_format_2[18] = "%f%c%H%VWINS:%02d";

static const uint8 hud_streak_format_3[18] = "%f%c%H%VWINS:%03d";

static const uint8 hud_game_over_format[18] = "%c%f%H%VGAME OVER";

static const uint8 hud_team_battle_format[22] = "%c%f%H%V  TEAM BATTLE";

static const uint8 hud_time_attack_format[22] = "%c%f%H%V  TIME ATTACK";

static const uint8 hud_survival_format[21] = "%c%f%H%V    SURVIVAL";

static const uint8 hud_tekken_ball_format[22] = "%c%f%H%V  TEKKEN BALL";

static const uint8 hud_force_score_format[20] = "%c%f%H%VSCORE %c%8D";

static const uint8 hud_force_rec_format[23] = "%c%f%H%VHI-SCORE %c%8D";

static const sint16 hud_banner_x[2] = {19, 208};

static const sint16 hud_banner_name_x[2] = {92, 284};

static const HUD_STREAK_LAYOUT hud_streak_layouts[4] = {
    {hud_streak_format_0, {12, 291}},
    {hud_streak_format_1, {12, 278}},
    {hud_streak_format_2, {12, 265}},
    {hud_streak_format_3, {12, 252}},
};

static const uint8 hud_match_wins_text_0[9] = " WIN:%1d";

static const uint8 hud_match_wins_text_1[9] = "WINS:%1d";

static const uint8 hud_match_wins_text_2[9] = "WINS:%2d";

static const uint8 hud_match_wins_text_3[9] = "WINS:%3d";

static const uint8 hud_match_wins_text_4[9] = "WINS:%4d";

static const uint8 *const hud_match_wins_text[5] = {hud_match_wins_text_0, hud_match_wins_text_1, hud_match_wins_text_2, hud_match_wins_text_3, hud_match_wins_text_4};

static const uint8 hud_intro_numbered_round[18] = "%c%f%H%VROUND %1x";
static const uint8 hud_intro_final_round[20] = "%c%f%H%VFINAL ROUND";
static const uint8 hud_intro_team_battle[20] = "%c%f%H%VTEAM BATTLE";
static const uint8 hud_intro_survival_battle[24] = "%c%f%H%VSURVIVAL BATTLE";
static const uint8 hud_intro_practice_mode[22] = "%c%f%H%VPRACTICE MODE";
static const uint8 hud_intro_numbered_stage[18] = "%c%f%H%VSTAGE %1x";
static const uint8 hud_intro_final_stage[20] = "%c%f%H%VFINAL STAGE";
static const uint8 hud_intro_ready[15] = "%c%f%H%VREADY?";

static const uint8 hud_result_time_up[16] = "%c%f%H%VTIME UP";
static const uint8 hud_result_perfect[17] = "%c%f%H%VPERFECT!";
static const uint8 hud_result_double_ko[20] = "%c%f%H%VDOUBLE K.O.";
static const uint8 hud_result_ko[13] = "%c%f%H%VK.O.";
static const uint8 hud_result_draw[13] = "%c%f%H%VDRAW";
static const uint8 hud_result_named_winner[17] = "%c%f%H%V%s WINS!";
static const uint8 hud_result_winner[15] = "%c%f%H%VWINNER";
static const uint8 hud_result_loser[14] = "%c%f%H%VLOSER";
static const uint8 hud_result_you_win[17] = "%c%f%H%VYOU WIN!";
static const uint8 hud_result_you_lose[17] = "%c%f%H%VYOU LOSE";

HUD_STATE hud_state;

typedef struct HUD_HEALTH_BAR_PLACEMENT
{
    uint16 forward;
    uint16 x;
    uint16 y;
} HUD_HEALTH_BAR_PLACEMENT;

static const HUD_HEALTH_BAR_PLACEMENT hud_health_bar_placements[HUD_SIDE_COUNT] = {
    {0, 10,  40},
    {1, 202, 40},
};

uint32 hud_reset_health_bars(void)
{
    uint32 idx;
    FUNCTION_MARKER(0x8004E238, "SLUS_004.02");
    for (idx = 0; idx < HUD_SIDE_COUNT; ++idx)
    {
        hud_state.health_bar[idx] = (HUD_HEALTH_BAR){0};
    }
    return 0;
}

static uint32 hud_native_empty_tags[2][3][3][3];

void hud_capture_native_segment(uint32 kind, uint32 side, uint32 segment, const void *packet, uint32 *ordering, const HUD_NATIVE_BAR *before, const HUD_NATIVE_BAR *current, uint32 color, uint16 clut)
{
    float a[4][2], b[4][2];
    float old_left = before->forward ? before->origin + before->boundary[segment] : before->origin - before->boundary[segment + 1];
    float new_left = current->forward ? current->origin + current->boundary[segment] : current->origin - current->boundary[segment + 1];
    float old_width = before->boundary[segment + 1] - before->boundary[segment];
    float new_width = current->boundary[segment + 1] - current->boundary[segment];

    if ((!packet && old_width == 0.0f) || (packet && old_left == new_left && old_width == new_width))
        return;
    for (uint32 corner = 0; corner < 4; ++corner)
    {
        a[corner][0] = old_left + ((corner & 1) ? old_width : 0.0f);
        a[corner][1] = before->y + ((corner & 2) ? 24.0f : 0.0f);
        b[corner][0] = new_left + ((corner & 1) ? new_width : 0.0f);
        b[corner][1] = current->y + ((corner & 2) ? 24.0f : 0.0f);
    }
    if (packet)
    {
        hd_ui_vertices_motion(packet, a, b);
    }
    else
    {
        if (!gpu_register_packet_range(hud_native_empty_tags, sizeof(hud_native_empty_tags)))
            abort();
        HD_UI_PRIMITIVE source = {.packet = &hud_native_empty_tags[frame_clock.draw_bank][kind][side][segment], .bytes = sizeof(uint32), .count = 4, .flags = (uint8)(((color >> 24) & 3) | GPU_DRAW_TEXTURE), .page = 13, .clut = clut, .page_explicit = 1, .anchor = 0};

        for (uint32 corner = 0; corner < 4; ++corner)
        {
            source.colors[corner] = color;
            source.uv[corner][0] = (corner & 1) ? 233.0f : 232.0f;
            source.uv[corner][1] = (corner & 2) ? 192.0f : 168.0f;
            for (uint32 axis = 0; axis < 2; ++axis)
            {
                source.xy[corner][axis] = b[corner][axis];
                source.corner_motion[corner][axis] = a[corner][axis] - b[corner][axis];
            }
        }
        hd_capture_ui_marker(&source, ordering);
    }
}

static uint32 hud_draw_health_bars(uint32 first_val, uint32 first_maximum, uint32 second_val, uint32 second_maximum)
{
    uint32 packet;
    uint32 *ordering;
    uint32 row;
    FUNCTION_MARKER(0x8004E274, "SLUS_004.02");
    packet = work_memory.packet_cursor;
    ordering = graphics_ui_ordering_entry(0);
    for (row = 0; row < HUD_SIDE_COUNT; ++row)
    {
        HUD_HEALTH_BAR *bar = &hud_state.health_bar[row];
        const HUD_HEALTH_BAR_PLACEMENT *placement = &hud_health_bar_placements[row];
        uint32 val = row ? second_val : first_val;
        uint32 maximum = row ? second_maximum : first_maximum;
        sint32 target = bar->target;
        sint32 cur = bar->cur;
        uint32 cached = bar->val;
        sint32 trailing = bar->trailing;
        sint32 old_cur = cur, old_trailing = trailing;
        uint32 segs[3];
        uint32 x;
        uint32 y;
        uint32 cursor;
        uint32 top;
        uint32 bottom;
        uint32 seg;
        if (cached != val)
        {
            sint32 divisor = (sint32)maximum / 152;
            uint32 numerator;
            bar->val = val;
            numerator = val - 1 + (uint32)divisor;
            if (!divisor)
                target = (sint32)numerator < 0 ? 1 : -1;
            else if (numerator == 0x80000000 && divisor == -1)
                target = 0x80000000;
            else
                target = (sint32)numerator / divisor;
        }
        if (target >= 153)
            target = 152;
        if (cur < trailing)
            trailing -= (trailing - cur + 15) >> 4;
        else
            trailing = cur;
        if (cur < target)
        {
            cur += 3;
            if (target < cur)
                cur = target;
        }
        else
        {
            cur = target;
        }
        if (trailing < cur)
            trailing = cur;
        bar->target = (sint16)target;
        bar->cur = (sint16)cur;
        bar->trailing = (sint16)trailing;
        segs[0] = cur;
        segs[1] = (uint32)trailing - (uint32)cur;
        segs[2] = 152 - (uint32)trailing;
        x = placement->x;
        y = placement->y;
        packet = graphics_append_native_four_word_packet(ordering, packet, 0x65000000, x | (y << 16), 0x00180006, 0x7EDEA8E0);
        packet = graphics_append_native_four_word_packet(ordering, packet, 0x65000000, ((x + 150) & 0xFFFF) | (y << 16), 0x00180006, 0x7EDEA8EA);
        if (placement->forward == 1)
            cursor = placement->x + 2;
        else
            cursor = placement->x + 154;
        y = placement->y;
        top = y << 16;
        bottom = (y + 24) << 16;
        HUD_NATIVE_BAR before = {
            (float)cursor, (float)y, {0, (float)old_cur, (float)old_trailing, 152.0f},
              placement->forward == 1
        };
        HUD_NATIVE_BAR current = {
            (float)cursor, (float)y, {0, (float)cur, (float)trailing, 152.0f},
              placement->forward == 1
        };

        for (seg = 0; seg < 3; ++seg)
        {
            uint32 len = segs[seg];
            const void *native_packet = NULL;
            if (len)
            {
                uint32 left;
                uint32 right;
                uint32 pal;
                if (placement->forward == 1)
                {
                    left = cursor;
                    cursor += len;
                }
                else
                {
                    cursor -= len;
                    left = cursor;
                }
                right = (left + len) & 0xFFFF;
                left &= 0xFFFF;
                pal = seg == 0 ? 0x7EDC : seg == 1 ? 0x7EDD : 0x7EDE;
                packet = graphics_append_native_textured_quad(ordering, packet, 0x2D000000, left | top, right | top, left | bottom, right | bottom, (pal << 16) | 0xA8E8, 0x000DA8E9, 0xC0E9C0E8);
                native_packet = ui_packet_read(packet - sizeof(POLY_FT4), sizeof(POLY_FT4));
            }
            hud_capture_native_segment(0, row, seg, native_packet, ordering, &before, &current, 0x2dffffff, (uint16)(seg == 0 ? 0x7edc : seg == 1 ? 0x7edd : 0x7ede));
        }
    }
    work_memory.packet_cursor = packet;
    return 0x800B0000;
}

typedef struct
{
    uint32 sel;
    uint16 target;
    uint16 cur;
    uint16 trailing;
} BALL_POWER_GAUGE;

static BALL_POWER_GAUGE ball_power_gauges[2];
static const uint16 ball_power_layout[2][3] = {
    {1, 10,  434},
    {0, 278, 434},
};

void hud_prepare_portraits(uint32 first_character, uint32 first_variant, uint32 second_character, uint32 second_variant)
{
    uint32 row;
    FUNCTION_MARKER(0x8004E79C, "SLUS_004.02");
    for (row = 0; row < HUD_SIDE_COUNT; ++row)
    {
        uint32 character = row ? second_character : first_character;
        uint32 variant = row ? second_variant : first_variant;
        const ACTOR_CHARACTER_RECORD *resource = actor_get_character_rec(character, variant);
        uint32 desc = hud_portrait_layouts[row].tex;
        uint32 val = resource->width;
        hud_state.portrait[row].width = (uint16)val;
        val = hud_portrait_cluts[variant];
        hud_state.portrait[row].tex = (desc | (val << 16));
        hud_state.portrait[row].variant = (uint16)variant;
        hud_state.portrait[row].tex_page = (uint16)(row ? 23 : 7);
    }
    return;
}

static uint32 hud_draw_portraits(void)
{
    uint32 packet;
    uint32 *ordering;
    uint32 row;
    FUNCTION_MARKER(0x8004E8B4, "SLUS_004.02");
    packet = work_memory.packet_cursor;
    ordering = graphics_ui_ordering_entry(0);
    for (row = 0; row < HUD_SIDE_COUNT; ++row)
    {
        uint32 x = hud_portrait_layouts[row].x;
        uint32 y = hud_portrait_layouts[row].y;
        uint32 tex = hud_state.portrait[row].tex;
        sint32 width = (sint16)hud_state.portrait[row].width;
        uint32 left;
        uint32 right;
        uint32 top;
        uint32 bottom;
        uint32 pal;
        uint32 variant;
        if (row)
            x -= (uint32)width;
        packet = graphics_append_native_four_word_packet(ordering, packet, 0x65000000, (x & 0xFFFF) | (y << 16), ((uint32)width & 0xFFFF) | 0x00100000, tex);
        packet = graphics_append_native_draw_mode(ordering, packet, hud_state.portrait[row].tex_page);
        left = (x - 4) & 0xFFFF;
        top = (y + 9) << 16;
        right = (x - 4 + (uint32)width + 8) & 0xFFFF;
        variant = hud_state.portrait[row].variant;
        pal = hud_label_cluts[variant];
        bottom = (y + 19) << 16;
        packet = graphics_append_native_textured_quad(ordering, packet, 0x2D000000, left | top, right | top, left | bottom, right | bottom, (pal << 16) | 0xA8DC, 0x000DA8DE, 0xB2DEB2DC);
    }
    work_memory.packet_cursor = packet;
    return 0x800B0000;
}

void hud_snapshot_round_wins(uint32 first, uint32 second)
{
    FUNCTION_MARKER(0x8004E580, "SLUS_004.02");
    hud_state.prev_wins[0] = ((uint8)first);
    hud_state.prev_wins[1] = ((uint8)second);
    return;
}

static uint32 hud_draw_round_wins(uint32 first, uint32 second)
{
    uint32 packet;
    uint32 *ordering;
    uint32 row;
    FUNCTION_MARKER(0x8004E594, "SLUS_004.02");
    packet = work_memory.packet_cursor;
    ordering = graphics_ui_ordering_entry(0);
    for (row = 0; row < HUD_SIDE_COUNT; ++row)
    {
        uint32 x = row ? 202 : 151;
        uint32 step = row ? 14 : (uint32)-14;
        uint32 wins = row ? second : first;
        uint32 slot = 0;
        if (round_state.wins_required)
        {
            do
            {
                uint32 empty;
                uint32 tex;
                if ((sint32)slot >= (sint32)wins)
                {
                    empty = 1;
                }
                else
                {
                    empty = 0;
                    if (slot == wins - 1 && hud_state.prev_wins[row] != wins)
                        empty = (frame_clock.sampled_tick & 0x10) != 0;
                }
                tex = hud_round_win_texs[empty];
                packet = graphics_append_native_four_word_packet(ordering, packet, 0x65000000, (x & 0xFFFF) | 0x00460000, 0x0012000F, tex);
                x += step;
                ++slot;
            } while ((sint32)slot < (sint32)round_state.wins_required);
        }
    }
    packet = graphics_append_native_draw_mode(ordering, packet, 13);
    work_memory.packet_cursor = packet;
    return packet;
}

void hud_update_streak(void)
{
    uint32 val;
    FUNCTION_MARKER(0x8004EA60, "SLUS_004.02");
    val = match_control.win_streak;
    hud_state.streak_side = (val ? match_control.primary_player : 0);
    if (val < 1000)
    {
        hud_state.streak_wins = (val);
        return;
    }
    hud_state.streak_wins = (999);
    return;
}

static uint32 hud_draw_streak(void)
{
    sint32 wins;
    uint32 side;
    const HUD_STREAK_LAYOUT *desc;
    uint32 x;
    const uint8 *format;
    FUNCTION_MARKER(0x8004EAB4, "SLUS_004.02");
    wins = hud_state.streak_wins;
    if (!wins)
        return 0x80090000;
    side = hud_state.streak_side != 0;
    if (wins < 2)
        desc = &hud_streak_layouts[0];
    else if (wins < 10)
        desc = &hud_streak_layouts[1];
    else if (wins < 100)
        desc = &hud_streak_layouts[2];
    else
        desc = &hud_streak_layouts[3];
    x = desc->x[side];
    format = desc->format;
    uint32 result = text_render_native(format, (uint32)1, (uint32)8, x, (uint32)432, (uint32)wins);
    return result;
}

void hud_reset_ball_power(void)
{
    uint32 idx;
    BALL_POWER_GAUGE *gauge;

    FUNCTION_MARKER(0x800B496C, "SLUS_004.02-BNS-logical-03");
    for (idx = 0; idx < 2; ++idx)
    {
        gauge = &ball_power_gauges[idx];
        gauge->sel = (0);
        gauge->target = (uint16)0;
        gauge->cur = (uint16)0;
        gauge->trailing = (uint16)0;
    }
    return;
}

void hud_draw_ball_power(uint32 first, uint32 maximum, uint32 second, uint32 highlighted)
{
    uint32 packet;
    uint32 *ordering;
    uint32 side;
    BALL_POWER_GAUGE *gauge;
    uint32 sel;
    uint32 target;
    uint32 cur;
    uint32 trailing;
    uint32 cached;
    uint32 lengths[3];
    uint32 idx;
    uint32 x;
    uint32 y;
    uint32 start;
    uint32 end;
    uint32 top;
    uint32 bottom;
    uint32 color;
    uint32 val;
    uint32 dir;
    uint32 code;
    uint32 pal;
    FUNCTION_MARKER(0x800B49A8, "SLUS_004.02-BNS-logical-03");
    packet = work_memory.packet_cursor;
    ordering = graphics_ui_ordering_entry(0);
    for (side = 0; side < 2; ++side)
    {
        gauge = &ball_power_gauges[side];
        sel = side ? second : first;
        code = side ? 61 : 62;
        target = (sint16)gauge->target;
        cur = (sint16)gauge->cur;
        cached = gauge->sel;
        trailing = (sint16)gauge->trailing;
        sint32 old_cur = (sint32)cur, old_trailing = (sint32)trailing;
        if (cached != sel)
        {
            gauge->sel = (sel);
            target = camera_divide(sel * 76, maximum);
        }
        if ((sint32)target >= 77)
            target = 76;
        if ((sint32)cur < (sint32)trailing)
        {
            val = trailing - cur + 15;
            trailing -= (uint32)((sint32)val >> 4);
        }
        else
        {
            trailing = cur;
        }
        if ((sint32)cur < (sint32)target)
        {
            cur += 3;
            if ((sint32)target < (sint32)cur)
                cur = target;
        }
        else
        {
            cur = target;
        }
        if ((sint32)trailing < (sint32)cur)
            trailing = cur;
        gauge->target = (uint16)target;
        gauge->cur = (uint16)cur;
        gauge->trailing = (uint16)trailing;
        lengths[1] = trailing - cur;
        lengths[2] = 76 - trailing;
        lengths[0] = cur;
        x = ball_power_layout[side][1];
        y = ball_power_layout[side][2];
        color = 0x00808080;
        if (highlighted == (1u << side) && !round_state.pause.owner)
        {
            val = graphics_triangle_wave(frame_clock.sampled_tick << 4);
            color = graphics_scale_rgb(0x00FFFFFF, val);
        }
        val = color | 0x64000000;
        packet = graphics_append_native_four_word_packet(ordering, packet, val, x | (y << 16), 0x00180006, 0x7EDEA8E0);
        packet = graphics_append_native_four_word_packet(ordering, packet, val, ((x + 74) & 0xFFFF) | (y << 16), 0x00180006, 0x7EDEA8EA);
        dir = ball_power_layout[side][0];
        x = ball_power_layout[side][1];
        x += dir == 1 ? 2 : 78;
        y = ball_power_layout[side][2];
        HUD_NATIVE_BAR before = {
            (float)x, (float)y, {0, (float)old_cur, (float)old_trailing, 76.0f},
              dir == 1
        };
        HUD_NATIVE_BAR current = {
            (float)x, (float)y, {0, (float)(sint32)cur, (float)(sint32)trailing, 76.0f},
              dir == 1
        };

        for (idx = 0; idx < 3; ++idx)
        {
            val = lengths[idx];
            uint16 native_clut = (uint16)(idx == 0 ? (((code >> 4) | 0x1f8) << 6) | (code & 15) | 0x10 : idx == 1 ? 0x7edc : 0x7edf);

            if (!val)
            {
                hud_capture_native_segment(1, side, idx, NULL, ordering, &before, &current, color | 0x2c000000, native_clut);
                continue;
            }
            dir = ball_power_layout[side][0];
            if (dir == 1)
            {
                start = x;
                x += val;
            }
            else
            {
                start = x - val;
                x = start;
            }
            if (idx == 0)
                pal = (((code >> 4) | 0x1F8) << 6) | (code & 15) | 0x10;
            else
                pal = idx == 1 ? 0x7EDC : 0x7EDF;
            top = y << 16;
            end = (start + val) & 0xFFFF;
            start &= 0xFFFF;
            bottom = (y + 24) << 16;
            packet = graphics_append_native_textured_quad(ordering, packet, color | 0x2C000000, start | top, end | top, start | bottom, end | bottom, (pal << 16) | 0xA8E8, 0x000DA8E9, 0xC0E9C0E8);
            hud_capture_native_segment(1, side, idx, ui_packet_read(packet - sizeof(POLY_FT4), sizeof(POLY_FT4)), ordering, &before, &current, color | 0x2c000000, native_clut);
        }
    }
    work_memory.packet_cursor = packet;
    return;
}

static void hud_draw_round_banner(MATCH_SESSION *context, uint32 actor, uint32 val)
{
    sint32 x;
    const uint8 *format;
    FUNCTION_MARKER(0x8004EB54, "SLUS_004.02");
    x = hud_banner_x[actor];
    switch (val)
    {
        case 1:
            scr_draw_pad_prompt(actor, hud_banner_name_x[actor], 24, 5);
            break;
        case 2:
            text_render_native(hud_game_over_format, (uint32)2, (uint32)0, (uint32)(x + 32), (uint32)24);
            break;
        case 3:
        {
            uint32 elapsed = context->progress.data.round_ticks;
            uint32 round = context->progress.data.battle_idx;
            uint32 adjust = context->progress.data.total_ticks;
            hud_draw_arcade_stage_clock(round + 1, elapsed + adjust, x, 24);
            break;
        }
        case 4:
        case 5:
        case 6:
        case 9:
            format = val == 4 ? hud_team_battle_format : val == 5 ? hud_time_attack_format : val == 6 ? hud_survival_format : hud_tekken_ball_format;
            text_render_native(format, (uint32)6, (uint32)0, (uint32)x, (uint32)24);
            break;
        case 8:
            hud_draw_survival_place(context->variant.result.totals.word, x, 24);
            hud_draw_match_wins(context->variant.result.stage_key.word, (x + 48), 24);
            break;
        case 10:
        {
            uint32 pal;
            uint32 score;
            if (!actor)
            {
                format = hud_force_score_format;
                pal = 5;
                score = force_run.score;
            }
            else
            {
                format = hud_force_rec_format;
                pal = 2;
                score = force_run.rec_score;
            }
            text_render_native(format, pal, (uint32)0, (uint32)x, (uint32)24, (uint32)6, score);
            break;
        }
        default:
            break;
    }
}

static uint32 hud_draw_match_wins(uint32 wins, uint32 x, uint32 y)
{
    uint32 variant;
    uint8 *tail;
    uint8 *text_buffer;
    const uint8 *text;
    FUNCTION_MARKER(0x800B1B3C, "SLUS_004.02-BNS-logical-00");
    if ((sint32)wins >= 10000)
        wins = 9999;
    if ((sint32)wins < 2)
        variant = 0;
    else if ((sint32)wins < 10)
        variant = 1;
    else if ((sint32)wins < 100)
        variant = 2;
    else if ((sint32)wins < 1000)
        variant = 3;
    else
        variant = 4;
    text_buffer = render_workspace.text_buffer;
    tail = text_copy_to_buffer(text_buffer, text_format_prefix);
    text = hud_match_wins_text[variant];
    text_copy_to_buffer(tail, text);
    return text_render_native(text_buffer, (uint32)1, (uint32)0, x, y, wins);
}

static void hud_draw_survival_place(uint32 count, uint32 x, uint32 y)
{
    uint8 *tail;
    uint8 *text_buffer;
    const uint8 *text;
    FUNCTION_MARKER(0x800B1C14, "SLUS_004.02-BNS-logical-00");
    if (!count)
        return;
    if ((sint32)count >= 11)
        count = 10;
    text_buffer = render_workspace.text_buffer;
    tail = text_copy_to_buffer(text_buffer, text_format_prefix);
    text = hud_survival_places[count - 1];
    text_copy_to_buffer(tail, text);
    text_render_native(text_buffer, (uint32)5, (uint32)0, x, y);
}

static uint32 hud_draw_round_intro(void)
{
    uint32 mode;
    uint32 maximum;
    uint32 round;
    uint32 stage;
    sint32 timer;
    FUNCTION_MARKER(0x8003DCC8, "SLUS_004.02");
    mode = match_control.session.mode;
    if (mode == 2)
    {
        text_render_native(hud_intro_team_battle, (uint32)8, (uint32)2, (uint32)63, (uint32)112);
    }
    else if (mode == 4)
    {
        text_render_native(hud_intro_survival_battle, (uint32)8, (uint32)2, (uint32)19, (uint32)112);
    }
    else if (mode == 5)
    {
        text_render_native(hud_intro_practice_mode, (uint32)8, (uint32)2, (uint32)41, (uint32)112);
    }
    else if (mode == 8)
    {
        stage = match_control.session.progress.data.battle_idx;
        if (stage < 4)
        {
            stage = match_control.session.progress.data.battle_idx;
            text_render_native(hud_intro_numbered_stage, (uint32)8, (uint32)2, (uint32)107, (uint32)112, stage + 1);
        }
        else
        {
            text_render_native(hud_intro_final_stage, (uint32)8, (uint32)2, (uint32)63, (uint32)112);
        }
    }
    else
    {
        maximum = round_state.round_cap;
        round = round_state.number;
        if ((sint32)round >= (sint32)maximum)
        {
            text_render_native(hud_intro_final_round, (uint32)8, (uint32)2, (uint32)63, (uint32)112);
        }
        else
        {
            timer = round_state.sim_tick;
            if ((round == 1 && timer < 61) || (round != 1 && timer <= 0))
                goto ready;
            round = round_state.number;
            text_render_native(hud_intro_numbered_round, (uint32)8, (uint32)2, (uint32)107, (uint32)112, round);
        }
    }
ready:
    round = round_state.number;
    timer = round_state.sim_tick;
    if (timer < (round == 1 ? 106 : 46))
        return 228;
    return text_render_native(hud_intro_ready, (uint32)9, (uint32)2, (uint32)118, (uint32)228);
}

static uint32 hud_draw_round_result(void)
{
    uint32 mode, maximum, round, flags;
    FUNCTION_MARKER(0x8003DF68, "SLUS_004.02");
    mode = match_control.session.mode;
    if (mode == 7)
    {
        maximum = match_control.session.variant.result.player[1].word;
        round = match_control.session.variant.result.player[0].word;
        --maximum;
        if ((sint32)round < (sint32)maximum)
            return maximum;
    }
    if (round_state.reset_request)
        return 0x800B0000;
    flags = round_state.result_flags;
    if (flags & 1)
        return text_render_native(hud_result_time_up, (uint32)3, (uint32)2, (uint32)107, (uint32)228);
    if (flags & 8)
        return text_render_native(hud_result_perfect, (uint32)2, (uint32)2, (uint32)96, (uint32)228);
    if (flags & 4)
        return text_render_native(hud_result_double_ko, (uint32)1, (uint32)2, (uint32)63, (uint32)228);
    return text_render_native(hud_result_ko, (uint32)1, (uint32)2, (uint32)140, (uint32)228);
}

static uint32 hud_draw_winner(void)
{
    sint32 first, second, character;
    uint32 winner, loser, flags, len, pos, val;
    const uint8 *name;
    const ACTOR_CHARACTER_RECORD *rec;
    FUNCTION_MARKER(0x8003E170, "SLUS_004.02");
    first = (sint16)actor_combat[0].round_result;
    second = (sint16)actor_combat[1].round_result;
    if (first == second)
        return text_render_native(hud_result_draw, (uint32)6, (uint32)2, (uint32)140, (uint32)368);
    winner = second >= first;
    loser = 1 - winner;
    flags = match_control.input_mask;
    if (flags == 3 || match_control.session.mode == 2)
    {
        character = (sint16)actor_identity[winner].variant_key;
        rec = actor_get_character_rec_by_key(character);
        name = rec->name.native;
        len = (uint32)strlen((const char *)name);
        pos = (sint32)(sint16)(184 - (len * 11 + 66));
        name = rec->name.native;
        text_render_native_strings(hud_result_named_winner, (uint32)4, (uint32)2, (pos), (uint32)368, name);
        val = match_control.session.result;
        if (!val)
            return val;
        val = match_control.session.mode;
        if (val)
            return val;
        text_render_native(hud_result_winner, (uint32)9, (uint32)1, (winner * 196 + 47), (uint32)104);
        return text_render_native(hud_result_loser, (uint32)9, (uint32)1, (loser * 195 + 54), (uint32)104);
    }
    flags = match_control.input_mask;
    if ((flags >> winner) & 1)
        return text_render_native(hud_result_you_win, (uint32)4, (uint32)2, (uint32)96, (uint32)368);
    return text_render_native(hud_result_you_lose, (uint32)5, (uint32)2, (uint32)96, (uint32)368);
}

static uint32 hud_draw_mode_round_banners(void)
{
    uint32 actor;
    FUNCTION_MARKER(0x8004ED10, "SLUS_004.02");
    for (actor = 0; actor < 2; ++actor)
    {
        uint32 mode = match_control.session.mode;
        uint32 val = 0;
        switch (mode)
        {
            case 0:
                val = match_arcade_prompt_kind(&match_control.session, actor);
                break;
            case 2:
                val = match_team_prompt_kind(&match_control.session, actor);
                break;
            case 3:
                val = match_time_attack_prompt_kind(&match_control.session, actor);
                break;
            case 4:
                val = match_survival_prompt_kind(&match_control.session, actor);
                break;
            case 6:
                val = 1;
                break;
            case 7:
                val = ball_hud_prompt_kind(&match_control.session, actor);
                break;
            case 8:
                val = 10;
                break;
            default:
                break;
        }
        hud_draw_round_banner(&match_control.session, actor, val);
    }
    return 0;
}

uint32 hud_update_round_disp(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second)
{
    uint32 val, state, mode, flag, left, right, timer;
    ACTOR_RESOURCE_INPUT pal;
    const ACTOR_IDENTITY *rec;
    const FORCE_ENEMY *player0, *player1;
    uint32 health0, maximum0, health1, maximum1;
    FUNCTION_MARKER(0x8003D6B0, "SLUS_004.02");
    const ACTOR_HEALTH_STATE *first_health = &actor_health[(uint32)(first - actor_identity)];
    const ACTOR_HEALTH_STATE *second_health = &actor_health[(uint32)(second - actor_identity)];
    val = frame_clock.catch_up_frame;
    if (val)
        return val;
    if (!match_control.demo_active && !match_control.session.challenger_active)
    {
        state = round_state.phase;
        if (!state)
        {
            if (round_state.sim_tick)
            {
                hud_draw_round_intro();
                round_play_announcer();
            }
        }
        else if (state == 2)
        {
            if (match_control.session.mode != 8 || (round_state.result_flags & 1))
            {
                hud_draw_round_result();
                if (!round_state.pause.owner)
                    round_play_result_cue();
            }
        }
        else if (state == 6 || state == 9)
        {
            mode = match_control.session.mode;
            if (mode != 8 && mode != 5)
            {
                hud_draw_winner();
                if (match_control.session.result || !round_state.skip_requested || round_state.pause.owner)
                    round_play_winner_cue();
            }
        }
    }
    if (!match_control.hud_enabled)
        return 0;
    flag = match_control.session.options.data.round_hud_variant;
    pal = work_memory.ui_ordering;
    if (flag)
        hud_draw_streak();
    mode = match_control.session.mode;
    if (mode != 6)
    {
        val = work_memory.secondary_ui_ordering.address;
        work_memory.ui_ordering = work_memory.secondary_ui_ordering;
    }
    if (mode == 8)
    {
        force_draw_portraits();
        hud_draw_mode_round_banners();
        timer = 0xFFFFFFFF;
        if (!round_state.timer_disabled)
        {
            val = round_state.time_left + 59;
            timer = ((sint32)val / 60);
        }
        text_draw_two_digit_number(timer, 184, 22, 0x7F1C);
        rec = force_primary_actor();
        player0 = force_get_enemy(0);
        player1 = force_get_enemy(1);
        force_draw_health(rec, player0, player1);
    }
    else
    {
        if (mode == 6)
            text_render_native(hud_game_over_format, (uint32)2, (uint32)1, (uint32)126, (uint32)260);
        hud_draw_portraits();
        if (mode == 2)
        {
            if (round_state.pause.menu_action != 2 || round_state.pause.menu_cooldown)
                team_draw_round_markers();
        }
        else
        {
            left = (sint16)actor_combat[(uint32)(first - actor_identity)].win_count;
            right = (sint16)actor_combat[(uint32)(second - actor_identity)].win_count;
            hud_draw_round_wins(left, right);
        }
        hud_draw_mode_round_banners();
        timer = 0xFFFFFFFF;
        if (!round_state.timer_disabled)
        {
            val = round_state.time_left + 59;
            timer = ((sint32)val / 60);
        }
        text_draw_two_digit_number(timer, 184, 22, 0x7F1C);
        health0 = first_health->cur;
        maximum0 = first_health->max;
        health1 = second_health->cur;
        maximum1 = second_health->max;
        hud_draw_health_bars(health0, maximum0, health1, maximum1);
    }
    work_memory.ui_ordering = pal;
    return 0x800B0000;
}

static const uint8 arcade_stage_format[] = "%c%f%H%VSTAGE%2d";

static const uint8 arcade_final_stage_format[] = "%c%f%H%V FINAL";

static const uint8 arcade_clock_separators[] = "%c%f%H%V'%H\"";

static const uint8 arcade_clock_digits[] = "%c%f%H%V%02d%H%02d%H%02d";

static uint32 hud_draw_arcade_stage_clock(uint32 round, uint32 elapsed, uint32 x, uint32 y)
{
    uint32 total_seconds, minutes, seconds, centiseconds, clock_x;
    FUNCTION_MARKER(0x800B19B0, "SLUS_004.02-BNS-logical-00");
    if (elapsed > 359999)
        elapsed = 359999;
    total_seconds = elapsed / 60;
    minutes = total_seconds / 60;
    seconds = total_seconds - minutes * 60;
    centiseconds = ((elapsed - total_seconds * 60) * 100) / 60;
    clock_x = x + 75;
    if ((sint32)round < 10 || (frame_clock.sampled_tick & 0x20))
        text_render_native(arcade_stage_format, (uint32)7, (uint32)0, x, y, round);
    else
        text_render_native(arcade_final_stage_format, (uint32)7, (uint32)0, x, y);
    text_render_native(arcade_clock_separators, (uint32)5, (uint32)0, clock_x + 17, y - 2, clock_x + 42);
    return text_render_native(arcade_clock_digits, (uint32)5, (uint32)0, clock_x, y, minutes, clock_x + 24, seconds, clock_x + 50, centiseconds);
}

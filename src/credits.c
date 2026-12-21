#include <stdlib.h>
#include <string.h>

#include "credits.h"
#include "credits_assets.h"
#include "gallery_assets.h"
#include "game_functions.h"
#include "hd.h"
#include "psx_gpu.h"
#include "resource_files.h"

typedef struct
{
    uint32 scroll_y;
    uint32 first_line;
    uint32 phase;
    uint8 fade_extent;
    uint8 reserved_phase_byte;
    uint8 r;
    uint8 g;
    uint8 b;
    uint32 center;
    uint32 text_y;
    uint32 text_left;
    uint32 text_right;
    uint32 margin;
    uint32 text_width;
    uint32 scroll_subframe;
    uint8 brightness;
    uint32 line;
    uint32 line_y;
    uint32 measured_width;
    uint32 fade_level;
    uint32 terminal_fade_ticks;
    uint32 terminal_hold_ticks;
    uint32 panel_packet;
    uint32 glyph_packet;
    uint32 *ordering;
} CREDITS_DRAW_STATE;

typedef union CREDITS_TIM_BUFFER
{
    uint32 alignment;
    uint16 pix[3812];
} CREDITS_TIM_BUFFER;

static CREDITS_TIM_BUFFER credits_tex_buffer;
static void credits_upload_tex(const GALLERY_RESOURCE *asset);

static CREDITS_DRAW_STATE credits_draw;
static sint32 credits_native_offset;
static float credits_native_motion;
static uint32 credits_native_ready;

typedef struct
{
    uint32 frame_ticks;
    uint32 skip_requested;
    uint32 terminal_stage;
} CREDITS_PROGRESS_STATE;

static CREDITS_PROGRESS_STATE credits_progress;

static void credits_set_brightness(uint32 distance);
static void credits_draw_fade(uint32 first, uint32 inverted, uint32 half);
static uint32 credits_draw_quad(uint32 packet, uint32 color0, uint32 color1, uint32 color2, uint32 color3, uint32 xy0, uint32 xy1, uint32 xy2, uint32 xy3);
static uint32 credits_draw_panel(uint32 left, uint32 top, uint32 text_left, uint32 right, uint32 width, uint32 red, uint32 green, uint32 blue);
static uint32 credits_draw_logo(uint32 color);
static uint32 credits_draw_text(uint32 x, uint32 y, uint32 font, uint32 color, const char *text);
static sint32 credits_limit_color(sint32 value, sint32 limit);
static uint32 credits_measure_text(const char *text, uint32 font);

static void credits_set_brightness(uint32 distance)
{
    uint32 candidate = ((distance * 2) | 1) & 255;

    if (candidate >= 91)
    {
        uint32 color = (90 - ((candidate - 90) >> 1)) & 255;

        credits_draw.brightness = (uint8)(color);
        if (color < 80)
            credits_draw.brightness = (uint8)(80);
    }
}

static void credits_draw_fade(uint32 first, uint32 inverted, uint32 half)
{
    sint32 r;
    sint32 g;
    sint32 b;
    uint32 left;
    uint32 top;
    uint32 text_left;
    uint32 right;
    uint32 width;
    uint32 r_byte;
    uint32 g_byte;
    uint32 b_byte;
    uint32 product = first * 7;

    r = credits_limit_color(half ? (sint32)product / 2 : (sint32)product, 253);
    product = first * (half ? 3 : 6);
    credits_draw.r = (uint8)(inverted ? 253 - (uint32)r : (uint32)r);
    g = credits_limit_color((sint32)product, 219);
    product = first * 5;
    credits_draw.g = (uint8)(inverted ? 219 - (uint32)g : (uint32)g);
    b = credits_limit_color(half ? (sint32)product / 2 : (sint32)product, 182);
    if (inverted)
    {
        left = credits_draw.center;
        top = credits_draw.text_y;
        text_left = credits_draw.text_left;
        right = credits_draw.text_right;
        width = credits_draw.text_width;
        credits_draw.b = (uint8)(182 - (uint32)b);
    }
    else
    {
        credits_draw.b = (uint8)(b);
        width = credits_draw.text_width;
        left = credits_draw.center;
        top = credits_draw.text_y;
        text_left = credits_draw.text_left;
        right = credits_draw.text_right;
    }
    r_byte = credits_draw.r;
    g_byte = credits_draw.g;
    b_byte = credits_draw.b;
    credits_draw_panel(left, top, text_left, right, width, r_byte, g_byte, b_byte);
}

uint32 credits_update(uint32 initialize, sint32 incoming_style)
{
    uint32 phase;
    uint32 buffer;
    uint32 idx;
    const char *pointer;
    uint32 width;
    uint32 center;
    uint32 margin;
    uint32 left;
    uint32 right;
    uint32 y;
    uint32 text_y;
    uint32 font;
    uint32 color;
    uint32 distance;
    uint32 counter;
    uint32 timer;
    uint32 result;
    uint32 first_input;
    uint32 second_input;
    sint32 signed_timer;
    sint32 terminal;
    sint32 style = incoming_style;

    FUNCTION_MARKER(0x80102EEC, "SLUS_004.02-BNS-logical-08");
    credits_draw.ordering = graphics_ui_ordering_entry(28);
    credits_native_motion = 0.0f;
    if (initialize != 0)
    {
        credits_native_ready = 0;
        credits_draw.phase = (0);
        credits_draw.scroll_y = (480);
        credits_draw.first_line = (0);
        credits_draw.fade_extent = (uint8)120;
        credits_draw.reserved_phase_byte = (uint8)0;
        credits_draw.margin = (32);
        credits_draw.scroll_subframe = (0);
        credits_progress.frame_ticks = (0);
        credits_progress.skip_requested = 0;
        credits_progress.terminal_stage = 0;
        credits_draw.line = (0);
        credits_draw.terminal_hold_ticks = (0);
        credits_draw.terminal_fade_ticks = (0);
        credits_draw.r = (uint8)253;
        credits_draw.g = (uint8)219;
        credits_draw.b = (uint8)182;
        credits_upload_tex(&credits_texs[0]);
        credits_upload_tex(&credits_texs[1]);
        credits_upload_tex(&credits_texs[2]);
        goto finish;
    }
    first_input = pad_input.pressed[0];
    second_input = pad_input.pressed[1];
    if (((first_input | second_input) & 0x8F0) != 0)
        credits_progress.skip_requested = (1);
    buffer = frame_clock.draw_bank;
    credits_draw.panel_packet = buffer * GALLERY_PANEL_BANK_BYTES;
    phase = credits_draw.phase;
    credits_draw.glyph_packet = 2 * GALLERY_PANEL_BANK_BYTES + buffer * CREDITS_GLYPH_BANK_BYTES;
    switch (phase)
    {
        case 0:
            if ((sint32)credits_progress.frame_ticks >= 31)
            {
                sound_play_effect(0, 0xC7C0, 0);
                credits_draw.phase = (1);
                credits_progress.frame_ticks = (0);
            }
            break;
        case 1:
            if (credits_progress.frame_ticks == 240)
            {
                music_play(4, 0);
                credits_draw.phase = (2);
            }
            break;
        case 2:
            if (media_poll_init() == 0)
            {
                credits_draw.phase = (3);
                credits_draw.first_line = (0);
                credits_progress.frame_ticks = (0);
            }
            break;
        case 3:
            if (credits_progress.frame_ticks == 60)
            {
                credits_draw.phase = (4);
                credits_progress.frame_ticks = (0);
            }
            break;
        case 4:
            credits_draw.brightness = (uint8)90;
            while ((idx = credits_draw.line), credits_titles[idx] != 0)
            {
                font = idx == 0;
                y = (font ? 0 : 18) + 220;
                idx = credits_draw.line;
                pointer = credits_titles[idx];
                width = credits_measure_text(pointer, font);
                credits_draw.measured_width = (width);
                center = 152 - (uint32)((sint32)width / 2);
                credits_draw.text_width = (width);
                margin = credits_draw.margin;
                signed_timer = credits_progress.frame_ticks;
                credits_draw.center = (center);
                credits_draw.text_y = (y);
                credits_draw.text_left = (center + margin);
                credits_draw.text_right = (center + margin + width);
                if (signed_timer < 37)
                {
                    if (signed_timer < 30)
                        credits_set_brightness(440 - y);
                    timer = credits_progress.frame_ticks;
                    credits_draw_fade(timer, 1, 0);
                }
                else if (signed_timer >= 181)
                {
                    distance = 210 - (uint32)signed_timer;
                    credits_draw.brightness = (uint8)(3 * distance + 1);
                    credits_draw.fade_level = (credits_draw.fade_extent - 4 * distance);
                }
                if ((sint32)credits_progress.frame_ticks < 210)
                {
                    left = credits_draw.text_left;
                    text_y = credits_draw.text_y;
                    idx = credits_draw.line;
                    color = credits_draw.brightness;
                    pointer = credits_titles[idx];
                    credits_draw_text(left, text_y, font, color, pointer);
                }
                credits_draw.line = (credits_draw.line + 1);
            }
            credits_draw.line = (0);
            if (credits_progress.frame_ticks == 239)
                credits_draw.phase = (5);
            break;
        case 5:
            y = credits_draw.scroll_y;
            if ((sint32)y < -18)
            {
                idx = credits_draw.first_line + 1;
                pointer = credits_lines[idx];
                credits_draw.scroll_y = (y + 18);
                credits_draw.first_line = (idx);
                if (pointer == 0)
                {
                    credits_draw.brightness = (uint8)0;
                    credits_draw.scroll_y = (0);
                    credits_draw.phase = (6);
                    return 0;
                }
            }
            sint32 native_offset = (sint32)credits_draw.scroll_y - (sint32)credits_draw.first_line * 18;
            credits_native_motion = credits_native_ready ? (float)(credits_native_offset - native_offset) : 0.0f;
            credits_native_offset = native_offset;
            credits_native_ready = 1;
            credits_draw.brightness = (uint8)90;
            credits_draw.line = (credits_draw.first_line);
            y = credits_draw.scroll_y;
            credits_draw.line_y = (y);
            if ((sint32)y < 480)
            {
                for (;;)
                {
                    pointer = credits_lines[credits_draw.line];
                    if (pointer == 0)
                    {
                        if (credits_progress.terminal_stage == 0)
                            credits_progress.terminal_stage = (1);
                        break;
                    }
                    switch (*pointer)
                    {
                        case '0':
                            style = 0;
                            break;
                        case '1':
                            style = 1;
                            break;
                        case '2':
                            style = 2;
                            break;
                        case '3':
                            style = game_settings.ball_unlocked ? 3 : -1;
                            break;
                        case '4':
                            style = game_settings.ball_unlocked ? -1 : 0;
                            break;
                        case '5':
                            style = (game_settings.costume_unlocks & 0x40000) ? 1 : -1;
                            break;
                        default:
                            break;
                    }
                    if (style == 0 || style == 1 || style == 3)
                    {
                        idx = credits_draw.line;
                        pointer = credits_lines[idx];
                        width = credits_measure_text(pointer, style == 1 ? 0 : 1);
                        center = 152 - (uint32)((sint32)width / 2);
                        credits_draw.measured_width = (width);
                        margin = credits_draw.margin;
                        credits_draw.center = (center);
                        credits_draw.text_width = (width);
                        left = center + margin;
                        y = credits_draw.line_y;
                        if (style == 0)
                            terminal = credits_progress.terminal_stage;
                        right = left + width;
                        credits_draw.text_left = (left);
                        credits_draw.text_right = (right);
                        text_y = y + (style == 0 ? 4 : style == 3 ? 20 : 0);
                        credits_draw.text_y = (text_y);
                        if (style == 0 && terminal != 0)
                        {
                            if (terminal == 1)
                                credits_draw.terminal_hold_ticks = (credits_draw.terminal_hold_ticks + 1);
                            if (credits_draw.terminal_hold_ticks == 620)
                            {
                                credits_progress.terminal_stage = (2);
                                credits_draw.terminal_hold_ticks = (0);
                            }
                            terminal = credits_progress.terminal_stage;
                            if (terminal >= 2)
                            {
                                counter = credits_draw.terminal_fade_ticks + 1;
                                credits_draw.terminal_fade_ticks = (counter);
                                if (terminal == 2)
                                {
                                    color = (uint8)credits_draw.terminal_fade_ticks;
                                    credits_draw.fade_level = (counter);
                                    credits_draw.brightness = (uint8)(80 - color);
                                    if (counter == 80)
                                    {
                                        credits_progress.terminal_stage = (3);
                                        credits_draw.terminal_fade_ticks = (0);
                                    }
                                    credits_draw_fade(counter, 0, 0);
                                }
                                else if (terminal == 3)
                                {
                                    credits_draw.fade_level = (counter);
                                    credits_draw.brightness = (uint8)1;
                                    if (counter == 80)
                                    {
                                        credits_progress.terminal_stage = (4);
                                        credits_draw.brightness = (uint8)0;
                                        credits_draw.scroll_y = (0);
                                        credits_draw.phase = (6);
                                        return 0;
                                    }
                                    credits_draw_fade(counter, 1, 0);
                                }
                                else
                                {
                                    credits_draw.brightness = (uint8)80;
                                }
                            }
                        }
                        else if (y - (style == 0 ? 356 : style == 1 ? 360 : 340) < 80)
                        {
                            distance = 440 - text_y;
                            credits_draw.fade_level = (distance);
                            credits_set_brightness(distance);
                            credits_draw_fade(credits_draw.fade_level, 1, 0);
                        }
                        else if (y - (style == 0 ? 16 : style == 1 ? 20 : 0) < 80)
                        {
                            distance = 100 - text_y;
                            color = (uint8)credits_draw.text_y;
                            credits_draw.fade_level = (distance);
                            credits_draw.brightness = (uint8)(color - 19);
                            credits_draw_fade(distance, 0, 1);
                        }
                        else if (y - (style == 0 ? 16 : style == 1 ? 20 : 0) < 420)
                        {
                            credits_draw.brightness = (uint8)80;
                        }
                        else
                        {
                            credits_draw.brightness = (uint8)1;
                            credits_draw_panel(center, text_y, left, right, width, 253, 219, 182);
                        }
                        if (style != 1)
                            (void)credits_draw.scroll_subframe;
                        if (style == 1)
                        {
                            y = credits_draw.line_y;
                            left = credits_draw.text_left;
                            color = credits_draw.brightness;
                        }
                        else
                        {
                            left = credits_draw.text_left;
                            color = credits_draw.brightness;
                            y = credits_draw.line_y;
                        }
                        idx = credits_draw.line;
                        pointer = credits_lines[idx];
                        if (style == 1)
                            (void)credits_draw.scroll_subframe;
                        credits_draw_text(left, y + (style == 0 ? 4 : style == 3 ? 20 : 0), style == 1 ? 0 : 1, color, pointer + 1);
                    }
                    idx = credits_draw.line;
                    y = credits_draw.line_y + 18;
                    credits_draw.line_y = (y);
                    credits_draw.line = (idx + 1);
                    if ((sint32)y >= 480)
                        break;
                }
            }
            if (credits_progress.terminal_stage == 0)
            {
                if (credits_draw.scroll_subframe != 0)
                    credits_draw.scroll_y = (credits_draw.scroll_y - 2);
                else
                    credits_draw.scroll_y = (credits_draw.scroll_y - 1);
            }
            break;
        case 6:
            if (credits_progress.frame_ticks == 9060)
            {
                credits_progress.frame_ticks = (0);
                credits_draw.phase = (7);
            }
            break;
        case 7:
            signed_timer = credits_progress.frame_ticks;
            if (signed_timer >= 180)
                return 1;
            if (signed_timer < 11)
                credits_draw.brightness = (uint8)(credits_draw.brightness + 12);
            else if (signed_timer >= 121)
                credits_draw.brightness = (uint8)(credits_draw.brightness - 2);
            credits_draw_logo(credits_draw.brightness);
            break;
        default:
            break;
    }
    counter = credits_draw.scroll_subframe + 1;
    credits_draw.scroll_subframe = (counter);
    if (counter == 2)
        credits_draw.scroll_subframe = (0);
finish:
    timer = credits_progress.frame_ticks;
    result = credits_progress.skip_requested;
    credits_progress.frame_ticks = (timer + 1);
    return result;
}

static uint32 credits_draw_quad(uint32 packet, uint32 color0, uint32 color1, uint32 color2, uint32 color3, uint32 xy0, uint32 xy1, uint32 xy2, uint32 xy3)
{
    uint32 *ordering = credits_draw.ordering;

    credits_draw.panel_packet = (uint32)(packet);
    hd_ui_translate(0, 0, 0, credits_native_motion);
    uint32 next = graphics_append_native_gouraud_quad(ordering, packet, color0, color1, color2, color3, xy0, xy1, xy2, xy3);
    hd_ui_translate(0, 0, 0, 0);
    return next;
}

static uint32 credits_draw_panel(uint32 left, uint32 top, uint32 text_left, uint32 right, uint32 width, uint32 r, uint32 g, uint32 b)
{
    uint32 packet;
    uint32 *ordering;
    uint32 bright;
    uint32 dim;
    uint32 bright_command;
    uint32 dim_command;
    uint32 edge_left;
    uint32 fade_left;
    uint32 inner_left;
    uint32 cap_left;
    uint32 stem_left;
    uint32 join_left;
    uint32 text_right;
    uint32 inner_right;
    uint32 cap_right;
    uint32 outer_right;
    uint32 stem_right;
    uint32 edge_right;
    uint32 join_right;
    uint32 row0;
    uint32 row1;
    uint32 row2;
    uint32 row3;
    uint32 row4;
    uint32 row5;

    FUNCTION_MARKER(0x80104190, "SLUS_004.02-BNS-logical-08");
    ordering = credits_draw.ordering;
    packet = credits_draw.panel_packet;
    r &= 255;
    g &= 255;
    b &= 255;
    bright = r | (g << 8) | (b << 16);
    dim = (r >> 1) | ((g >> 1) << 8) | ((b >> 1) << 16);
    bright_command = bright | 0x3A000000;
    dim_command = dim | 0x3A000000;
    packet = graphics_append_native_draw_mode(ordering, packet, 32);

    edge_left = (left - 32) & 0xFFFF;
    fade_left = (left - 16) & 0xFFFF;
    inner_left = (left + 24) & 0xFFFF;
    cap_left = (left + 48) & 0xFFFF;
    stem_left = (left + 36) & 0xFFFF;
    join_left = (left + 22) & 0xFFFF;
    text_right = (text_left + width - 24) & 0xFFFF;
    text_left = (text_left + 16) & 0xFFFF;
    inner_right = (right - 24) & 0xFFFF;
    cap_right = right & 0xFFFF;
    outer_right = (right + 40) & 0xFFFF;
    stem_right = (right - 12) & 0xFFFF;
    edge_right = (right + 56) & 0xFFFF;
    join_right = (right + 2) & 0xFFFF;
    row0 = (top - 2) << 16;
    row1 = (top + 1) << 16;
    row2 = (top + 4) << 16;
    row3 = (top + 7) << 16;
    row4 = (top + 10) << 16;
    row5 = (top + 13) << 16;

    packet = credits_draw_quad(packet, 0x3A000000, dim, 0, dim, fade_left | row0, inner_left | row0, fade_left | row1, inner_left | row1);
    packet = credits_draw_quad(packet, dim_command, dim, dim, bright, inner_left | row0, cap_left | row0, inner_left | row1, cap_left | row1);
    packet = credits_draw_quad(packet, dim_command, dim, bright, bright, text_left | row0, text_right | row0, text_left | row1, text_right | row1);
    packet = credits_draw_quad(packet, dim_command, dim, dim, bright, cap_right | row0, inner_right | row0, cap_right | row1, inner_right | row1);
    packet = credits_draw_quad(packet, 0x3A000000, dim, 0, dim, outer_right | row0, cap_right | row0, outer_right | row1, cap_right | row1);

    packet = credits_draw_quad(packet, 0x3A000000, bright, 0, bright, edge_left | row1, stem_left | row1, edge_left | row2, stem_left | row2);
    packet = credits_draw_quad(packet, bright_command, bright, bright, bright, stem_left | row1, cap_left | row1, stem_left | row2, cap_left | row2);
    packet = credits_draw_quad(packet, bright_command, bright, bright, bright, text_left | row1, text_right | row1, text_left | row2, text_right | row2);
    packet = credits_draw_quad(packet, bright_command, bright, bright, bright, inner_right | row1, stem_right | row1, inner_right | row2, stem_right | row2);
    packet = credits_draw_quad(packet, bright_command, 0, bright, 0, stem_right | row1, edge_right | row1, stem_right | row2, edge_right | row2);

    packet = credits_draw_quad(packet, 0x3A000000, dim, 0, bright, edge_left | row2, join_left | row2, edge_left | row3, join_left | row3);
    packet = credits_draw_quad(packet, dim_command, bright, bright, bright, join_left | row2, cap_left | row2, join_left | row3, cap_left | row3);
    packet = credits_draw_quad(packet, bright_command, bright, bright, bright, text_left | row2, text_right | row2, text_left | row3, text_right | row3);
    packet = credits_draw_quad(packet, dim_command, bright, bright, bright, join_right | row2, inner_right | row2, join_right | row3, inner_right | row3);
    packet = credits_draw_quad(packet, 0x3A000000, dim, 0, bright, edge_right | row2, join_right | row2, edge_right | row3, join_right | row3);

    packet = credits_draw_quad(packet, 0x3A000000, bright, 0, bright, edge_left | row3, stem_left | row3, edge_left | row4, stem_left | row4);
    packet = credits_draw_quad(packet, bright_command, bright, bright, bright, stem_left | row3, cap_left | row3, stem_left | row4, cap_left | row4);
    packet = credits_draw_quad(packet, bright_command, bright, bright, bright, text_left | row3, text_right | row3, text_left | row4, text_right | row4);
    packet = credits_draw_quad(packet, bright_command, bright, bright, bright, inner_right | row3, stem_right | row3, inner_right | row4, stem_right | row4);
    packet = credits_draw_quad(packet, bright_command, 0, bright, 0, stem_right | row3, edge_right | row3, stem_right | row4, edge_right | row4);

    packet = credits_draw_quad(packet, dim_command, 0, dim, 0, inner_left | row4, fade_left | row4, inner_left | row5, fade_left | row5);
    packet = credits_draw_quad(packet, bright_command, dim, dim, dim, cap_left | row4, inner_left | row4, cap_left | row5, inner_left | row5);
    packet = credits_draw_quad(packet, bright_command, bright, dim, dim, text_left | row4, text_right | row4, text_left | row5, text_right | row5);
    packet = credits_draw_quad(packet, bright_command, dim, dim, dim, inner_right | row4, cap_right | row4, inner_right | row5, cap_right | row5);
    packet = credits_draw_quad(packet, dim_command, 0, dim, 0, cap_right | row4, outer_right | row4, cap_right | row5, outer_right | row5);
    credits_draw.panel_packet = (packet);
    return packet;
}

static uint32 credits_draw_logo(uint32 color)
{
    uint32 packet;
    uint32 next_packet;
    uint32 *ordering;
    uint32 *ordering_header;
    uint32 tag;
    uint32 link;
    uint32 result;
    uint32 part;
    uint32 left;
    uint32 right;
    uint32 tex_right;

    FUNCTION_MARKER(0x80104CA4, "SLUS_004.02-BNS-logical-08");
    next_packet = credits_draw.glyph_packet;
    for (part = 0; part < 2; ++part)
    {
        left = part == 0 ? 54 : 310;
        right = part == 0 ? 310 : 315;
        tex_right = part == 0 ? 255 : 4;
        POLY_FT4 *poly = (POLY_FT4 *)ui_packet_view(next_packet, sizeof(*poly));
        setPolyFT4(poly);
        setShadeTex(poly, 0);
        setSemiTrans(poly, 1);
        setRGB0(poly, color, color, color);
        poly->p[1].attr = part == 0 ? 10 : 11;
        poly->p[0].attr = 0x2C28;
        setUV4(poly, 0, 128, tex_right, 128, 0, 172, tex_right, 172);
        packet = next_packet;
        ordering = credits_draw.ordering;
        tag = poly->tag;
        setXY4(poly, left, 220, right, 220, left, 265, right, 265);
        ordering_header = ordering;
        link = *ordering_header;
        poly->tag = (tag & 0xFF000000) | (link & 0xFFFFFF);
        next_packet = packet + sizeof(*poly);
        link = *ordering_header;
        credits_draw.glyph_packet = (next_packet);
        result = (link & 0xFF000000) | ui_packet_link(packet, poly);
        hd_capture_ui_polygon(poly, sizeof(*poly), 4, (uint32[]){poly->rgbc.rgbc, poly->rgbc.rgbc, poly->rgbc.rgbc, poly->rgbc.rgbc}, (uint32[]){poly->p[0].xy.xy, poly->p[1].xy.xy, poly->p[2].xy.xy, poly->p[3].xy.xy}, (uint32[]){poly->p[0].uv_attr, poly->p[1].uv_attr, poly->p[2].uv_attr, poly->p[3].uv_attr}, poly->p[1].attr, poly->p[0].attr);
        *ordering_header = result;
    }
    return result;
}

static uint32 credits_draw_text(uint32 x, uint32 y, uint32 font, uint32 color, const char *text)
{
    const uint8 *widths;
    uint32 space;
    uint32 row_base;
    uint32 bottom;
    uint32 character;
    uint32 width;
    uint32 tex_x;
    uint32 tex_y;
    uint32 packet;
    POLY_FT4 *poly;
    uint32 *ordering;
    uint32 *ordering_header;
    uint32 tag;
    uint32 link;
    sint32 columns;
    sint32 cell_width;
    sint32 glyph;

    FUNCTION_MARKER(0x80104FA0, "SLUS_004.02-BNS-logical-08");
    hd_ui_translate(0, 0, 0, credits_native_motion);
    color &= 255;
    if ((font & 0xFFFF) != 0)
    {
        columns = 21;
        row_base = 0;
        cell_width = 12;
        space = 8;
        widths = credits_small_widths;
    }
    else
    {
        columns = 14;
        row_base = 36;
        cell_width = 18;
        space = 12;
        widths = credits_large_widths;
    }
    bottom = y + 12;
    for (;;)
    {
        character = *text;
        ++text;
        if (character == 0)
        {
            hd_ui_translate(0, 0, 0, 0);
            return 0;
        }
        if (character == 32)
            width = space;
        else
        {
            glyph = (sint32)character - (character < 0x31 ? 33 : 34);
            tex_y = (uint32)((glyph / columns) * 12) + row_base;
            width = widths[glyph];
            tex_x = ((glyph % columns) * cell_width);
            packet = credits_draw.glyph_packet;
            poly = (POLY_FT4 *)ui_packet_view(packet, sizeof(*poly));
            setPolyFT4(poly);
            setShadeTex(poly, 0);
            setSemiTrans(poly, 1);
            setRGB0(poly, color, color, color);
            poly->p[0].uv.u = (uint8)tex_x;
            poly->p[1].attr = (uint16)42;
            poly->p[0].attr = (uint16)0x1828;
            poly->p[0].uv.v = (uint8)tex_y;
            poly->p[1].uv.u = (uint8)(tex_x + width);
            poly->p[1].uv.v = (uint8)tex_y;
            poly->p[2].uv.u = (uint8)tex_x;
            poly->p[2].uv.v = (uint8)(tex_y + 12);
            poly->p[3].uv.u = (uint8)(tex_x + width);
            poly->p[3].uv.v = (uint8)(tex_y + 12);
            poly->p[1].xy.x = (sint16)(x + width);
            poly->p[3].xy.x = (sint16)(x + width);
            ordering = graphics_ui_ordering_entry(24);
            tag = poly->tag;
            poly->p[0].xy.x = (sint16)x;
            poly->p[0].xy.y = (sint16)y;
            poly->p[1].xy.y = (sint16)y;
            poly->p[2].xy.x = (sint16)x;
            poly->p[2].xy.y = (sint16)bottom;
            poly->p[3].xy.y = (sint16)bottom;
            ordering_header = ordering;
            link = *ordering_header;
            poly->tag = (tag & 0xFF000000) | (link & 0xFFFFFF);
            link = *ordering_header;
            credits_draw.glyph_packet = packet + sizeof(*poly);
            *ordering_header = (link & 0xFF000000) | ui_packet_link(packet, poly);
            hd_capture_ui_polygon(poly, sizeof(*poly), 4, (uint32[]){poly->rgbc.rgbc, poly->rgbc.rgbc, poly->rgbc.rgbc, poly->rgbc.rgbc}, (uint32[]){poly->p[0].xy.xy, poly->p[1].xy.xy, poly->p[2].xy.xy, poly->p[3].xy.xy}, (uint32[]){poly->p[0].uv_attr, poly->p[1].uv_attr, poly->p[2].uv_attr, poly->p[3].uv_attr}, poly->p[1].attr, poly->p[0].attr);
        }
        x += width;
    }
}

static sint32 credits_limit_color(sint32 val, sint32 limit)
{
    FUNCTION_MARKER(0x80104BE8, "SLUS_004.02-BNS-logical-08");
    return val < limit ? val : limit;
}

static uint32 credits_measure_text(const char *text, uint32 font)
{
    const uint8 *widths;
    uint32 space;
    uint32 width;
    uint32 character;

    FUNCTION_MARKER(0x80104C04, "SLUS_004.02-BNS-logical-08");
    widths = font != 0 ? credits_small_widths : credits_large_widths;
    space = font != 0 ? 8 : 10;
    character = *text;
    width = 0;
    while (character != 0)
    {
        if (character < 0x31)
        {
            if (character == 0x20)
                width += space;
            else
                width += widths[*text - 33];
        }
        else
            width += widths[*text - 34];
        ++text;
        character = *text;
    }
    return width;
}

static void credits_upload_tex(const GALLERY_RESOURCE *asset)
{
    GpuTimImage decoded;
    uint8 *data = (uint8 *)credits_tex_buffer.pix;
    uint32 bytes = asset->bytes;

    FUNCTION_MARKER(0x80104F30, "SLUS_004.02-BNS-logical-08");
    frame_clock_adjust_draw_hold(1);
    memcpy(data, asset->data, bytes);
    if (data[0] != 16 || data[1] || data[2] || data[3] || !gpu_read_tim_body(data + 4, bytes - 4, &decoded) || !decoded.clut_data || (uint32)decoded.clut.w * (uint32)decoded.clut.h * 2 > bytes - (uint32)(decoded.clut_data - data) || (uint32)decoded.pixels.w * (uint32)decoded.pixels.h * 2 > bytes - (uint32)(decoded.pixel_data - data))
    {
        frame_clock_adjust_draw_hold(0);
        return;
    }
    LoadImagePSX(&decoded.clut, (uint32 *)decoded.clut_data);
    DrawSync(0);
    LoadImagePSX(&decoded.pixels, (uint32 *)decoded.pixel_data);
    DrawSync(0);
    frame_clock_adjust_draw_hold(0);
}

void credits_reset_progress(void)
{
    credits_progress = (CREDITS_PROGRESS_STATE){0};
}

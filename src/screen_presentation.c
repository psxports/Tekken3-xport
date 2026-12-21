#include <stdarg.h>
#include <string.h>

#include "game_functions.h"
#include "hd.h"

static const uint8 namco_presents_format[] = "%c%f%H%VNAMCO %cPRESENTS.";

uint32 scr_append_opaque_backdrop(uint32 *ordering, uint32 packet, uint32 rgb)
{
    frame_clock.rebuild_scene = FRAME_REBUILD_OPAQUE_BACKDROP;
    return graphics_append_native_three_word_packet(ordering, packet, 0x60000000 | rgb, 0, 0x01E00170);
}

void scr_draw_namco_presents(sint32 mode, sint32 fade)
{
    uint32 packet;
    uint32 *ordering_entry;
    FUNCTION_MARKER(0x8004F750, "SLUS_004.02");
    if (mode != 1 && mode != 2 && mode != 0)
        return;
    if (mode == 0 && fade < 256)
    {
        uint32 shade = 255 - (uint32)fade;
        uint32 color = shade | (shade << 8) | (shade << 16) | 0x62000000;
        packet = work_memory.packet_cursor;
        ordering_entry = graphics_ui_ordering_entry(28);
        packet = graphics_append_native_three_word_packet(ordering_entry, packet, color, 0x00F00075, 0x00120087);
        ordering_entry = graphics_ui_ordering_entry(28);
        work_memory.packet_cursor = packet;
        work_memory.packet_cursor = graphics_append_native_draw_mode(ordering_entry, packet, 0x40);
    }
    if (mode != 2)
        text_render_native(namco_presents_format, 2, 0, 117, 240, 6);
    ordering_entry = graphics_ui_ordering_entry(0);
    packet = work_memory.packet_cursor;
    work_memory.packet_cursor = scr_append_opaque_backdrop(ordering_entry, packet, 0);
}

uint32 scr_append_fade(uint32 *ordering, uint32 packet, sint32 level)
{
    uint32 shade, blend;
    uint32 *words;
    FUNCTION_MARKER(0x8004E000, "SLUS_004.02");
    if (level >= 512)
        level = 511;
    if (level == 256)
        return packet;
    if (level < 256)
    {
        shade = 255 - (uint32)level;
        blend = 2;
    }
    else
    {
        shade = (uint32)level - 256;
        blend = 1;
    }
    words = (uint32 *)ui_packet_view(packet, 7 * sizeof(*words));
    words[1] = shade | (shade << 8) | (shade << 16) | 0x62000000;
    words[2] = 0;
    words[3] = 0x01E00170;
    words[0] = (*ordering & 0xFFFFFF) | 0x03000000;
    hd_capture_ui_rectangle(words, 16, shade | (shade << 8) | (shade << 16) | 0x62000000, 0, 0x01E00170, 0, 0, 0);
    hd_span_drawable(words);
    *ordering = ui_packet_link(packet, words) | (*ordering & 0xFF000000);
    packet += 16;
    SetDrawMode((DR_MODE *)(words + 4), 0, 1, (blend & 3) << 5, 0);
    words[4] = (*ordering & 0xFFFFFF) | 0x02000000;
    *ordering = ui_packet_link(packet, words + 4) | (*ordering & 0xFF000000);
    return packet + 12;
}

typedef struct CONTROLLER_PROMPT
{
    const uint8 *label;
    uint32 offset;
} CONTROLLER_PROMPT;

static const uint8 pad_insert_coin[] = "INSERT COIN";
static const uint8 pad_player_one_start[] = "PUSH P1 START";
static const uint8 pad_player_two_start[] = "PUSH P2 START";

static const CONTROLLER_PROMPT pad_start_prompts[] = {
    {pad_insert_coin,      49},
    {pad_player_one_start, 58},
    {pad_player_two_start, 58},
};

static const uint8 pad_free_play[] = " FREE PLAY";
static const uint8 pad_zero_credits[] = " CREDIT 0";

static const CONTROLLER_PROMPT pad_credit_prompts[] = {
    {pad_free_play,    45},
    {pad_zero_credits, 40},
};

static const uint8 pad_prompt_format[] = "%H%V%c%s";

void scr_draw_pad_prompt(uint32 pad, uint32 x, uint32 y, uint32 color)
{
    uint32 flags;
    uint32 idx;
    const CONTROLLER_PROMPT *prompts;
    FUNCTION_MARKER(0x8004EEE8, "SLUS_004.02");
    flags = frame_clock.sampled_tick;
    if (!(flags & 0x30))
        return;
    if (flags & 0x40)
    {
        idx = pad_is_connected(pad) == 0;
        prompts = pad_credit_prompts;
    }
    else
    {
        uint32 active = pad_is_connected(pad);
        idx = 0;
        if ((sint32)active > 0)
            idx = pad ? 2 : 1;
        prompts = pad_start_prompts;
    }
    text_render_native_strings(pad_prompt_format, x - prompts[idx].offset, y, color, prompts[idx].label);
}

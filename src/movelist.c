#include "game_functions.h"
#include "movelist.h"

typedef struct
{
    uint32 sel, scroll;
    uint8 text[416];
} MOVELIST_SIDE;

typedef struct
{
    MOVELIST_SIDE side[2];
    uint32 reset_word;
} MOVELIST_STATE;

static MOVELIST_STATE movelist_state;

static const uint8 movelist_exit_format[] = "%p%f%H%V%cPUSH %cBUTTON %cTO %cEXIT";

uint32 movelist_reset(void)
{
    uint32 idx;
    FUNCTION_MARKER(0x800784B0, "SLUS_004.02");
    movelist_state.reset_word = 0;
    for (idx = 0; idx < 2; ++idx)
    {
        movelist_state.side[idx].sel = 0;
        movelist_state.side[idx].scroll = 0;
    }
    return 0;
}

const uint8 *movelist_load(RESOURCE_ARCHIVE_SECTION src, uint32 idx)
{
    uint8 *dst = movelist_state.side[idx].text;
    uint32 offset;
    uint32 bytes = src.size;
    FUNCTION_MARKER(0x800784E4, "SLUS_004.02");
    if (bytes > 416)
        bytes = 416;
    for (offset = 0; offset < bytes; ++offset)
        dst[offset] = src.data[offset];
    dst[415] = 0;
    return dst;
}

static const uint8 *movelist_skip_strings(const uint8 *text, uint32 count)
{
    FUNCTION_MARKER(0x80079144, "SLUS_004.02");
    while ((sint32)count > 0)
    {
        uint32 character;
        --count;
        do
        {
            character = *text;
            ++text;
        } while (character);
    }
    return text;
}

static const uint8 *movelist_copy_line(uint8 *output, const uint8 *text, uint32 budget)
{
    FUNCTION_MARKER(0x80079170, "SLUS_004.02");
    while ((sint32)budget > 0)
    {
        uint32 character = *text;
        if (character == 252)
        {
            *output = 0;
            return text + 1;
        }
        if (character == 251)
        {
            budget -= 10;
        }
        else if (character >= 161)
        {
            budget -= 2;
        }
        else if (character < 32)
        {
            character = *text;
            budget += command_small_widths[character];
        }
        else
        {
            --budget;
        }
        character = *text;
        ++text;
        *output++ = (uint8)character;
    }
    *output = 0;
    return text;
}

static uint32 movelist_measure(const uint8 *text)
{
    uint32 len = 0;
    uint32 character;
    FUNCTION_MARKER(0x80079208, "SLUS_004.02");
    character = *text++;
    while (character)
    {
        if (character == 252)
            len += 100;
        else if (character == 251)
            len += 10;
        else if (character >= 161)
            len += 2;
        else if (character < 32)
            len += command_small_widths[character];
        else
            ++len;
        character = *text++;
    }
    return len;
}

static uint32 movelist_draw_panel(uint32 side, uint32 pad_select)
{
    const uint8 *text_base;
    uint32 pressed;
    uint32 held;
    uint32 x_offset;
    MOVELIST_SIDE *selection;
    uint32 count;
    uint32 scroll;
    uint32 disabled;
    uint32 page_offset;
    uint32 idx;
    uint32 y;
    const uint8 *text;
    uint32 rows;
    uint32 row;
    uint32 packed_y;
    uint8 first_line[24];

    FUNCTION_MARKER(0x80078550, "SLUS_004.02");
    side &= 255;
    text_base = movelist_state.side[side].text;
    pressed = (pad_select ? pad_input.pressed[1] : pad_input.pressed[0]);
    held = (pad_select ? pad_input.held[1] : pad_input.held[0]);
    x_offset = side ? 184 : 0;
    selection = &movelist_state.side[side];
    disabled = frame_clock.catch_up_frame;
    count = text_base[0];
    if (!disabled)
    {
        uint32 delta = pressed == 0x4000;
        uint32 sel;
        if (pressed == 0x1000)
            delta = -1;
        if (!(held & 0x5000))
        {
            if (pressed == 0x2000)
                delta = 5;
            else if (pressed == 0x8000)
                delta = -5;
        }
        if (delta)
            sound_play_effect(0, 0x546C, 0);
        sel = selection->sel;
        if ((sint32)sel >= (sint32)count)
            sel = 0;
        sel += delta;
        if ((sint32)sel < 0)
            sel += count;
        if ((sint32)sel >= (sint32)count)
            sel -= count;
        scroll = selection->scroll;
        selection->sel = (sel);
        selection->scroll = (scroll + (delta << 6));
    }
    scroll = selection->scroll;
    if (scroll)
    {
        uint32 negative = (sint32)scroll < 0;
        sint32 reduction;
        if (negative)
            scroll = 0 - scroll;
        reduction = (sint32)(scroll + 3) / 3;
        scroll -= (uint32)reduction;
        if ((sint32)scroll <= 0)
            scroll = 0;
        if (negative)
            scroll = 0 - scroll;
    }
    disabled = frame_clock.catch_up_frame;
    selection->scroll = (scroll);
    if (disabled)
        return disabled;
    page_offset = (uint32)((sint32)scroll / 64) + ((sint32)scroll > 0);
    idx = selection->sel - page_offset;
    y = scroll + 118 - (page_offset << 6);
    while ((sint32)idx < 0)
        idx += count;
    while ((sint32)idx >= (sint32)count)
        idx -= count;
    text = movelist_skip_strings(text_base + 1, idx << 1);
    rows = 6;
    if ((sint16)actor_identity[side].character == 15)
    {
        y = 246;
        rows = 1;
    }
    command_text_print(command_text_panel_format, (uint32)0x707070, side);
    packed_y = (y << 16) - 0x20000;
    for (row = 0; row < rows; ++row)
    {
        uint32 color0;
        uint32 color1;
        uint32 gradient = 1;
        uint32 packet;
        uint32 second_color;
        uint32 second_pos;
        uint32 second_size;
        if ((sint32)movelist_measure(text) >= 29)
        {
            command_text_print(command_text_pos_format, x_offset + 6, y);
            text = movelist_copy_line(first_line, text, 28);
            command_text_print(first_line);
            command_text_print(command_text_pos_format, x_offset + 6, y + 12);
        }
        else
        {
            command_text_print(command_text_pos_format, x_offset + 6, y + 6);
        }
        text = command_text_print(text);
        command_text_print(command_text_pos_format, x_offset + 6, y + 39);
        text = command_text_print(text);
        color0 = 0x602010;
        color1 = 0xB89246;
        if ((sint16)actor_identity[side].character == 6)
        {
            if (idx - 6 < 8)
            {
                color0 = 0x204000;
                color1 = 0x5FA255;
                if ((sint32)idx < 7)
                {
                    color1 = 0x602010;
                    gradient = 0;
                }
            }
            else if ((sint32)idx >= 14)
            {
                color0 = 0x103040;
                color1 = 0x2090A0;
                if ((sint32)idx < 15)
                {
                    color1 = 0x602010;
                    gradient = 0;
                }
            }
        }
        if (gradient)
        {
            uint32 pos = (x_offset | 3) | packed_y;
            uint32 bottom = (y + 24) << 16;
            packet = graphics_append_native_gouraud_quad(graphics_ui_ordering_entry(4), work_memory.packet_cursor, color0 | 0x38000000, color0, color1, color1, pos, (x_offset + 181) | packed_y, (x_offset | 3) | bottom, (x_offset + 181) | bottom);
            work_memory.packet_cursor = packet;
            packet = graphics_append_native_three_word_packet(graphics_ui_ordering_entry(4), packet, color0 | 0x60000000, pos, 0x3F00B2);
            second_color = 0x60D0D0D0;
            second_pos = (x_offset | 2) | ((y - 3) << 16);
            second_size = 0x4200B4;
        }
        else
        {
            packet = graphics_append_native_three_word_packet(graphics_ui_ordering_entry(4), work_memory.packet_cursor, color1 | 0x60000000, (x_offset | 3) | packed_y, 0x1A00B2);
            second_color = color0 | 0x60000000;
            second_pos = (x_offset | 2) | packed_y;
            second_size = 0x3F00B4;
        }
        work_memory.packet_cursor = packet;
        packet = graphics_append_native_three_word_packet(graphics_ui_ordering_entry(4), packet, second_color, second_pos, second_size);
        work_memory.packet_cursor = packet;
        ++idx;
        if ((sint32)idx >= (sint32)count)
        {
            text = text_base + 1;
            idx = 0;
        }
        packed_y += 0x400000;
        y += 64;
    }
    command_text_print(command_text_footer_format, x_offset + 39, (uint32)97, (uint32)0);
    {
        uint32 packet;
        packet = graphics_append_native_three_word_packet(graphics_ui_ordering_entry(0), work_memory.packet_cursor, 0x60E0E0E0, x_offset | 0x720002, 0x200B4);
        work_memory.packet_cursor = packet;
        packet = graphics_append_native_three_word_packet(graphics_ui_ordering_entry(0), packet, 0x60E0E0E0, x_offset | 0x1B30002, 0x200B4);
        work_memory.packet_cursor = packet;
        packet = graphics_append_native_three_word_packet(graphics_ui_ordering_entry(0), packet, 0x60602010, x_offset | 0x5C0001, 0x17000B6);
        work_memory.packet_cursor = packet;
        return packet;
    }
}

void movelist_draw_training(uint32 mask, uint32 idx)
{
    WORK_ORDERING_TABLE *context_header;
    uint32 *ordering_entry;
    uint32 val, side, packet, x, y, width, height;
    PSX_RECT rect;

    FUNCTION_MARKER(0x80078BCC, "SLUS_004.02");
    if (frame_clock.catch_up_frame)
    {
        for (side = 0; side < 2; ++side)
        {
            if ((mask >> side) & 1)
                movelist_draw_panel(side, side);
        }
        return;
    }
    val = round_state.pause.menu_cooldown;
    if (val)
    {
        round_state.pause.menu_cooldown = (uint8)(val - 1);
        return;
    }
    ordering_entry = graphics_ui_ordering_entry(0);
    packet = work_memory.packet_cursor;
    x = ((uint16)render_viewport.x);
    y = ((uint16)render_viewport.y);
    rect.w = 0;
    rect.h = 0;
    rect.x = (sint16)x;
    rect.y = (sint16)y;
    packet = graphics_append_native_draw_area(ordering_entry, packet, &rect);
    ordering_entry = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = packet;
    packet = graphics_append_native_draw_area(ordering_entry + 1, packet, &rect);
    work_memory.packet_cursor = packet;
    text_render_native(movelist_exit_format, 0, 0, (idx * 184) | 6, 440, 6, 5, 6, 5);
    for (side = 0; side < 2; ++side)
    {
        if ((mask >> side) & 1)
            movelist_draw_panel(side, side);
    }
    ordering_entry = graphics_ui_ordering_entry(0);
    packet = work_memory.packet_cursor;
    x = ((uint16)render_viewport.x);
    width = ((uint16)render_viewport.w);
    y = ((uint16)render_viewport.y);
    height = ((uint16)render_viewport.h);
    rect.y = 92;
    rect.x = (sint16)x;
    rect.w = (sint16)width;
    rect.h = (sint16)(uint16)(y + height - 92);
    packet = graphics_append_native_draw_area(ordering_entry, packet, &rect);
    x = ((uint16)render_viewport.x);
    ordering_entry = graphics_ui_ordering_entry(0);
    rect.y = 116;
    rect.h = 319;
    width = ((uint16)render_viewport.w);
    work_memory.packet_cursor = packet;
    rect.x = (sint16)x;
    rect.w = (sint16)width;
    packet = graphics_append_native_draw_area(ordering_entry + 1, packet, &rect);
    x = ((uint16)render_viewport.x);
    y = ((uint16)render_viewport.y);
    context_header = work_memory.ordering_table;
    rect.w = render_viewport.w;
    rect.h = render_viewport.h;
    work_memory.packet_cursor = packet;
    rect.x = (sint16)x;
    rect.y = (sint16)y;
    ordering_entry = graphics_game_ordering_tail(context_header);
    packet = graphics_append_native_draw_area(ordering_entry, packet, &rect);
    work_memory.packet_cursor = packet;
}

uint32 movelist_draw_pause(uint32 paused)
{
    WORK_ORDERING_TABLE *ordering_header;
    PSX_RECT rect;
    uint32 idx;
    uint32 countdown;
    uint32 *ordering;
    uint32 packet;
    uint32 x;
    uint32 width;
    uint32 y;
    uint32 height;
    FUNCTION_MARKER(0x80078DF8, "SLUS_004.02");
    if (frame_clock.catch_up_frame)
    {
        if (match_control.session.mode == 7)
            return movelist_draw_panel(0, force_player.human_pad);
        for (idx = 0; idx < 2; ++idx)
        {
            if ((match_control.session.human_mask >> idx) & 1)
                movelist_draw_panel(idx, idx);
        }
        return 0;
    }
    countdown = round_state.pause.menu_cooldown;
    if (countdown)
    {
        round_state.pause.menu_cooldown = (uint8)(countdown - 1);
        return countdown - 1;
    }
    ordering = graphics_ui_ordering_entry(0);
    packet = work_memory.packet_cursor;
    x = ((uint16)render_viewport.x);
    y = ((uint16)render_viewport.y);
    rect.x = (sint16)x;
    rect.y = (sint16)y;
    rect.w = 0;
    rect.h = 0;
    packet = graphics_append_native_draw_area(ordering, packet, &rect);
    ordering = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = packet;
    packet = graphics_append_native_draw_area(ordering + 1, packet, &rect);
    work_memory.packet_cursor = packet;
    if ((paused == 1 ? pad_input.pressed[0] : pad_input.pressed[1]) & 0x8F0)
    {
        round_state.pause.menu_action = (uint8)(0);
        round_state.pause.menu_cursor = (uint8)(0);
        round_state.pause.menu_cooldown = (uint8)(2);
        stage_scene_request_overlay();
        sound_play_effect(0, 0x50F4, 0);
    }
    if (match_control.session.mode == 8)
    {
        text_render_native(movelist_exit_format, 0, 0, 6, 440, 6, 5, 6, 5);
        movelist_draw_panel(0, force_player.human_pad);
    }
    else
    {
        text_render_native(movelist_exit_format, 0, 0, ((paused - 1) * 184) | 6, 440, 6, 5, 6, 5);
        for (idx = 0; idx < 2; ++idx)
        {
            if ((match_control.session.human_mask >> idx) & 1)
                movelist_draw_panel(idx, idx);
        }
    }
    ordering = graphics_ui_ordering_entry(0);
    packet = work_memory.packet_cursor;
    x = ((uint16)render_viewport.x);
    width = ((uint16)render_viewport.w);
    y = ((uint16)render_viewport.y);
    height = ((uint16)render_viewport.h);
    rect.x = (sint16)x;
    rect.y = 92;
    rect.w = (sint16)width;
    rect.h = (sint16)(y + height - 92);
    packet = graphics_append_native_draw_area(ordering, packet, &rect);
    x = ((uint16)render_viewport.x);
    ordering = graphics_ui_ordering_entry(0);
    rect.y = 116;
    rect.h = 319;
    width = ((uint16)render_viewport.w);
    work_memory.packet_cursor = packet;
    rect.x = (sint16)x;
    rect.w = (sint16)width;
    packet = graphics_append_native_draw_area(ordering + 1, packet, &rect);
    x = ((uint16)render_viewport.x);
    y = ((uint16)render_viewport.y);
    width = ((uint16)render_viewport.w);
    ordering_header = work_memory.ordering_table;
    rect.h = render_viewport.h;
    work_memory.packet_cursor = packet;
    rect.x = (sint16)x;
    rect.y = (sint16)y;
    rect.w = (sint16)width;
    ordering = graphics_game_ordering_tail(ordering_header);
    packet = graphics_append_native_draw_area(ordering, packet, &rect);
    work_memory.packet_cursor = packet;
    return packet;
}

void movelist_initialize_state(void)
{
    movelist_state = (MOVELIST_STATE){0};
}

#include <stdarg.h>

#include "game_functions.h"
#include "hd.h"
#include "render_scratch.h"
#include "command_text.h"

const uint8 command_text_panel_format[5] = {255, 105, 255, 116, 0};

const uint8 command_text_pos_format[5] = {255, 72, 255, 86, 0};

const uint8 command_text_footer_format[8] = {255, 72, 255, 86, 255, 112, 1, 0};

typedef struct
{
    uint16 origin[2], cursor[2];
    uint32 color, font;
} COMMAND_TEXT_STATE;

static COMMAND_TEXT_STATE command_text_state;

static const uint16 command_font_profiles[2][5] = {
    {6, 12, 6, 12, 39},
    {6, 12, 6, 12, 39},
};

const uint8 command_small_widths[32] = {0, 17, 13, 4, 7, 5, 4, 3, 3, 4, 6, 6, 5, 4, 5, 5, 4, 5, 5, 10, 5, 10, 8, 5, 7, 6, 5, 9, 4, 4, 6, 8};

static const uint8 command_extended_widths[35] = {7, 8, 9, 10, 6, 5, 9, 5, 6, 5, 6, 4, 6, 4, 4, 10, 3, 4, 7, 7, 7, 6, 8, 4, 5, 9, 9, 7, 6, 5, 5, 8, 6, 6, 10};

static const uint16 command_icon_tex_page[1] = {6};

static const uint16 command_icon_metadata[9][2] = {
    {0xE03C, 0x0000},
    {0xE050, 0x0000},
    {0xE03C, 0x0001},
    {0xE064, 0x0000},
    {0xE064, 0x0001},
    {0xE03C, 0x0002},
    {0xE050, 0x0003},
    {0xE03C, 0x0003},
    {0xE028, 0x0000},
};

static uint32 command_text_draw_icon(uint32 *ordering_entry, uint32 packet, COMMAND_TEXT_SCRATCH *cursor, uint32 flags)
{
    uint32 idx, color, uv, flips, first, second, third, fourth, y, x, xy, tag;
    POLY_FT4 *polygon = (POLY_FT4 *)ui_packet_view(packet, sizeof(*polygon));
    uint32 *ordering_header;
    FUNCTION_MARKER(0x800775C0, "SLUS_004.02");
    idx = flags & 7;
    if ((flags & 0xFF) == 16)
        idx = 8;
    color = cursor->color;
    uv = command_icon_metadata[idx][0];
    flips = command_icon_metadata[idx][1];
    polygon->rgbc.rgbc = color | 0x2C000000;
    polygon->p[1].uv_attr = uv + 19;
    polygon->p[0].uv_attr = uv;
    polygon->p[2].uv_attr = uv + 0x1F00;
    polygon->p[3].uv_attr = uv + 0x1F13;
    if (flips & 1)
    {
        first = polygon->p[0].uv_attr;
        second = polygon->p[1].uv_attr;
        fourth = polygon->p[3].uv_attr;
        polygon->p[1].uv_attr = first;
        third = polygon->p[2].uv_attr;
        polygon->p[0].uv_attr = second;
        polygon->p[2].uv_attr = fourth;
        polygon->p[3].uv_attr = third;
    }
    if (flips & 2)
    {
        first = polygon->p[0].uv_attr;
        third = polygon->p[2].uv_attr;
        fourth = polygon->p[3].uv_attr;
        polygon->p[2].uv_attr = first;
        second = polygon->p[1].uv_attr;
        polygon->p[0].uv_attr = third;
        polygon->p[1].uv_attr = fourth;
        polygon->p[3].uv_attr = second;
    }
    polygon->p[1].uv_attr = polygon->p[1].uv_attr | 0x60000;
    uv = polygon->p[0].uv_attr;
    polygon->p[0].uv_attr = uv | ((flags & 8) ? 0x7FB30000 : 0x7FB40000);
    y = (sint16)cursor->cursor.half[1];
    x = (sint16)cursor->cursor.half[0];
    xy = ((y - 12) << 16) | x;
    polygon->p[1].xy.xy = xy + 19;
    polygon->p[2].xy.xy = xy + 0x1F0000;
    polygon->p[3].xy.xy = xy + 0x1F0013;
    polygon->p[0].xy.xy = xy;
    cursor->cursor.half[0] = (uint16)(xy + 20);
    ordering_header = ordering_entry;
    tag = *ordering_header;
    polygon->tag = (tag & 0xFFFFFF) | 0x09000000;
    tag = *ordering_header;
    *ordering_header = ui_packet_link(packet, polygon) | (tag & 0xFF000000);
    hd_capture_ui_polygon(polygon, sizeof(*polygon), 4, (uint32[]){polygon->rgbc.rgbc, polygon->rgbc.rgbc, polygon->rgbc.rgbc, polygon->rgbc.rgbc}, (uint32[]){polygon->p[0].xy.xy, polygon->p[1].xy.xy, polygon->p[2].xy.xy, polygon->p[3].xy.xy}, (uint32[]){polygon->p[0].uv_attr, polygon->p[1].uv_attr, polygon->p[2].uv_attr, polygon->p[3].uv_attr}, polygon->p[1].attr, polygon->p[0].attr);
    return packet + sizeof(*polygon);
}

static uint32 command_text_vrender(const uint8 *text, va_list *arguments)
{
    COMMAND_TEXT_SCRATCH *scratch = &render_workspace.presentation.val.command;
    uint32 packet = work_memory.packet_cursor;
    uint32 ox = command_text_state.origin[0];
    uint32 oy = command_text_state.origin[1];
    uint32 x = command_text_state.cursor[0];
    uint32 y = command_text_state.cursor[1];
    uint32 color = command_text_state.color;
    const uint16 *font = command_font_profiles[command_text_state.font];
    uint32 *ordering_entry;
    uint32 offset = 0;
    uint32 command = 0;
    uint32 icons = 0;
    uint32 character;

    scratch->origin[1] = (uint16)(oy);
    scratch->origin[0] = (uint16)(ox);
    scratch->cursor.half[0] = (uint16)(x);
    scratch->cursor.half[1] = (uint16)(y);
    scratch->color = (uint32)(color);
    scratch->step[0] = (uint16)(font[0]);
    scratch->step[1] = (uint16)(font[1]);
    scratch->size.half[0] = (uint16)(font[2]);
    scratch->size.half[1] = (uint16)(font[3]);
    ordering_entry = graphics_ui_ordering_entry(4);
    scratch->tex_page = (uint16)(font[4]);
    for (;;)
    {
        character = text[offset];
        ++offset;
        if (!character)
            break;
        if (character == 255)
        {
            if (!command)
            {
                command = 1;
                continue;
            }
            command = 0;
        }
        if (command)
        {
            uint32 val;
            command = 0;
            switch (character)
            {
                case 'H':
                case 'h':
                    val = va_arg(*arguments, uint32);
                    if (character == 'h')
                        val *= (uint32)(sint16)scratch->step[0];
                    scratch->cursor.half[0] = (uint16)(val);
                    scratch->origin[0] = (uint16)(val);
                    continue;
                case 'V':
                case 'v':
                    val = va_arg(*arguments, uint32);
                    if (character == 'v')
                        val *= (uint32)(sint16)scratch->step[1];
                    scratch->cursor.half[1] = (uint16)(val);
                    scratch->origin[1] = (uint16)(val);
                    continue;
                case 'i':
                    scratch->color = (uint32)(va_arg(*arguments, uint32));
                    continue;
                case 'n':
                    goto command_newline;
                case 'p':
                    val = va_arg(*arguments, uint32);
                    packet = graphics_append_native_draw_mode(ordering_entry, packet, scratch->tex_page);
                    ordering_entry = graphics_ui_ordering_entry(val * 4);
                    continue;
                case 't':
                    val = va_arg(*arguments, uint32);
                    packet = graphics_append_native_draw_mode(ordering_entry, packet, scratch->tex_page);
                    font = command_font_profiles[val];
                    scratch->step[0] = (uint16)(font[0]);
                    scratch->step[1] = (uint16)(font[1]);
                    scratch->size.half[0] = (uint16)(font[2]);
                    scratch->size.half[1] = (uint16)(font[3]);
                    command_text_state.font = (uint32)(val);
                    scratch->tex_page = (uint16)(font[4]);
                    continue;
                case 's':
                {
                    const uint8 *string = va_arg(*arguments, const uint8 *);

                    XASSERT(string != NULL);
                    character = *string++;
                    while (character)
                    {
                        uint32 glyph = character - 32;
                        uint32 pos = scratch->cursor.word;
                        uint32 dimensions;
                        SPRT *spr = (SPRT *)ui_packet_view(packet, sizeof(*spr));
                        uint32 *ordering_header;
                        spr->rgbc.rgbc = scratch->color | 0x64000000;
                        spr->p[0].xy.xy = pos;
                        x = scratch->step[0];
                        dimensions = scratch->size.word;
                        scratch->cursor.half[0] = (uint16)(x + pos);
                        spr->w = (sint16)dimensions;
                        spr->h = (sint16)(dimensions >> 16);
                        spr->p[0].uv_attr = (((12 * (glyph >> 6) + 16) & 255) << 8) + 6 * (glyph & 15) + 64 | (((glyph & 48) >> 4) | 0x7ED8) << 16;
                        ordering_header = ordering_entry;
                        spr->tag = (*ordering_header & 0xFFFFFF) | 0x04000000;
                        *ordering_header = ui_packet_link(packet, spr) | (*ordering_header & 0xFF000000);
                        hd_capture_ui_rectangle(spr, sizeof(*spr), spr->rgbc.rgbc, spr->p[0].xy.xy, (uint16)spr->w | ((uint32)(uint16)spr->h << 16), spr->p[0].uv_attr, 0, 1);
                        packet += sizeof(*spr);
                        character = *string++;
                    }
                    continue;
                }
                default:
                    game_exit(0);
                    break;
            }
        }
        if (((character + 111) & 255) < 16)
        {
            uint32 icon = character + 111;
            uint32 pos;
            uint32 next;
            SPRT *spr0;
            SPRT *spr1;
            uint32 *ordering_header;
            if (!icons)
                packet = graphics_append_native_draw_mode(ordering_entry, packet, scratch->tex_page);
            y = scratch->cursor.half[1];
            x = (uint32)(sint16)scratch->cursor.half[0];
            color = scratch->color;
            spr0 = (SPRT *)ui_packet_view(packet, sizeof(*spr0));
            spr0->p[0].uv_attr = ((((icon & 8 ? 1 : 0) + 508) << 6 | (icon & 7) | 48) << 16) | 0xE000;
            spr0->w = 20;
            spr0->h = 32;
            spr0->rgbc.rgbc = color | 0x64000000;
            pos = ((y << 16) - 0xC0000) | x;
            spr0->p[0].xy.xy = pos;
            ordering_header = ordering_entry;
            spr0->tag = (*ordering_header & 0xFFFFFF) | 0x04000000;
            *ordering_header = ui_packet_link(packet, spr0) | (*ordering_header & 0xFF000000);
            hd_capture_ui_rectangle(spr0, sizeof(*spr0), spr0->rgbc.rgbc, spr0->p[0].xy.xy, (uint16)spr0->w | ((uint32)(uint16)spr0->h << 16), spr0->p[0].uv_attr, 0, 1);
            color = scratch->color;
            spr1 = (SPRT *)ui_packet_view(packet + sizeof(*spr0), sizeof(*spr1));
            spr1->p[0].uv_attr = 0x7FB1E014;
            spr1->p[0].xy.xy = pos;
            spr1->w = 20;
            spr1->h = 32;
            spr1->rgbc.rgbc = color | 0x64000000;
            spr1->tag = (*ordering_header & 0xFFFFFF) | 0x04000000;
            *ordering_header = ui_packet_link(packet + sizeof(*spr0), spr1) | (*ordering_header & 0xFF000000);
            hd_capture_ui_rectangle(spr1, sizeof(*spr1), spr1->rgbc.rgbc, spr1->p[0].xy.xy, (uint16)spr1->w | ((uint32)(uint16)spr1->h << 16), spr1->p[0].uv_attr, 0, 1);
            scratch->cursor.half[0] = (uint16)(pos + 20);
            icons = 1;
            next = text[offset];
            packet += 2 * sizeof(*spr0);
            if (((next + 111) & 255) >= 16)
                packet = graphics_append_native_draw_mode(ordering_entry, packet, command_icon_tex_page[0]);
            continue;
        }
        if (!icons)
            packet = graphics_append_native_draw_mode(ordering_entry, packet, scratch->tex_page);
        if (((character + 128) & 255) < 17)
        {
            icons = 1;
            packet = graphics_append_native_draw_mode(ordering_entry, packet, scratch->tex_page);
            packet = command_text_draw_icon(ordering_entry, packet, scratch, (character + 128) & 255);
            continue;
        }
        icons = 0;
        if (character == 252)
        {
        command_newline:
            y = scratch->origin[1] + scratch->step[1];
            x = scratch->origin[0];
            scratch->cursor.half[0] = (uint16)(x);
            scratch->origin[1] = (uint16)(y);
            scratch->cursor.half[1] = (uint16)(y);
        }
        else if (character == 32 || character == 251 || character == 253 || character == 254)
        {
            uint32 advance;
            if (character == 251)
                advance = (uint32)(sint16)scratch->step[0] * 10;
            else if (character == 253)
                advance = (uint32)(sint16)scratch->step[0] * 2;
            else
                advance = scratch->step[0];
            scratch->cursor.half[0] = (uint16)(scratch->cursor.half[0] + advance);
        }
        else
        {
            uint32 glyph = character - 32;
            uint32 pos;
            uint32 tex;
            SPRT *spr = (SPRT *)ui_packet_view(packet, sizeof(*spr));
            uint32 *ordering_header;
            if ((glyph & 255) < 129)
            {
                color = scratch->color;
                pos = scratch->cursor.word;
                spr->rgbc.rgbc = color | 0x64000000;
                spr->p[0].xy.xy = pos;
                x = scratch->step[0];
                y = scratch->size.word;
                scratch->cursor.half[0] = (uint16)(x + pos);
                spr->w = (sint16)y;
                spr->h = (sint16)(y >> 16);
                tex = (((12 * (glyph >> 6) + 16) & 255) << 8) + 6 * (glyph & 15) + 64;
                tex |= (((glyph & 48) >> 4) | 0x7ED8) << 16;
            }
            else
            {
                uint32 advance;
                const uint8 *widths = character < 32 ? command_small_widths : command_extended_widths;
                uint32 width_idx = character < 32 ? character : character - 161;
                uint32 page;
                uint32 column;
                advance = (uint32)(sint16)scratch->step[0] * widths[width_idx];
                pos = scratch->cursor.word;
                color = scratch->color;
                spr->p[0].xy.xy = pos;
                spr->rgbc.rgbc = color | 0x64000000;
                y = scratch->size.half[1];
                scratch->cursor.half[0] = (uint16)(advance + pos);
                spr->w = (sint16)advance;
                spr->h = (sint16)y;
                if (character < 32)
                {
                    if (character - 1 < 34)
                    {
                        page = ((character + 5) >> 2) * 3072 + 4096;
                        column = ((character + 1) & 3) | 0x7ED8;
                        tex = 0x40;
                    }
                    else
                    {
                        page = ((character - 27) >> 2) * 3072 + 4096;
                        column = ((character - 35) & 3) | 0x7ED8;
                        tex = 0x7C;
                    }
                }
                else if (character - 130 < 34)
                {
                    page = ((character - 124) >> 2) * 3072 + 4096;
                    column = ((character - 128) & 3) | 0x7ED8;
                    tex = 0x40;
                }
                else
                {
                    page = ((character - 156) >> 2) * 3072 + 4096;
                    column = ((character - 164) & 3) | 0x7ED8;
                    tex = 0x7C;
                }
                tex |= page | (column << 16);
            }
            spr->p[0].uv_attr = tex;
            ordering_header = ordering_entry;
            spr->tag = (*ordering_header & 0xFFFFFF) | 0x04000000;
            *ordering_header = ui_packet_link(packet, spr) | (*ordering_header & 0xFF000000);
            hd_capture_ui_rectangle(spr, sizeof(*spr), spr->rgbc.rgbc, spr->p[0].xy.xy, (uint16)spr->w | ((uint32)(uint16)spr->h << 16), spr->p[0].uv_attr, 0, 1);
            packet += sizeof(*spr);
        }
    }
    work_memory.packet_cursor = graphics_append_native_draw_mode(ordering_entry, packet, scratch->tex_page);
    command_text_state.origin[0] = (uint16)(scratch->origin[0]);
    command_text_state.origin[1] = (uint16)(scratch->origin[1]);
    command_text_state.cursor[0] = (uint16)(scratch->cursor.half[0]);
    command_text_state.cursor[1] = (uint16)(scratch->cursor.half[1]);
    command_text_state.color = (uint32)(scratch->color);
    return offset;
}

const uint8 *command_text_print(const uint8 *text, ...)
{
    va_list arguments;
    uint32 consumed;
    FUNCTION_MARKER(0x80077724, "SLUS_004.02");
    va_start(arguments, text);
    consumed = command_text_vrender(text, &arguments);
    va_end(arguments);
    return text + consumed;
}

void command_text_initialize_state(void)
{
    command_text_state = (COMMAND_TEXT_STATE){0};
}

#include "game_functions.h"
#include "hd.h"
#include "render_scratch.h"

static const uint16 spr_page_limits[4][2] = {
    {128,   128},
    {128,   64 },
    {64,    64 },
    {53248, 0  },
};

typedef struct SPRITE_PORTRAIT_IMAGE
{
    uint32 uv;
    uint16 page;
} SPRITE_PORTRAIT_IMAGE;

static const uint32 spr_portrait_pal[4][3] = {
    {0x00000000, 0x00F888C0, 0x00E0E0E0},
    {0x00008080, 0x0000C0C0, 0x0000FFFF},
    {0x00000080, 0x000000C0, 0x000000FF},
    {0x00008000, 0x0000C000, 0x0000FF00},
};

static const uint32 spr_portrait_lines[10][3] = {
    {0x00000000, 0x00000001, 0x00000022},
    {0x00000001, 0x00010001, 0x00010022},
    {0x00000002, 0x00020001, 0x00020022},
    {0x00000002, 0x003D0001, 0x003D0022},
    {0x00000001, 0x003E0001, 0x003E0022},
    {0x00000000, 0x003F0001, 0x003F0022},
    {0x00000000, 0x00000000, 0x003F0000},
    {0x00000000, 0x00000023, 0x003F0023},
    {0x00000002, 0x00030001, 0x003C0001},
    {0x00000002, 0x00030022, 0x003C0022},
};

static const SPRITE_PORTRAIT_IMAGE spr_portrait_images[24] = {
    {0x78101880, 0x0000008E},
    {0x785018A0, 0x0000008E},
    {0x789018C0, 0x0000008E},
    {0x78D018E0, 0x0000008E},
    {0x79105280, 0x0000008E},
    {0x795052A0, 0x0000008E},
    {0x799052C0, 0x0000008E},
    {0x79D052E0, 0x0000008E},
    {0x7A108C80, 0x0000008E},
    {0x7A508CA0, 0x0000008E},
    {0x7A908CC0, 0x0000008E},
    {0x7AD08CE0, 0x0000008E},
    {0x7B10C680, 0x0000008E},
    {0x7B50C6A0, 0x0000008E},
    {0x7B90C6C0, 0x0000008E},
    {0x7BD0C6E0, 0x0000008E},
    {0x7C101860, 0x0000008E},
    {0x7C505260, 0x0000008E},
    {0x7C908C60, 0x0000008E},
    {0x7CD0C660, 0x0000008E},
    {0x7D100080, 0x0000008E},
    {0x7D100080, 0x0000008E},
    {0x7F1B0EA0, 0x0000000F},
    {0x7F1A0EA0, 0x0000000F},
};

uint32 spr_draw_portrait_border(uint32 *ordering, uint32 packet, uint32 x, uint32 y, uint32 flags)
{
    uint32 colors[3], intensity, idx, first_xy, second_xy, color_idx, pos;
    FUNCTION_MARKER(0x8004B7D0, "SLUS_004.02");
    if (flags & 0x10)
        intensity = graphics_triangle_wave(frame_clock.sampled_tick << 4);
    else
        intensity = 128;
    for (idx = 0; idx != 3; ++idx)
        colors[idx] = graphics_scale_rgb(spr_portrait_pal[flags & 3][idx], intensity << 1) | 0x40000000;
    pos = (x & 0xFFFF) | (y << 16);
    for (idx = 0; idx != 10; ++idx)
    {
        first_xy = spr_portrait_lines[idx][1];
        second_xy = spr_portrait_lines[idx][2];
        color_idx = spr_portrait_lines[idx][0];
        packet = graphics_append_native_flat_line(ordering, packet, colors[color_idx], pos + first_xy, pos + second_xy);
    }
    return packet;
}

uint32 spr_draw_portrait(uint32 *order, uint32 packet, uint32 x, uint32 y, uint32 code, uint32 flags)
{
    uint32 colors[3], shade, i, xy, first, second, idx, uv, page, size;
    FUNCTION_MARKER(0x8004B928, "SLUS_004.02");
    if (!(flags & 8))
    {
        shade = (flags & 16) ? graphics_triangle_wave(frame_clock.sampled_tick << 4) : 128;
        for (i = 0; i < 3; ++i)
            colors[i] = graphics_scale_rgb(spr_portrait_pal[flags & 3][i], shade << 1) | 0x40000000;
        xy = (x & 0xFFFF) | (y << 16);
        for (i = 0; i < 10; ++i)
        {
            first = spr_portrait_lines[i][1];
            second = spr_portrait_lines[i][2];
            idx = spr_portrait_lines[i][0];
            packet = graphics_append_native_flat_line(order, packet, colors[idx], xy + first, xy + second);
        }
        x += 2;
        y += 3;
    }
    if (flags & 0x40)
    {
        packet = graphics_append_native_four_word_packet(order, packet, 0x65000000, (x & 0xFFFF) | ((y - 5) << 16), 0x200020, 0x7F1DE000);
        packet = graphics_append_native_four_word_packet(order, packet, 0x65000000, (x & 0xFFFF) | ((y + 27) << 16), 0x200020, 0x7F1DE020);
        packet = graphics_append_native_draw_mode(order, packet, 31);
    }
    if (flags & 0x80)
        return packet;
    idx = ((sint32)code >> 2);
    if (code == 89)
        ++idx;
    XASSERT(idx < sizeof(spr_portrait_images) / sizeof(spr_portrait_images[0]));
    if (idx >= sizeof(spr_portrait_images) / sizeof(spr_portrait_images[0]))
        return packet;
    uv = spr_portrait_images[idx].uv;
    page = spr_portrait_images[idx].page;
    if (flags & 0x20)
        uv = (uv & 0xFFFF) | 0x7D500000;
    xy = (x & 0xFFFF) | (y << 16);
    if (idx == 20)
    {
        packet = graphics_append_native_four_word_packet(order, packet, 0x65000000, xy, 0x180020, uv);
        uv += 32;
        packet = graphics_append_native_four_word_packet(order, packet, 0x65000000, (x & 0xFFFF) | ((y + 24) << 16), 0x180020, uv);
        uv += 32;
        xy = (x & 0xFFFF) | ((y + 48) << 16);
        size = 0xA0020;
    }
    else if ((sint32)idx < 22)
        size = 0x3A0020;
    else
    {
        packet = graphics_append_native_four_word_packet(order, packet, 0x65000000, xy, 0xA0020, uv);
        uv &= 0xFFFF00FF;
        packet = graphics_append_native_four_word_packet(order, packet, 0x65000000, (x & 0xFFFF) | ((y + 10) << 16), 0x180020, uv + 32);
        uv += 64;
        xy = (x & 0xFFFF) | ((y + 34) << 16);
        size = 0x180020;
    }
    packet = graphics_append_native_four_word_packet(order, packet, 0x65000000, xy, size, uv);
    return graphics_append_native_draw_mode(order, packet, page);
}

uint32 spr_draw_tex_rect(uint32 *ordering, uint32 packet, uint32 x, uint32 y, uint32 width, uint32 height, uint32 tex_origin_x, uint32 tex_origin_y, uint32 clut, uint32 mode)
{
    uint32 format;
    const uint16 *page_limits;
    SPRITE_RECT_SCRATCH *scratch = &render_workspace.sprs.val;
    uint32 boundary_x;
    uint32 boundary_y;
    uint32 remaining_y;
    FUNCTION_MARKER(0x8004DB9C, "SLUS_004.02");
    scratch->command = 0x65000000;
    scratch->clut = clut << 16;
    format = (mode & 0x180) >> 7;
    page_limits = spr_page_limits[format];
    scratch->draw_mode = (uint16)(mode & 0xFFFFFFE0);
    boundary_x = page_limits[0];
    scratch->format = (uint16)format;
    scratch->tex_shift = (uint16)(2 - format);
    scratch->column_span = (uint16)boundary_x;
    boundary_y = page_limits[1];
    scratch->y = (uint16)y;
    scratch->v = (uint16)tex_origin_y;
    scratch->remaining_height = (uint16)height;
    scratch->chunk_height = 256;
    scratch->column_mask = (uint16)(boundary_x - 1);
    scratch->row_span = (uint16)(boundary_y << 8);
    scratch->row_mask = (uint16)((boundary_y - 1) << 8);
    if (tex_origin_y & 255)
        scratch->chunk_height = (uint16)(256 - (tex_origin_y & 255));
    if (!(height & 0xFFFF))
        return packet;
    do
    {
        uint32 available = scratch->remaining_height;
        uint32 extent = scratch->chunk_height;
        uint32 shifted;
        uint32 remaining_x;
        if (available < extent)
            scratch->chunk_height = (uint16)available;
        shifted = tex_origin_x << (scratch->tex_shift & 31);
        scratch->u = (uint16)shifted;
        scratch->remaining_width = (uint16)width;
        scratch->chunk_width = 256;
        scratch->x = (uint16)x;
        if (shifted & 255)
            scratch->chunk_width = (uint16)(256 - (shifted & 255));
        remaining_x = scratch->remaining_width;
        if (remaining_x)
        {
            uint32 *ordering_tag = ordering;
            do
            {
                uint32 rows;
                uint32 span;
                uint32 scr_y;
                uint32 tex_y;
                uint32 mask;
                uint32 page;
                uint32 shift;
                uint32 cursor;
                DR_MODE *draw_mode;
                uint32 step;
                uint32 tex_x;
                uint32 scr_x;
                extent = scratch->chunk_width;
                if (remaining_x < extent)
                    scratch->chunk_width = (uint16)remaining_x;
                rows = scratch->chunk_height;
                span = scratch->row_span;
                scr_y = scratch->y << 16;
                tex_y = (scratch->v & 255) << 8;
                mask = scratch->row_mask;
                if (tex_y & mask)
                    span -= tex_y & mask;
                while (rows & 0xFFFF)
                {
                    uint32 columns;
                    uint32 limit;
                    uint32 horizontal_mask;
                    uint32 vertical = (rows & 0xFFFF) << 8;
                    if (vertical < span)
                        span = vertical;
                    scr_x = scratch->x;
                    columns = scratch->chunk_width;
                    limit = scratch->column_span;
                    tex_x = scratch->u & 255;
                    horizontal_mask = scratch->column_mask;
                    if (tex_x & horizontal_mask)
                        limit -= tex_x & horizontal_mask;
                    if (columns & 0xFFFF)
                    {
                        do
                        {
                            uint32 uv = tex_x | tex_y;
                            uint32 xy;
                            uint32 size;
                            uint32 command;
                            uint32 tag;
                            uint32 *words;
                            if ((columns & 0xFFFF) < limit)
                                limit = columns & 0xFFFF;
                            tex_x += limit;
                            xy = scr_x | scr_y;
                            scr_x = (scr_x + limit) & 0xFFFF;
                            size = limit | (span << 8);
                            command = scratch->command;
                            columns -= limit;
                            words = (uint32 *)ui_packet_view(packet, 5 * sizeof(*words));
                            words[2] = xy;
                            words[4] = size;
                            words[1] = command;
                            uv |= scratch->clut;
                            words[3] = uv;
                            tag = *ordering_tag;
                            words[0] = (tag & 0xFFFFFF) | 0x04000000;
                            tag = *ordering_tag;
                            *ordering_tag = ui_packet_link(packet, words) | (tag & 0xFF000000);
                            hd_capture_ui_rectangle(words, 20, command, xy, size, uv, 0, 1);
                            limit = scratch->column_span;
                            packet += 20;
                        } while (columns & 0xFFFF);
                    }
                    tex_y += span;
                    scr_y += span << 8;
                    rows = (((rows & 0xFFFF) << 8) - span) >> 8;
                    span = scratch->row_span;
                }
                tex_x = scratch->u;
                shift = scratch->tex_shift;
                tex_y = scratch->v;
                page = (((tex_x & 0xFF00) >> (shift & 31)) & 0x3FF) >> 6;
                page |= (tex_y & 0x100) >> 4;
                page |= scratch->draw_mode;
                draw_mode = (DR_MODE *)ui_packet_view(packet, sizeof(*draw_mode));
                SetDrawMode(draw_mode, 0, 1, page, 0);
                cursor = *ordering_tag;
                draw_mode->tag = (cursor & 0xFFFFFF) | 0x02000000;
                cursor = *ordering_tag;
                *ordering_tag = ui_packet_link(packet, draw_mode) | (cursor & 0xFF000000);
                packet += 12;
                step = scratch->chunk_width;
                remaining_x = scratch->remaining_width - step;
                scratch->remaining_width = (uint16)remaining_x;
                tex_x = scratch->u;
                scr_x = scratch->x;
                scratch->chunk_width = 256;
                scratch->u = (uint16)(tex_x + step);
                scratch->x = (uint16)(scr_x + step);
            } while (remaining_x);
        }
        {
            uint32 step = scratch->chunk_height;
            uint32 tex_y = scratch->v;
            uint32 remaining = scratch->remaining_height;
            uint32 scr_y;
            scratch->v = (uint16)(tex_y + step);
            scr_y = scratch->y;
            remaining_y = remaining - step;
            scratch->chunk_height = 256;
            scratch->remaining_height = (uint16)remaining_y;
            scratch->y = (uint16)(scr_y + step);
        }
    } while (remaining_y);
    return packet;
}

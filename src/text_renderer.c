#include <stdarg.h>
#include <string.h>

#include "text_renderer.h"
#include "hd.h"
#include "game_functions.h"
#include "render_scratch.h"

const uint8 text_format_prefix[9] = {37, 99, 37, 102, 37, 72, 37, 86, 0};

typedef struct TEXT_FONT_PROFILE
{
    const uint16 *glyphs;
    uint32 carried_glyph_word;
    uint16 advance[2];
    uint16 size[2];
    uint16 tex_page;
    uint8 pal_offset;
} TEXT_FONT_PROFILE;

static const uint16 text_glyph_coords[390] = {0x0000, 0xEDD0, 0xEEBB, 0x0DDE, 0x0000, 0xE5E5, 0x5E00, 0x005E, 0x0000, 0x5BE5, 0x53DD, 0x005E, 0x0000, 0xE5E5, 0x5E00, 0x005E, 0x9680, 0x0098, 0x4240, 0x000F, 0x86A0, 0x0001, 0x2710, 0x0000, 0x03E8, 0x0000, 0x0064, 0x0000, 0x000A, 0x0000, 0x0000, 0x0000, 0x0004, 0xC0AE, 0xC0B8, 0xC0C2, 0xC0CC, 0xC0D6, 0xC0E0, 0xC0EA, 0xC0F4, 0xD0AE, 0xD0B8, 0xD0C2, 0xD0CC, 0xD0D6, 0xD0E0, 0xD0EA, 0xF02C, 0xD0F4, 0xE004, 0xE00E, 0xE018, 0xE022, 0xE02C, 0xE036, 0xE040, 0xE04A, 0xE054, 0xE05E, 0xE068, 0xE072, 0xE07C, 0xE086, 0xE090, 0xE09A, 0xE0A4, 0xE0AE, 0xE0B8, 0xE0C2, 0xE0CC, 0xE0D6, 0xE0E0, 0xE0EA, 0xE0F4, 0xF004, 0xF00E, 0xF018, 0xF022, 0xF02C, 0xF036, 0xF040, 0xF04A, 0xF054, 0xF05E, 0xF068, 0xF072, 0xF07C, 0xF086, 0xF090, 0xF09A, 0xF0A4, 0xF0AE, 0xF0B8, 0xF0C2, 0xF0CC, 0x0004, 0xF0D6,
                                              0xF0E0, 0xF0EA, 0xF0F4, 0x0000, 0x90AC, 0x78F2, 0xA8AC, 0x90AC, 0x90AC, 0x90AC, 0x90AC, 0x90F2, 0x90AC, 0x90AC, 0x90AC, 0x90AC, 0x90C8, 0x90D6, 0x90BA, 0x90AC, 0x48F2, 0x00AC, 0x00BA, 0x00C8, 0x00D6, 0x00E4, 0x00F2, 0x18AC, 0x18BA, 0x18C8, 0x90E4, 0x90AC, 0xA8BA, 0xA8C8, 0x90AC, 0x90AC, 0x90AC, 0x18D6, 0x18E4, 0x18F2, 0x30AC, 0x30BA, 0x30C8, 0x30D6, 0x30E4, 0x30F2, 0x48AC, 0x48BA, 0x48C8, 0x48D6, 0x48E4, 0x48F2, 0x60AC, 0x60BA, 0x60C8, 0x60D6, 0x60E4, 0x60F2, 0x78AC, 0x78BA, 0x78C8, 0x78D6, 0x78E4, 0x90AC, 0x90AC, 0x90AC, 0x90AC, 0x90AC, 0x7848, 0x7830, 0x7848, 0x7848, 0x7848, 0x7848, 0x7848, 0x7878, 0x7848, 0x7848, 0x7848, 0x7848, 0x7848, 0xA0A8, 0x7860, 0x7848, 0x2890, 0x7890, 0x78A8, 0xA000, 0xA018, 0xA030, 0xA048, 0xA060, 0xA078, 0xA090, 0x7848, 0x7848, 0x7848, 0x7848,
                                              0x7848, 0x7848, 0x7848, 0x0000, 0x0018, 0x0030, 0x0048, 0x0060, 0x0078, 0x0090, 0x00A8, 0x2800, 0x2818, 0x2830, 0x2848, 0x2860, 0x2878, 0x2890, 0x28A8, 0x5000, 0x5018, 0x5030, 0x5048, 0x5060, 0x5078, 0x5090, 0x50A8, 0x7800, 0x7818, 0x7848, 0x7848, 0x7848, 0x7848, 0x7848, 0x1B98, 0x8002, 0x0009, 0x0012, 0x000A, 0x0010, 0x002D, 0x0000, 0x1C24, 0x8002, 0x000D, 0x001A, 0x000E, 0x0018, 0x002D, 0x0010, 0x1CA4, 0x8002, 0x0016, 0x002A, 0x0018, 0x0028, 0x002E, 0x0020, 0x1CA4, 0x8002, 0x0015, 0x002A, 0x0018, 0x0028, 0x002E, 0x0020, 0x3130, 0x3332, 0x3534, 0x3736, 0x3938, 0x4241, 0x4443, 0x4645, 0x0000, 0x0000, 0xD070, 0x8004, 0xD080, 0x8004, 0xD080, 0x8004, 0xD080, 0x8004, 0xD080, 0x8004, 0xD080, 0x8004, 0xD080, 0x8004, 0xD080, 0x8004, 0xD080, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004,
                                              0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD5AC, 0x8004, 0xD090, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD410, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD420, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004, 0xD0CC, 0x8004, 0xD480, 0x8004, 0xD0A0, 0x8004, 0xD604, 0x8004, 0xD4F4, 0x8004, 0xD604, 0x8004, 0xD430, 0x8004, 0xD604, 0x8004, 0xD604, 0x8004};

static const TEXT_FONT_PROFILE text_font_profiles[4] = {
    {text_glyph_coords + 0,   0x80021B98, {9, 18},  {10, 16}, 45, 0 },
    {text_glyph_coords + 70,  0x80021C24, {13, 26}, {14, 24}, 45, 16},
    {text_glyph_coords + 134, 0x80021CA4, {22, 42}, {24, 40}, 46, 32},
    {text_glyph_coords + 134, 0x80021CA4, {21, 42}, {24, 40}, 46, 32},
};

typedef struct TEXT_RENDER_STATE
{
    uint16 origin[2];
    uint16 cursor[2];
    uint32 color;
} TEXT_RENDER_STATE;

static TEXT_RENDER_STATE text_render_state;

static const uint32 text_decimal_divisors[8] = {10000000, 1000000, 100000, 10000, 1000, 100, 10, 0};

static const uint8 text_hex_digits[16] = {0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46};

static const uint32 text_two_digit_texs[12] = {0x0000D000, 0x0000D010, 0x0000D020, 0x0000D030, 0x0000D040, 0x0000D050, 0x0000D060, 0x0000D070, 0x0000D080, 0x0000D090, 0x0000D0A0, 0x0000D0B0};

static uint32 text_render_core(const uint8 *text, va_list *arguments, uint32 *tex_page_output)
{
    TEXT_RENDER_SCRATCH *scratch;
    uint32 packet;
    uint32 *ordering_entry;
    uint32 format = 0;
    uint32 zero_pad = 0;
    uint32 width = 0;
    uint32 character;
    uint32 color;
    uint32 font_offset;
    uint32 ox;
    uint32 oy;
    uint32 pos_x;
    uint32 pos_y;
    const TEXT_FONT_PROFILE *font;
    uint32 advance_x;
    uint32 advance_y;
    uint32 size_x;
    uint32 size_y;
    uint32 tex_page;
    uint32 combined;
    uint32 clut;
    uint32 disabled;
    disabled = frame_clock.catch_up_frame;
    if (disabled)
    {
        if (tex_page_output)
        {
            scratch = &render_workspace.presentation.val.text;
            *tex_page_output = scratch->tex_page;
        }
        return disabled;
    }
    scratch = &render_workspace.presentation.val.text;
    packet = work_memory.packet_cursor;
    color = (uint8)text_render_state.color;
    font = &text_font_profiles[0];
    font_offset = font->pal_offset;
    scratch->color = (uint8)color;
    scratch->font_offset = (uint8)font_offset;
    ordering_entry = graphics_ui_ordering_entry(28);
    ox = text_render_state.origin[0];
    oy = text_render_state.origin[1];
    pos_x = text_render_state.cursor[0];
    pos_y = text_render_state.cursor[1];
    advance_x = font->advance[0];
    advance_y = font->advance[1];
    size_x = font->size[0];
    size_y = font->size[1];
    tex_page = font->tex_page;
    color = scratch->color;
    font_offset = scratch->font_offset;
    scratch->color = (uint8)color;
    combined = color + font_offset;
    clut = (((((combined >> 4) + 24) | 0x1E0) << 6) | (combined & 15) | 16) << 16;
    scratch->origin[0] = (uint16)ox;
    scratch->origin[1] = (uint16)oy;
    scratch->cursor.half[0] = (uint16)pos_x;
    scratch->cursor.half[1] = (uint16)pos_y;
    scratch->glyphs = font->carried_glyph_word;
    scratch->advance[0] = (uint16)advance_x;
    scratch->advance[1] = (uint16)advance_y;
    scratch->size.half[0] = (uint16)size_x;
    scratch->size.half[1] = (uint16)size_y;
    scratch->tex_page = (uint16)tex_page;
    scratch->clut = clut;
    character = *text++;
    while (character)
    {
        if (character == 32)
        {
            pos_x = scratch->cursor.half[0];
            advance_x = scratch->advance[0];
            scratch->cursor.half[0] = (uint16)(pos_x + advance_x);
            goto next_character;
        }
        if (character == 10)
        {
            oy = scratch->origin[1];
            advance_y = scratch->advance[1];
            ox = scratch->origin[0];
            oy += advance_y;
            scratch->cursor.half[0] = (uint16)ox;
            scratch->origin[1] = (uint16)oy;
            scratch->cursor.half[1] = (uint16)oy;
            goto next_character;
        }
        if (character == '%')
        {
            if (format != 1)
            {
                width = 0;
                format = 1;
                zero_pad = 0;
                goto next_character;
            }
            format = 0;
        }
        if (format)
        {
            format = 0;
            switch (character)
            {
                case '0':
                    zero_pad = 1;
                    format = 1;
                    break;
                case '1':
                case '2':
                case '3':
                case '4':
                case '5':
                case '6':
                case '7':
                case '8':
                    width = character - '0';
                    format = 1;
                    break;
                case 'D':
                case 'd':
                case 'b':
                case 'x':
                {
                    uint32 val = va_arg(*arguments, uint32);
                    uint32 negative = 0;
                    uint32 digits;
                    uint32 shift;
                    uint32 step;
                    if (character == 'd' && (sint32)val < 0)
                    {
                        val = 0 - val;
                        negative = 1;
                    }
                    if (character == 'D' || character == 'd')
                        val = text_pack_decimal(val);
                    digits = text_count_hex_digits(val);
                    if (!digits)
                        digits = 1;
                    if (!width)
                        width = digits;
                    else
                    {
                        if (negative)
                            --width;
                        if ((sint32)width < (sint32)digits || zero_pad)
                            digits = width;
                    }
                    if ((sint32)digits < (sint32)width)
                    {
                        uint32 padding = width - digits;
                        uint32 advance;
                        if (character == 'b')
                            padding <<= 2;
                        advance = (uint32)(sint16)scratch->advance[0];
                        pos_x = scratch->cursor.half[0];
                        scratch->cursor.half[0] = (uint16)(pos_x + padding * advance);
                    }
                    if (negative)
                    {
                        uint32 size;
                        uint32 glyph;
                        uint32 tag;
                        uint32 *ordering_header;
                        SPRT *spr = (SPRT *)ui_packet_view(packet, sizeof(*spr));
                        pos_x = scratch->cursor.word;
                        spr->rgbc.rgbc = 0x65000000;
                        spr->p[0].xy.xy = pos_x;
                        advance_x = scratch->advance[0];
                        size = scratch->size.word;
                        scratch->cursor.half[0] = (uint16)(pos_x + advance_x);
                        spr->w = (sint16)size;
                        spr->h = (sint16)(size >> 16);
                        clut = scratch->clut;
                        glyph = font->glyphs[45];
                        spr->p[0].uv_attr = glyph | clut;
                        ordering_header = ordering_entry;
                        tag = *ordering_header;
                        spr->tag = (tag & 0xFFFFFF) | 0x04000000;
                        tag = *ordering_header;
                        *ordering_header = ui_packet_link(packet, spr) | (tag & 0xFF000000);
                        hd_capture_ui_glyph(spr, (sint16)pos_x, (sint16)(pos_x >> 16), (uint16)size, (uint16)(size >> 16), (uint16)glyph, scratch->tex_page, (uint16)(clut >> 16));
                        packet += sizeof(*spr);
                    }
                    step = character == 'b' ? 1 : 4;
                    shift = character == 'b' ? digits * 4 - 1 : (digits - 1) * 4;
                    while ((sint32)shift >= 0)
                    {
                        uint32 digit = (uint32)((sint32)val >> (shift & 31));
                        uint32 size;
                        uint32 glyph;
                        uint32 tag;
                        uint32 *ordering_header;
                        SPRT *spr = (SPRT *)ui_packet_view(packet, sizeof(*spr));
                        digit &= character == 'b' ? 1 : 15;
                        digit = text_hex_digits[digit];
                        pos_x = scratch->cursor.word;
                        shift -= step;
                        spr->rgbc.rgbc = 0x65000000;
                        spr->p[0].xy.xy = pos_x;
                        advance_x = scratch->advance[0];
                        size = scratch->size.word;
                        scratch->cursor.half[0] = (uint16)(pos_x + advance_x);
                        spr->w = (sint16)size;
                        spr->h = (sint16)(size >> 16);
                        glyph = font->glyphs[digit];
                        clut = scratch->clut;
                        spr->p[0].uv_attr = glyph | clut;
                        ordering_header = ordering_entry;
                        tag = *ordering_header;
                        spr->tag = (tag & 0xFFFFFF) | 0x04000000;
                        tag = *ordering_header;
                        *ordering_header = ui_packet_link(packet, spr) | (tag & 0xFF000000);
                        hd_capture_ui_glyph(spr, (sint16)pos_x, (sint16)(pos_x >> 16), (uint16)size, (uint16)(size >> 16), (uint16)glyph, scratch->tex_page, (uint16)(clut >> 16));
                        packet += sizeof(*spr);
                    }
                    break;
                }
                case 's':
                {
                    const uint8 *native_string = 0;
                    uint32 byte;
                    native_string = va_arg(*arguments, const uint8 *);
                    byte = *native_string++;
                    while (byte)
                    {
                        if (byte == 32)
                        {
                            pos_x = scratch->cursor.half[0];
                            advance_x = scratch->advance[0];
                            scratch->cursor.half[0] = (uint16)(pos_x + advance_x);
                        }
                        else
                        {
                            uint32 size;
                            uint32 glyph;
                            uint32 tag;
                            uint32 *ordering_header;
                            SPRT *spr = (SPRT *)ui_packet_view(packet, sizeof(*spr));
                            pos_x = scratch->cursor.word;
                            spr->rgbc.rgbc = 0x65000000;
                            spr->p[0].xy.xy = pos_x;
                            advance_x = scratch->advance[0];
                            size = scratch->size.word;
                            scratch->cursor.half[0] = (uint16)(pos_x + advance_x);
                            spr->w = (sint16)size;
                            spr->h = (sint16)(size >> 16);
                            glyph = font->glyphs[byte];
                            clut = scratch->clut;
                            spr->p[0].uv_attr = glyph | clut;
                            ordering_header = ordering_entry;
                            tag = *ordering_header;
                            spr->tag = (tag & 0xFFFFFF) | 0x04000000;
                            tag = *ordering_header;
                            *ordering_header = ui_packet_link(packet, spr) | (tag & 0xFF000000);
                            hd_capture_ui_glyph(spr, (sint16)pos_x, (sint16)(pos_x >> 16), (uint16)size, (uint16)(size >> 16), (uint16)glyph, scratch->tex_page, (uint16)(clut >> 16));
                            packet += sizeof(*spr);
                        }
                        byte = *native_string++;
                    }
                    break;
                }
                case 'H':
                case 'h':
                {
                    uint32 val;
                    if (character == 'h')
                    {
                        uint32 advance = (uint32)(sint16)scratch->advance[0];
                        val = va_arg(*arguments, uint32) * advance;
                    }
                    else
                        val = va_arg(*arguments, uint32);
                    scratch->cursor.half[0] = (uint16)val;
                    scratch->origin[0] = (uint16)val;
                    break;
                }
                case 'V':
                case 'v':
                {
                    uint32 val;
                    if (character == 'v')
                    {
                        uint32 advance = (uint32)(sint16)scratch->advance[1];
                        val = va_arg(*arguments, uint32) * advance;
                    }
                    else
                        val = va_arg(*arguments, uint32);
                    scratch->cursor.half[1] = (uint16)val;
                    scratch->origin[1] = (uint16)val;
                    break;
                }
                case 'c':
                {
                    uint32 val = va_arg(*arguments, uint32);
                    combined = val + scratch->font_offset;
                    clut = ((((((uint32)((sint32)combined >> 4) + 24) & 31) + 480) << 6) | (combined & 15) | 16) << 16;
                    scratch->color = (uint8)val;
                    scratch->clut = clut;
                    break;
                }
                case 'p':
                    packet = graphics_append_native_draw_mode(ordering_entry, packet, scratch->tex_page);
                    ordering_entry = graphics_ui_ordering_entry(va_arg(*arguments, uint32) * 4);
                    break;
                case 'f':
                {
                    uint32 sel = va_arg(*arguments, uint32);
                    packet = graphics_append_native_draw_mode(ordering_entry, packet, scratch->tex_page);
                    font = &text_font_profiles[sel];
                    scratch->glyphs = font->carried_glyph_word;
                    scratch->advance[0] = font->advance[0];
                    scratch->advance[1] = font->advance[1];
                    scratch->size.half[0] = font->size[0];
                    scratch->size.half[1] = font->size[1];
                    scratch->tex_page = font->tex_page;
                    scratch->font_offset = font->pal_offset;
                    color = scratch->color;
                    font_offset = scratch->font_offset;
                    scratch->color = (uint8)color;
                    combined = color + font_offset;
                    clut = (((((combined >> 4) + 24) | 0x1E0) << 6) | (combined & 15) | 16) << 16;
                    scratch->clut = clut;
                    break;
                }
                case 'C':
                    character = va_arg(*arguments, uint32) & 255;
                    if (character == 32)
                    {
                        pos_x = scratch->cursor.half[0];
                        advance_x = scratch->advance[0];
                        scratch->cursor.half[0] = (uint16)(pos_x + advance_x);
                        break;
                    }
                    goto draw_character;
                default:
                    game_exit(0);
                    goto draw_character;
            }
        }
        else
        {
        draw_character:
        {
            uint32 size;
            uint32 glyph;
            uint32 tag;
            uint32 *ordering_header;
            SPRT *spr = (SPRT *)ui_packet_view(packet, sizeof(*spr));
            pos_x = scratch->cursor.word;
            spr->rgbc.rgbc = 0x65000000;
            spr->p[0].xy.xy = pos_x;
            advance_x = scratch->advance[0];
            size = scratch->size.word;
            scratch->cursor.half[0] = (uint16)(pos_x + advance_x);
            spr->w = (sint16)size;
            spr->h = (sint16)(size >> 16);
            glyph = font->glyphs[character];
            clut = scratch->clut;
            spr->p[0].uv_attr = glyph | clut;
            ordering_header = ordering_entry;
            tag = *ordering_header;
            spr->tag = (tag & 0xFFFFFF) | 0x04000000;
            tag = *ordering_header;
            *ordering_header = ui_packet_link(packet, spr) | (tag & 0xFF000000);
            hd_capture_ui_glyph(spr, (sint16)pos_x, (sint16)(pos_x >> 16), (uint16)size, (uint16)(size >> 16), (uint16)glyph, scratch->tex_page, (uint16)(clut >> 16));
            packet += sizeof(*spr);
        }
        }
    next_character:
        character = *text++;
    }
    work_memory.packet_cursor = graphics_append_native_draw_mode(ordering_entry, packet, scratch->tex_page);
    text_render_state.origin[0] = (uint16)(scratch->origin[0]);
    text_render_state.origin[1] = (uint16)(scratch->origin[1]);
    text_render_state.cursor[0] = (uint16)(scratch->cursor.half[0]);
    text_render_state.cursor[1] = (uint16)(scratch->cursor.half[1]);
    text_render_state.color = (uint32)(scratch->color);
    if (tex_page_output)
        *tex_page_output = scratch->tex_page;
    return 0x800A0000;
}

uint32 text_render_with_page(const uint8 *text, uint32 *tex_page_output, ...)
{
    va_list arguments;
    uint32 result;
    FUNCTION_MARKER(0x8004CE74, "SLUS_004.02");
    va_start(arguments, tex_page_output);
    result = text_render_core(text, &arguments, tex_page_output);
    va_end(arguments);
    return result;
}

uint32 text_render_native(const uint8 *text, ...)
{
    va_list arguments;
    uint32 result;
    va_start(arguments, text);
    result = text_render_core(text, &arguments, NULL);
    va_end(arguments);
    return result;
}

uint32 text_render_native_strings(const uint8 *text, ...)
{
    va_list arguments;
    uint32 result;
    va_start(arguments, text);
    result = text_render_core(text, &arguments, NULL);
    va_end(arguments);
    return result;
}

void *text_copy_to_buffer(void *dst, const uint8 *src)
{
    uint8 *output = dst;
    uint8 val;
    do
    {
        val = *src++;
        *output++ = val;
    } while (val);
    return output - 1;
}

uint32 text_count_hex_digits(uint32 val)
{
    uint32 count = 0;

    FUNCTION_MARKER(0x8004CCD8, "SLUS_004.02");
    while (val != 0)
    {
        val >>= 4;
        ++count;
    }
    return count;
}

uint32 text_pack_decimal(uint32 val)
{
    uint32 packed = 0;
    uint32 shift = 28;
    uint32 idx = 0;
    uint32 divisor;
    FUNCTION_MARKER(0x8004CB8C, "SLUS_004.02");
    if (val > 100000000)
        return 0x99999999;
    divisor = text_decimal_divisors[idx];
    while (divisor)
    {
        divisor = text_decimal_divisors[idx];
        if (val >= divisor)
        {
            uint32 quotient = divisor ? val / divisor : 0xFFFFFFFF;
            val = divisor ? val % divisor : val;
            packed |= quotient << (shift & 31);
        }
        ++idx;
        divisor = text_decimal_divisors[idx];
        shift -= 4;
    }
    return packed + val;
}

uint32 text_draw_two_digit_number(uint32 number, uint32 x, uint32 y, uint32 pal)
{
    uint32 packet;
    uint32 *ordering_entry;
    uint32 packed;
    uint32 idx;
    FUNCTION_MARKER(0x8004E128, "SLUS_004.02");
    packet = work_memory.packet_cursor;
    ordering_entry = graphics_ui_ordering_entry(0);
    packed = number == 0xFFFFFFFF ? 0xAB : text_pack_decimal(number);
    pal <<= 16;
    for (idx = 0; idx < 2; ++idx)
    {
        uint32 digit = packed & 15;
        uint32 tex;
        packed >>= 4;
        tex = text_two_digit_texs[digit] | pal;
        packet = graphics_append_native_four_word_packet(ordering_entry, packet, 0x65000000, (x & 0xFFFF) | (y << 16), 0x002E0010, tex);
        x -= 15;
    }
    packet = graphics_append_native_draw_mode(ordering_entry, packet, 14);
    work_memory.packet_cursor = packet;
    return packet;
}

void text_render_initialize_state(void)
{
    text_render_state = (TEXT_RENDER_STATE){0};
}

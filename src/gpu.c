#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#include "game_functions.h"
#include "psx_gpu.h"
#include "hd.h"

static uint32 graphics_clear_ui_ordering(ACTOR_RESOURCE_INPUT table);

typedef struct GRAPHICS_CONFIGURATION
{
    PSX_RECT clip;
    uint16 width;
    uint16 height;
    uint16 mode;
    uint16 back_buffer_y;
} GRAPHICS_CONFIGURATION;

static const GRAPHICS_CONFIGURATION graphics_cfg = {
    {0, 20, 368, 448},
    384,
    480,
    5,
    0
};

static uint32 graphics_ordering_packets[2][5];

static void graphics_set_origin(uint32 x, uint32 y)
{
    FUNCTION_MARKER(0x80081068, "SLUS_004.02");
    GsSetOrign(((uint16)x), (sint16)(uint16)y);
}

static void graphics_set_near_clip(uint32 distance)
{
    FUNCTION_MARKER(0x80081088, "SLUS_004.02");
    gs_set_clip_distance(distance);
}

static void graphics_set_far_clip(uint32 distance)
{
    FUNCTION_MARKER(0x80081098, "SLUS_004.02");
    GsSetFarClip(distance);
}

uint32 graphics_init_default(void)
{
    uint32 width;
    uint32 height;
    uint32 mode;
    uint32 first;
    uint32 second;
    uint32 x;
    uint32 y;
    FUNCTION_MARKER(0x800B0840, "SLUS_004.02");
    width = graphics_cfg.width;
    height = graphics_cfg.height;
    mode = graphics_cfg.mode;
    GsInitGraph(width, height, mode, 1, 0);
    height = graphics_cfg.back_buffer_y;
    GsDefDispBuff(0, 0, 0, height);
    GsInit3D();
    GsSetClip2D(&graphics_cfg.clip);
    width = graphics_cfg.width;
    height = graphics_cfg.height;
    SetGeomOffset((sint16)width >> 1, (sint16)height >> 1);
    graphics_set_origin(0, 0);
    x = game_settings.scr_x;
    y = game_settings.scr_y;
    gs_set_display_screen(&(PSX_RECT){(sint8)x, (sint8)y, 258, 240});
    first = ((uint16)graphics_cfg.clip.x | ((uint32)(uint16)graphics_cfg.clip.y << 16));
    first = ((uint16)graphics_cfg.clip.x | ((uint32)(uint16)graphics_cfg.clip.y << 16));
    second = ((uint16)graphics_cfg.clip.w | ((uint32)(uint16)graphics_cfg.clip.h << 16));
    second = ((uint16)graphics_cfg.clip.w | ((uint32)(uint16)graphics_cfg.clip.h << 16));
    render_viewport.x = (sint16)first;
    render_viewport.y = (sint16)(first >> 16);
    render_viewport.x = (sint16)first;
    render_viewport.y = (sint16)(first >> 16);
    render_viewport.w = (sint16)second;
    render_viewport.h = (sint16)(second >> 16);
    render_viewport.w = (sint16)second;
    render_viewport.h = (sint16)(second >> 16);
    SetGeomScreen(500);
    graphics_set_near_clip(1000);
    graphics_set_far_clip(10000);
    return 0x800B0000;
}

uint32 graphics_prepare_ui_bank(uint32 buffer_idx)
{
    enum
    {
        UI_PACKET_BYTES = 400
    };

    uint32 *frame_words = work_memory.ui_frame_words[buffer_idx];
    uint32 buffer = 0x800A8D78 + buffer_idx * 472;
    FUNCTION_MARKER(0x8004C684, "SLUS_004.02");
    work_memory.default_ui_bank.size = UI_PACKET_BYTES;
    work_memory.default_ui_bank.words = frame_words + 18;
    work_memory.ui_packet_bank = &work_memory.default_ui_bank;
    work_memory.packet_cursor = 0;
    work_memory.ui_ordering = (ACTOR_RESOURCE_INPUT){(uint8 *)frame_words, buffer, 36};
    work_memory.secondary_ui_ordering = (ACTOR_RESOURCE_INPUT){(uint8 *)(frame_words + 9), buffer + 36, 36};
    graphics_clear_ui_ordering(work_memory.ui_ordering);
    return graphics_clear_ui_ordering(work_memory.secondary_ui_ordering);
}

PSX_RECT render_viewport;

TIM_RESOURCE_IMAGE *tim_read(ACTOR_RESOURCE_INPUT input, TIM_RESOURCE_IMAGE *image)
{
    uint32 src = input.address;
    uint32 offset = src & 0x1FFFFFFF;
    uint32 magic;
    const uint8 *native_data = input.data;
    uint32 pix_origin;
    uint32 clut;
    const uint8 *body;
    GpuTimImage decoded;

    if (!image || offset > PSX_DRAM_SIZE - 8)
        return NULL;
    XASSERT(native_data != NULL && input.size >= PSX_DRAM_SIZE - offset);
    memcpy(&magic, native_data, sizeof(magic));
    if (magic != 0x10)
        return NULL;
    body = native_data + 4;
    if (!gpu_read_tim_body(body, PSX_DRAM_SIZE - offset - 4, &decoded))
        return NULL;
    pix_origin = src + 4 + (uint32)(decoded.pixel_data - body);
    clut = decoded.clut_data != NULL ? src + 4 + (uint32)(decoded.clut_data - body) : 0;
    image->mode = decoded.mode;
    image->clut_rect = decoded.clut_data ? (PSX_RECT *)(decoded.clut_data - 8) : (PSX_RECT *)work_unallocated_carry.bytes;
    image->pal_src = decoded.clut_data ? (TIM_PIXEL_SOURCE){decoded.clut_data, PSX_DRAM_SIZE - offset - (uint32)(decoded.clut_data - native_data), clut} : (TIM_PIXEL_SOURCE){work_unallocated_carry.bytes, sizeof(work_unallocated_carry), 0};
    image->img_rect = (PSX_RECT *)(decoded.pixel_data - 8);
    image->pix_src = (TIM_PIXEL_SOURCE){decoded.pixel_data, PSX_DRAM_SIZE - offset - (uint32)(decoded.pixel_data - native_data), pix_origin};
    return image;
}

static uint32 tim_directory_word(const uint8 *data)
{
    return (uint32)data[0] | ((uint32)data[1] << 8) | ((uint32)data[2] << 16) | ((uint32)data[3] << 24);
}

static uint32 tim_decode_archive_image(const uint8 *rec, uint32 size, GpuTimImage *image, uint32 require_clut)
{
    const uint8 *image_header;
    uint32 image_offset;
    uint32 image_size;

    if (!gpu_decode_tim_body(rec + 4, size - 4, image) || (require_clut && !image->clut_data))
        abort();
    image_header = image->pixel_data - 12;
    image_offset = (uint32)(image_header - rec);
    image_size = tim_directory_word(image_header) & 0xFFFFFFFC;
    if (image_size < 12 || image_size > size - image_offset || (uint32)image->pixels.w * (uint32)image->pixels.h * 2 > image_size - 12)
        abort();
    return image_offset + image_size;
}

uint32 tim_upload_sequence(const uint8 *rec, uint32 size)
{
    uint32 count = 0;

    FUNCTION_MARKER(0x8006E37C, "SLUS_004.02");
    while (size >= 4 && tim_directory_word(rec) == 16)
    {
        GpuTimImage image;
        uint32 rec_size = tim_decode_archive_image(rec, size, &image, 1);

        LoadImagePSX((PSX_RECT *)(image.clut_data - 8), (uint32 *)image.clut_data);
        DrawSync(0);
        hd_texture_image(&image.pixels, image.mode);
        LoadImagePSX((PSX_RECT *)(image.pixel_data - 8), (uint32 *)image.pixel_data);
        DrawSync(0);

        rec += rec_size;
        size -= rec_size;
        ++count;
    }
    return count;
}

uint32 tim_upload_indexed_archive(const uint8 *archive, uint32 size)
{
    const uint8 *directory;
    uint32 directory_end;
    sint32 count;
    sint32 idx;

    FUNCTION_MARKER(0x800B45A4, "SLUS_004.02-BNS-logical-02");
    if (size < 4)
        abort();
    count = tim_directory_word(archive);
    if (count > 0 && (uint32)count > (size - 4) / 8)
        abort();
    frame_clock_adjust_draw_hold(1);
    if (count > 0)
    {
        directory_end = 4 + (uint32)count * 8;
        directory = archive + 4;
        for (idx = 0; idx < count; ++idx)
        {
            uint32 offset = tim_directory_word(directory);
            uint32 len = tim_directory_word(directory + 4);
            GpuTimImage image;

            if (offset < directory_end || offset > size || len < 8 || len > size - offset)
                abort();
            if (tim_directory_word(archive + offset) != 16)
                abort();
            tim_decode_archive_image(archive + offset, len, &image, 1);
            directory += 8;
            hd_texture_image(&image.pixels, image.mode);
            LoadImagePSX((PSX_RECT *)(image.pixel_data - 8), (uint32 *)image.pixel_data);
            DrawSync(0);
            LoadImagePSX((PSX_RECT *)(image.clut_data - 8), (uint32 *)image.clut_data);
            DrawSync(0);
        }
    }
    return frame_clock_adjust_draw_hold(0);
}

void graphics_clear_object_ordering(uint32 *ordering, uint32 count, uint32 diagnostic_address)
{
#ifdef _DEBUG
    if ((uint8)graph_debug_level >= 2)
        printf("ClearOTagR(%08x,%d)...\n", diagnostic_address, (sint32)count);
#endif
    ClearOTagR(ordering, (sint32)count);
    setlen(graphics_ordering_packets[1], 4);
    AddPrim(ordering, graphics_ordering_packets[0]);
    AddPrim(ordering, graphics_ordering_packets[1]);
}

static uint32 graphics_clear_ui_ordering(ACTOR_RESOURCE_INPUT table)
{
    uint32 *tags;

#ifdef _DEBUG
    if ((uint8)graph_debug_level >= 2)
        printf("ClearOTag(%08x,%d)...\n", table.address, 9);
#endif
    tags = (uint32 *)table.data;
    ClearOTag(tags, 9);
    ClearOTagR(tags + 8, 1);
    setlen(graphics_ordering_packets[1], 4);
    AddPrim(tags + 8, graphics_ordering_packets[0]);
    AddPrim(tags + 8, graphics_ordering_packets[1]);
    return table.address + 32;
}

uint32 graphics_link_ui_packet(uint32 *ordering, void *packet)
{
    AddPrim(ordering, packet);
    return *ordering;
}

void tim_upload(PSX_RECT *rect, TIM_PIXEL_SOURCE pix_src)
{
    sint32 width = rect->w;
    sint32 height = rect->h;
    uint32 bytes = width > 0 && height > 0 ? (uint32)width * (uint32)height * 2 : 0;
    const uint8 *data = pix_src.data;

    if (data)
    {
        if (bytes > pix_src.size)
            abort();
    }
    XASSERT(data != NULL);
    LoadImagePSX(rect, (uint32 *)data);
}

uint32 matrix_apply_long_software(const MATRIX *matrix, uint32 x, uint32 y, uint32 z, uint32 *output_x, uint32 *output_y, uint32 *output_z)
{
    uint32 result;
    uint32 coefficient;

    if (((uint32)(uint16)matrix->m[0][0] | ((uint32)(uint16)matrix->m[0][1] << 16)) == 0x1000 && matrix->m[0][2] == 0)
        *output_x = x;
    else
    {
        result = (uint32)matrix->m[0][0] * x;
        result += (uint32)matrix->m[0][1] * y;
        result += (uint32)matrix->m[0][2] * z;
        *output_x = (uint32)((sint32)result >> 12);
    }
    coefficient = (uint32)matrix->m[1][0];
    if (coefficient == 0)
    {
        if (((uint32)(uint16)matrix->m[1][1] | ((uint32)(uint16)matrix->m[1][2] << 16)) == 0x1000)
        {
            *output_y = y;
            goto third_row;
        }
        coefficient = (uint32)matrix->m[1][0];
    }
    result = coefficient * x;
    result += (uint32)matrix->m[1][1] * y;
    result += (uint32)matrix->m[1][2] * z;
    *output_y = (uint32)((sint32)result >> 12);

third_row:
    if (((uint32)(uint16)matrix->m[2][0] | ((uint32)(uint16)matrix->m[2][1] << 16)) == 0 && matrix->m[2][2] == 0x1000)
    {
        *output_z = z;
        return 0x1000;
    }
    result = (uint32)matrix->m[2][0] * x;
    result += (uint32)matrix->m[2][1] * y;
    result += (uint32)matrix->m[2][2] * z;
    result = (uint32)((sint32)result >> 12);
    *output_z = result;
    return result;
}

void geometry_project_vertices(const GEOMETRY_VERTEX *vertices, uint32 *scr, uint16 *depths, uint32 count)
{
    sint32 remaining;
    FUNCTION_MARKER(0x80036AF8, "SLUS_004.02");
    if ((sint32)count < -2147483645)
    {
        xport_mips_overflow_exception(0x80036AF8);
        return;
    }
    remaining = (count - 3);
    xport_gte_write_data(0, vertices[0].words[0]);
    if (remaining >= 0)
    {
        xport_gte_write_data(1, vertices[0].words[1]);
        xport_gte_write_data(2, vertices[1].words[0]);
        xport_gte_write_data(3, vertices[1].words[1]);
        xport_gte_write_data(4, vertices[2].words[0]);
        xport_gte_write_data(5, vertices[2].words[1]);
        vertices += 3;
        xport_gte_execute(0x4A280030);
        remaining -= 3;
        for (;;)
        {
            uint32 first_depth;
            uint32 second_depth;
            uint32 third_depth;
            scr += 3;
            depths += 3;
            scr[-3] = xport_gte_read_data(12);
            if (remaining < 0)
                break;
            {
                uint32 first_xy = vertices[0].words[0];
                uint32 first_z = vertices[0].words[1];
                uint32 second_xy = vertices[1].words[0];
                uint32 second_z = vertices[1].words[1];
                uint32 third_xy = vertices[2].words[0];
                uint32 third_z = vertices[2].words[1];
                scr[-3] = xport_gte_read_data(12);
                scr[-2] = xport_gte_read_data(13);
                scr[-1] = xport_gte_read_data(14);
                xport_gte_write_data(0, first_xy);
                xport_gte_write_data(1, first_z);
                xport_gte_write_data(2, second_xy);
                xport_gte_write_data(3, second_z);
                xport_gte_write_data(4, third_xy);
                xport_gte_write_data(5, third_z);
            }
            first_depth = xport_gte_read_data(17);
            second_depth = xport_gte_read_data(18);
            third_depth = xport_gte_read_data(19);
            xport_gte_execute(0x4A280030);
            depths[-3] = (uint32)((sint32)first_depth >> 5);
            depths[-2] = (uint32)((sint32)second_depth >> 5);
            depths[-1] = (uint32)((sint32)third_depth >> 5);
            vertices += 3;
            remaining -= 3;
        }
        scr[-2] = xport_gte_read_data(13);
        scr[-1] = xport_gte_read_data(14);
        {
            uint32 first_depth = xport_gte_read_data(17);
            uint32 second_depth = xport_gte_read_data(18);
            uint32 third_depth = xport_gte_read_data(19);
            depths[-3] = (uint32)((sint32)first_depth >> 5);
            depths[-2] = (uint32)((sint32)second_depth >> 5);
            depths[-1] = (uint32)((sint32)third_depth >> 5);
        }
    }
    remaining += 2;
    if (remaining < 0)
        return;
    xport_gte_write_data(0, vertices[0].words[0]);
    xport_gte_write_data(1, vertices[0].words[1]);
    if (remaining)
    {
        uint32 first_depth;
        uint32 second_depth;
        xport_gte_write_data(2, vertices[1].words[0]);
        xport_gte_write_data(3, vertices[1].words[1]);
        xport_gte_execute(0x4A280030);
        scr[0] = xport_gte_read_data(12);
        scr[1] = xport_gte_read_data(13);
        first_depth = xport_gte_read_data(17);
        second_depth = xport_gte_read_data(18);
        depths[0] = (uint32)((sint32)first_depth >> 5);
        depths[1] = (uint32)((sint32)second_depth >> 5);
    }
    else
    {
        xport_gte_execute(0x4A180001);
        scr[0] = xport_gte_read_data(14);
        depths[0] = (uint32)((sint32)xport_gte_read_data(19) >> 5);
    }
}

const void *ui_packet_read(uint32 cursor, uint32 size)
{
    const UI_PACKET_BANK *bank = work_memory.ui_packet_bank;
    if (!bank || (cursor & 3) || cursor > bank->size || size > bank->size - cursor)
        abort();
    return bank->words + cursor / sizeof(*bank->words);
}

void *ui_packet_view(uint32 cursor, uint32 size)
{
    void *packet = (void *)ui_packet_read(cursor, size);

    hd_ui_packet_write(packet, size);
    return packet;
}

uint32 ui_packet_link(uint32 cursor, const void *packet)
{
    const UI_PACKET_BANK *bank = work_memory.ui_packet_bank;
    if (!bank || (cursor & 3) || cursor > bank->size || sizeof(uint32) > bank->size - cursor || packet != bank->words + cursor / sizeof(*bank->words))
        abort();
    return gpu_packet_link((uintptr_t)packet);
}

static uint32 graphics_build_three_word_packet(uint32 *ordering, uint32 packet, uint32 first, uint32 second, uint32 third)
{
    uint32 *words;
    uint32 tag;

    FUNCTION_MARKER(0x8004DA10, "SLUS_004.02");
    words = (uint32 *)ui_packet_view(packet, 4 * sizeof(*words));
    words[1] = first;
    words[2] = second;
    words[3] = third;
    tag = *ordering;
    words[0] = (tag & 0xFFFFFF) | 0x03000000;
    tag = *ordering;
    *ordering = ui_packet_link(packet, words) | (tag & 0xFF000000);
    if ((first >> 29) == 3)
        hd_capture_ui_rectangle(words, 16, first, second, third, 0, 0, 0);
    else
        hd_capture_ui_polygon(words, 16, 2, (uint32[]){first, first}, (uint32[]){second, third}, NULL, 0, 0);
    return packet + 16;
}

static uint32 graphics_build_draw_mode(uint32 *ordering, uint32 packet, uint32 tex_page)
{
    uint32 *words;
    uint32 tag;

    FUNCTION_MARKER(0x8004DAA8, "SLUS_004.02");
    words = (uint32 *)ui_packet_view(packet, 3 * sizeof(*words));
    SetDrawMode((DR_MODE *)words, 0, 1, tex_page, NULL);
    tag = *ordering;
    words[0] = (tag & 0xFFFFFF) | 0x02000000;
    tag = *ordering;
    *ordering = ui_packet_link(packet, words) | (tag & 0xFF000000);
    return packet + 12;
}

static uint32 graphics_build_draw_area(uint32 *ordering, uint32 packet, const PSX_RECT *rect)
{
    uint32 *words;
    uint32 tag;

    FUNCTION_MARKER(0x8004DB28, "SLUS_004.02");
    words = (uint32 *)ui_packet_view(packet, 3 * sizeof(*words));
    SetDrawArea((DR_AREA *)words, rect);
    tag = *ordering;
    words[0] = (tag & 0xFFFFFF) | 0x02000000;
    tag = *ordering;
    *ordering = ui_packet_link(packet, words) | (tag & 0xFF000000);
    return packet + 12;
}

static uint32 graphics_build_gouraud_quad(uint32 *ordering, uint32 packet, uint32 color0, uint32 color1, uint32 color2, uint32 color3, uint32 xy0, uint32 xy1, uint32 xy2, uint32 xy3)
{
    uint32 *words;
    uint32 tag;

    FUNCTION_MARKER(0x8004D8B0, "SLUS_004.02");
    words = (uint32 *)ui_packet_view(packet, 9 * sizeof(*words));
    words[1] = color0;
    words[3] = color1;
    words[5] = color2;
    words[7] = color3;
    words[2] = xy0;
    words[4] = xy1;
    words[6] = xy2;
    words[8] = xy3;
    tag = *ordering;
    words[0] = (tag & 0xFFFFFF) | 0x08000000;
    tag = *ordering;
    *ordering = ui_packet_link(packet, words) | (tag & 0xFF000000);
    hd_capture_ui_polygon(words, 36, 4, (uint32[]){color0, color1, color2, color3}, (uint32[]){xy0, xy1, xy2, xy3}, NULL, 0, 0);
    return packet + 36;
}

uint32 graphics_scale_rgb(uint32 color, uint32 scale)
{
    uint32 r;
    uint32 g;
    uint32 b;

    FUNCTION_MARKER(0x8004DF6C, "SLUS_004.02");
    r = ((color & 0xFF) * scale) >> 8;
    if (r >= 256)
        r = 255;
    g = (((color >> 8) & 0xFF) * scale) >> 8;
    if (g >= 256)
        g = 255;
    b = (((color >> 16) & 0xFF) * scale) >> 8;
    if (b >= 256)
        b = 255;
    return r | (g << 8) | (b << 16);
}

uint32 graphics_triangle_wave(uint32 phase)
{
    FUNCTION_MARKER(0x8004DFE0, "SLUS_004.02");
    phase &= 511;
    if (phase >= 256)
        return 511 - phase;
    return phase;
}

static uint32 graphics_build_four_word_packet(uint32 *ordering, uint32 packet, uint32 first, uint32 second, uint32 fourth, uint32 third)
{
    uint32 *words;
    FUNCTION_MARKER(0x8004D9BC, "SLUS_004.02");
    words = (uint32 *)ui_packet_view(packet, 5 * sizeof(*words));
    words[1] = first;
    words[2] = second;
    words[4] = fourth;
    words[3] = third;
    words[0] = (*ordering & 0xFFFFFF) | 0x04000000;
    *ordering = ui_packet_link(packet, words) | (*ordering & 0xFF000000);
    if ((first >> 29) == 3)
        hd_capture_ui_rectangle(words, 20, first, second, fourth, third, 0, 1);
    else if ((first >> 28) == 5)
        hd_capture_ui_polygon(words, 20, 2, (uint32[]){first, third}, (uint32[]){second, fourth}, NULL, 0, 0);
    else
        hd_capture_ui_polygon(words, 20, 3, (uint32[]){first, first, first}, (uint32[]){second, third, fourth}, NULL, 0, 0);
    return packet + 20;
}

uint32 tim_decompress(const uint8 *native_data, uint32 native_size, uint8 *native_output)
{
    uint32 src = 0;
    uint32 produced = 0;
    uint32 control;
    FUNCTION_MARKER(0x80031BFC, "SLUS_004.02");
    if (!native_data || !native_output)
    {
        XASSERT(0 && "Cannot decode texture stream from DATA/TEKKEN3");
        return 0;
    }
    for (;;)
    {
        if (src >= native_size)
            abort();
        control = native_data[src++];
        if (!control)
            break;
        while (control >= 2)
        {
            if (control & 1)
            {
                uint32 byte;
                if (src >= native_size)
                    abort();
                byte = native_data[src++];
                if (produced == TIM_DECOMPRESSED_LIMIT)
                    abort();
                native_output[produced++] = byte;
            }
            else
            {
                uint32 pair;
                uint32 distance;
                uint32 len;
                uint32 copy;
                uint32 idx;
                if (native_size - src < 2)
                    abort();
                pair = ((uint32)native_data[src] << 8) | native_data[src + 1];
                src += 2;
                distance = pair & 0x7FF;
                if (!distance)
                    distance = 2048;
                len = (pair >> 11) & 31;
                if (!len)
                    len = 32;
                if (distance > produced || len > TIM_DECOMPRESSED_LIMIT - produced)
                    abort();
                copy = produced - distance;
                for (idx = 0; idx < len; ++idx)
                    native_output[produced++] = native_output[copy++];
            }
            control >>= 1;
        }
    }
    return produced;
}

uint32 tim_load_compressed(const uint8 *native_data, uint32 native_size, uint8 *scratch, uint32 *initialized_bytes)
{
    FUNCTION_MARKER(0x8004C6FC, "SLUS_004.02");
    GpuTimImage decoded;
    uint32 size = tim_decompress(native_data, native_size, scratch);

    if (size > *initialized_bytes)
        *initialized_bytes = size;
    if (*initialized_bytes < 8 || tim_directory_word(scratch) != 16 || !gpu_read_tim_body(scratch + 4, *initialized_bytes - 4, &decoded))
        abort();
    if (decoded.pixels.x || decoded.pixels.y)
    {
        if (decoded.pixels.w > 0 && decoded.pixels.h > 0 && (uint32)decoded.pixels.w * (uint32)decoded.pixels.h * 2 > *initialized_bytes - (uint32)(decoded.pixel_data - scratch))
            abort();
        hd_texture_image(&decoded.pixels, decoded.mode);
        LoadImagePSX(&decoded.pixels, (uint32 *)decoded.pixel_data);
    }
    if (decoded.clut_data && (decoded.clut.x || decoded.clut.y))
    {
        if (decoded.clut.w > 0 && decoded.clut.h > 0 && (uint32)decoded.clut.w * (uint32)decoded.clut.h * 2 > *initialized_bytes - (uint32)(decoded.clut_data - scratch))
            abort();
        LoadImagePSX(&decoded.clut, (uint32 *)decoded.clut_data);
    }
    return DrawSync(0);
}

uint32 tim_load_compressed_at(uint32 clut_x, uint32 clut_y, uint32 image_x, uint32 image_y, const uint8 *native_data, uint32 native_size)
{
    uint8 *output;
    FUNCTION_MARKER(0x8004C7E4, "SLUS_004.02");
    if (!native_data)
    {
        XASSERT(0 && "Cannot read texture stream from DATA/TEKKEN3");
        return 0;
    }
    output = malloc(TIM_DECOMPRESSED_LIMIT);
    if (!output)
    {
        XASSERT(0 && "Cannot allocate texture stream buffer");
        return 0;
    }
    GpuTimImage decoded;
    uint32 size = tim_decompress(native_data, native_size, output);
    uint32 result;
    if (size < 8 || tim_directory_word(output) != 16)
        abort();
    tim_decode_archive_image(output, size, &decoded, 1);
    decoded.pixels.x = ((uint16)image_x);
    decoded.pixels.y = ((uint16)image_y);
    decoded.clut.x = ((uint16)clut_x);
    decoded.clut.y = ((uint16)clut_y);
    if (decoded.pixels.x || decoded.pixels.y)
    {
        hd_texture_image(&decoded.pixels, decoded.mode);
        LoadImagePSX(&decoded.pixels, (uint32 *)decoded.pixel_data);
    }
    if (decoded.clut.x || decoded.clut.y)
        LoadImagePSX(&decoded.clut, (uint32 *)decoded.clut_data);
    result = DrawSync(0);
    free(output);
    return result;
}

uint32 tim_load_archive_entry(const uint8 *compressed, uint32 bytes)
{
    uint8 *scratch;
    uint32 initialized_bytes = 0;
    FUNCTION_MARKER(0x8004C91C, "SLUS_004.02");
    frame_clock_adjust_draw_hold(1);
    if (!compressed)
    {
        XASSERT(0 && "Cannot read score textures from DATA/TEKKEN3");
        return frame_clock_adjust_draw_hold(0);
    }
    scratch = malloc(TIM_DECOMPRESSED_LIMIT);
    if (!scratch)
    {
        XASSERT(0 && "Cannot allocate score texture buffer");
        return frame_clock_adjust_draw_hold(0);
    }
    tim_load_compressed(compressed, bytes, scratch, &initialized_bytes);
    free(scratch);
    return frame_clock_adjust_draw_hold(0);
}

uint32 tim_load_archive(const uint8 *native_data, uint32 native_size, uint8 *scratch)
{
    sint32 count;
    uint32 idx;
    uint32 directory_size = 0;
    uint32 initialized_bytes = 0;
    uint8 *output = scratch;
    FUNCTION_MARKER(0x8004CA40, "SLUS_004.02");
    frame_clock_adjust_draw_hold(1);
    if (!native_data)
    {
        XASSERT(0 && "Cannot read texture archive from DATA/TEKKEN3");
        return frame_clock_adjust_draw_hold(0);
    }
    if (native_size < 4)
        abort();
    count = tim_directory_word(native_data);
    if (count > 0)
    {
        if ((uint32)count > (native_size - 4) / 8)
            abort();
        directory_size = 4 + (uint32)count * 8;
        if (!output)
            output = malloc(TIM_DECOMPRESSED_LIMIT);
        if (!output)
        {
            XASSERT(0 && "Cannot allocate texture archive buffer");
            return frame_clock_adjust_draw_hold(0);
        }
    }
    for (idx = 0; (sint32)idx < count; ++idx)
    {
        const uint8 *rec = native_data + 4 + idx * 8;
        uint32 offset = tim_directory_word(rec);
        uint32 len = tim_directory_word(rec + 4);
        if (offset < directory_size || offset > native_size || len > native_size - offset)
            abort();
        tim_load_compressed(native_data + offset, len, output, &initialized_bytes);
    }
    if (!scratch)
        free(output);
    return frame_clock_adjust_draw_hold(0);
}

static uint32 graphics_build_textured_quad(uint32 *ordering, uint32 packet, uint32 first, uint32 second, uint32 fourth, uint32 sixth, uint32 eighth, uint32 third, uint32 fifth, uint32 split)
{
    FUNCTION_MARKER(0x8004D830, "SLUS_004.02");
    POLY_FT4 *poly = ui_packet_view(packet, sizeof(*poly));
    poly->rgbc.rgbc = first;
    poly->p[0].xy.xy = second;
    poly->p[1].xy.xy = fourth;
    poly->p[2].xy.xy = sixth;
    poly->p[3].xy.xy = eighth;
    poly->p[0].uv_attr = third;
    poly->p[1].uv_attr = fifth;
    poly->p[2].uv_attr = split & 0xFFFF;
    poly->p[3].uv_attr = split >> 16;
    poly->tag = (*ordering & 0xFFFFFF) | 0x09000000;
    *ordering = ui_packet_link(packet, poly) | (*ordering & 0xFF000000);
    hd_capture_ui_polygon(poly, sizeof(*poly), 4, (uint32[]){first, first, first, first}, (uint32[]){second, fourth, sixth, eighth}, (uint32[]){third, fifth, split & 0xffff, split >> 16}, (uint16)(fifth >> 16), (uint16)(third >> 16));
    return packet + sizeof(*poly);
}

uint32 graphics_reset_boot_framebuffer(void)
{
    PSX_RECT rect;
    FUNCTION_MARKER(0x800B0788, "SLUS_004.02");
    SetGraphDebug(0);
    SetDispMask(0);
    ResetGraph(0);
    rect.w = 384;
    rect.x = 0;
    rect.y = 0;
    rect.h = 480;
    return ClearImage(&rect, 0, 0, 0);
}

uint32 graphics_append_gouraud_textured_quad(uint32 *ordering, uint32 packet, uint32 color0, uint32 color1, uint32 color2, uint32 color3, uint32 xy0, uint32 xy1, uint32 xy2, uint32 xy3, uint32 uv0, uint32 uv1, uint32 uv23)
{
    POLY_GT4 *poly;
    uint32 *head;
    uint32 tag;

    FUNCTION_MARKER(0x8004D924, "SLUS_004.02");
    poly = ui_packet_view(packet, sizeof(*poly));
    head = ordering;
    poly->p[0].rgbc.rgbc = color0;
    poly->p[1].rgbc.rgbc = color1;
    poly->p[2].rgbc.rgbc = color2;
    poly->p[3].rgbc.rgbc = color3;
    poly->p[0].xy.xy = xy0;
    poly->p[1].xy.xy = xy1;
    poly->p[2].xy.xy = xy2;
    poly->p[3].xy.xy = xy3;
    poly->p[0].uv_attr = uv0;
    poly->p[1].uv_attr = uv1;
    poly->p[2].uv_attr = uv23 & 0xFFFF;
    poly->p[3].uv_attr = uv23 >> 16;
    tag = *head;
    poly->tag = (tag & 0xFFFFFF) | 0x0C000000;
    tag = *head;
    *head = ui_packet_link(packet, poly) | (tag & 0xFF000000);
    hd_capture_ui_polygon(poly, sizeof(*poly), 4, (uint32[]){color0, color1, color2, color3}, (uint32[]){xy0, xy1, xy2, xy3}, (uint32[]){uv0, uv1, uv23 & 0xffff, uv23 >> 16}, (uint16)(uv1 >> 16), (uint16)(uv0 >> 16));
    return packet + sizeof(*poly);
}

uint32 graphics_append_flat_quad(uint32 *ordering, uint32 packet, uint32 color, uint32 xy0, uint32 xy1, uint32 xy2, uint32 xy3)
{
    uint32 *words;
    uint32 *head;
    uint32 tag;

    FUNCTION_MARKER(0x8004D7D4, "SLUS_004.02");
    words = ui_packet_view(packet, 6 * sizeof(*words));
    head = ordering;
    words[1] = color;
    words[2] = xy0;
    words[3] = xy1;
    words[4] = xy2;
    words[5] = xy3;
    tag = *head;
    words[0] = (tag & 0xFFFFFF) | 0x05000000;
    tag = *head;
    *head = ui_packet_link(packet, words) | (tag & 0xFF000000);
    hd_capture_ui_polygon(words, 24, 4, (uint32[]){color, color, color, color}, (uint32[]){xy0, xy1, xy2, xy3}, NULL, 0, 0);
    return packet + 24;
}

uint32 graphics_append_flat_triangle(uint32 *ordering, uint32 packet, uint32 color, uint32 xy0, uint32 xy1, uint32 xy2)
{
    FUNCTION_MARKER(0x8004D71C, "SLUS_004.02");
    return graphics_append_native_four_word_packet(ordering, packet, color, xy0, xy2, xy1);
}

static uint32 graphics_build_flat_line(uint32 *ordering, uint32 packet, uint32 first, uint32 second, uint32 third)
{
    FUNCTION_MARKER(0x8004DA5C, "SLUS_004.02");
    return graphics_append_native_three_word_packet(ordering, packet, first, second, third);
}

void graphics_clear_game_ordering(WORK_ORDERING_TABLE *ordering)
{
    ACTOR_RESOURCE_INPUT tags = ordering->tags;

    ClearOTagR((uint32 *)tags.data, WORK_ORDERING_TAG_COUNT);
}

uint32 *graphics_game_ordering_tail(const WORK_ORDERING_TABLE *ordering)
{
    return graphics_game_ordering_entry(ordering, WORK_ORDERING_TAG_COUNT - 1);
}

uint32 graphics_append_native_draw_mode(uint32 *ordering, uint32 packet, uint32 tex_page)
{
    return graphics_build_draw_mode(ordering, packet, tex_page);
}

uint32 graphics_append_native_four_word_packet(uint32 *ordering, uint32 packet, uint32 first, uint32 second, uint32 fourth, uint32 third)
{
    return graphics_build_four_word_packet(ordering, packet, first, second, fourth, third);
}

uint32 graphics_append_native_gouraud_quad(uint32 *ordering, uint32 packet, uint32 color0, uint32 color1, uint32 color2, uint32 color3, uint32 xy0, uint32 xy1, uint32 xy2, uint32 xy3)
{
    return graphics_build_gouraud_quad(ordering, packet, color0, color1, color2, color3, xy0, xy1, xy2, xy3);
}

uint32 *graphics_ui_ordering_entry(uint32 byte_offset)
{
    ACTOR_RESOURCE_INPUT tags = work_memory.ui_ordering;
    size_t bytes = 9 * sizeof(uint32) - byte_offset;

    XASSERT(tags.data != NULL && byte_offset <= tags.size && bytes <= tags.size - byte_offset);
    return (uint32 *)(tags.data + byte_offset);
}

uint32 graphics_append_native_textured_quad(uint32 *ordering, uint32 packet, uint32 first, uint32 second, uint32 fourth, uint32 sixth, uint32 eighth, uint32 third, uint32 fifth, uint32 split)
{
    return graphics_build_textured_quad(ordering, packet, first, second, fourth, sixth, eighth, third, fifth, split);
}

uint32 graphics_append_native_three_word_packet(uint32 *ordering, uint32 packet, uint32 first, uint32 second, uint32 third)
{
    return graphics_build_three_word_packet(ordering, packet, first, second, third);
}

uint32 graphics_append_native_draw_area(uint32 *ordering, uint32 packet, const PSX_RECT *rect)
{
    return graphics_build_draw_area(ordering, packet, rect);
}

uint32 *graphics_game_ordering_entry(const WORK_ORDERING_TABLE *ordering, uint32 entry)
{
    return graphics_ordering_tag(ordering->tags, entry * 4);
}

uint32 graphics_append_native_flat_line(uint32 *ordering, uint32 packet, uint32 first, uint32 second, uint32 third)
{
    return graphics_build_flat_line(ordering, packet, first, second, third);
}

uint32 tim_read_rec_word(ACTOR_RESOURCE_INPUT storage, uint32 origin, TIM_RECORD_WORD field, uint32 clut_size)
{
    uint32 address;
    uint32 offset;
    const uint8 *data;

    switch (field)
    {
        case TIM_RECORD_MAGIC:
            address = origin;
            break;
        case TIM_RECORD_CLUT_SIZE:
            address = origin + 8;
            break;
        case TIM_RECORD_IMAGE_SIZE:
            address = origin + 8 + clut_size;
            break;
        default:
            abort();
    }
    offset = address - storage.address;
    XASSERT(storage.data != NULL && offset <= storage.size && sizeof(uint32) <= storage.size - offset);
    data = storage.data + offset;
    return (uint32)data[0] | ((uint32)data[1] << 8) | ((uint32)data[2] << 16) | ((uint32)data[3] << 24);
}

uint32 *graphics_ordering_tag(ACTOR_RESOURCE_INPUT tags, uint32 byte_offset)
{
    XASSERT(tags.data != NULL && byte_offset <= tags.size && sizeof(uint32) <= tags.size - byte_offset);
    return (uint32 *)(tags.data + byte_offset);
}

void graphics_initialize_ordering_packets(void)
{
    static const uint32 initial_packets[2][5] = {
        {0x04FFFFFFu, 0,           0, 0, 0},
        {0,           0x80000000u, 0, 0, 2},
    };

    memcpy(graphics_ordering_packets, initial_packets, sizeof(graphics_ordering_packets));
    if (!gpu_register_packet_range_at(graphics_ordering_packets, (uint32)sizeof(graphics_ordering_packets), 0x00098C64u))
        abort();
}

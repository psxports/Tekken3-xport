#include <string.h>

#include "game_functions.h"
#include "hd.h"
#include "render_scratch.h"

typedef char STAGE_GRID_VERTEX_LAYOUT[(sizeof(STAGE_GRID_VERTEX) == 4 && offsetof(STAGE_GRID_VERTEX, z) == 0 && offsetof(STAGE_GRID_VERTEX, x) == 2) ? 1 : -1];

typedef struct STAGE_FLOOR_ORIGIN
{
    uint32 x;
    uint32 z;
} STAGE_FLOOR_ORIGIN;

static sint32 stage_floor_visible_x(const uint32 *screen, const uint32 *vertices, sint32 padding)
{
    sint32 left = 0, right = 0;

    for (uint32 i = 0; i < 4; ++i)
    {
        sint32 x = (sint16)screen[vertices[i]];

        if (!padding)
        {
            if ((uint16)x < 368)
                return 1;
        }
        else
        {
            left |= x < 368 + padding;
            right |= x >= -padding;
        }
    }
    return left && right;
}

void stage_intro_floor_packets(const STAGE_GRID_GEOMETRY *geometry, const STAGE_FLOOR_TILE *tiles, const STAGE_UV_QUAD *uv_table, const uint8 *layers, uint32 tile_x, uint32 tile_z, const uint32 *scr, const uint16 *depths, uint32 pitch, uint32 threshold, POLY_FT4 *poly, POLY_FT4 *split, STAGE_INTRO_EMIT emit, void *context)
{
    uint32 row, column, map_x, corners, p0, p1, p2, p3, first, tex, pal, key;
    uint32 split_count = 0, split_packets = 0, quarter, u, v, page, tmp;
    uint32 top_x, top_y, left_x, left_y, bottom_x, bottom_y, right_x, right_y, center_x, center_y;
    uint32 uv0, uv1, uv2, uv3;
    sint32 scr_y, x0, x1, x2, x3, y0, y1, y2, y3;
    const uint32 *grid = geometry->quads;
    const STAGE_UV_QUAD *rotation;
    POLY_FT4 *small_poly;

    for (row = 0; row < 10; ++row)
    {
        map_x = tile_x;
        for (column = 0; column < 10; ++column)
        {
            corners = grid[((uint32)(sint32)(sint16)(column * 4 + row * 40)) / 4];
            p0 = corners & 255;
            p1 = (corners >> 8) & 255;
            p2 = (corners >> 16) & 255;
            p3 = corners >> 24;
            if (!depths[p0] || !depths[p1] || !depths[p2] || !depths[p3])
                goto next_tile;
            scr_y = (sint16)(scr[p0] >> 16);
            if (scr_y < 0 || scr_y >= 480)
            {
                scr_y = (sint16)(scr[p1] >> 16);
                if (scr_y < 0 || scr_y >= 480)
                {
                    scr_y = (sint16)(scr[p2] >> 16);
                    if (scr_y < 0 || scr_y >= 480)
                    {
                        scr_y = (sint16)(scr[p3] >> 16);
                        if (scr_y < 0 || scr_y >= 480)
                            goto next_tile;
                    }
                }
            }
            if ((uint16)scr[p0] >= 368 && (uint16)scr[p1] >= 368 && (uint16)scr[p2] >= 368 && (uint16)scr[p3] >= 368)
                goto next_tile;
            first = scr[p0];
            poly->p[0].xy.xy = first;
            poly->p[1].xy.xy = scr[p1];
            poly->p[2].xy.xy = scr[p2];
            poly->p[3].xy.xy = scr[p3];
            tex = tiles[tile_z * 10 + map_x].attributes;
            pal = tiles[tile_z * 10 + map_x].pal;
            rotation = &uv_table[tex >> 30];
            tex &= 0x3FFFFFFF;
            key = layers[tile_z * 10 + map_x];
            if ((sint32)split_count >= STAGE_INTRO_SPLIT_LIMIT || ((sint32)depths[p0] >= (sint32)threshold && (sint32)depths[p1] >= (sint32)threshold && (sint32)depths[p2] >= (sint32)threshold && (sint32)depths[p3] >= (sint32)threshold && (uint32)pitch - 1024 >= 513))
            {
                uv0 = rotation->vertex[0].uv;
                uv1 = rotation->vertex[1].uv;
                uv2 = rotation->vertex[2].uv;
                uv3 = rotation->vertex[3].uv;
                u = tex & 0xFFFF;
                poly->p[0].uv_attr = pal | (u + uv0);
                poly->p[1].uv_attr = (tex & 0x39FF0000) | (u + uv1);
                poly->p[2].uv_attr = u + uv2;
                poly->p[3].uv_attr = u + uv3;
                setlen(poly, 9);
                emit(context, key, poly);
            }
            else
            {
                small_poly = &split[split_packets];
                u = tex;
                v = (tex >> 8) & 255;
                page = (tex >> 16) & 0x39FF;
                ++split_count;
                x0 = poly->p[0].xy.x;
                x1 = poly->p[1].xy.x;
                y0 = poly->p[0].xy.y;
                y1 = poly->p[1].xy.y;
                top_x = ((x0 + x1) / 2);
                top_y = ((y0 + y1) / 2);
                x2 = poly->p[2].xy.x;
                y2 = poly->p[2].xy.y;
                left_x = ((x0 + x2) / 2);
                left_y = ((y0 + y2) / 2);
                x3 = poly->p[3].xy.x;
                y3 = poly->p[3].xy.y;
                bottom_x = ((x2 + x3) / 2);
                bottom_y = ((y2 + y3) / 2);
                right_x = ((x1 + x3) / 2);
                right_y = ((y1 + y3) / 2);
                center_x = (((sint16)left_x + (sint16)right_x) / 2);
                center_y = (((sint16)top_y + (sint16)bottom_y) / 2);
                for (quarter = 0; quarter < 4; ++quarter)
                {
                    switch (quarter)
                    {
                        case 0:
                            tmp = (uint16)poly->p[0].xy.x;
                            small_poly->p[0].xy.x = (sint16)tmp;
                            tmp = (uint16)poly->p[0].xy.y;
                            small_poly->p[1].xy.x = (sint16)top_x;
                            small_poly->p[1].xy.y = (sint16)top_y;
                            small_poly->p[2].xy.y = (sint16)left_y;
                            small_poly->p[3].xy.x = (sint16)center_x;
                            small_poly->p[3].xy.y = (sint16)center_y;
                            small_poly->p[0].uv.u = (uint8)u;
                            small_poly->p[0].uv.v = (uint8)v;
                            small_poly->p[1].uv.u = (uint8)(u + 31);
                            small_poly->p[1].uv.v = (uint8)v;
                            small_poly->p[2].uv.u = (uint8)u;
                            small_poly->p[2].uv.v = (uint8)(v + 31);
                            small_poly->p[3].uv.u = (uint8)(u + 31);
                            small_poly->p[3].uv.v = (uint8)(v + 31);
                            small_poly->p[0].xy.y = (sint16)tmp;
                            small_poly->p[2].xy.x = (sint16)left_x;
                            break;
                        case 1:
                            small_poly->p[0].xy.x = (sint16)top_x;
                            small_poly->p[0].xy.y = (sint16)top_y;
                            tmp = (uint16)poly->p[1].xy.x;
                            small_poly->p[1].xy.x = (sint16)tmp;
                            tmp = (uint16)poly->p[1].xy.y;
                            small_poly->p[2].xy.x = (sint16)center_x;
                            small_poly->p[2].xy.y = (sint16)center_y;
                            small_poly->p[3].xy.x = (sint16)right_x;
                            small_poly->p[3].xy.y = (sint16)right_y;
                            small_poly->p[0].uv.u = (uint8)(u + 32);
                            small_poly->p[0].uv.v = (uint8)v;
                            small_poly->p[1].uv.u = (uint8)(u + 63);
                            small_poly->p[1].uv.v = (uint8)v;
                            small_poly->p[2].uv.u = (uint8)(u + 32);
                            small_poly->p[2].uv.v = (uint8)(v + 31);
                            small_poly->p[3].uv.u = (uint8)(u + 63);
                            small_poly->p[3].uv.v = (uint8)(v + 31);
                            small_poly->p[1].xy.y = (sint16)tmp;
                            break;
                        case 2:
                            small_poly->p[0].xy.y = (sint16)left_y;
                            small_poly->p[1].xy.x = (sint16)center_x;
                            small_poly->p[1].xy.y = (sint16)center_y;
                            small_poly->p[0].xy.x = (sint16)left_x;
                            tmp = (uint16)poly->p[2].xy.x;
                            small_poly->p[2].xy.x = (sint16)tmp;
                            tmp = (uint16)poly->p[2].xy.y;
                            small_poly->p[3].xy.y = (sint16)bottom_y;
                            small_poly->p[0].uv.u = (uint8)u;
                            small_poly->p[0].uv.v = (uint8)(v + 32);
                            small_poly->p[1].uv.u = (uint8)(u + 31);
                            small_poly->p[1].uv.v = (uint8)(v + 32);
                            small_poly->p[2].uv.u = (uint8)u;
                            small_poly->p[2].uv.v = (uint8)(v + 63);
                            small_poly->p[3].uv.u = (uint8)(u + 31);
                            small_poly->p[3].uv.v = (uint8)(v + 63);
                            small_poly->p[3].xy.x = (sint16)bottom_x;
                            small_poly->p[2].xy.y = (sint16)tmp;
                            break;
                        case 3:
                            small_poly->p[0].xy.x = (sint16)center_x;
                            small_poly->p[0].xy.y = (sint16)center_y;
                            small_poly->p[1].xy.x = (sint16)right_x;
                            small_poly->p[1].xy.y = (sint16)right_y;
                            small_poly->p[2].xy.y = (sint16)bottom_y;
                            small_poly->p[2].xy.x = (sint16)bottom_x;
                            tmp = (uint16)poly->p[3].xy.x;
                            small_poly->p[3].xy.x = (sint16)tmp;
                            tmp = (uint16)poly->p[3].xy.y;
                            small_poly->p[0].uv.u = (uint8)(u + 32);
                            small_poly->p[0].uv.v = (uint8)(v + 32);
                            small_poly->p[1].uv.u = (uint8)(u + 63);
                            small_poly->p[1].uv.v = (uint8)(v + 32);
                            small_poly->p[2].uv.u = (uint8)(u + 32);
                            small_poly->p[2].uv.v = (uint8)(v + 63);
                            small_poly->p[3].uv.u = (uint8)(u + 63);
                            small_poly->p[3].uv.v = (uint8)(v + 63);
                            small_poly->p[3].xy.y = (sint16)tmp;
                            break;
                    }
                    small_poly->p[1].attr = (uint16)page;
                    small_poly->p[0].attr = (uint16)(pal >> 16);
                    setlen(small_poly, 9);
                    emit(context, key, small_poly);
                    ++small_poly;
                }
                split_packets += 4;
            }
        next_tile:
            ++poly;
            if (++map_x >= 10)
                map_x = 0;
        }
        if ((sint32)--tile_z < 0)
            tile_z = 9;
    }
}

void stage_scene_project_vertices(const uint8 *carry, uint32 *scr, uint16 *depths)
{
    const STAGE_GRID_GEOMETRY *grid = &stage_scene.grid;
    const STAGE_GRID_VERTEX *vertices = grid->vertices;
    STAGE_GRID_VERTEX prefetch[3];
    uint32 count = grid->vertex_count;
    uint32 first;
    uint32 second;
    uint32 third;
    FUNCTION_MARKER(0x8004A364, "SLUS_004.02");
    if ((sint32)count <= 0)
        return;
    first = vertices[0].packed;
    second = vertices[1].packed;
    third = vertices[2].packed;
    xport_gte_write_data(1, first);
    xport_gte_write_data(3, second);
    xport_gte_write_data(5, third);
    first >>= 16;
    second >>= 16;
    third >>= 16;
    do
    {
        uint32 first_depth;
        uint32 second_depth;
        uint32 third_depth;
        xport_gte_write_data(0, first);
        xport_gte_write_data(2, second);
        xport_gte_write_data(4, third);
        vertices += 3;
        xport_gte_execute(0x4A280030);
        if ((sint32)count <= 3)
        {
            uint32 copied = grid->decoded_vertex_words - (uint32)(vertices - grid->vertices);
            size_t carry_bytes = (3 - copied) * sizeof(*vertices);
            if (copied != 0)
                prefetch[0] = vertices[0];
            // the final GTE prefetch extends beyond the decoded model
            memcpy(prefetch + copied, carry + grid->carry_offset, carry_bytes);
            vertices = prefetch;
        }
        first = vertices[0].packed;
        second = vertices[1].packed;
        third = vertices[2].packed;
        xport_gte_write_data(1, first);
        xport_gte_write_data(3, second);
        xport_gte_write_data(5, third);
        first >>= 16;
        second >>= 16;
        third >>= 16;
        scr[0] = xport_gte_read_data(12);
        scr[1] = xport_gte_read_data(13);
        scr[2] = xport_gte_read_data(14);
        first_depth = xport_gte_read_data(17);
        second_depth = xport_gte_read_data(18);
        third_depth = xport_gte_read_data(19);
        depths[0] = first_depth;
        depths[1] = second_depth;
        depths[2] = third_depth;
        count -= 3;
        scr += 3;
        depths += 3;
    } while ((sint32)count > 0);
}

static uint32 stage_signed_divide(uint32 numerator, uint32 denominator)
{
    if (!denominator)
        return (sint32)numerator < 0 ? 1 : 0xFFFFFFFF;
    return ((sint64)(sint32)numerator / (sint32)denominator);
}

static uint32 stage_signed_remainder(uint32 numerator, uint32 denominator)
{
    if (!denominator)
        return numerator;
    return ((sint64)(sint32)numerator % (sint32)denominator);
}

static const uint8 floor_attenuation[1024] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06,
    0x06, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0B, 0x0B, 0x0B, 0x0B, 0x0B, 0x0B, 0x0B, 0x0B, 0x0B, 0x0B, 0x0B, 0x0B, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0D, 0x0D, 0x0D, 0x0D, 0x0D, 0x0D, 0x0D, 0x0D, 0x0D, 0x0D, 0x0D, 0x0D, 0x0E, 0x0E, 0x0E, 0x0E, 0x0E, 0x0E, 0x0E, 0x0E, 0x0E, 0x0E, 0x0E, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x13, 0x13, 0x13, 0x13, 0x13, 0x13,
    0x13, 0x13, 0x13, 0x13, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x15, 0x15, 0x15, 0x15, 0x15, 0x15, 0x15, 0x15, 0x15, 0x15, 0x16, 0x16, 0x16, 0x16, 0x16, 0x16, 0x16, 0x16, 0x16, 0x16, 0x17, 0x17, 0x17, 0x17, 0x17, 0x17, 0x17, 0x17, 0x17, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x19, 0x19, 0x19, 0x19, 0x19, 0x19, 0x19, 0x19, 0x19, 0x1A, 0x1A, 0x1A, 0x1A, 0x1A, 0x1A, 0x1A, 0x1A, 0x1A, 0x1B, 0x1B, 0x1B, 0x1B, 0x1B, 0x1B, 0x1B, 0x1B, 0x1B, 0x1C, 0x1C, 0x1C, 0x1C, 0x1C, 0x1C, 0x1C, 0x1C, 0x1C, 0x1D, 0x1D, 0x1D, 0x1D, 0x1D, 0x1D, 0x1D, 0x1D, 0x1D, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x23, 0x23, 0x23, 0x23, 0x23, 0x23, 0x23, 0x23, 0x24,
    0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x25, 0x25, 0x25, 0x25, 0x25, 0x25, 0x25, 0x25, 0x26, 0x26, 0x26, 0x26, 0x26, 0x26, 0x26, 0x26, 0x27, 0x27, 0x27, 0x27, 0x27, 0x27, 0x27, 0x27, 0x28, 0x28, 0x28, 0x28, 0x28, 0x28, 0x28, 0x28, 0x29, 0x29, 0x29, 0x29, 0x29, 0x29, 0x29, 0x29, 0x2A, 0x2A, 0x2A, 0x2A, 0x2A, 0x2A, 0x2A, 0x2B, 0x2B, 0x2B, 0x2B, 0x2B, 0x2B, 0x2B, 0x2B, 0x2C, 0x2C, 0x2C, 0x2C, 0x2C, 0x2C, 0x2C, 0x2C, 0x2D, 0x2D, 0x2D, 0x2D, 0x2D, 0x2D, 0x2D, 0x2E, 0x2E, 0x2E, 0x2E, 0x2E, 0x2E, 0x2E, 0x2E, 0x2F, 0x2F, 0x2F, 0x2F, 0x2F, 0x2F, 0x2F, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x31, 0x31, 0x31, 0x31, 0x31, 0x31, 0x31, 0x31, 0x32, 0x32, 0x32, 0x32, 0x32, 0x32, 0x32, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x34, 0x34, 0x34, 0x34, 0x34, 0x34, 0x34, 0x35, 0x35, 0x35, 0x35, 0x35, 0x35, 0x35, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x37, 0x37, 0x37, 0x37,
    0x37, 0x37, 0x37, 0x38, 0x38, 0x38, 0x38, 0x38, 0x38, 0x38, 0x39, 0x39, 0x39, 0x39, 0x39, 0x39, 0x39, 0x3A, 0x3A, 0x3A, 0x3A, 0x3A, 0x3A, 0x3A, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3C, 0x3C, 0x3C, 0x3C, 0x3C, 0x3C, 0x3C, 0x3D, 0x3D, 0x3D, 0x3D, 0x3D, 0x3D, 0x3D, 0x3E, 0x3E, 0x3E, 0x3E, 0x3E, 0x3E, 0x3E, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x41, 0x41, 0x41, 0x41, 0x41, 0x41, 0x41, 0x42, 0x42, 0x42, 0x42, 0x42, 0x42, 0x42, 0x43, 0x43, 0x43, 0x43, 0x43, 0x43, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x45, 0x45, 0x45, 0x45, 0x45, 0x45, 0x46, 0x46, 0x46, 0x46, 0x46, 0x46, 0x46, 0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x48, 0x48, 0x48, 0x48, 0x48, 0x48, 0x48, 0x49, 0x49, 0x49, 0x49, 0x49, 0x49, 0x4A, 0x4A, 0x4A, 0x4A, 0x4A, 0x4A, 0x4A, 0x4B, 0x4B, 0x4B, 0x4B, 0x4B, 0x4B, 0x4C, 0x4C, 0x4C, 0x4C, 0x4C, 0x4C, 0x4D, 0x4D, 0x4D, 0x4D, 0x4D,
    0x4D, 0x4D, 0x4E, 0x4E, 0x4E, 0x4E, 0x4E, 0x4E, 0x4F, 0x4F, 0x4F, 0x4F, 0x4F, 0x4F, 0x50, 0x50, 0x50, 0x50, 0x50, 0x50, 0x51, 0x51, 0x51, 0x51, 0x51, 0x51, 0x52, 0x52, 0x52, 0x52, 0x52, 0x52, 0x52, 0x53, 0x53, 0x53, 0x53, 0x53, 0x53, 0x54, 0x54, 0x54, 0x54, 0x54, 0x54, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x56, 0x56, 0x56, 0x56, 0x56, 0x56, 0x57, 0x57, 0x57, 0x57, 0x57, 0x57, 0x58, 0x58, 0x58, 0x58, 0x58, 0x58, 0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5B, 0x5B, 0x5B, 0x5B, 0x5B, 0x5B, 0x5C, 0x5C, 0x5C, 0x5C, 0x5C, 0x5C, 0x5D, 0x5D, 0x5D, 0x5D, 0x5D, 0x5D, 0x5E, 0x5E, 0x5E, 0x5E, 0x5E, 0x5E, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x5F, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x61, 0x61, 0x61, 0x61, 0x61, 0x62, 0x62, 0x62, 0x62, 0x62, 0x62, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x64, 0x64, 0x64, 0x64, 0x64, 0x64, 0x65, 0x65, 0x65, 0x65, 0x65, 0x65, 0x66,
    0x66, 0x66, 0x66, 0x66, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x68, 0x68, 0x68, 0x68, 0x68, 0x68, 0x69, 0x69, 0x69, 0x69, 0x69, 0x69, 0x6A, 0x6A, 0x6A, 0x6A, 0x6A, 0x6B, 0x6B, 0x6B, 0x6B, 0x6B, 0x6B, 0x6C, 0x6C, 0x6C, 0x6C, 0x6C, 0x6D, 0x6D, 0x6D, 0x6D, 0x6D, 0x6D, 0x6E, 0x6E, 0x6E, 0x6E, 0x6E, 0x6E, 0x6F, 0x6F, 0x6F, 0x6F, 0x6F, 0x70, 0x70, 0x70, 0x70, 0x70, 0x70, 0x71, 0x71, 0x71, 0x71, 0x71, 0x72, 0x72, 0x72, 0x72, 0x72, 0x72, 0x73, 0x73, 0x73, 0x73, 0x73, 0x74, 0x74, 0x74, 0x74, 0x74, 0x74, 0x75, 0x75, 0x75, 0x75, 0x75, 0x76, 0x76, 0x76, 0x76, 0x76, 0x76, 0x77, 0x77, 0x77, 0x77, 0x77, 0x78, 0x78, 0x78, 0x78, 0x78, 0x78, 0x79, 0x79, 0x79, 0x79, 0x79, 0x7A, 0x7A, 0x7A, 0x7A, 0x7A, 0x7A, 0x7B, 0x7B, 0x7B, 0x7B, 0x7B, 0x7C, 0x7C, 0x7C, 0x7C, 0x7C, 0x7D, 0x7D, 0x7D, 0x7D, 0x7D, 0x7D, 0x7E, 0x7E, 0x7E, 0x7E, 0x7E, 0x7F, 0x7F, 0x7F, 0x7F, 0x7F,
};

static uint32 stage_scene_compute_floor_origin(STAGE_FLOOR_ORIGIN *output)
{
    uint32 pitch, height, idx, mag, product, numerator, horizontal, distance, extent_x, extent_z, radius;
    uint32 yaw, x, z, quadrant, parity, clip, limit_x, limit_z, offset, camera, result;
    sint32 c, s, denominator;
    FUNCTION_MARKER(0x800489D4, "SLUS_004.02");
    pitch = (camera_state.transform.data.pitch);
    height = (camera_state.transform.data.pos.y);
    idx = ((pitch + 239) & 0xFFF) * 2;
    c = rcos(idx >> 1);
    mag = (sint32)height < 0 ? 0 - height : height;
    numerator = mag * (uint32)c;
    denominator = rsin(idx >> 1);
    horizontal = denominator ? (uint32)((sint64)(sint32)numerator / denominator) : ((sint32)numerator < 0 ? 1 : 0xFFFFFFFF);
    distance = stage_scene.spacing;
    product = distance * stage_scene.columns;
    extent_x = (sint32)product / 2;
    product = distance * stage_scene.rows;
    extent_z = (sint32)product / 2;
    radius = geometry_gte_sq_root(horizontal * horizontal + height * height) * 184;
    radius = (sint32)radius / 536;
    yaw = (camera_state.transform.data.yaw);
    idx = ((yaw + 1024) & 0xFFF) * 2;
    c = rcos(idx >> 1);
    s = rsin(idx >> 1);
    product = horizontal * (uint32)c;
    x = (uint32)camera_state.transform.data.pos.x + (sint32)product / 4096;
    product = horizontal * (uint32)s;
    z = (uint32)camera_state.transform.data.pos.z + (sint32)product / 4096;
    quadrant = ((yaw + 1536) & 0xFFF) >> 10;
    parity = (((yaw + 1536) & 0xFFF) >> 9) & 1;
    product = stage_scene.spacing << 12;
    clip = (sint32)product / 300;
    product = ((uint32)-1230 - height) * clip;
    clip = (sint32)product / 4096;
    limit_x = (sint32)extent_x < (sint32)clip ? extent_x : clip;
    limit_z = (sint32)extent_z < (sint32)clip ? extent_z : clip;
    if (quadrant == 0 || quadrant == 2)
    {
        product = radius * (uint32)s;
        offset = (sint32)product / 4096;
        x = parity ? x - offset : x + offset;
        distance = (sint32)stage_scene.spacing / 2;
        if (quadrant == 0)
        {
            x -= distance;
            camera = (camera_state.transform.data.pos.x);
            x += limit_x;
        }
        else
        {
            x += distance;
            camera = (camera_state.transform.data.pos.x);
            x -= limit_x;
        }
        numerator = (uint32)s * (x - camera);
        offset = c ? (uint32)((sint64)(sint32)numerator / c) : ((sint32)numerator < 0 ? 1 : 0xFFFFFFFF);
        result = (camera_state.transform.data.pos.z);
        z = offset + result;
    }
    else
    {
        product = radius * (uint32)c;
        offset = (sint32)product / 4096;
        z = parity ? z + offset : z - offset;
        distance = (sint32)stage_scene.spacing / 2;
        if (quadrant == 1)
        {
            z -= distance;
            camera = (camera_state.transform.data.pos.z);
            z += limit_z;
        }
        else
        {
            z += distance;
            camera = (camera_state.transform.data.pos.z);
            z -= limit_z;
        }
        numerator = (uint32)c * (z - camera);
        offset = s ? (uint32)((sint64)(sint32)numerator / s) : ((sint32)numerator < 0 ? 1 : 0xFFFFFFFF);
        result = (camera_state.transform.data.pos.x);
        x = offset + result;
    }
    output->x = x;
    output->z = z;
    return result;
}

static uint32 stage_scene_draw_grid(const STAGE_FLOOR_ORIGIN *pos)
{
    uint32 spacing, x, z, tile_x, tile_z, count, cell_x, cell_z, ox, oz;
    uint32 divisor, val, first, second, i;
    const WORK_ORDERING_TABLE *ordering;
    const uint8 *carry;
    STAGE_GRID_SCRATCH *scratch;
    STAGE_UV_QUAD *uv_table;
    const STAGE_UV_QUAD *uv;
    STAGE_GRID_SHADE_CACHE *cache;
    uint16 *depths;
    uint32 *scr;
    const uint32 *packed_idxs;
    uint32 distance, sum, dx, dz, row, column, quad, vertex[4], valid, table, desc, tex, layer, flip, field;
    uint32 cached, amplitude_base, scale, product, dimensions, result;
    sint32 scr_y, shade, offset;
    POLY_GT4 *poly;
    uint32 *ot_entry;
    sint32 capture;
    FUNCTION_MARKER(0x80048FF8, "SLUS_004.02");
    spacing = stage_scene.spacing;
    x = pos->x;
    z = pos->z;
    x += (sint32)spacing / 2;
    z += (sint32)spacing / 2;
    tile_x = spacing ? (uint32)((sint64)(sint32)x / (sint32)spacing) : ((sint32)x < 0 ? 1 : 0xFFFFFFFF);
    count = stage_scene.grid.vertex_count;
    scratch = &render_workspace.grid;
    if (count == 44)
    {
        uv_table = scratch->force.uv;
        cache = &scratch->force.lighting.cache;
        depths = scratch->force.lighting.proj.depths;
    }
    else if (count == 121)
    {
        uv_table = scratch->normal.uv;
        cache = &scratch->normal.cache;
        depths = scratch->normal.depths;
    }
    else
    {
        uv_table = scratch->empty.texs.uv;
        cache = &scratch->empty.lighting.cache;
        depths = scratch->empty.proj.depths;
    }
    scr = scratch->scr;
    if ((sint32)x < 0)
        --tile_x;
    ox = tile_x * spacing;
    tile_z = spacing ? (uint32)((sint64)(sint32)z / (sint32)spacing) : ((sint32)z < 0 ? 1 : 0xFFFFFFFF);
    if ((sint32)z < 0)
        --tile_z;
    divisor = stage_scene.columns;
    cell_x = divisor ? (uint32)((sint64)(sint32)tile_x % (sint32)divisor) : tile_x;
    oz = tile_z * spacing;
    if ((sint32)cell_x < 0)
        cell_x += divisor;
    divisor = stage_scene.rows;
    cell_z = divisor ? (uint32)((sint64)(sint32)tile_z % (sint32)divisor) : tile_z;
    if ((sint32)cell_z < 0)
        cell_z += divisor;
    cell_z = divisor - (cell_z + 1);
    for (i = 0; i < 4; ++i)
    {
        first = stage_scene.uv[i].words[0];
        first = stage_scene.uv[i].words[0];
        second = stage_scene.uv[i].words[1];
        second = stage_scene.uv[i].words[1];
        uv_table[i].words[0] = first;
        uv_table[i].words[0] = first;
        uv_table[i].words[1] = second;
        uv_table[i].words[1] = second;
    }
    camera_apply_gte_origin(ox, 0, oz);
    capture = hd_capture_floor(&camera_state.matrix.data, ox, oz);
    sint32 padding = hd_world_padding();
    carry = work_memory.grid_carry;
    if (!hd_skip_software_world())
        stage_scene_project_vertices(carry, scr, depths);
    count = (stage_scene.grid.vertex_count + 3) >> 2;
    for (i = 0; i < count; ++i)
        cache->words[i] = 0xFFFFFFFF;
    ordering = work_memory.ordering_table;
    packed_idxs = stage_scene.grid.quads;
    poly = stage_scene.floor_packets.match[frame_clock.draw_bank];
    if (match_control.session.mode == 8)
    {
        distance = (camera_state.transform.data.pos.z);
        if ((sint32)distance < 0)
            distance = 0 - distance;
    }
    else
    {
        sum = actor_pose_root[0].word[5];
        sum += actor_pose_root[1].word[5];
        dx = (uint32)camera_state.transform.data.pos.x - (uint32)((sint32)sum / 2);
        sum = actor_pose_root[0].word[7];
        sum += actor_pose_root[1].word[7];
        dz = (uint32)camera_state.transform.data.pos.z - (uint32)((sint32)sum / 2);
        distance = SquareRoot0((dx * dx + dz * dz));
    }
    if (capture)
    {
        HD_FLOOR_LIGHTING lighting = {.distance = (sint32)distance, .scale = (sint32)(stage_scene.attenuation_distance ? (sint64)0x4000000 / (sint32)stage_scene.attenuation_distance : -1), .amplitude = stage_scene.floor.shade_amplitude};

        hd_capture_floor_scene(&stage_scene, cell_x, cell_z, frame_clock.draw_bank, &lighting, floor_attenuation);
        if (hd_skip_software_world())
            return 0;
    }
    result = stage_scene.rows;
    if ((sint32)result <= 0)
        return result;
    row = 0;
    do
    {
        dimensions = stage_scene.columns;
        column = 0;
        x = cell_x;
        if ((sint32)dimensions > 0)
        {
            do
            {
                offset = (sint16)((column * 4 + row * 40) & 0xFFFF);
                quad = packed_idxs[(uint32)offset / 4];
                for (i = 0; i < 4; ++i)
                    vertex[i] = (quad >> (i * 8)) & 255;
                valid = 1;
                for (i = 0; i < 4; ++i)
                    if (!depths[vertex[i]])
                    {
                        valid = 0;
                        break;
                    }
                if (valid)
                {
                    valid = 0;
                    for (i = 0; i < 4; ++i)
                    {
                        scr_y = (sint16)(scr[vertex[i]] >> 16);
                        if (scr_y >= 0 && scr_y < 480)
                        {
                            valid = 1;
                            break;
                        }
                    }
                }
                if (valid)
                    valid = stage_floor_visible_x(scr, vertex, padding);
                if (valid && padding && !stage_floor_visible_x(scr, vertex, 0))
                    valid = hd_mark_wide_polygon(poly);
                if (valid)
                {
                    for (i = 0; i < 3; ++i)
                        poly->p[i].xy.xy = scr[vertex[i]];
                    val = scr[vertex[3]];
                    poly->p[3].xy.xy = val;
                    desc = stage_scene.floor.tiles[cell_z][x].attributes;
                    layer = stage_scene.cell_layer[cell_z][x];
                    amplitude_base = stage_scene.floor.shade_amplitude;
                    tex = stage_scene.floor.tiles[cell_z][x].pal;
                    uv = &uv_table[desc >> 30];
                    desc &= 0x3FFFFFFF;
                    if (amplitude_base)
                    {
                        for (i = 0; i < 4; ++i)
                        {
                            cached = cache->values[vertex[i]];
                            if (cached == 255)
                            {
                                val = depths[vertex[i]] - distance;
                                if ((sint32)val < 0)
                                    val = 0;
                                divisor = stage_scene.attenuation_distance;
                                scale = divisor ? (uint32)((sint64)0x4000000 / (sint32)divisor) : 0xFFFFFFFF;
                                product = val * scale;
                                offset = (sint32)product >> 16;
                                if (offset >= 1024)
                                    offset = 1023;
                                val = floor_attenuation[offset];
                                product = val * amplitude_base;
                                shade = ((sint32)product >> 7) + 128;
                                if (shade < 0)
                                    shade = 0;
                                else if (shade >= 255)
                                    shade = 254;
                                cached = shade;
                                cache->values[vertex[i]] = cached;
                            }
                            else
                                cached = cache->values[vertex[i]];
                            poly->p[i].rgbc.b = (uint8)cached;
                            poly->p[i].rgbc.g = (uint8)cached;
                            poly->p[i].rgbc.r = (uint8)cached;
                        }
                    }
                    flip = (desc >> 25) & 3;
                    for (i = 0; i < 4; ++i)
                    {
                        field = (desc & 0xFFFF) + uv->vertex[i ^ flip].uv;
                        if (i == 0)
                            field |= tex;
                        else if (i == 1)
                            field |= desc & 0x39FF0000;
                        poly->p[i].uv_attr = field;
                    }
                    table = 1021 - layer;
                    ot_entry = graphics_game_ordering_entry(ordering, table);
                    setlen(poly, 12);
                    AddPrim(ot_entry, poly);
                }
                dimensions = stage_scene.columns;
                ++x;
                ++poly;
                if ((sint32)x >= (sint32)dimensions)
                    x = 0;
                ++column;
            } while ((sint32)column < (sint32)dimensions);
        }
        --cell_z;
        if ((sint32)cell_z < 0)
            cell_z = stage_scene.rows - 1;
        dimensions = stage_scene.rows;
        ++row;
        result = 0x800A0000;
    } while ((sint32)row < (sint32)dimensions);
    return result;
}

uint32 stage_scene_draw_floor(const ACTOR_IDENTITY *first_actor, const ACTOR_IDENTITY *second_actor)
{
    uint32 pitch, idx, result, first, second, yaw, distance, c_product, s_product;
    STAGE_FLOOR_ORIGIN pos;
    sint32 s, c, signed_pitch;
    FUNCTION_MARKER(0x80048E58, "SLUS_004.02");
    pitch = (camera_state.transform.data.pitch);
    idx = ((pitch + 239) & 0xFFF) * 2;
    s = rsin(idx >> 1);
    result = s > 0;
    stage_scene.floor_visible = result;
    if (!result)
        return 0;
    if ((pitch & 0xFFF) != 0 && (pitch & 0x800) == 0 && camera_state.transform.data.pos.y < -1720)
        stage_scene_compute_floor_origin(&pos);
    else
    {
        first = actor_pose_root[(uint32)(first_actor - actor_identity)].word[5];
        second = actor_pose_root[(uint32)(second_actor - actor_identity)].word[5];
        pos.x = ((sint32)(first + second) / 2);
        first = actor_pose_root[(uint32)(first_actor - actor_identity)].word[7];
        second = actor_pose_root[(uint32)(second_actor - actor_identity)].word[7];
        pitch = (camera_state.transform.data.pitch);
        pos.z = ((sint32)(first + second) / 2);
        signed_pitch = pitch & 0xFFF;
        if (pitch & 0x800)
            signed_pitch -= 4096;
        if (signed_pitch < -37)
        {
            yaw = (camera_state.transform.data.yaw);
            distance = stage_scene.spacing;
            idx = ((yaw + 1024) & 0xFFF) * 2;
            c = rcos(idx >> 1);
            c_product = distance * (uint32)c;
            s = rsin(idx >> 1);
            s_product = distance * (uint32)s;
            pos.x -= (uint32)((sint32)c_product / 4096);
            pos.z -= (uint32)((sint32)s_product / 4096);
        }
    }
    if (match_control.session.mode == 8)
        pos.z = 325;
    return stage_scene_draw_grid(&pos);
}

uint32 stage_scene_draw_lit_floor(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    uint32 count = stage_scene.grid.vertex_count;
    STAGE_GRID_SCRATCH *scratch;
    STAGE_UV_QUAD *uv_table;
    const STAGE_UV_QUAD *uv;
    STAGE_GRID_SHADE_CACHE *cache;
    uint16 *depths;
    uint32 *scr;
    const uint32 *first_pos = &actor_pose_root[(uint32)(actor - actor_identity)].word[5];
    const uint32 *second_pos = &actor_pose_root[(uint32)(opponent - actor_identity)].word[5];
    uint32 has_third = match_control.session.mode == 8;
    const uint32 *third_pos = NULL;
    uint32 x, z, spacing, half, tile_x, tile_z, ox, oz;
    uint32 divisor, cell_x, cell_z;
    const uint8 *carry;
    const STAGE_GRID_VERTEX *point;
    const uint32 *idxs;
    uint32 first, second, idx;
    const WORK_ORDERING_TABLE *ordering;
    uint32 first_x, first_z, second_x, second_z, scale = 0;
    uint32 row, column, packed, vertex[4], visible;
    uint32 layer, tex, attributes, flip, field, tag;
    uint8 *cache_address;
    uint32 dx, dz, denominator, attenuation, sum;
    static const uint8 initial_actor_shade[3] = {0x28, 0xB4, 0x40};
    uint32 shade = initial_actor_shade[(uint32)(actor - actor_identity)];
    sint32 light_type, s, scr_y;
    POLY_GT4 *poly;
    uint32 *ot_entry;
    sint32 capture;
    FUNCTION_MARKER(0x80049848, "SLUS_004.02");
    if (has_third)
    {
        const ACTOR_IDENTITY *third_actor = force_primary_actor();
        third_pos = &actor_pose_root[((uint32)(third_actor - actor_identity))].word[5];
    }
    s = rsin((((uint32)camera_state.transform.data.pitch + 239) & 0xFFF));
    stage_scene.floor_visible = s > 0;
    if (!s)
        return 0;
    scratch = &render_workspace.grid;
    if (count == 44)
    {
        uv_table = scratch->force.uv;
        cache = &scratch->force.lighting.cache;
        depths = scratch->force.lighting.proj.depths;
    }
    else if (count == 121)
    {
        uv_table = scratch->normal.uv;
        cache = &scratch->normal.cache;
        depths = scratch->normal.depths;
    }
    else
    {
        uv_table = scratch->empty.texs.uv;
        cache = &scratch->empty.lighting.cache;
        depths = scratch->empty.proj.depths;
    }
    scr = scratch->scr;
    if (match_control.session.mode == 8)
    {
        spacing = stage_scene.spacing;
        half = ((sint32)spacing / 2);
        z = third_pos[2];
        x = third_pos[0];
        z += half;
    }
    else
    {
        sum = first_pos[0];
        sum += second_pos[0];
        first = first_pos[2];
        second = second_pos[2];
        x = ((sint32)sum / 2);
        z = ((sint32)(first + second) / 2);
    }
    spacing = stage_scene.spacing;
    half = ((sint32)spacing / 2);
    x += half;
    z += half;
    tile_x = stage_signed_divide(x, spacing);
    if ((sint32)x < 0)
        --tile_x;
    ox = tile_x * spacing;
    tile_z = stage_signed_divide(z, spacing);
    if ((sint32)z < 0)
        --tile_z;
    divisor = stage_scene.columns;
    cell_x = stage_signed_remainder(tile_x, divisor);
    oz = tile_z * spacing;
    if ((sint32)cell_x < 0)
        cell_x += divisor;
    divisor = stage_scene.rows;
    cell_z = stage_signed_remainder(tile_z, divisor);
    if ((sint32)cell_z < 0)
        cell_z += divisor;
    cell_z = divisor - (cell_z + 1);
    for (idx = 0; idx < 4; ++idx)
    {
        first = stage_scene.uv[idx].words[0];
        first = stage_scene.uv[idx].words[0];
        second = stage_scene.uv[idx].words[1];
        second = stage_scene.uv[idx].words[1];
        uv_table[idx].words[0] = first;
        uv_table[idx].words[0] = first;
        uv_table[idx].words[1] = second;
        uv_table[idx].words[1] = second;
    }
    camera_apply_gte_origin(ox, 0, oz);
    capture = hd_capture_floor(&camera_state.matrix.data, ox, oz);
    sint32 padding = hd_world_padding();
    carry = work_memory.grid_carry;
    if (!hd_skip_software_world())
        stage_scene_project_vertices(carry, scr, depths);
    count = (stage_scene.grid.vertex_count + 3) >> 2;
    for (idx = 0; idx < count; ++idx)
        cache->words[idx] = 0xFFFFFFFF;
    ordering = work_memory.ordering_table;
    first_x = first_pos[0] - ox;
    first_z = first_pos[2] - oz;
    second_x = second_pos[0] - ox;
    second_z = second_pos[2] - oz;
    idxs = stage_scene.grid.quads;
    poly = stage_scene.floor_packets.match[frame_clock.draw_bank];
    light_type = (sint16)stage_scene.lighting_mode;
    switch (light_type)
    {
        case 1:
            scale = 0x0F200000;
            break;
        case 2:
            scale = 0x2FAF0800;
            break;
        case 3:
            scale = 0x1E848000;
            break;
        case 4:
            scale = 0x18B82000;
            break;
    }
    if (capture)
    {
        HD_FLOOR_LIGHTING lighting = {
            .mode = (sint16)stage_scene.lighting_mode, .scale = (sint32)scale, .limit = (sint32)stage_scene.lighting_limit, .fallback = (sint32)shade, .emitter = {{(sint32)first_pos[0], (sint32)first_pos[2]}, {(sint32)second_pos[0], (sint32)second_pos[2]}, {0, 0}}
        };

        if (has_third)
        {
            lighting.emitter[2][0] = (sint32)third_pos[0];
            lighting.emitter[2][1] = (sint32)third_pos[2];
        }
        else if (lighting.mode == 3)
        {
            lighting.mode = 5;
        }
        if (lighting.mode == 4)
        {
            lighting.emitter[2][0] = camera_state.transform.data.pos.x;
            lighting.emitter[2][1] = -2000;
        }
        hd_capture_floor_scene(&stage_scene, cell_x, cell_z, frame_clock.draw_bank, &lighting, floor_attenuation);
        if (hd_skip_software_world())
            return 0;
    }
    first = stage_scene.rows;
    if ((sint32)first <= 0)
        return first;
    row = 0;
    do
    {
        divisor = stage_scene.columns;
        column = 0;
        x = cell_x;
        if ((sint32)divisor > 0)
        {
            do
            {
                packed = idxs[((uint32)(sint32)(sint16)(column * 4 + row * 40)) / 4];
                for (idx = 0; idx < 4; ++idx)
                    vertex[idx] = (packed >> (idx * 8)) & 255;
                visible = 1;
                for (idx = 0; idx < 4; ++idx)
                {
                    if (!(sint16)depths[vertex[idx]])
                    {
                        visible = 0;
                        break;
                    }
                }
                if (visible)
                {
                    visible = 0;
                    for (idx = 0; idx < 4; ++idx)
                    {
                        scr_y = (sint16)(scr[vertex[idx]] >> 16);
                        if (scr_y >= 0 && scr_y < 480)
                        {
                            visible = 1;
                            break;
                        }
                    }
                }
                if (visible)
                    visible = stage_floor_visible_x(scr, vertex, padding);
                if (visible && padding && !stage_floor_visible_x(scr, vertex, 0))
                    visible = hd_mark_wide_polygon(poly);
                if (visible)
                {
                    for (idx = 0; idx < 4; ++idx)
                        poly->p[idx].xy.xy = scr[vertex[idx]];
                    layer = stage_scene.cell_layer[cell_z][x];
                    tex = stage_scene.floor.tiles[cell_z][x].pal;
                    attributes = stage_scene.floor.tiles[cell_z][x].attributes;
                    uv = &uv_table[attributes >> 30];
                    attributes &= 0x3FFFFFFF;
                    for (idx = 0; idx < 4; ++idx)
                    {
                        cache_address = &cache->values[vertex[idx]];
                        first = *cache_address;
                        if (first != 255)
                        {
                            shade = first;
                        }
                        else
                        {
                            light_type = (sint16)stage_scene.lighting_mode;
                            point = stage_scene.grid.vertices + vertex[idx];
                            switch (light_type)
                            {
                                case 1:
                                    dx = first_x - (uint32)point->x;
                                    dz = first_z - (uint32)point->z;
                                    denominator = dx * dx + dz * dz;
                                    if (!denominator)
                                        denominator = 1;
                                    dx = second_x - (uint32)point->x;
                                    dz = second_z - (uint32)point->z;
                                    attenuation = stage_signed_divide(scale, denominator);
                                    denominator = dx * dx + dz * dz;
                                    if (!denominator)
                                        denominator = 1;
                                    shade = attenuation + stage_signed_divide(scale, denominator);
                                    if ((sint32)shade >= 255)
                                        shade = 254;
                                    *cache_address = shade;
                                    break;
                                case 2:
                                    sum = first_pos[0] + second_pos[0];
                                    dx = (uint32)((sint32)sum / 2) - (ox + (uint32)point->x);
                                    sum = first_pos[2] + second_pos[2];
                                    dz = (uint32)((sint32)sum / 2) - (oz + (uint32)point->z);
                                    denominator = dx * dx + dz * dz;
                                    if (!denominator)
                                        denominator = 1;
                                    attenuation = stage_signed_divide(scale, denominator);
                                    shade = stage_scene.lighting_limit;
                                    if ((sint32)shade >= (sint32)attenuation)
                                        shade = attenuation;
                                    *cache_address = shade;
                                    break;
                                case 3:
                                    /* Keep the prior color when no third actor was acquired */
                                    if (!has_third)
                                        break;
                                    dx = third_pos[0] - (ox + (uint32)point->x);
                                    dz = third_pos[2] - (oz + (uint32)point->z);
                                    denominator = dx * dx + dz * dz;
                                    if (!denominator)
                                        denominator = 1;
                                    shade = stage_signed_divide(scale, denominator);
                                    if ((sint32)shade >= 255)
                                        shade = 254;
                                    *cache_address = shade;
                                    break;
                                case 4:
                                    dx = (uint32)camera_state.transform.data.pos.x - (ox + (uint32)point->x);
                                    dz = (uint32)-2000 - (oz + (uint32)point->z);
                                    denominator = dx * dx + dz * dz;
                                    if (!denominator)
                                        denominator = 1;
                                    shade = stage_signed_divide(scale, denominator);
                                    if ((sint32)shade >= 255)
                                        shade = 254;
                                    *cache_address = shade;
                                    break;
                            }
                        }
                        poly->p[idx].rgbc.b = (uint8)shade;
                        poly->p[idx].rgbc.g = (uint8)shade;
                        poly->p[idx].rgbc.r = (uint8)shade;
                    }
                    flip = (attributes >> 16) & 0x600;
                    for (idx = 0; idx < 4; ++idx)
                    {
                        field = idx ^ (flip >> 9);
                        first = (attributes & 0xFFFF) + uv->vertex[field].uv;
                        if (idx == 0)
                            first |= tex;
                        else if (idx == 1)
                            first |= attributes & 0x39FF0000;
                        poly->p[idx].uv_attr = first;
                    }
                    tag = 1021 - layer;
                    ot_entry = graphics_game_ordering_entry(ordering, tag);
                    setlen(poly, 12);
                    AddPrim(ot_entry, poly);
                }
                divisor = stage_scene.columns;
                ++x;
                ++poly;
                if ((sint32)x >= (sint32)divisor)
                    x = 0;
                ++column;
            } while ((sint32)column < (sint32)divisor);
        }
        --cell_z;
        if ((sint32)cell_z < 0)
            cell_z = stage_scene.rows - 1;
        first = stage_scene.rows;
        ++row;
    } while ((sint32)row < (sint32)first);
    return 0x800A0000;
}

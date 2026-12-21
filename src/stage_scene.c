#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "render_scratch.h"
#include "stage_scene.h"
#include "game_functions.h"
#include "frontend_assets.h"
#include "hd.h"

static uint32 stage_scene_init_overlay(sint32 mode);
static uint32 stage_scene_draw_overlay(void);
static uint32 stage_grid_select_visible_cells(uint32 field_of_view, uint32 yaw, uint32 x, uint32 z, uint32 cell_width, uint32 *selection);

typedef char STAGE_UV_LAYOUT[(sizeof(UV) == 2 && sizeof(STAGE_UV_QUAD) == 8) ? 1 : -1];
typedef char STAGE_TILE_LAYOUT[(sizeof(TILE) == 16) ? 1 : -1];
typedef char STAGE_POLYGON_PACKET_CAPACITY[(STAGE_POLYGON_PACKET_BANK_BYTES % sizeof(uint32) == 0 && STAGE_POLYGON_PACKET_LIMIT * sizeof(POLY_FT4) <= STAGE_POLYGON_PACKET_BANK_BYTES) ? 1 : -1];

static const uint8 stage_grid_n[932] = {
    0x41, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0xAC, 0x01, 0x00, 0x00, 0x79, 0x00, 0x00, 0x00, 0x90, 0x03, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x1C, 0x00, 0x00, 0x00, 0x64, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x03, 0x01, 0x04, 0x03, 0x05, 0x04, 0x06, 0x05, 0x07, 0x06, 0x08, 0x07, 0x09, 0x08, 0x0A, 0x09, 0x0B, 0x0A, 0x0C, 0x0B, 0x0D, 0x0C, 0x0E, 0x0D, 0x0F, 0x0E, 0x10, 0x0F, 0x11, 0x10, 0x12, 0x11, 0x13, 0x12, 0x14, 0x13, 0x15, 0x16, 0x17, 0x00, 0x01, 0x17, 0x18, 0x01, 0x04, 0x18, 0x19, 0x04, 0x06, 0x19, 0x1A, 0x06, 0x08, 0x1A, 0x1B, 0x08, 0x0A, 0x1B, 0x1C, 0x0A, 0x0C, 0x1C, 0x1D, 0x0C, 0x0E, 0x1D, 0x1E, 0x0E, 0x10, 0x1E, 0x1F, 0x10, 0x12, 0x1F, 0x20, 0x12, 0x14, 0x21, 0x22, 0x16, 0x17, 0x22, 0x23, 0x17, 0x18, 0x23, 0x24, 0x18, 0x19, 0x24, 0x25, 0x19, 0x1A, 0x25, 0x26, 0x1A, 0x1B, 0x26, 0x27, 0x1B, 0x1C, 0x27, 0x28, 0x1C, 0x1D, 0x28, 0x29, 0x1D, 0x1E, 0x29, 0x2A, 0x1E, 0x1F,
    0x2A, 0x2B, 0x1F, 0x20, 0x2C, 0x2D, 0x21, 0x22, 0x2D, 0x2E, 0x22, 0x23, 0x2E, 0x2F, 0x23, 0x24, 0x2F, 0x30, 0x24, 0x25, 0x30, 0x31, 0x25, 0x26, 0x31, 0x32, 0x26, 0x27, 0x32, 0x33, 0x27, 0x28, 0x33, 0x34, 0x28, 0x29, 0x34, 0x35, 0x29, 0x2A, 0x35, 0x36, 0x2A, 0x2B, 0x37, 0x38, 0x2C, 0x2D, 0x38, 0x39, 0x2D, 0x2E, 0x39, 0x3A, 0x2E, 0x2F, 0x3A, 0x3B, 0x2F, 0x30, 0x3B, 0x3C, 0x30, 0x31, 0x3C, 0x3D, 0x31, 0x32, 0x3D, 0x3E, 0x32, 0x33, 0x3E, 0x3F, 0x33, 0x34, 0x3F, 0x40, 0x34, 0x35, 0x40, 0x41, 0x35, 0x36, 0x42, 0x43, 0x37, 0x38, 0x43, 0x44, 0x38, 0x39, 0x44, 0x45, 0x39, 0x3A, 0x45, 0x46, 0x3A, 0x3B, 0x46, 0x47, 0x3B, 0x3C, 0x47, 0x48, 0x3C, 0x3D, 0x48, 0x49, 0x3D, 0x3E, 0x49, 0x4A, 0x3E, 0x3F, 0x4A, 0x4B, 0x3F, 0x40, 0x4B, 0x4C, 0x40, 0x41, 0x4D, 0x4E, 0x42, 0x43, 0x4E, 0x4F, 0x43, 0x44, 0x4F, 0x50, 0x44, 0x45, 0x50, 0x51, 0x45, 0x46, 0x51, 0x52, 0x46, 0x47, 0x52, 0x53, 0x47, 0x48, 0x53, 0x54, 0x48, 0x49, 0x54, 0x55, 0x49, 0x4A,
    0x55, 0x56, 0x4A, 0x4B, 0x56, 0x57, 0x4B, 0x4C, 0x58, 0x59, 0x4D, 0x4E, 0x59, 0x5A, 0x4E, 0x4F, 0x5A, 0x5B, 0x4F, 0x50, 0x5B, 0x5C, 0x50, 0x51, 0x5C, 0x5D, 0x51, 0x52, 0x5D, 0x5E, 0x52, 0x53, 0x5E, 0x5F, 0x53, 0x54, 0x5F, 0x60, 0x54, 0x55, 0x60, 0x61, 0x55, 0x56, 0x61, 0x62, 0x56, 0x57, 0x63, 0x64, 0x58, 0x59, 0x64, 0x65, 0x59, 0x5A, 0x65, 0x66, 0x5A, 0x5B, 0x66, 0x67, 0x5B, 0x5C, 0x67, 0x68, 0x5C, 0x5D, 0x68, 0x69, 0x5D, 0x5E, 0x69, 0x6A, 0x5E, 0x5F, 0x6A, 0x6B, 0x5F, 0x60, 0x6B, 0x6C, 0x60, 0x61, 0x6C, 0x6D, 0x61, 0x62, 0x6E, 0x6F, 0x63, 0x64, 0x6F, 0x70, 0x64, 0x65, 0x70, 0x71, 0x65, 0x66, 0x71, 0x72, 0x66, 0x67, 0x72, 0x73, 0x67, 0x68, 0x73, 0x74, 0x68, 0x69, 0x74, 0x75, 0x69, 0x6A, 0x75, 0x76, 0x6A, 0x6B, 0x76, 0x77, 0x6B, 0x6C, 0x77, 0x78, 0x6C, 0x6D, 0xE0, 0xE3, 0xD8, 0xDC, 0xE0, 0xE3, 0xE0, 0xE3, 0xD8, 0xDC, 0xD8, 0xDC, 0xD8, 0xDC, 0xE0, 0xE3, 0xE0, 0xE3, 0xE8, 0xEA, 0xD8, 0xDC, 0xE8, 0xEA, 0xE0, 0xE3, 0xF0, 0xF1,
    0xD8, 0xDC, 0xF0, 0xF1, 0xE0, 0xE3, 0xF8, 0xF8, 0xD8, 0xDC, 0xF8, 0xF8, 0xE0, 0xE3, 0x00, 0x00, 0xD8, 0xDC, 0x00, 0x00, 0xE0, 0xE3, 0x08, 0x07, 0xD8, 0xDC, 0x08, 0x07, 0xE0, 0xE3, 0x10, 0x0E, 0xD8, 0xDC, 0x10, 0x0E, 0xE0, 0xE3, 0x18, 0x15, 0xD8, 0xDC, 0x18, 0x15, 0xE0, 0xE3, 0x20, 0x1C, 0xD8, 0xDC, 0x20, 0x1C, 0xE0, 0xE3, 0x28, 0x23, 0xD8, 0xDC, 0x28, 0x23, 0xE8, 0xEA, 0xD8, 0xDC, 0xE8, 0xEA, 0xE0, 0xE3, 0xE8, 0xEA, 0xE8, 0xEA, 0xE8, 0xEA, 0xF0, 0xF1, 0xE8, 0xEA, 0xF8, 0xF8, 0xE8, 0xEA, 0x00, 0x00, 0xE8, 0xEA, 0x08, 0x07, 0xE8, 0xEA, 0x10, 0x0E, 0xE8, 0xEA, 0x18, 0x15, 0xE8, 0xEA, 0x20, 0x1C, 0xE8, 0xEA, 0x28, 0x23, 0xF0, 0xF1, 0xD8, 0xDC, 0xF0, 0xF1, 0xE0, 0xE3, 0xF0, 0xF1, 0xE8, 0xEA, 0xF0, 0xF1, 0xF0, 0xF1, 0xF0, 0xF1, 0xF8, 0xF8, 0xF0, 0xF1, 0x00, 0x00, 0xF0, 0xF1, 0x08, 0x07, 0xF0, 0xF1, 0x10, 0x0E, 0xF0, 0xF1, 0x18, 0x15, 0xF0, 0xF1, 0x20, 0x1C, 0xF0, 0xF1, 0x28, 0x23, 0xF8, 0xF8, 0xD8, 0xDC, 0xF8, 0xF8, 0xE0, 0xE3,
    0xF8, 0xF8, 0xE8, 0xEA, 0xF8, 0xF8, 0xF0, 0xF1, 0xF8, 0xF8, 0xF8, 0xF8, 0xF8, 0xF8, 0x00, 0x00, 0xF8, 0xF8, 0x08, 0x07, 0xF8, 0xF8, 0x10, 0x0E, 0xF8, 0xF8, 0x18, 0x15, 0xF8, 0xF8, 0x20, 0x1C, 0xF8, 0xF8, 0x28, 0x23, 0x00, 0x00, 0xD8, 0xDC, 0x00, 0x00, 0xE0, 0xE3, 0x00, 0x00, 0xE8, 0xEA, 0x00, 0x00, 0xF0, 0xF1, 0x00, 0x00, 0xF8, 0xF8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x07, 0x00, 0x00, 0x10, 0x0E, 0x00, 0x00, 0x18, 0x15, 0x00, 0x00, 0x20, 0x1C, 0x00, 0x00, 0x28, 0x23, 0x08, 0x07, 0xD8, 0xDC, 0x08, 0x07, 0xE0, 0xE3, 0x08, 0x07, 0xE8, 0xEA, 0x08, 0x07, 0xF0, 0xF1, 0x08, 0x07, 0xF8, 0xF8, 0x08, 0x07, 0x00, 0x00, 0x08, 0x07, 0x08, 0x07, 0x08, 0x07, 0x10, 0x0E, 0x08, 0x07, 0x18, 0x15, 0x08, 0x07, 0x20, 0x1C, 0x08, 0x07, 0x28, 0x23, 0x10, 0x0E, 0xD8, 0xDC, 0x10, 0x0E, 0xE0, 0xE3, 0x10, 0x0E, 0xE8, 0xEA, 0x10, 0x0E, 0xF0, 0xF1, 0x10, 0x0E, 0xF8, 0xF8, 0x10, 0x0E, 0x00, 0x00, 0x10, 0x0E, 0x08, 0x07, 0x10, 0x0E, 0x10, 0x0E,
    0x10, 0x0E, 0x18, 0x15, 0x10, 0x0E, 0x20, 0x1C, 0x10, 0x0E, 0x28, 0x23, 0x18, 0x15, 0xD8, 0xDC, 0x18, 0x15, 0xE0, 0xE3, 0x18, 0x15, 0xE8, 0xEA, 0x18, 0x15, 0xF0, 0xF1, 0x18, 0x15, 0xF8, 0xF8, 0x18, 0x15, 0x00, 0x00, 0x18, 0x15, 0x08, 0x07, 0x18, 0x15, 0x10, 0x0E, 0x18, 0x15, 0x18, 0x15, 0x18, 0x15, 0x20, 0x1C, 0x18, 0x15, 0x28, 0x23, 0x20, 0x1C, 0xD8, 0xDC, 0x20, 0x1C, 0xE0, 0xE3, 0x20, 0x1C, 0xE8, 0xEA, 0x20, 0x1C, 0xF0, 0xF1, 0x20, 0x1C, 0xF8, 0xF8, 0x20, 0x1C, 0x00, 0x00, 0x20, 0x1C, 0x08, 0x07, 0x20, 0x1C, 0x10, 0x0E, 0x20, 0x1C, 0x18, 0x15, 0x20, 0x1C, 0x20, 0x1C, 0x20, 0x1C, 0x28, 0x23, 0x28, 0x23, 0xD8, 0xDC, 0x28, 0x23, 0xE0, 0xE3, 0x28, 0x23, 0xE8, 0xEA, 0x28, 0x23, 0xF0, 0xF1, 0x28, 0x23, 0xF8, 0xF8, 0x28, 0x23, 0x00, 0x00, 0x28, 0x23, 0x08, 0x07, 0x28, 0x23, 0x10, 0x0E, 0x28, 0x23, 0x18, 0x15, 0x28, 0x23, 0x20, 0x1C, 0x28, 0x23, 0x28, 0x23, 0xF0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

static const uint8 stage_grid_force[344] = {
    0x41, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x94, 0x00, 0x00, 0x00, 0x2C, 0x00, 0x00, 0x00, 0x44, 0x01, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x1C, 0x00, 0x00, 0x00, 0x1E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x03, 0x01, 0x04, 0x03, 0x05, 0x04, 0x06, 0x05, 0x07, 0x06, 0x08, 0x07, 0x09, 0x08, 0x0A, 0x09, 0x0B, 0x0A, 0x0C, 0x0B, 0x0D, 0x0C, 0x0E, 0x0D, 0x0F, 0x0E, 0x10, 0x0F, 0x11, 0x10, 0x12, 0x11, 0x13, 0x12, 0x14, 0x13, 0x15, 0x16, 0x17, 0x00, 0x01, 0x17, 0x18, 0x01, 0x04, 0x18, 0x19, 0x04, 0x06, 0x19, 0x1A, 0x06, 0x08, 0x1A, 0x1B, 0x08, 0x0A, 0x1B, 0x1C, 0x0A, 0x0C, 0x1C, 0x1D, 0x0C, 0x0E, 0x1D, 0x1E, 0x0E, 0x10, 0x1E, 0x1F, 0x10,
    0x12, 0x1F, 0x20, 0x12, 0x14, 0x21, 0x22, 0x16, 0x17, 0x22, 0x23, 0x17, 0x18, 0x23, 0x24, 0x18, 0x19, 0x24, 0x25, 0x19, 0x1A, 0x25, 0x26, 0x1A, 0x1B, 0x26, 0x27, 0x1B, 0x1C, 0x27, 0x28, 0x1C, 0x1D, 0x28, 0x29, 0x1D, 0x1E, 0x29, 0x2A, 0x1E, 0x1F, 0x2A, 0x2B, 0x1F, 0x20, 0x3C, 0xF6, 0x2C, 0xCF, 0x3C, 0xF6, 0xF0, 0xD8, 0x78, 0xEC, 0x2C, 0xCF, 0x78, 0xEC, 0xF0, 0xD8, 0x3C, 0xF6, 0xB4, 0xE2, 0x78, 0xEC, 0xB4, 0xE2, 0x3C, 0xF6, 0x78, 0xEC, 0x78, 0xEC, 0x78, 0xEC, 0x3C, 0xF6, 0x3C, 0xF6, 0x78, 0xEC, 0x3C, 0xF6, 0x3C, 0xF6, 0x00, 0x00, 0x78, 0xEC, 0x00, 0x00, 0x3C, 0xF6, 0xC4, 0x09, 0x78, 0xEC, 0xC4, 0x09, 0x3C, 0xF6, 0x88, 0x13, 0x78, 0xEC, 0x88, 0x13, 0x3C, 0xF6, 0x4C, 0x1D, 0x78, 0xEC,
    0x4C, 0x1D, 0x3C, 0xF6, 0x10, 0x27, 0x78, 0xEC, 0x10, 0x27, 0x3C, 0xF6, 0xD4, 0x30, 0x78, 0xEC, 0xD4, 0x30, 0x00, 0x00, 0x2C, 0xCF, 0x00, 0x00, 0xF0, 0xD8, 0x00, 0x00, 0xB4, 0xE2, 0x00, 0x00, 0x78, 0xEC, 0x00, 0x00, 0x3C, 0xF6, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC4, 0x09, 0x00, 0x00, 0x88, 0x13, 0x00, 0x00, 0x4C, 0x1D, 0x00, 0x00, 0x10, 0x27, 0x00, 0x00, 0xD4, 0x30, 0xC4, 0x09, 0x2C, 0xCF, 0xC4, 0x09, 0xF0, 0xD8, 0xC4, 0x09, 0xB4, 0xE2, 0xC4, 0x09, 0x78, 0xEC, 0xC4, 0x09, 0x3C, 0xF6, 0xC4, 0x09, 0x00, 0x00, 0xC4, 0x09, 0xC4, 0x09, 0xC4, 0x09, 0x88, 0x13, 0xC4, 0x09, 0x4C, 0x1D, 0xC4, 0x09, 0x10, 0x27, 0xC4, 0x09, 0xD4, 0x30, 0xF0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

typedef char STAGE_GRID_ZERO_CARRY_EXTENT[(WORK_GRID_ZERO_CARRY_BYTES == sizeof(stage_grid_n) + 3 * sizeof(STAGE_GRID_VERTEX) && WORK_GRID_ZERO_CARRY_BYTES >= sizeof(stage_grid_force) + 3 * sizeof(STAGE_GRID_VERTEX)) ? 1 : -1];

STAGE_SCENE_STATE stage_scene;

uint32 stage_scene_storage_size(void)
{
    FUNCTION_MARKER(0x800484EC, "SLUS_004.02");
    return 0x2E84;
}

static uint32 stage_scene_init(void)
{
    uint32 force;
    uint32 row;
    uint32 idx;
    static const uint16 coords[16] = {0, 63, 0x3F00, 0x3F3F, 0x3F00, 0, 0x3F3F, 63, 0x3F3F, 0x3F00, 63, 0, 63, 0x3F3F, 0, 0x3F00};
    FUNCTION_MARKER(0x800484F4, "SLUS_004.02");
    DrawSync(0);
    force = match_control.session.mode == 8;
    stage_scene_load_grid(force);
    for (row = 0; row < 2; ++row)
    {
        for (idx = 0; idx < STAGE_GRID_QUAD_WORDS; ++idx)
        {
            POLY_GT4 *packet = &stage_scene.floor_packets.match[row][idx];
            uint32 vertex;
            setPolyGT4(packet);
            setSemiTrans(packet, 0);
            setShadeTex(packet, 0);
            for (vertex = 0; vertex < 4; ++vertex)
            {
                packet->p[vertex].rgbc.r = 128;
                packet->p[vertex].rgbc.g = 128;
                packet->p[vertex].rgbc.b = 128;
            }
        }
    }
    if (match_control.session.mode == 8)
    {
        stage_scene.spacing = 2500;
        stage_scene.columns = 10;
        stage_scene.rows = 3;
    }
    else
    {
        stage_scene.spacing = 1800;
        stage_scene.columns = 10;
        stage_scene.rows = 10;
    }
    for (idx = 0; idx < 16; ++idx)
        stage_scene.uv[idx / 4].vertex[idx % 4].uv = coords[idx];
    return 0x8009E800;
}

static const STAGE_FLOOR_DESCRIPTOR *stage_scene_floor(void);

static uint32 stage_scene_prepare(sint32 stage)
{
    uint32 keys[40];
    uint32 count = 0;
    const STAGE_FLOOR_DESCRIPTOR *floor;
    uint32 lighting;
    uint32 mode;
    uint32 row;
    uint32 column;
    uint32 bank;
    sint32 stage_number = (sint16)(uint16)stage;
    FUNCTION_MARKER(0x8004870C, "SLUS_004.02");
    stage_scene_init();
    floor = stage_scene_floor();
    lighting = floor->lighting_kind;
    mode = match_control.session.mode;
    stage_scene.lighting_mode = lighting;
    if (mode == 8)
    {
        if (match_control.session.progress.data.battle_idx == 4)
            stage_scene.lighting_mode = 4;
    }
    else if (match_control.session.selection_status && !lighting)
        stage_scene.lighting_mode = 2;
    for (row = 0; row < 10; ++row)
    {
        for (column = 0; column < 10; ++column)
        {
            uint32 key = floor->tiles[row][column].attributes & 0x39FFFFFF;
            uint32 idx;
            for (idx = 0; idx < count; ++idx)
            {
                if (keys[idx] == key)
                    break;
            }
            stage_scene.cell_layer[row][column] = (uint8)idx;
            if (idx == count)
                keys[count++] = key;
        }
    }
    stage_scene.layer_count = (uint16)count;
    if (count >= 41)
        return 0xFFFFFFFF;
    if ((sint16)stage_scene.lighting_mode)
        return 0;
    for (bank = 0; bank < 2; ++bank)
    {
        uint32 idx;
        for (idx = 0; idx < STAGE_GRID_QUAD_WORDS; ++idx)
        {
            uint32 raw_tex = floor->shade_amplitude == 0;
            setShadeTex(&stage_scene.floor_packets.match[bank][idx], raw_tex);
        }
    }
    stage_scene.attenuation_distance = stage_number > 0 && (stage_number < 3 || stage_number == 7) ? 6500 : 10000;
    return 0;
}

static const STAGE_FLOOR_DESCRIPTOR *stage_scene_floor(void)
{
    FUNCTION_MARKER(0x80048230, "SLUS_004.02");
    return &stage_scene.floor;
}

static uint32 stage_scene_invoke(STAGE_SCENE_RENDER render, const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    if (!render)
    {
#ifdef _DEBUG
        fprintf(stderr, "Unresolved T3 callback %08X/%u\n", 0u, 2u);
#endif
        abort();
    }
    return render(actor, opponent);
}

uint32 stage_scene_select_renderer(uint32 mode)
{
    sint32 sel = (sint16)mode;
    sint32 kind;
    uint32 active;
    FUNCTION_MARKER(0x8004808C, "SLUS_004.02");
    if ((sint16)game_flow.scr == 6)
    {
        stage_scene.render = intro_floor_draw;
        intro_floor_prepare();
        return stage_scene_init_overlay(sel);
    }
    kind = (sint16)stage_scene_floor()->lighting_kind;
    if (kind == 0)
    {
        if (match_control.session.mode == 8)
            active = match_control.session.progress.data.battle_idx == 4;
        else
            active = match_control.session.selection_status != 0;
        if (active)
        {
            stage_scene.render = stage_scene_draw_lit_floor;
            stage_scene.lighting_limit = sel == 13 || sel == 19 ? 128 : 192;
        }
        else
            stage_scene.render = stage_scene_draw_floor;
    }
    else if (kind == 1 || kind == 2 || kind == 3)
    {
        if (kind == 2)
            stage_scene.lighting_limit = 192;
        stage_scene.render = stage_scene_draw_lit_floor;
    }
    else
        return stage_scene_init_overlay(sel);
    stage_scene_prepare(sel);
    return stage_scene_init_overlay(sel);
}

uint32 stage_scene_draw_frame(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    uint32 disabled;
    STAGE_SCENE_RENDER callback;
    FUNCTION_MARKER(0x80048240, "SLUS_004.02");
    disabled = frame_clock.catch_up_frame;
    if (disabled)
        return disabled;
    camera_build_matrix(&camera_state.transform, &camera_state.matrix.data);
    callback = stage_scene.render;
    stage_scene_invoke(callback, actor, opponent);
    return stage_scene_draw_overlay();
}

uint32 stage_scene_init_background(uint32 mode)
{
    uint32 idx;
    FUNCTION_MARKER(0x800482B0, "SLUS_004.02");
    for (idx = 0; idx < 2; ++idx)
    {
        TILE *tile = &stage_scene.tiles.background[idx];
        if (mode == 11 && !match_control.session.selection_status)
        {
            tile->rgbc.r = 72;
            tile->rgbc.g = 104;
            tile->rgbc.b = 200;
        }
        else
        {
            tile->rgbc.r = 0;
            tile->rgbc.g = 0;
            tile->rgbc.b = 0;
        }
        tile->w = 368;
        tile->h = 480;
        tile->p[0].x = 0;
        tile->p[0].y = 0;
        setTile(tile);
    }
    return 11;
}

static uint32 stage_scene_link_tile(TILE *tile)
{
    uint32 *ordering = graphics_game_ordering_tail(work_memory.ordering_table);
    hd_span_drawable(tile);
    AddPrim(ordering, tile);
    return *ordering;
}

uint32 stage_scene_draw_background(uint32 idx)
{
    FUNCTION_MARKER(0x80048374, "SLUS_004.02");
    return stage_scene_link_tile(&stage_scene.tiles.background[idx]);
}

static const uint32 stage_overlay_colors[15] = {
    0x00202830,
    0x00202838,
    0x00001810,
    0x00080000,
    0x00304040,
    0x00303030,
    0x00000000,
    0x00283040,
    0x00000000,
    0x00000000,
    0x00002810,
    0x00C86848,
    0x00000000,
    0x00708888,
    0x00000000,
};

static uint32 stage_scene_init_overlay(sint32 mode)
{
    uint32 color = 0;
    uint32 idx;
    FUNCTION_MARKER(0x800483B0, "SLUS_004.02");
    stage_scene.overlay_frames = 0;
    if ((uint32)mode < 15u)
        color = stage_overlay_colors[mode];
    color |= 0x60000000;
    for (idx = 0; idx < 2; ++idx)
    {
        TILE *tile = &stage_scene.tiles.overlay[idx];
        tile->rgbc.rgbc = color;
        tile->p[0].xy = 0x01180000;
        tile->wh = 0x00500170;
        setTile(tile);
    }
    return 0;
}

static uint32 stage_scene_draw_overlay(void)
{
    uint32 count;
    uint32 idx;
    FUNCTION_MARKER(0x80048470, "SLUS_004.02");
    count = stage_scene.overlay_frames;
    if (!count)
        return 0;
    stage_scene.overlay_frames = count - 1;
    idx = frame_clock.draw_bank;
    return stage_scene_link_tile(&stage_scene.tiles.overlay[idx]);
}

uint32 stage_scene_request_overlay(void)
{
    uint32 val;
    FUNCTION_MARKER(0x800484C8, "SLUS_004.02");
    val = match_control.session.selection_status;
    if (!val)
    {
        val = 2;
        stage_scene.overlay_frames = val;
    }
    return val;
}

static uint32 stage_resource_word(const uint8 *bytes)
{
    return (uint32)bytes[0] | ((uint32)bytes[1] << 8) | ((uint32)bytes[2] << 16) | ((uint32)bytes[3] << 24);
}

void stage_scene_load_grid(uint32 force)
{
    const uint8 *model;
    uint32 bytes;
    uint32 vertex_offset;
    uint32 quad_offset;
    uint32 quad_count;
    uint32 idx;
    STAGE_GRID_GEOMETRY *grid = &stage_scene.grid;

    if (force)
    {
        model = stage_grid_force;
        bytes = sizeof(stage_grid_force);
    }
    else
    {
        model = stage_grid_n;
        bytes = sizeof(stage_grid_n);
    }
    vertex_offset = 12 + stage_resource_word(model + 12);
    quad_offset = 12 + stage_resource_word(model + 28);
    quad_count = stage_resource_word(model + 32);
    grid->vertex_count = stage_resource_word(model + 16);
    grid->decoded_vertex_words = (bytes - vertex_offset) / 4;
    grid->carry_offset = bytes;
    for (idx = 0; idx < grid->decoded_vertex_words; ++idx)
        grid->vertices[idx].packed = stage_resource_word(model + vertex_offset + idx * 4);
    for (idx = 0; idx < quad_count; ++idx)
        grid->quads[idx] = stage_resource_word(model + quad_offset + idx * 4);
    if (!force)
    {
        const uint32 offset = sizeof(stage_grid_force);
        const uint32 count = 2 * sizeof(STAGE_GRID_VERTEX);

        // force can inherit these two words from a normal grid in the same workspace
        memcpy(work_memory.grid_carry + offset, model + offset, count);
    }
}

typedef struct STAGE_CONFIGURATION_VIEW
{
    const uint8 *data;
    uint32 size;
} STAGE_CONFIGURATION_VIEW;

static STAGE_CONFIGURATION_VIEW stage_scene_cfg(uint32 intro)
{
    STAGE_CONFIGURATION_VIEW cfg;

    FUNCTION_MARKER(0x8006C800, "SLUS_004.02");
    if (intro)
    {
        cfg.data = intro_stage_cfg.data;
        cfg.size = intro_stage_cfg.bytes;
    }
    else
    {
        cfg.data = stage_scene.cfg.data.bytes;
        cfg.size = stage_scene.cfg.size;
    }
    return cfg;
}

static uint32 stage_scene_add_instance(const STAGE_CONFIGURATION_VIEW *cfg, uint32 first, uint32 second, uint32 third, uint32 idx)
{
    const uint8 *desc;
    uint32 vertex_offset;
    uint32 polygon_offset;
    uint32 polygon_count;
    uint32 vertex_count;
    uint32 result;
    uint32 desc_offset = idx * 28;
    uint32 vertex_bytes;
    STAGE_INSTANCE *object;
    FUNCTION_MARKER(0x8006CB18, "SLUS_004.02");
    if (desc_offset > cfg->size || cfg->size - desc_offset < 24)
        abort();
    desc = cfg->data + desc_offset;
    vertex_offset = stage_resource_word(desc);
    polygon_offset = stage_resource_word(desc + 16);
    polygon_count = stage_resource_word(desc + 20);
    if ((sint32)polygon_count <= 0)
        return polygon_offset;
    object = &stage_scene.instances[stage_scene.instance_count];
    object->cell = idx;
    object->polygon_count = 0;
    object->pos[0] = (sint16)first;
    object->pos[1] = (sint16)second;
    object->pos[2] = (sint16)third;
    object->rotation[2] = 0;
    object->rotation[1] = 0;
    object->rotation[0] = 0;
    object->polygons = (STAGE_POLYGON_STREAM){0};
    object->vertices = NULL;
    vertex_count = stage_resource_word(desc + 4);
    object->polygon_count = polygon_count;
    object->vertex_count = vertex_count;
    result = (sint32)vertex_count < 257;
    if (!result || (sint32)vertex_count < 0)
        return result;
    vertex_bytes = (vertex_count ? vertex_count : 1) * sizeof(*object->vertices);
    if (polygon_offset >= cfg->size || vertex_offset > cfg->size || vertex_bytes > cfg->size - vertex_offset)
        abort();
    object->polygons.size = cfg->size - polygon_offset;
    if (polygon_count <= object->polygons.size / 20)
        object->polygons.size = polygon_count * 20;
    object->polygons.data = cfg->data + polygon_offset;
    object->vertices = (const GEOMETRY_VERTEX *)(cfg->data + vertex_offset);
    return ++stage_scene.instance_count;
}

uint32 stage_scene_init_instances(uint32 mode, uint32 intro)
{
    STAGE_CONFIGURATION_VIEW cfg;
    STAGE_CONFIGURATION_VIEW descs;
    uint32 val;
    uint32 step;
    uint32 negative;
    uint32 scaled;
    uint32 half;
    uint32 depth;
    uint32 idx;
    uint32 row;
    uint32 column;
    sint32 count;
    sint32 high;
    sint64 product;
    FUNCTION_MARKER(0x8006C95C, "SLUS_004.02");
    hd_forget_stage();
    stage_scene.instance_stage = (mode);
    stage_scene.view_yaw = (0);
    stage_scene.instance_count = (0);
    val = (uint32)camera_state.transform.data.yaw & 0xFFF;
    stage_scene.prev_camera_yaw = (val);
    stage_scene.sampled_camera_yaw = (val);
    cfg = stage_scene_cfg(intro);
    if (cfg.size < 12)
        abort();
    descs.data = cfg.data + 12;
    descs.size = cfg.size - 12;
    val = stage_resource_word(cfg.data + 4);
    step = val * 10;
    negative = 0 - step;
    scaled = val * 140;
    stage_scene.cell_origin_x = (negative * 3);
    product = (sint64)(sint32)scaled * 0x66666667;
    stage_scene.cell_origin_z = (negative * 3);
    count = stage_resource_word(cfg.data + 8);
    stage_scene.instance_spacing = (step);
    high = (product >> 32);
    stage_scene.ray_step = ((uint32)(high >> 3) - (uint32)((sint32)scaled >> 31));
    if (count >= 36)
    {
        half = ((sint32)(negative + (negative >> 31)) >> 1);
        depth = half * 5;
        idx = 0;
        for (row = 0; row < 6; ++row)
        {
            uint32 x;
            step = stage_scene.instance_spacing;
            half = ((sint32)(step + (step >> 31)) >> 1);
            x = 0 - half * 5;
            for (column = 0; column < 6; ++column)
            {
                stage_scene_add_instance(&descs, x, 0, depth, idx);
                ++idx;
                step = stage_scene.instance_spacing;
                x += step;
            }
            depth += step;
        }
    }
    hd_prepare_stage(stage_scene.instances, stage_scene.instance_count);
    return stage_scene_init_background(stage_scene.instance_stage);
}

uint32 stage_scene_reset_view_yaw(void)
{
    FUNCTION_MARKER(0x8006C858, "SLUS_004.02");
    stage_scene.view_yaw = (0);
    return 0x800B0000;
}

static uint32 stage_scene_camera_turn_step(void)
{
    uint32 x;
    uint32 z;
    uint32 center_x;
    uint32 center_z;
    uint32 angle;
    uint32 desired;
    uint32 prev;
    uint32 lookup;
    uint32 s;
    uint32 c;
    uint32 scaled_cur;
    uint32 difference;
    uint32 mag;
    sint32 turn;
    uint32 amount;
    FUNCTION_MARKER(0x8006E1B8, "SLUS_004.02");
    x = stage_scene.camera_forward[0];
    z = stage_scene.camera_forward[1];
    center_x = (camera_state.transform.data.pos.x);
    center_z = (camera_state.transform.data.pos.z);
    stage_scene.prev_camera_forward[0] = (x);
    stage_scene.prev_camera_forward[1] = (z);
    desired = geometry_dir_angle12(x - center_x, z - center_z);
    angle = (uint32)camera_state.transform.data.yaw & 0xFFF;
    lookup = ((0 - angle) & 0xFFF) * 2;
    prev = stage_scene.sampled_camera_yaw & 0xFFF;
    s = rsin((lookup) >> 1);
    c = rcos((lookup) >> 1);
    center_x = (camera_state.transform.data.pos.x);
    stage_scene.prev_camera_yaw = (prev);
    center_z = (camera_state.transform.data.pos.z);
    stage_scene.sampled_camera_yaw = (angle);
    stage_scene.camera_forward[0] = (s);
    stage_scene.camera_forward[1] = (c);
    stage_scene.camera_forward[0] = (s + center_x);
    stage_scene.camera_forward[1] = (c + center_z);
    desired = ((uint32)(sint32)(sint16)desired - 1024) & 0xFFF;
    if (!round_state.phase)
        return 0;
    prev = (uint16)stage_scene.prev_camera_yaw;
    scaled_cur = (uint32)(uint16)stage_scene.sampled_camera_yaw << 4;
    difference = (prev << 4) - scaled_cur;
    mag = (sint16)difference < 0 ? 0 - difference : difference;
    if ((sint16)mag >= 17)
        return 0;
    turn = (sint16)((desired << 4) - scaled_cur);
    if (turn >= 0)
    {
        amount = (uint32)turn / 24;
        if ((sint16)amount >= 171)
            amount = 170;
        return amount & 0xFFF;
    }
    amount = (uint16)((angle - desired) << 4) / 24;
    if (amount >= 171)
        amount = 170;
    return (0 - amount) & 0xFFF;
}

static STAGE_INSTANCE *stage_scene_get_instance(uint32 idx)
{
    FUNCTION_MARKER(0x8006C828, "SLUS_004.02");
    return &stage_scene.instances[idx];
}

uint32 stage_scene_decode_polygon(const uint8 *data, uint32 size, STAGE_POLYGON *polygon)
{
    uint8 opcode;
    uint32 bytes;
    uint32 indices;

    if (size < 4)
        abort();
    opcode = data[3];
    if (opcode != 0x24 && opcode != 0x28 && opcode != 0x2C)
        return 0;
    bytes = opcode == 0x28 ? 8 : 20;
    if (size < bytes)
        abort();
    *polygon = (STAGE_POLYGON){
        .color = stage_resource_word(data) & 0xFFFFFF,
        .vertex_count = opcode == 0x24 ? 3 : 4,
        .textured = opcode != 0x28,
    };
    if (polygon->textured)
    {
        uint32 uv0 = stage_resource_word(data + 4);
        uint32 uv1 = stage_resource_word(data + 8);
        uint32 uv2 = stage_resource_word(data + 12);

        polygon->uv[0] = (uint16)uv0;
        polygon->uv[1] = (uint16)uv1;
        polygon->uv[2] = (uint16)uv2;
        polygon->uv[3] = (uint16)(uv2 >> 16);
        polygon->clut = (uint16)(uv0 >> 16);
        polygon->tpage = (uint16)(uv1 >> 16);
    }
    indices = stage_resource_word(data + bytes - 4);
    for (uint32 i = 0; i < polygon->vertex_count; ++i)
        polygon->vertex[i] = (uint8)(indices >> (i * 8));
    return bytes;
}

static uint32 stage_scene_draw_polygons(const STAGE_INSTANCE *instance, uint32 packet, uint32 *native_packets, uint32 *ordering, STAGE_POLYGON_CONTROL *control, const STAGE_SCREEN_POINT *scr)
{
    uint32 count;
    uint32 remaining;
    uint32 bytes = 0;
    uint32 available = instance->polygons.size;
    const uint8 *rec = instance->polygons.data;
    FUNCTION_MARKER(0x8006CC28, "SLUS_004.02");
    count = control->count_or_bytes;
    remaining = control->remaining;
    sint32 padding = hd_world_padding();
    do
    {
        STAGE_POLYGON polygon;
        uint32 advance = stage_scene_decode_polygon(rec, available, &polygon);
        if (advance)
        {
            uint32 coords[4];
            uint32 vertex;
            uint32 vertices_count = polygon.vertex_count;
            uint32 visible = 1;
            uint32 outside_original = 0;
            uint32 all_negative = 1;
            if (vertices_count == 4)
            {
                for (vertex = 0; vertex < 4; ++vertex)
                    coords[vertex] = scr[polygon.vertex[vertex]].bits;
                for (vertex = 0; vertex < 4; ++vertex)
                {
                    if ((sint32)coords[vertex] >= 0)
                        all_negative = 0;
                }
                if (all_negative)
                    visible = 0;
            }
            if (visible)
            {
                sint32 left = scr[polygon.vertex[0]].signed_half[0], right = left;

                for (vertex = 1; vertex < vertices_count; ++vertex)
                {
                    sint32 x = scr[polygon.vertex[vertex]].signed_half[0];

                    left = x < left ? x : left;
                    right = x > right ? x : right;
                }
                visible = left < 368 + padding && right >= -padding;
                outside_original = left >= 368 || right < 0;
            }
            uint32 *wide = visible && outside_original ? hd_wide_stage_packet() : NULL;
            if (visible && (!outside_original || wide))
            {
                uint32 len;
                uint32 dec_pc;
                uint32 bytes_pc;
                uint32 packet_pc;
                uint32 tag;
                uint32 *output;
                len = !polygon.textured ? 24 : vertices_count == 4 ? 40 : 32;
                output = wide ? wide : native_packets + bytes / sizeof(uint32);
                for (vertex = 0; vertex < vertices_count; ++vertex)
                    coords[vertex] = scr[polygon.vertex[vertex]].bits;
                if (!polygon.textured)
                {
                    output[2] = coords[0];
                    output[3] = coords[1];
                    output[4] = coords[2];
                    output[5] = coords[3];
                    tag = *ordering;
                    output[0] = 0x05000000;
                    output[1] = 0x28000000 | polygon.color;
                    output[0] = (tag & 0xFFFFFF) | 0x05000000;
                    dec_pc = 0x8006CFF8;
                    bytes_pc = 0x8006CFFC;
                    packet_pc = 0x8006D000;
                }
                else
                {
                    uint32 quad = vertices_count == 4;
                    output[0] = quad ? 0x09000000 : 0x07000000;
                    output[1] = (quad ? 0x2C000000 : 0x24000000) | polygon.color;
                    output[2] = coords[0];
                    output[3] = ((uint32)polygon.clut << 16) | polygon.uv[0];
                    output[4] = coords[1];
                    output[5] = ((uint32)polygon.tpage << 16) | polygon.uv[1];
                    if (quad)
                        output[8] = coords[3];
                    tag = *ordering;
                    output[6] = coords[2];
                    output[7] = polygon.uv[2];
                    if (quad)
                        output[9] = polygon.uv[3];
                    output[0] = (tag & 0xFFFFFF) | (quad ? 0x09000000 : 0x07000000);
                    dec_pc = quad ? 0x8006CDD8 : 0x8006CEC0;
                    bytes_pc = quad ? 0x8006CDDC : 0x8006CEC4;
                    packet_pc = quad ? 0x8006CDE0 : 0x8006CEC8;
                }
                *ordering = gpu_packet_link((uintptr_t)output);
                if (!wide)
                {
                    if (remaining == 0x80000000)
                    {
                        xport_mips_overflow_exception(dec_pc);
                        return remaining;
                    }
                    --remaining;
                    if ((sint64)(sint32)bytes + len > 0x7FFFFFFF)
                    {
                        xport_mips_overflow_exception(bytes_pc);
                        return remaining;
                    }
                    bytes += len;
                    if ((sint64)(sint32)packet + len > 0x7FFFFFFF)
                    {
                        xport_mips_overflow_exception(packet_pc);
                        return remaining;
                    }
                    packet += len;
                }
            }
            rec += advance;
            available -= advance;
        }
        if (count == 0x80000000)
        {
            xport_mips_overflow_exception(0x8006CC74);
            return remaining;
        }
        --count;
    } while ((sint32)remaining > 0 && (sint32)count > 0);
    control->count_or_bytes = bytes;
    control->remaining = remaining;
    return remaining;
}

static const uint16 stage_instance_vertical_origins[20] = {
    460, 440, 350, 290, 460, 460, 290, 460, 290, 290, 340, 310, 290, 350, 290, 360, 360, 33023, 1, 2,
};

void stage_scene_recovery_cells(uint32 field_of_view, sint32 yaw, sint32 x, sint32 z, uint32 spacing, uint32 selection[36])
{
    stage_grid_select_visible_cells(field_of_view, (uint32)yaw, (uint32)x, (uint32)z, spacing, selection);
}

static uint32 stage_scene_draw_instances(void)
{
    STAGE_INSTANCE_SCRATCH *scratch;
    SVECTOR camera_rotation;
    uint32 selection[36];
    uint32 native_selection[36];
    sint32 native_track_actor = -1;
    VECTORF native_origin;
    uint16 depths[256];
    uint32 camera_x;
    uint32 camera_y;
    uint32 camera_z;
    uint32 history;
    uint32 history_idx;
    uint32 first;
    uint32 second;
    uint32 third;
    uint32 fourth;
    uint32 x;
    uint32 z;
    uint32 angle;
    uint32 step;
    uint32 enabled;
    uint32 flags;
    sint32 matrix_yx;
    sint32 matrix_yy;
    sint32 matrix_yz;
    STAGE_INSTANCE *rec;
    uint32 packet;
    uint32 *native_packets;
    uint32 active_buffer;
    uint32 *ordering;
    uint32 result;
    uint32 idx = 0;
    FUNCTION_MARKER(0x8006D014, "SLUS_004.02");
    scratch = &render_workspace.instances;
    camera_x = (camera_state.transform.data.pos.x);
    camera_y = (camera_state.transform.data.pos.y);
    camera_z = (camera_state.transform.data.pos.z);
    history = stage_scene.history_tick + 1;
    scratch->frame.camera_pos[0].bits = camera_x;
    scratch->frame.camera_pos[1].bits = camera_y;
    history_idx = history & 3;
    scratch->frame.camera_pos[2].bits = camera_z;
    stage_scene.actor_history[0][history_idx].x = actor_pose_root[0].word[5];
    stage_scene.actor_history[0][history_idx].z = actor_pose_root[0].word[7];
    stage_scene.actor_history[1][history_idx].x = actor_pose_root[1].word[5];
    z = actor_pose_root[1].word[7];
    stage_scene.history_tick = history;
    stage_scene.actor_history[1][history_idx].z = z;
    angle = stage_scene_camera_turn_step();
    angle = (stage_scene.view_yaw + angle) & 0xFFF;
    stage_scene.view_yaw = (angle);
    angle = (uint16)stage_scene.view_yaw;
    scratch->frame.input.vz = (sint16)0;
    scratch->frame.input.vx = (sint16)0;
    scratch->frame.input.vy = ((uint16)angle);
    actor_pose_build_scene_rotation(&scratch->frame.input, &scratch->frame.camera);
    first = actor_pose_root[1].word[5];
    second = actor_pose_root[0].word[5];
    scratch->frame.input.vy = (sint16)0;
    third = actor_pose_root[1].word[7];
    fourth = actor_pose_root[0].word[7];
    x = ((sint32)(first - second) >> 1);
    first = actor_pose_root[0].half[10];
    z = ((sint32)(third - fourth) >> 1);
    x += first;
    first = scratch->frame.camera_pos[0].half[0];
    scratch->frame.input.vx = ((uint16)(first - x));
    first = actor_pose_root[0].half[14];
    second = scratch->frame.camera_pos[2].half[0];
    scratch->frame.input.vz = ((uint16)(second - (first + z)));
    ApplyMatrix(&scratch->frame.camera, &scratch->frame.input, &scratch->frame.origin);
    if ((sint16)game_flow.scr == 6)
    {
        x = scratch->frame.origin.vx;
        z = scratch->frame.origin.vz;
        first = (camera_state.transform.data.yaw);
        angle = stage_scene.view_yaw;
        step = stage_scene.instance_spacing;
        if (!hd_skip_software_world())
            stage_grid_select_visible_cells(780, first - angle, x, z, step, selection);
        enabled = (sint32)scratch->frame.camera_pos[1].bits >= -1600;
        selection[10] = enabled;
        selection[16] = enabled;
        selection[22] = enabled;
        selection[28] = enabled;
        enabled = (sint32)scratch->frame.camera_pos[1].bits >= -2000;
    }
    else
    {
        x = scratch->frame.origin.vx;
        z = scratch->frame.origin.vz;
        first = (camera_state.transform.data.yaw);
        angle = stage_scene.view_yaw;
        step = stage_scene.instance_spacing;
        if (!hd_skip_software_world())
            stage_grid_select_visible_cells(600, first - angle, x, z, step, selection);
        camera_y = scratch->frame.camera_pos[1].bits;
        if ((sint32)camera_y < -5000)
            enabled = 0;
        else if ((sint32)camera_y >= -2800)
            enabled = 1;
        else
        {
            x = scratch->frame.camera_pos[0].bits;
            z = scratch->frame.camera_pos[2].bits;
            enabled = (sint32)geometry_gte_sq_root(x * x + z * z) >= 10000;
        }
    }
    selection[14] = enabled;
    selection[15] = enabled;
    selection[20] = enabled;
    selection[21] = enabled;
    for (uint32 cell = 0; cell < STAGE_INSTANCE_CAPACITY; ++cell)
        native_selection[cell] = 1;
    // authored vertical scene gates remain independent of hardware frustum clipping
    native_selection[14] = native_selection[15] = native_selection[20] = native_selection[21] = enabled;
    if ((sint16)game_flow.scr == 6)
        native_selection[10] = native_selection[16] = native_selection[22] = native_selection[28] = (sint32)camera_state.transform.data.pos.y >= -1600;
    first = (uint16)camera_state.transform.data.pitch;
    camera_rotation.vx = ((uint16)(first & 0xFFF));
    first = (uint16)camera_state.transform.data.yaw;
    second = (uint16)camera_state.transform.data.roll;
    camera_rotation.vy = ((uint16)(first & 0xFFF));
    camera_rotation.vz = ((uint16)((0 - second) & 0xFFF));
    actor_pose_build_scene_rotation(&camera_rotation, &scratch->frame.camera);
    angle = (uint16)stage_scene.view_yaw;
    scratch->frame.input.vx = (sint16)0;
    scratch->frame.input.vz = (sint16)0;
    scratch->frame.input.vy = ((uint16)((0 - angle) & 0xFFF));
    actor_pose_build_scene_rotation(&scratch->frame.input, &scratch->frame.rotation);
    matrix_yx = scratch->frame.camera.m[1][0] * 20;
    matrix_yy = scratch->frame.camera.m[1][1] * 20;
    matrix_yz = scratch->frame.camera.m[1][2] * 20;
    scratch->frame.camera.m[1][0] = ((uint16)(matrix_yx / 12));
    scratch->frame.camera.m[1][1] = ((uint16)(matrix_yy / 12));
    flags = match_control.session.selection_detail;
    scratch->frame.camera.m[1][2] = ((uint16)(matrix_yz / 12));
    if (flags)
    {
        x = scratch->frame.camera_pos[0].bits;
        z = scratch->frame.camera_pos[2].bits;
        scratch->frame.relative_origin[0].bits = 0 - x;
        scratch->frame.relative_origin[2].bits = 0 - z;
    }
    else
    {
        sint32 side = camera_find_special_track_actor();

        native_track_actor = side;
        if (side == -1)
        {
            first = actor_pose_root[1].word[5];
            second = actor_pose_root[0].word[5];
            camera_x = scratch->frame.camera_pos[0].signed_half[0];
            third = actor_pose_root[0].word[7];
            x = ((sint32)(first + second) >> 1);
            fourth = actor_pose_root[1].word[7];
            scratch->frame.relative_origin[0].bits = x - camera_x;
            camera_z = scratch->frame.camera_pos[2].signed_half[0];
            z = ((sint32)(fourth + third) >> 1);
            scratch->frame.relative_origin[2].bits = z - camera_z;
        }
        else if (side == 0)
        {
            first = stage_scene.actor_history[0][0].x;
            second = stage_scene.actor_history[0][1].x;
            fourth = stage_scene.actor_history[0][3].x;
            first += second;
            third = stage_scene.actor_history[0][2].x;
            x = ((sint32)(first + third + fourth) >> 2);
            first = stage_scene.actor_history[0][0].z;
            second = stage_scene.actor_history[0][1].z;
            scratch->frame.avg[0][0].bits = x;
            third = stage_scene.actor_history[0][2].z;
            fourth = stage_scene.actor_history[0][3].z;
            z = ((sint32)(first + second + third + fourth) >> 2);
            x = scratch->frame.avg[0][0].bits;
            first = actor_pose_root[1].word[5];
            x = ((sint32)(x + first) >> 1);
            scratch->frame.avg[0][2].bits = z;
            camera_x = scratch->frame.camera_pos[0].signed_half[0];
            first = actor_pose_root[1].word[7];
            scratch->frame.relative_origin[0].bits = x - camera_x;
            camera_z = scratch->frame.camera_pos[2].signed_half[0];
            z = ((sint32)(z + first) >> 1);
            scratch->frame.relative_origin[2].bits = z - camera_z;
        }
        else if (side == 1)
        {
            first = stage_scene.actor_history[1][0].x;
            second = stage_scene.actor_history[1][1].x;
            fourth = stage_scene.actor_history[1][3].x;
            first += second;
            third = stage_scene.actor_history[1][2].x;
            x = ((sint32)(first + third + fourth) >> 2);
            first = stage_scene.actor_history[1][0].z;
            second = stage_scene.actor_history[1][1].z;
            scratch->frame.avg[1][0].bits = x;
            third = stage_scene.actor_history[1][2].z;
            fourth = stage_scene.actor_history[1][3].z;
            z = ((sint32)(first + second + third + fourth) >> 2);
            x = scratch->frame.avg[1][0].bits;
            first = actor_pose_root[0].word[5];
            scratch->frame.avg[1][2].bits = z;
            second = actor_pose_root[0].word[7];
            x = ((sint32)(x + first) >> 1);
            camera_x = scratch->frame.camera_pos[0].signed_half[0];
            z = ((sint32)(z + second) >> 1);
            scratch->frame.relative_origin[0].bits = x - camera_x;
            camera_z = scratch->frame.camera_pos[2].signed_half[0];
            scratch->frame.relative_origin[2].bits = z - camera_z;
        }
    }
    rec = stage_scene_get_instance(0);
    first = scratch->frame.relative_origin[0].half[0];
    scratch->frame.input.vx = ((uint16)first);
    first = stage_scene.instance_stage;
    second = stage_instance_vertical_origins[first];
    third = scratch->frame.relative_origin[2].half[0];
    scratch->frame.input.vz = ((uint16)third);
    fourth = scratch->frame.camera_pos[1].half[0];
    first = (uint16)scratch->frame.input.vx;
    scratch->frame.input.vy = ((uint16)(second - fourth));
    second = (uint16)scratch->frame.input.vz;
    scratch->frame.input.vx = ((uint16)((sint16)first >> 3));
    first = (uint16)scratch->frame.input.vy;
    scratch->frame.input.vz = ((uint16)((sint16)second >> 3));
    scratch->frame.input.vy = ((uint16)((sint16)first >> 3));
    ApplyMatrix(&scratch->frame.camera, &scratch->frame.input, &scratch->translation.output);
    MulMatrix2(&scratch->frame.camera, &scratch->frame.rotation);
    SetRotMatrix(&scratch->frame.rotation);
    SetTransMatrix(&scratch->frame.camera);
    hd_capture_stage(&scratch->frame.rotation, &scratch->frame.camera);
    native_origin = (VECTORF){0};
    if (!flags)
    {
        native_origin.vx = ((float)(sint32)actor_pose_root[0].word[5] + (float)(sint32)actor_pose_root[1].word[5]) * 0.5f;
        native_origin.vz = ((float)(sint32)actor_pose_root[0].word[7] + (float)(sint32)actor_pose_root[1].word[7]) * 0.5f;
        if (native_track_actor == 0 || native_track_actor == 1)
        {
            float history_x = 0.0f, history_z = 0.0f;

            for (uint32 i = 0; i < 4; ++i)
            {
                history_x += (float)stage_scene.actor_history[native_track_actor][i].x;
                history_z += (float)stage_scene.actor_history[native_track_actor][i].z;
            }
            native_origin.vx = (history_x * 0.25f + (float)(sint32)actor_pose_root[1 - native_track_actor].word[5]) * 0.5f;
            native_origin.vz = (history_z * 0.25f + (float)(sint32)actor_pose_root[1 - native_track_actor].word[7]) * 0.5f;
        }
    }
    native_origin.vx = (native_origin.vx - (float)(sint32)camera_state.transform.data.pos.x) * 0.125f;
    native_origin.vy = ((float)stage_instance_vertical_origins[stage_scene.instance_stage] - (float)(sint32)camera_state.transform.data.pos.y) * 0.125f;
    native_origin.vz = (native_origin.vz - (float)(sint32)camera_state.transform.data.pos.z) * 0.125f;
    hd_capture_stage_native((sint16)stage_scene.view_yaw, &native_origin);
    scratch->draw.polygons.remaining = STAGE_POLYGON_PACKET_LIMIT;
    // retain the original packet coordinate for the MIPS overflow check
    packet = work_memory.mode_render;
    active_buffer = frame_clock.draw_bank;
    native_packets = stage_scene.polygon_packets[active_buffer];
    if (packet)
        packet += active_buffer * STAGE_POLYGON_PACKET_BANK_BYTES;
    active_buffer = frame_clock.draw_bank;
    ordering = &stage_scene.object_ordering[active_buffer][1];
    hd_capture_stage_group(ordering, &stage_scene.object_ordering[active_buffer][0], native_selection, 1);
    hd_capture_stage_recovery(scratch->frame.origin.vx, scratch->frame.origin.vz, camera_state.transform.data.yaw - stage_scene.view_yaw, stage_scene.instance_spacing, (sint16)game_flow.scr == 6 ? 780 : 600);
    if (hd_skip_software_world())
        return 0;
    result = stage_scene.instance_count;
    if ((sint32)result <= 0)
        return result;
    do
    {
        result = scratch->draw.polygons.remaining;
        if (!result)
            return result;
        first = rec->cell;
        if ((sint32)selection[first] > 0)
        {
            geometry_project_vertices(rec->vertices, scratch->scr, depths, rec->vertex_count);
            second = rec->polygon_count;
            scratch->draw.polygons.count_or_bytes = second;
            stage_scene_draw_polygons(rec, packet, native_packets, ordering, &scratch->draw.polygons, scratch->point);
            first = scratch->draw.polygons.count_or_bytes;
            native_packets += first / sizeof(uint32);
            packet += (uint32)((sint32)first >> 2) << 2;
        }
        ++idx;
        ++rec;
        result = (sint32)idx < (sint32)stage_scene.instance_count;
    } while (result);
    return result;
}

uint32 stage_scene_draw_objects(void)
{
    WORK_ORDERING_TABLE *owner_header;
    uint32 status;
    uint32 mode;
    uint32 idx;
    uint32 *ordering;
    uint32 *object_ordering;
    uint32 packet_tag;
    uint32 ordering_tag;
    uint32 offset;
    uint32 result;
    uint32 special;
    FUNCTION_MARKER(0x8006D7CC, "SLUS_004.02");
    status = frame_clock.catch_up_frame;
    if (status)
        return status;
    mode = match_control.session.mode;
    if (mode == 8)
        return force_draw_foreground();
    if (match_control.session.selection_status)
        return stage_scene_draw_background(frame_clock.draw_bank);
    if (mode == 7)
        return ball_background_draw();
    idx = frame_clock.draw_bank;
    graphics_clear_object_ordering(stage_scene.object_ordering[idx], 2, 0x800A08C8 + idx * 8);
    stage_scene_draw_instances();
    special = stage_selection.stage == 11;
    offset = special ? 0xFF4 : 0xFC8;
    idx = frame_clock.draw_bank;
    owner_header = work_memory.ordering_table;
    object_ordering = stage_scene.object_ordering[idx];
    ordering = graphics_game_ordering_entry(owner_header, offset >> 2);
    packet_tag = object_ordering[0];
    ordering_tag = *ordering;
    object_ordering[0] = (packet_tag & 0xFF000000) | (ordering_tag & 0x00FFFFFF);
    ordering_tag = *ordering;
    result = (ordering_tag & 0xFF000000) | (gpu_packet_link((uintptr_t)&object_ordering[1]) & 0x00FFFFFF);
    *ordering = result;
    if (special)
        return stage_scene_draw_background(idx);
    return result;
}

uint32 stage_cfg_storage_size(void)
{
    FUNCTION_MARKER(0x8006C7F8, "SLUS_004.02");
    return 0x5F4C;
}

uint32 stage_archive_storage_size(void)
{
    FUNCTION_MARKER(0x80048074, "SLUS_004.02");
    return 0x328;
}

static STAGE_FLOOR_DESCRIPTOR *stage_scene_floor_storage(void)
{
    FUNCTION_MARKER(0x8004807C, "SLUS_004.02");
    return &stage_scene.floor;
}

static void stage_scene_decode_floor(STAGE_FLOOR_DESCRIPTOR *floor, const uint8 *data, uint32 size)
{
    const uint8 *tile;
    uint32 row;
    uint32 column;

    if (size != 808)
        abort();
    tile = data + 4;
    for (row = 0; row < 10; ++row)
    {
        for (column = 0; column < 10; ++column)
        {
            floor->tiles[row][column].attributes = stage_resource_word(tile);
            floor->tiles[row][column].pal = stage_resource_word(tile + 4);
            tile += 8;
        }
    }
    floor->lighting_kind = (uint16)((uint32)tile[0] | ((uint32)tile[1] << 8));
    floor->shade_amplitude = (sint16)((uint32)tile[2] | ((uint32)tile[3] << 8));
}

static void stage_scene_load_cfg(uint32 file)
{
    uint32 size = resource_file_size(file);
    if (size < 12 || size > sizeof(stage_scene.cfg.data.bytes))
        abort();
    hd_forget_stage();
    resource_load_wait_to((ACTOR_RESOURCE_INPUT){0}, (sint32)file, stage_scene.cfg.data.bytes, (uint32)sizeof(stage_scene.cfg.data.bytes));
    stage_scene.cfg.size = size;
}

uint32 stage_scene_load_resources(uint32 archive)
{
    STAGE_FLOOR_DESCRIPTOR *primary;
    RESOURCE_ARCHIVE_SECTION sections[4];
    uint32 extra = 0;
    uint32 mode;
    uint32 file;
    uint32 section_count;
    uint8 *native_data = NULL;
    uint32 native_capacity = 0;
    ACTOR_RESOURCE_INPUT archive_input = {NULL, archive, 0};
    FUNCTION_MARKER(0x80036600, "SLUS_004.02");
    primary = stage_scene_floor_storage();
    mode = match_control.session.mode;
    if (mode == 7)
    {
        archive_input = work_memory_get_base();
        archive = archive_input.address;
        section_count = 3;
    }
    else if (mode == 8)
    {
        extra = force_init_stage();
        section_count = extra ? 4 : 3;
    }
    else if (resource_cache_changed(16, 0) && (sint16)game_flow.scr != 6)
    {
        section_count = 2;
    }
    else
    {
        section_count = 0;
    }

    if (section_count)
    {
        if (mode != 7 && !archive)
            archive = actor_motion_reserve_first();
        file = stage_selection.stage + 34;
        if (mode != 7)
        {
            ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
            uint32 offset = archive - storage.address;
            uint32 bytes = resource_file_size(file);

            if (!storage.data || offset > storage.size || bytes > storage.size - offset)
                abort();
            // retain the native view when loading directly into shared motion storage
            archive_input = (ACTOR_RESOURCE_INPUT){storage.data + offset, archive, storage.size - offset};
        }
        if (mode != 7 && file - 34 < 20 && work_memory.animation_banks.encoded_base && archive >= work_memory.animation_banks.encoded_base && archive - work_memory.animation_banks.encoded_base < actor_motion_reserved_storage_size(0))
        {
            uint32 size = resource_file_size(file);
            uint32 idx;

            // use native staging when the pending motion load replaces the entire archive span
            for (idx = 0; idx < 2; ++idx)
            {
                const ACTOR_MOTION_REQUEST *request = &actor_motion.requests[idx];
                uint32 key = request->key;
                if (request->dirty && request->resource.encoded_base == archive && key < 21 && size <= resource_file_size(key + 74) && size <= actor_motion_reserved_storage_size(0) - (archive - work_memory.animation_banks.encoded_base))
                {
                    native_capacity = size;
                    native_data = malloc(size);
                    break;
                }
            }
        }
        archive_input.address = archive;
        resource_load_wait_to(native_data ? (ACTOR_RESOURCE_INPUT){0} : archive_input, file, native_data, native_capacity);
        resource_archive_sections(archive, resource_file_size(file), native_data ? native_data : (resource_file_size(file) <= archive_input.size ? archive_input.data : NULL), sections, section_count);
        if (mode == 7)
        {
            stage_scene_decode_floor(primary, sections[1].data, sections[1].size);
            ball_background_load(stage_selection.stage, sections[2].data, sections[2].size, sections[0].data, sections[0].size);
        }
        else if (mode == 8)
        {
            stage_scene_decode_floor(primary, sections[1].data, sections[1].size);
            if (extra)
                force_load_commands(sections[3].data, sections[3].size);
            tim_upload_indexed_archive(sections[0].data, sections[0].size);
            force_init_foreground(sections[2].data, sections[2].size);
        }
        else
        {
            tim_upload_sequence(sections[0].data, sections[0].size);
            stage_scene_decode_floor(primary, sections[1].data, sections[1].size);
            stage_scene_load_cfg(stage_selection.stage + 54);
        }
        free(native_data);
    }
    if (mode != 7 && mode != 8)
    {
        stage_scene_init_instances(stage_selection.stage, 0);
        resource_cache_changed(16, 1);
    }
    return stage_scene_select_renderer(((sint16)stage_selection.stage));
}

uint32 stage_scene_load_cached_resources(void)
{
    STAGE_FLOOR_DESCRIPTOR *dst;
    RESOURCE_ARCHIVE_SECTION sections[2];
    ACTOR_RESOURCE_INPUT buffer;
    uint32 selection;
    FUNCTION_MARKER(0x80036974, "SLUS_004.02");
    dst = stage_scene_floor_storage();
    buffer = work_memory_get_base();
    resource_cache_invalidate(31);
    selection = stage_selection.stage;
    resource_cache_set_requested(selection, 0xFFFFFFFF, 0xFFFFFFFF);
    if (resource_cache_changed(16, 0))
    {
        selection = stage_selection.stage;
        resource_load_wait(buffer, selection + 34);
        resource_archive_sections(buffer.address, resource_file_size(selection + 34), resource_file_size(selection + 34) <= buffer.size ? buffer.data : NULL, sections, 2);
        tim_upload_sequence(sections[0].data, sections[0].size);
        stage_scene_decode_floor(dst, sections[1].data, sections[1].size);
        selection = stage_selection.stage;
        stage_scene_load_cfg(selection + 54);
    }
    selection = stage_selection.stage;
    stage_scene_init_instances(selection, 0);
    selection = (sint16)stage_selection.stage;
    stage_scene_select_renderer(selection);
    return resource_cache_changed(16, 1);
}

uint32 stage_render_reserved_storage_size(void)
{
    FUNCTION_MARKER(0x8006D00C, "SLUS_004.02");
    return 0x41A0;
}

static uint32 stage_grid_divide(uint32 numerator, uint32 denominator)
{
    if (!denominator)
        return (sint32)numerator < 0 ? 1 : 0xFFFFFFFF;
    return ((sint64)(sint32)numerator / (sint32)denominator);
}

static uint32 stage_grid_sel_distance(const uint32 *table, uint32 ox, uint32 oy, uint32 x, uint32 y)
{
    uint32 delta_x = x - ox;
    uint32 delta_y;
    FUNCTION_MARKER(0x8006DEAC, "SLUS_004.02");
    if (!table[y * 6 + x])
        return 0x7FFF;
    delta_y = y - oy;
    if ((sint32)delta_x < 0)
        delta_x = 0 - delta_x;
    if ((sint32)delta_y < 0)
        delta_y = 0 - delta_y;
    return delta_x + delta_y;
}

static uint32 stage_grid_select_visible_cells(uint32 field_of_view, uint32 yaw, uint32 x, uint32 z, uint32 cell_width, uint32 *selection)
{
    uint32 idx;
    uint32 negative;
    uint32 lower;
    uint32 upper;
    uint32 angle;
    uint32 s;
    uint32 c;
    uint32 stride;
    uint32 x_offset;
    uint32 z_offset;
    uint32 x_step;
    uint32 z_step;
    uint32 cell_x;
    uint32 cell_z;
    /* Valid stage bounds guarantee both endpoint assignments */
    uint32 endpoint_x[2];
    uint32 endpoint_z[2];
    uint32 ray;
    uint32 row;
    uint32 column;
    uint32 end;
    uint32 fill;
    uint32 ox;
    uint32 oz;
    uint32 minimum;
    uint32 val;
    FUNCTION_MARKER(0x8006D95C, "SLUS_004.02");
    for (idx = 36; idx > 0; --idx)
        selection[idx - 1] = 0;
    negative = 0 - cell_width;
    lower = negative * 2;
    upper = cell_width * 2;
    if ((sint32)x < (sint32)lower)
        x = lower + negative;
    if ((sint32)x >= (sint32)upper)
        x = upper + cell_width - 1;
    if ((sint32)z < (sint32)lower)
        z = lower + negative;
    if ((sint32)z >= (sint32)upper)
        z = upper + cell_width - 1;
    for (ray = 0; ray < 2; ++ray)
    {
        uint32 half_angle = ((sint32)field_of_view >> 1);
        angle = 0 - yaw;
        angle = (ray ? angle + half_angle : angle - half_angle) & 4095;
        s = rsin(angle);
        stride = stage_scene.ray_step;
        c = rcos(angle);
        z_offset = z - stage_scene.cell_origin_z;
        x_offset = x - stage_scene.cell_origin_x;
        x_step = ((sint32)(stride * s) >> 15);
        z_step = ((sint32)(stride * c) >> 15);
        for (;;)
        {
            cell_x = stage_grid_divide(x_offset, cell_width);
            cell_z = stage_grid_divide(z_offset, cell_width);
            if (cell_x >= 6)
                break;
            x_offset += x_step;
            if (cell_z >= 6)
                break;
            endpoint_x[ray] = cell_x;
            endpoint_z[ray] = cell_z;
            idx = cell_z * 6 + cell_x;
            z_offset += z_step;
            selection[idx] = 1;
        }
    }
    cell_x = endpoint_x[0];
    cell_z = endpoint_z[0];
    for (;;)
    {
        if (cell_z == 5 && (sint32)cell_x < 5)
        {
            ++cell_x;
            selection[cell_x + 30] = 1;
            if (cell_x == endpoint_x[1] && endpoint_z[1] == 5)
                break;
        }
        if (cell_x == 5 && (sint32)cell_z > 0)
        {
            --cell_z;
            selection[cell_z * 6 + 5] = 1;
            if (cell_z == endpoint_z[1] && endpoint_x[1] == 5)
                break;
        }
        if (cell_z == 0 && (sint32)cell_x > 0)
        {
            --cell_x;
            selection[cell_x] = 1;
            if (cell_x == endpoint_x[1] && endpoint_z[1] == 0)
                break;
        }
        if (cell_x == 0 && (sint32)cell_z < 5)
        {
            ++cell_z;
            selection[cell_z * 6] = 1;
            if (cell_z == endpoint_z[1] && endpoint_x[1] == 0)
                break;
        }
    }
    for (row = 0; row < 6; ++row)
    {
        for (column = 0; column < 6; ++column)
        {
            if (selection[row * 6 + column] && column < 5)
            {
                for (end = 5; end > column; --end)
                {
                    if (selection[row * 6 + end])
                    {
                        for (fill = column; fill < end; ++fill)
                            selection[row * 6 + fill] = 1;
                    }
                }
            }
        }
    }
    ox = stage_grid_divide(x - stage_scene.cell_origin_x, cell_width);
    oz = stage_grid_divide(z - stage_scene.cell_origin_z, cell_width);
    selection[oz * 6 + ox] = 0xFFFFFFFE;
    minimum = 32767;
    val = stage_grid_sel_distance(selection, ox, oz, 2, 2);
    if ((sint32)val < (sint32)minimum)
        minimum = val;
    val = stage_grid_sel_distance(selection, ox, oz, 2, 3);
    if ((sint32)val < (sint32)minimum)
        minimum = val;
    val = stage_grid_sel_distance(selection, ox, oz, 3, 2);
    if ((sint32)val < (sint32)minimum)
        minimum = val;
    val = stage_grid_sel_distance(selection, ox, oz, 3, 3);
    if ((sint32)val < (sint32)minimum)
        minimum = val;
    for (row = 0; row < 6; ++row)
    {
        for (column = 0; column < 6; ++column)
        {
            if (selection[row * 6 + column])
            {
                val = stage_grid_sel_distance(selection, ox, oz, column, row);
                if ((sint32)minimum >= (sint32)val)
                    selection[row * 6 + column] = 0;
            }
        }
    }
    return 0;
}

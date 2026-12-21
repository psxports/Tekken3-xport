#include <stdlib.h>

#include "force.h"
#include "game_functions.h"
#include "hd.h"
#include "psx_gpu.h"

typedef struct FORCE_FOREGROUND
{
    uint32 columns;
    uint32 rows;
    uint32 scroll_divisor;
    uint32 bucket;
    uint32 angle;
    uint32 stage;
    uint16 tiles[80];
    uint16 pals[80];
} FORCE_FOREGROUND;

typedef struct FORCE_FOREGROUND_PACKETS
{
    SPRT sprs[2][35];
    DR_TPAGE commands[2][35];
    TILE mask[2];
    TILE bottom[2][3];
} FORCE_FOREGROUND_PACKETS;

static FORCE_FOREGROUND force_foreground;
static FORCE_FOREGROUND_PACKETS force_foreground_packets;

uint32 force_init_foreground(const uint8 *cfg, uint32 size)
{
    const uint8 *tiles;
    const uint8 *pals;
    uint32 stage;
    uint32 width;
    uint32 height;
    uint32 cells;
    uint32 cell;
    uint32 buffer;
    uint32 row;
    uint32 idx;
    SPRT *spr;
    TILE *mask;

    FUNCTION_MARKER(0x800B4660, "SLUS_004.02-BNS-logical-02");
    if (!gpu_register_packet_range(&force_foreground_packets, (uint32)sizeof(force_foreground_packets)))
        abort();
    if (size < 4)
        abort();
    width = (uint32)cfg[0] | ((uint32)cfg[1] << 8);
    height = (uint32)cfg[2] | ((uint32)cfg[3] << 8);
    cells = width * height;
    if (width < 3 || height == 0 || height > 5 || cells > sizeof(force_foreground.tiles) / sizeof(force_foreground.tiles[0]) || cells > (size - 4) / 4)
        abort();
    stage = stage_selection.stage - 15;
    force_foreground.stage = stage;
    force_foreground.columns = width;
    force_foreground.rows = height;
    tiles = cfg + 4;
    pals = tiles + cells * 2;
    for (cell = 0; cell < cells; ++cell)
    {
        force_foreground.tiles[cell] = (uint16)((uint32)tiles[0] | ((uint32)tiles[1] << 8));
        force_foreground.pals[cell] = (uint16)((uint32)pals[0] | ((uint32)pals[1] << 8));
        tiles += 2;
        pals += 2;
    }
    force_foreground.scroll_divisor = 20;
    if (stage == 3)
    {
        force_foreground.angle = (216);
        force_foreground.bucket = (1022);
    }
    else
    {
        force_foreground.angle = (0);
        force_foreground.bucket = (1008);
    }
    if (force_script.boss_stage)
        force_foreground.bucket = (1008);
    for (buffer = 0; buffer < 2; ++buffer)
    {
        spr = force_foreground_packets.sprs[buffer];
        if (((sint32)force_foreground.rows) > 0)
        {
            row = 0;
            do
            {
                for (idx = 0; idx < 7; ++idx)
                {
                    spr->rgbc.r = (uint8)128;
                    spr->rgbc.g = (uint8)128;
                    spr->rgbc.b = (uint8)128;
                    spr->w = (sint16)64;
                    spr->h = (sint16)64;
                    setShadeTex(spr, 1);
                    setSprt(spr);
                    ++spr;
                }
                ++row;
            } while ((sint32)row < ((sint32)force_foreground.rows));
        }
        if (force_foreground.stage == 3 || force_script.boss_stage)
        {
            mask = &force_foreground_packets.mask[buffer];
            if (!force_script.boss_stage)
            {
                mask->w = (sint16)272;
                mask->h = (sint16)100;
            }
            mask->p[0].x = (sint16)0;
            mask->p[0].y = (sint16)20;
            mask->rgbc.r = (uint8)0;
            mask->rgbc.g = (uint8)0;
            mask->rgbc.b = (uint8)0;
            setTile(mask);
            for (idx = 0; idx < 3; ++idx)
            {
                mask = &force_foreground_packets.bottom[buffer][idx];
                mask->rgbc.r = (uint8)0;
                mask->rgbc.g = (uint8)0;
                mask->rgbc.b = (uint8)0;
                mask->w = (sint16)64;
                mask->h = (sint16)32;
                setTile(mask);
            }
        }
    }
    HD_FORCE_FOREGROUND_SOURCE source = {.tiles = force_foreground.tiles, .pals = force_foreground.pals, .columns = force_foreground.columns, .rows = force_foreground.rows, .stage = force_foreground.stage, .boss = force_script.boss_stage, .bucket = force_foreground.bucket, .scroll_divisor = force_foreground.scroll_divisor, .cosine = (float)rcos(force_foreground.angle & 0xfff) / 4096.0f, .sine = (float)rsin(force_foreground.angle & 0xfff) / 4096.0f};

    hd_prepare_force_foreground(&source);
    force_court.proj_x = (0);
    return 0x800B0000;
}

uint32 force_draw_foreground(void)
{
    WORK_ORDERING_TABLE *owner_header;
    VECTOR input;
    VECTOR rotated;
    SVECTOR origin = {0};
    MATRIX matrix;
    sint32 scr;
    sint32 proj;
    sint32 flags;
    uint32 buffer;
    uint32 numerator;
    uint32 divisor;
    uint32 quotient;
    uint32 span;
    uint32 offset;
    uint32 columns;
    uint32 base_y;
    uint32 first_column;
    void *packet;
    TILE *mask;
    uint32 bucket;
    uint32 *ordering;
    DR_TPAGE *command_cursor;
    SPRT *spr_cursor;
    uint32 angle;
    uint32 c;
    uint32 s;
    uint32 slope;
    uint32 x_start;
    uint32 row_y;
    uint32 row;
    uint32 bottom_count = 0;
    sint32 height;
    FUNCTION_MARKER(0x800B4914, "SLUS_004.02-BNS-logical-02");
    input.vx = camera_state.transform.data.pos.x;
    input.vy = camera_state.transform.data.pos.y;
    input.vz = camera_state.transform.data.pos.z;
    buffer = frame_clock.draw_bank;
    ApplyMatrixLV(&camera_state.matrix.data, &input, &rotated);
    numerator = rotated.vx;
    divisor = force_foreground.scroll_divisor;
    quotient = camera_divide(numerator, divisor);
    columns = force_foreground.columns;
    span = columns << 6;
    offset = quotient - camera_divide(quotient, span) * span;
    force_court.proj_x = (numerator);
    if ((sint32)offset < 0)
        offset += span;
    actor_pose_build_scene_rotation(&origin, &matrix);
    matrix.t[1] = 0;
    numerator = (camera_state.transform.data.pos.x);
    matrix.t[2] = 2500;
    matrix.t[0] = numerator;
    actor_render_set_composed_gte_matrix(&camera_state.matrix.data, &matrix);
    RotTransPers(&origin, &scr, &proj, &flags);
    height = (force_foreground.rows);
    base_y = (uint32)(scr >> 16) - ((uint32)height << 6);
    first_column = ((sint32)offset / 64);
    const HD_FORCE_FOREGROUND_PACKETS native_packets = {
        .data = {force_foreground_packets.sprs[buffer],         force_foreground_packets.commands[buffer],         &force_foreground_packets.mask[buffer],        force_foreground_packets.bottom[buffer]        },
          .bytes = {sizeof(force_foreground_packets.sprs[buffer]), sizeof(force_foreground_packets.commands[buffer]), sizeof(force_foreground_packets.mask[buffer]), sizeof(force_foreground_packets.bottom[buffer])}
    };

    hd_capture_force_foreground(&camera_state.matrix.data, &input, buffer, &native_packets);
    if (force_foreground.stage == 3 || force_script.boss_stage)
    {
        if (force_script.boss_stage)
        {
            mask = &force_foreground_packets.mask[frame_clock.draw_bank];
            mask->w = (sint16)368;
            mask->h = (sint16)((uint32)(scr >> 16) - 16);
        }
        mask = &force_foreground_packets.mask[frame_clock.draw_bank];
        owner_header = work_memory.ordering_table;
        bucket = force_foreground.bucket;
        ordering = graphics_game_ordering_entry(owner_header, bucket + 1);
        AddPrim(ordering, mask);
        if (force_script.boss_stage)
            return 0x800B0000;
    }
    command_cursor = force_foreground_packets.commands[buffer];
    spr_cursor = force_foreground_packets.sprs[buffer];
    angle = (force_foreground.angle & 0xFFF) << 1;
    c = rcos((angle) >> 1);
    quotient = camera_divide(0xC0000, c);
    s = rsin((angle) >> 1);
    slope = quotient * s;
    quotient = ((sint32)offset / 192);
    numerator = 0xB8000 - ((quotient * 192 - offset) << 12);
    quotient = camera_divide(numerator, c);
    x_start = ((first_column << 6) - offset) << 12;
    height = (force_foreground.rows);
    row_y = (base_y << 12) + quotient * s;
    if (height <= 0)
        return height;
    row = 0;
    do
    {
        uint32 column = first_column;
        uint32 x = x_start;
        uint32 y = row_y;
        uint32 cell;
        SPRT *spr = spr_cursor;
        DR_TPAGE *command = command_cursor;
        for (cell = 0; cell < 7; ++cell)
        {
            if ((sint32)y >= -262144 && (sint32)y <= 1966080)
            {
                uint32 remainder;
                uint32 tile_idx;
                uint32 tile;
                uint32 pal;
                uint32 page;
                columns = force_foreground.columns;
                remainder = column - camera_divide(column, columns) * columns;
                tile_idx = (remainder + row * columns) << 1;
                tile = force_foreground.tiles[tile_idx >> 1];
                pal = force_foreground.pals[tile_idx >> 1];
                spr->p[0].attr = (uint16)pal;
                spr->p[0].uv.u = (uint8)((tile & 3) << 6);
                spr->p[0].uv.v = (uint8)((tile << 4) & 0xC0);
                page = ((tile >> 8) & 16) | ((tile >> 8) & 15);
                spr->p[0].xy.x = (sint16)((uint32)((sint32)x / 4096));
                spr->p[0].xy.y = (sint16)((uint32)((sint32)y / 4096));
                ++spr_cursor;
                ++command_cursor;
                packet = spr;
                ++spr;
                owner_header = work_memory.ordering_table;
                bucket = force_foreground.bucket;
                ordering = graphics_game_ordering_entry(owner_header, bucket);
                AddPrim(ordering, packet);
                setlen(command, 1);
                command->code[0] = (page | 0xE1000200);
                packet = command;
                ++command;
                owner_header = work_memory.ordering_table;
                bucket = force_foreground.bucket;
                ordering = graphics_game_ordering_entry(owner_header, bucket);
                AddPrim(ordering, packet);
            }
            if (force_foreground.stage == 3 && row == force_foreground.rows - 1)
            {
                uint32 remainder;
                columns = force_foreground.columns;
                remainder = column - camera_divide(column, columns) * columns;
                if (!remainder)
                {
                    buffer = frame_clock.draw_bank;
                    mask = &force_foreground_packets.bottom[buffer][bottom_count];
                    mask->p[0].x = (sint16)((uint32)((sint32)x / 4096));
                    ++bottom_count;
                    mask->p[0].y = (sint16)((uint32)((sint32)y / 4096) + 64);
                    owner_header = work_memory.ordering_table;
                    bucket = force_foreground.bucket;
                    ordering = graphics_game_ordering_entry(owner_header, bucket);
                    AddPrim(ordering, mask);
                }
            }
            ++column;
            x += 0x40000;
            if ((sint32)column % 3 == 0)
                y -= slope;
        }
        ++row;
        height = (force_foreground.rows);
        row_y += 0x40000;
    } while ((sint32)row < height);
    return 0;
}

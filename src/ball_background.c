#include <stdlib.h>

#include "ball_background.h"
#include "hd.h"
#include "game_functions.h"
#include "psx_gpu.h"

enum
{
    BALL_BACKGROUND_COLUMNS = 15,
    BALL_BACKGROUND_ROWS = 8,
    BALL_BACKGROUND_PACKETS = BALL_BACKGROUND_COLUMNS * BALL_BACKGROUND_ROWS,
    BALL_BACKGROUND_MAP_WIDTH = 32,
    BALL_BACKGROUND_MAP_CELLS = BALL_BACKGROUND_MAP_WIDTH * BALL_BACKGROUND_ROWS,
    BALL_BACKGROUND_MAP_BYTES = 4 + BALL_BACKGROUND_MAP_CELLS * 4
};

typedef struct
{
    uint32 width;
    uint32 height;
    uint16 tiles[BALL_BACKGROUND_MAP_CELLS];
    uint16 pals[BALL_BACKGROUND_MAP_CELLS];
    uint32 world_scale;
    uint32 last_result;
    uint32 origin_yaw;
} BALL_BACKGROUND;

static BALL_BACKGROUND ball_background;

static struct
{
    SPRT sprs[2][BALL_BACKGROUND_PACKETS];
    DR_TPAGE pages[2][BALL_BACKGROUND_PACKETS];
    TILE clips[2];
} ball_background_packets;

static void ball_background_load_map(const uint8 *data, uint32 size)
{
    const uint8 *tile;
    const uint8 *pal;
    uint32 cell;

    if (size != BALL_BACKGROUND_MAP_BYTES)
        abort();
    if (data[0] != BALL_BACKGROUND_MAP_WIDTH || data[1] != 0 || data[2] != BALL_BACKGROUND_ROWS || data[3] != 0)
        abort();
    ball_background.width = BALL_BACKGROUND_MAP_WIDTH;
    ball_background.height = BALL_BACKGROUND_ROWS;
    tile = data + 4;
    pal = tile + BALL_BACKGROUND_MAP_CELLS * 2;
    for (cell = 0; cell < BALL_BACKGROUND_MAP_CELLS; ++cell)
    {
        ball_background.tiles[cell] = (uint16)((uint32)tile[0] | ((uint32)tile[1] << 8));
        ball_background.pals[cell] = (uint16)((uint32)pal[0] | ((uint32)pal[1] << 8));
        tile += 2;
        pal += 2;
    }
    ball_background.world_scale = 96;
    hd_prepare_ball_background(ball_background.tiles, ball_background.pals, ball_background.world_scale);
}

uint32 ball_background_load(uint32 stage, const uint8 *map, uint32 map_size, const uint8 *texs, uint32 tex_size)
{
    uint32 idx;
    uint32 buffer;
    uint32 row;

    FUNCTION_MARKER(0x800B5800, "SLUS_004.02-BNS-logical-03");
    ball_background_load_map(map, map_size);
    if (!gpu_register_packet_range(&ball_background_packets, (uint32)sizeof(ball_background_packets)))
        abort();
    tim_upload_indexed_archive(texs, tex_size);
    for (buffer = 0; buffer < 2; ++buffer)
    {
        TILE *clip = &ball_background_packets.clips[buffer];
        if ((sint32)ball_background.height > 0)
        {
            row = 0;
            do
            {
                for (idx = 0; idx < BALL_BACKGROUND_COLUMNS; ++idx)
                {
                    SPRT *spr = &ball_background_packets.sprs[buffer][row * BALL_BACKGROUND_COLUMNS + idx];
                    setRGB0(spr, 128, 128, 128);
                    spr->w = 32;
                    spr->h = 32;
                    setShadeTex(spr, 1);
                    setSprt(spr);
                }
                ++row;
            } while ((sint32)row < (sint32)ball_background.height);
        }
        setRGB0(clip, 33, 58, 148);
        clip->p[0].x = render_viewport.x;
        clip->p[0].y = render_viewport.y;
        setTile(clip);
    }
    if (match_control.session.selection_status)
        return stage_scene_init_background(stage);
    return 0;
}

uint32 ball_background_draw(void)
{
    VECTOR input;
    VECTOR t;
    MATRIX matrix;
    SVECTOR angles;
    sint32 scr;
    sint32 proj;
    sint32 flags;
    uint32 state;
    uint32 s;
    uint32 c;
    uint32 val;
    uint32 other;
    uint32 divisor;
    uint32 quotient;
    uint32 offset;
    uint32 column_start;
    uint32 bank;
    TILE *clip;
    uint32 width;
    uint32 *ordering;
    uint32 row;
    uint32 column;
    uint32 x_start;
    uint32 x;
    uint32 y;
    uint32 tile;
    uint32 pal;
    uint32 tex_page;
    uint32 culled;
    uint32 emitted = 0;
    FUNCTION_MARKER(0x800B5A48, "SLUS_004.02-BNS-logical-03");
    state = match_control.session.variant.result.player[0].word;
    if (state == 1)
        return 1;
    val = ball_background.last_result;
    if (state != val)
    {
        val = (camera_state.transform.data.yaw);
        ball_background.origin_yaw = (val);
    }
    val = (camera_state.transform.data.yaw);
    input.vz = ((uint32)(camera_state.transform.data.pos.z));
    val = (val & 0xFFF) << 1;
    c = (uint16)rcos(val >> 1);
    s = (uint16)rsin(val >> 1);
    input.vx = ((uint32)(camera_state.transform.data.pos.x));
    input.vy = ((uint32)(camera_state.transform.data.pos.y));
    ball_background.last_result = (state);
    bank = frame_clock.draw_bank;
    ApplyMatrixLV(&camera_state.matrix.data, &input, &t);
    val = (uint32)t.vx * (uint32)(sint32)(sint16)c;
    other = (uint32)t.vz * (uint32)(sint32)(sint16)s;
    divisor = ball_background.world_scale;
    val = camera_divide(val + other, divisor);
    other = ball_background.origin_yaw;
    other -= (uint32)camera_state.transform.data.yaw;
    other = ((sint32)other >> 1);
    offset = (uint32)((sint32)val >> 12) + other;
    divisor = ball_background.width << 5;
    quotient = camera_divide(offset, divisor);
    offset -= quotient * divisor;
    if ((sint32)offset < 0)
        offset += divisor;
    val = ((sint32)offset / 32);
    column_start = val + 2;
    other = round_state.phase;
    if (other == 2 && match_control.session.variant.result.player[0].word)
    {
        column_start = val + 16;
    }
    else if ((sint32)round_state.phase >= 3)
    {
        column_start += 8;
    }
    const HD_FORCE_FOREGROUND_PACKETS native_packets = {
        .data = {ball_background_packets.sprs[bank],         ball_background_packets.pages[bank],         &ball_background_packets.clips[bank],        NULL},
          .bytes = {sizeof(ball_background_packets.sprs[bank]), sizeof(ball_background_packets.pages[bank]), sizeof(ball_background_packets.clips[bank]), 0   }
    };

    hd_capture_ball_background(&camera_state.matrix.data, &input, camera_state.transform.data.yaw, (sint32)ball_background.origin_yaw, column_start - (offset / 32), bank, &native_packets);
    angles.vz = 0;
    angles.vy = 0;
    angles.vx = 0;
    actor_pose_build_scene_rotation(&angles, &matrix);
    matrix.t[1] = 256;
    val = (uint32)(sint32)(sint16)s * 6656;
    other = (camera_state.transform.data.pos.x);
    matrix.t[0] = (sint32)(other - val) >> 12;
    val = (uint32)(sint32)(sint16)c * 6656;
    other = (camera_state.transform.data.pos.z);
    matrix.t[2] = (sint32)(other + val) >> 12;
    actor_render_set_composed_gte_matrix(&camera_state.matrix.data, &matrix);
    RotTransPers(&angles, &scr, &proj, &flags);
    val = ball_background.height;
    y = (uint32)((sint32)(sint16)((uint32)scr >> 16)) - (val << 5);
    other = render_viewport.h;
    clip = &ball_background_packets.clips[bank];
    width = ((uint16)render_viewport.w);
    if ((sint32)y < (sint32)other)
    {
        clip->h = ((uint16)y);
        clip->w = ((uint16)width);
    }
    else
    {
        clip->w = ((uint16)width);
        other = ((uint16)render_viewport.h);
        clip->h = ((uint16)other);
    }
    val = ((sint32)offset / 32);
    x_start = ((val << 5) - offset) << 12;
    y <<= 12;
    ordering = graphics_game_ordering_entry(work_memory.ordering_table, 0xFC0 / 4);
    other = ball_background.height;
    row = 0;
    if ((sint32)other > 0)
    {
        do
        {
            culled = (sint32)y < -131072 || (sint32)y > 1966080;
            x = x_start;
            for (column = 0; column < BALL_BACKGROUND_COLUMNS; ++column)
            {
                if (!culled)
                {
                    SPRT *spr_packet;
                    DR_TPAGE *page_packet;
                    divisor = ball_background.width;
                    val = column_start + column;
                    quotient = camera_divide(val, divisor);
                    val -= quotient * divisor;
                    val += row * divisor;
                    tile = ball_background.tiles[val];
                    pal = ball_background.pals[val];
                    spr_packet = &ball_background_packets.sprs[bank][emitted];
                    spr_packet->p[0].attr = (uint16)pal;
                    spr_packet->p[0].uv.u = (uint8)((tile & 7) << 5);
                    spr_packet->p[0].uv.v = (uint8)((tile << 2) & 0xE0);
                    tex_page = (tile >> 8) & 0x1F;
                    spr_packet->p[0].xy.x = (sint16)((sint32)x / 4096);
                    spr_packet->p[0].xy.y = (sint16)((sint32)y / 4096);
                    AddPrim(ordering, spr_packet);
                    page_packet = &ball_background_packets.pages[bank][emitted];
                    setlen(page_packet, 1);
                    page_packet->code[0] = tex_page | 0xE1000200;
                    AddPrim(ordering, page_packet);
                    ++emitted;
                }
                x += 0x20000;
            }
            ++row;
            other = ball_background.height;
            y += 0x20000;
        } while ((sint32)row < (sint32)other);
    }
    ordering = graphics_game_ordering_entry(work_memory.ordering_table, 0xFF8 / 4);
    AddPrim(ordering, clip);
    return *ordering;
}

void ball_background_reset_history(void)
{
    ball_background.last_result = 1;
}

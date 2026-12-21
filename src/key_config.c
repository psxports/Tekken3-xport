#include <string.h>

#include "game_functions.h"
#include "psx_gpu.h"
#include "hd.h"

typedef struct KEY_CONFIG_PROFILE
{
    uint16 button_mask;
    uint8 binding_idx;
    uint8 depth;
    uint16 coords[8];
    uint32 color;
} KEY_CONFIG_PROFILE;

const uint16 key_config_saved_button_masks[256] = {
    128,  16,   64,  32, 144,   96,    192,   48,    160,   80,    1,     4,  0,     0,     256,   0,     0,     2048,  4096, 8192, 16384, 32768, 3084,  3084,  769,   2,    20302, 21792, 17747, 0,     8224,  21587, 20549, 0, 19276, 21035, 80,    0,   20556, 21035, 75,    0,   20562, 21035, 75,    0,   20556, 19499, 75,    0,   19276, 21035, 75,    0,     20556, 21035, 80,   0,    19282, 0,    19276, 0, 20562, 0,     20556, 0, 28709, 25381, 26149, 18469, 22053, 29477, 0,     0,    48, 140, 136,   140, 44,    156, 140,   156, 138,   214, 150,   230,   132,   244,   120,   226,  52,  144, 132,   144,   48,    158,   136,   158,   134,  214,   146,  230,   128,   244, 116,   226, 25381, 26149, 18469, 22053, 17747, 21588, 20041, 71,    17753, 83, 20000, 79,   25381, 26149, 18469, 22053, 18774, 21058, 21569, 20297, 8270,  8224,
    9504, 9571, 115, 0,  25381, 26149, 18469, 22053, 17732, 16710, 19541, 84, 25381, 26149, 18469, 22053, 22597, 21577, 0,    0,    25381, 26149, 18469, 22053, 17739, 8281, 20291, 17998, 18249, 21077, 21569, 20297, 78,    0, 14373, 100,   14117, 100, 13861, 100,   13605, 100, 13349, 100,   13093, 100, 12837, 100,   12581, 100, 25381, 26149, 18469, 22053, 0,     0,     8224, 8224, 8224,  8224, 0,     0, 8224,  12320, 9509,  0, 12576, 12336, 9509,  0,     12837, 11876, 12581, 9592, 37, 0,   18516, 0,   17490, 0,   17486, 0,   21587, 0,   25381, 26149, 18469, 22053, 12837, 9572, 115, 0,   25381, 26149, 18469, 22053, 12325, 25650, 9511, 12848, 8804, 12325, 25650, 0,   18775, 78,  18775, 21326, 0,     0,     25381, 26149, 18469, 22053, 29477, 0,  18775, 8270, 22081, 21061, 18241, 8261,  16708, 16724, 0,     0,     18499, 21057,
};

const uint8 key_config_default_bindings[8] = {12, 12, 12, 12, 1, 3, 2, 0};

static const KEY_CONFIG_PROFILE key_config_profiles[8] = {
    {1,   0, 0, {18, 90, 105, 74, 30, 22, 0, 0},   14737632},
    {2,   1, 0, {103, 90, 16, 74, 29, 22, 60, 0},  14737632},
    {4,   2, 1, {14, 114, 105, 74, 26, 22, 0, 0},  14737632},
    {8,   3, 1, {107, 114, 16, 74, 33, 22, 60, 0}, 14737632},
    {16,  4, 1, {90, 278, 16, 74, 0, 0, 60, 0},    8452096 },
    {32,  5, 0, {98, 304, 16, 74, 0, 0, 60, 0},    16632   },
    {64,  6, 0, {30, 304, 16, 74, 60, 0, 60, 0},   16285760},
    {128, 7, 1, {22, 278, 16, 74, 60, 0, 60, 0},   16269560},
};

KEY_CONFIG_PLAYER key_config_players[2];

typedef struct KEY_CONFIG_VISUAL
{
    float x, y, ox, oy, expanded_x, expanded_y;
    float label_x, label_y, expanded_label_x, expanded_label_y, factor;
    uint8 valid;
} KEY_CONFIG_VISUAL;

static KEY_CONFIG_VISUAL key_config_before[2][8];

static KEY_CONFIG_VISUAL key_config_visual(const KEY_CONFIG_PLAYER *state, const KEY_CONFIG_BINDING *row)
{
    return (KEY_CONFIG_VISUAL){(float)(sint32)state->x, (float)(sint32)state->y, (float)(sint32)row->ox, (float)(sint32)row->oy, (float)(sint32)row->expanded_x, (float)(sint32)row->expanded_y, (float)(sint32)row->label_x, (float)(sint32)row->label_y, (float)(sint32)row->expanded_label_x, (float)(sint32)row->expanded_label_y, (float)row->expansion, 1};
}

static float key_config_visual_pos(float first, float target, float factor)
{
    return first + (target - first) * factor / 8.0f;
}

static void key_config_visual_rect(const void *packet, float bx, float by, float bw, float bh, float x, float y, float width, float height)
{
    const float before[4][2] = {
        {bx,      by     },
        {bx + bw, by     },
        {bx,      by + bh},
        {bx + bw, by + bh},
    };
    const float current[4][2] = {
        {x,         y         },
        {x + width, y         },
        {x,         y + height},
        {x + width, y + height},
    };

    hd_ui_vertices_motion(packet, before, current);
}

uint32 key_config_initialize(void)
{
    uint32 pad;
    KEY_CONFIG_PLAYER *state;
    KEY_CONFIG_BINDING *row;
    const KEY_CONFIG_PROFILE *src;
    uint32 idx;
    uint32 field;
    uint16 *output;
    const uint16 *input;
    const uint8 *saved_mapping;
    uint32 val;

    FUNCTION_MARKER(0x800DF3D0, "SLUS_004.02-BNS-logical-05");
    for (pad = 0; pad < 2; ++pad)
    {
        state = &key_config_players[pad];
        state->pad = (pad);
        state->menu_row = (0);
        state->input_activated = (0);
        state->x = (pad * 184);
        state->y = (0);
        state->busy = (0);
        state->device_kind = (0);
        row = state->bindings;
        src = key_config_profiles;
        for (idx = 0; idx < 8; ++idx)
        {
            key_config_before[pad][idx].valid = 0;
            row->phase = (0);
            row->expansion = (0);
            val = src->button_mask;
            row->button_mask = (val);
            val = src->binding_idx;
            row->binding_idx = (val);
            val = src->depth;
            row->depth = (val);
            for (field = 0; field < 8; ++field)
            {
                val = src->coords[field];
                switch (field)
                {
                    case 0:
                        row->ox = (val);
                        break;
                    case 1:
                        row->oy = (val);
                        break;
                    case 2:
                        row->expanded_x = (val);
                        break;
                    case 3:
                        row->expanded_y = (val);
                        break;
                    case 4:
                        row->label_x = (val);
                        break;
                    case 5:
                        row->label_y = (val);
                        break;
                    case 6:
                        row->expanded_label_x = (val);
                        break;
                    case 7:
                        row->expanded_label_y = (val);
                        break;
                }
            }
            val = src->color;
            row->color = (val);
            ++row;
            ++src;
        }
        output = pad_input.mapping[pad];
        saved_mapping = game_settings.bindings[pad];
        for (idx = 0; idx < 8; ++idx)
        {
            val = (*saved_mapping);
            ++saved_mapping;
            val = key_config_saved_button_masks[val];
            *output = val;
            ++output;
        }
        input = key_config_saved_button_masks + 14;
        for (idx = 0; idx < 8; ++idx)
        {
            val = *input;
            ++input;
            *output = val;
            ++output;
        }
    }
    return 0;
}

uint32 key_config_apply_mapping(uint32 pad)
{
    uint16 *dst;
    const uint16 *src;
    const uint8 *saved_mapping;
    uint32 idx;
    uint32 code;
    uint32 val;

    FUNCTION_MARKER(0x800DE198, "SLUS_004.02-BNS-logical-05");
    dst = pad_input.mapping[pad];
    saved_mapping = game_settings.bindings[pad];
    for (idx = 0; idx < 8; ++idx)
    {
        code = (*saved_mapping++);
        val = key_config_saved_button_masks[code];
        *dst = val;
        ++dst;
    }
    src = key_config_saved_button_masks + 14;
    for (idx = 0; idx < 8; ++idx)
    {
        val = *src;
        ++src;
        *dst = val;
        ++dst;
    }
    return 0;
}

static uint32 key_config_draw_controls(KEY_CONFIG_PLAYER *state, uint32 selected, uint32 incoming_expanded, uint32 incoming_depth);

static const uint8 key_config_button_text[80] = {78, 79, 32, 85, 83, 69, 0, 0, 32, 32, 83, 84, 69, 80, 0, 0, 76, 75, 43, 82, 80, 0, 0, 0, 76, 80, 43, 82, 75, 0, 0, 0, 82, 80, 43, 82, 75, 0, 0, 0, 76, 80, 43, 76, 75, 0, 0, 0, 76, 75, 43, 82, 75, 0, 0, 0, 76, 80, 43, 82, 80, 0, 0, 0, 82, 75, 0, 0, 76, 75, 0, 0, 82, 80, 0, 0, 76, 80, 0, 0};

static const uint8 *const key_config_button_labels[13] = {key_config_button_text + 76, key_config_button_text + 72, key_config_button_text + 68, key_config_button_text + 64, key_config_button_text + 56, key_config_button_text + 48, key_config_button_text + 40, key_config_button_text + 32, key_config_button_text + 24, key_config_button_text + 16, key_config_button_text + 8, key_config_button_text + 8, key_config_button_text + 0};

static const uint8 *const key_config_rumble_labels[2] = {(const uint8 *)" NO", (const uint8 *)"YES"};

static const uint8 key_config_format_button[13] = "%p%c%f%H%V%s";

static const uint8 key_config_format_setting[16] = "%c%f%H%VSETTING";

static const uint8 key_config_format_rumble[26] = "%c%f%H%VVIBRATION    %c%s";

static const uint8 key_config_format_reset[16] = "%c%f%H%VDEFAULT";

static const uint8 key_config_format_exit[13] = "%c%f%H%VEXIT";

static const uint8 key_config_format_title[26] = "%c%f%H%VKEY CONFIGURATION";

static const uint16 key_config_binding_endpoints[2][8][2] = {
    {{48, 140}, {136, 140}, {44, 156}, {140, 156}, {138, 214}, {150, 230}, {132, 244}, {120, 226}},
    {{52, 144}, {132, 144}, {48, 158}, {136, 158}, {134, 214}, {146, 230}, {128, 244}, {116, 226}},
};

static uint32 key_config_draw_button(uint32 x, uint32 y, uint32 code, uint32 depth, uint32 highlighted, uint32 used_mask)
{
    uint32 color;
    uint32 tex;
    uint32 packet;
    uint32 *ordering_entry;
    const uint8 *text;
    uint32 width;
    uint32 result;

    FUNCTION_MARKER(0x800DE21C, "SLUS_004.02-BNS-logical-05");
    if ((sint32)code >= 13)
        return 0;
    color = 5;
    if (highlighted == 0)
        color = (used_mask & (1u << (code & 31))) != 0 ? 10 : 6;
    if (code == 11 || code == 10)
    {
        tex = ((color | 0x7E10) << 16) | (code == 11 ? 0x8A : 0x80);
        packet = work_memory.packet_cursor;
        ordering_entry = graphics_ui_ordering_entry(0);
        packet = graphics_append_native_four_word_packet(ordering_entry + depth, packet, 0x65000000, ((x + 8) & 0xFFFF) | ((y + 3) << 16), 0x0010000A, tex);
        ordering_entry = graphics_ui_ordering_entry(0);
        work_memory.packet_cursor = packet;
        packet = graphics_append_native_draw_mode(ordering_entry + depth, packet, 11);
        work_memory.packet_cursor = packet;
    }
    text = key_config_button_labels[code];
    width = (uint32)strlen((const char *)text) * 9;
    text_render_with_page(key_config_format_button, 0, depth, color, 0, x - ((uint32)((sint32)width >> 1) - 32), y + 3, text);
    result = 0x800B0000;
    if (highlighted != 0)
    {
        color = graphics_triangle_wave(frame_clock.sampled_tick << 4);
        color = graphics_scale_rgb(0xFF4020, (color >> 1) + 128);
        packet = work_memory.packet_cursor;
        ordering_entry = graphics_ui_ordering_entry(0);
        result = graphics_append_native_three_word_packet(ordering_entry + depth, packet, color | 0x60000000, ((x + 1) & 0xFFFF) | ((y + 2) << 16), 0x0012003E);
        work_memory.packet_cursor = result;
    }
    return result;
}

static uint32 key_config_interpolate_pos(uint32 cur, uint32 target, uint32 factor)
{
    uint32 difference;
    uint32 step;

    if ((sint32)cur < (sint32)target)
    {
        difference = target - cur;
        step = ((sint32)(difference * factor) >> 3);
        return cur + step;
    }
    difference = cur - target;
    step = ((sint32)(difference * factor) >> 3);
    return cur - step;
}

static uint32 key_config_draw_binding(KEY_CONFIG_PLAYER *state, KEY_CONFIG_BINDING *row, uint32 incoming_expanded, uint32 incoming_depth, uint32 *next_expanded)
{
    uint32 kind;
    uint32 expanded;
    uint32 depth;
    uint32 identity;
    uint32 row_idx;
    uint32 used_mask;
    uint32 mapped;
    uint32 idx;
    uint32 code;
    uint32 highlighted;
    uint32 item_depth;
    uint32 cur;
    uint32 target;
    uint32 factor;
    uint32 local_x;
    uint32 local_y;
    uint32 base_x;
    uint32 base_y;
    uint32 x;
    uint32 y;
    uint32 height;
    uint32 color;
    uint32 packet;
    uint32 *ordering_entry;
    uint32 device_type;
    const uint16 *endpoints;
    uint32 target_x;
    uint32 target_y;
    uint32 endpoint;

    FUNCTION_MARKER(0x800DE42C, "SLUS_004.02-BNS-logical-05");
    KEY_CONFIG_VISUAL current = key_config_visual(state, row);
    KEY_CONFIG_VISUAL before = key_config_before[state->pad][row->binding_idx];

    if (!before.valid)
        before = current;
    kind = row->phase;
    expanded = incoming_expanded;
    depth = incoming_depth;
    if (kind == 0)
    {
        depth = row->depth;
        expanded = 0;
    }
    else if (kind == 1 || kind == 2)
    {
        depth = 4;
        expanded = 1;
    }
    else if (kind == 3)
    {
        depth = 3;
        expanded = 0;
    }
    identity = state->pad;
    row_idx = row->binding_idx;
    used_mask = state->used_bindings;
    mapped = game_settings.bindings[identity][row_idx];
    for (idx = 0; idx < (expanded != 0 ? 13u : 1u); ++idx)
    {
        code = expanded != 0 ? idx : mapped;
        highlighted = expanded != 0 && code == mapped;
        item_depth = depth + highlighted;
        cur = row->ox;
        target = row->expanded_x;
        factor = row->expansion;
        local_x = key_config_interpolate_pos(cur, target, factor);
        if (expanded != 0)
        {
            cur = row->oy;
            base_x = state->x;
        }
        else
        {
            base_x = state->x;
            cur = row->oy;
        }
        target = row->expanded_y;
        factor = row->expansion;
        x = base_x + local_x;
        local_y = key_config_interpolate_pos(cur, target + code * 18, factor);
        base_y = state->y;
        float native_x = current.x + key_config_visual_pos(current.ox, current.expanded_x, current.factor);
        float native_y = current.y + key_config_visual_pos(current.oy, current.expanded_y + code * 18.0f, current.factor);
        float old_x = before.x + key_config_visual_pos(before.ox, before.expanded_x, before.factor);
        float old_y = before.y + key_config_visual_pos(before.oy, before.expanded_y + code * 18.0f, before.factor);

        hd_ui_translate(native_x - (sint16)x, native_y - (sint16)(base_y + local_y), old_x - native_x, old_y - native_y);
        key_config_draw_button(x, base_y + local_y, code, item_depth, highlighted, expanded != 0 ? used_mask : 0);
        hd_ui_translate(0.0f, 0.0f, 0.0f, 0.0f);
    }
    cur = row->ox;
    target = row->expanded_x;
    factor = row->expansion;
    local_x = key_config_interpolate_pos(cur, target, factor);
    cur = row->oy;
    base_x = state->x;
    target = row->expanded_y;
    factor = row->expansion;
    x = base_x + local_x;
    local_y = key_config_interpolate_pos(cur, target, factor);
    factor = row->expansion;
    packet = work_memory.packet_cursor;
    ordering_entry = graphics_ui_ordering_entry(0);
    base_y = state->y;
    y = base_y + local_y;
    height = ((sint32)(factor * 216) >> 3);
    float native_x = current.x + key_config_visual_pos(current.ox, current.expanded_x, current.factor);
    float native_y = current.y + key_config_visual_pos(current.oy, current.expanded_y, current.factor);
    float old_x = before.x + key_config_visual_pos(before.ox, before.expanded_x, before.factor);
    float old_y = before.y + key_config_visual_pos(before.oy, before.expanded_y, before.factor);

    color = row->color;
    packet = graphics_append_native_three_word_packet(ordering_entry + depth, packet, 0x60000000, ((x + 1) & 0xFFFF) | ((y + 2) << 16), ((height + 18) << 16) | 62);
    key_config_visual_rect(ui_packet_read(packet - sizeof(TILE), sizeof(TILE)), old_x + 1.0f, old_y + 2.0f, 62.0f, before.factor * 27.0f + 18.0f, native_x + 1.0f, native_y + 2.0f, 62.0f, current.factor * 27.0f + 18.0f);
    ordering_entry = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = packet;
    packet = graphics_append_native_three_word_packet(ordering_entry + depth, packet, color | 0x60000000, (x & 0xFFFF) | (y << 16), ((height + 22) << 16) | 64);
    key_config_visual_rect(ui_packet_read(packet - sizeof(TILE), sizeof(TILE)), old_x, old_y, 64.0f, before.factor * 27.0f + 22.0f, native_x, native_y, 64.0f, current.factor * 27.0f + 22.0f);
    cur = row->label_x;
    target = row->expanded_label_x;
    factor = row->expansion;
    work_memory.packet_cursor = packet;
    local_x = key_config_interpolate_pos(cur, target, factor);
    cur = row->label_y;
    target = row->expanded_label_y;
    factor = row->expansion;
    x += local_x;
    local_y = key_config_interpolate_pos(cur, target, factor);
    y += local_y;
    native_x += key_config_visual_pos(current.label_x, current.expanded_label_x, current.factor);
    native_y += key_config_visual_pos(current.label_y, current.expanded_label_y, current.factor);
    old_x += key_config_visual_pos(before.label_x, before.expanded_label_x, before.factor);
    old_y += key_config_visual_pos(before.label_y, before.expanded_label_y, before.factor);
    device_type = state->device_kind;
    packet = work_memory.packet_cursor;
    row_idx = row->binding_idx;
    ordering_entry = graphics_ui_ordering_entry(0);
    base_y = state->y;
    endpoints = key_config_binding_endpoints[device_type != 9][row_idx];
    target_x = endpoints[0];
    base_x = state->x;
    target_x += base_x;
    target_y = endpoints[1];
    endpoint = (target_x & 0xFFFF) | ((target_y + base_y) << 16);
    packet = graphics_append_native_flat_line(ordering_entry + depth, packet, color | 0x40000000, ((x + 2) & 0xFFFF) | (y << 16), endpoint);
    hd_ui_vertices_motion(ui_packet_read(packet - 16, 16),
                          (float[4][2]){
                              {old_x + 2.0f,            old_y                          },
                              {(float)(sint16)endpoint, (float)(sint16)(endpoint >> 16)}
    },
                          (float[4][2]){{native_x + 2.0f, native_y}, {(float)(sint16)endpoint, (float)(sint16)(endpoint >> 16)}});
    ordering_entry = graphics_ui_ordering_entry(0);
    target_x = endpoints[0];
    base_x = state->x;
    base_y = state->y;
    work_memory.packet_cursor = packet;
    target_x += base_x;
    target_y = endpoints[1];
    endpoint = (target_x & 0xFFFF) | ((target_y + base_y) << 16);
    packet = graphics_append_native_four_word_packet(ordering_entry + depth, packet, color | 0x20000000, (x & 0xFFFF) | (y << 16), endpoint, ((x + 5) & 0xFFFF) | (y << 16));
    hd_ui_vertices_motion(ui_packet_read(packet - sizeof(POLY_F3), sizeof(POLY_F3)),
                          (float[4][2]){
                              {old_x,                   old_y                          },
                              {old_x + 5.0f,            old_y                          },
                              {(float)(sint16)endpoint, (float)(sint16)(endpoint >> 16)}
    },
                          (float[4][2]){{native_x, native_y}, {native_x + 5.0f, native_y}, {(float)(sint16)endpoint, (float)(sint16)(endpoint >> 16)}});
    work_memory.packet_cursor = packet;
    *next_expanded = color | 0x20000000;
    return packet;
}

static uint32 key_config_update_binding(KEY_CONFIG_PLAYER *state, KEY_CONFIG_BINDING *row)
{
    uint32 held;
    uint32 buttons;
    uint32 old_kind;
    uint32 kind;
    uint32 counter;
    uint32 dir;
    uint32 identity;
    uint32 idx;
    uint32 val;
    uint32 mask;
    uint32 bit;

    FUNCTION_MARKER(0x800DE97C, "SLUS_004.02-BNS-logical-05");
    key_config_before[state->pad][row->binding_idx] = key_config_visual(state, row);
    held = state->held;
    buttons = row->button_mask;
    old_kind = row->phase;
    if ((held & buttons) != 0)
    {
        counter = row->expansion + 1;
        row->expansion = (counter);
        if ((sint32)counter < 9)
        {
            row->phase = (1);
        }
        else
        {
            row->expansion = (8);
            row->phase = (2);
        }
    }
    else
    {
        counter = row->expansion - 1;
        row->expansion = (counter);
        if ((sint32)counter > 0)
        {
            row->phase = (3);
        }
        else
        {
            row->expansion = (0);
            row->phase = (0);
        }
    }
    if (row->expansion != 0)
        state->busy = (1);
    kind = row->phase;
    if (old_kind == 0 && kind == 1)
    {
        sound_play_effect(0, 0x45CA, 0);
        kind = row->phase;
    }
    if (kind == 2)
    {
        buttons = state->repeated;
        dir = ((buttons >> 14) & 1) - ((buttons >> 12) & 1);
        if (dir != 0)
            sound_play_effect(0, 0x546C, 0);
        identity = state->pad;
        idx = row->binding_idx;
        val = game_settings.bindings[identity][idx];
        val = game_wrap_val(0, dir + val, 12);
        identity = state->pad;
        idx = row->binding_idx;
        game_settings.bindings[identity][idx] = (uint8)val;
    }
    identity = state->pad;
    idx = row->binding_idx;
    val = game_settings.bindings[identity][idx];
    mask = state->used_bindings;
    bit = 1u << (val & 31);
    state->used_bindings = (mask | bit);
    return bit;
}

static uint32 key_config_draw_rumble(KEY_CONFIG_PLAYER *state, uint32 sel)
{
    uint32 identity;
    uint8 *dst;
    uint32 enabled;
    uint32 color;
    uint32 val_color;
    uint32 x;
    uint32 y;
    const uint8 *text;

    FUNCTION_MARKER(0x800DED08, "SLUS_004.02-BNS-logical-05");
    identity = state->pad;
    dst = &game_settings.rumble[identity];
    enabled = (*dst);
    if (sel != 0 && (pad_input.pressed[((identity << 1)) >> 1] & 0xA000) != 0)
    {
        enabled = (enabled + 1) & 1;
        *dst = enabled;
        identity = state->pad;
        state->busy = (1);
        match_control.human_enabled[((identity << 1)) >> 1] = (uint16)1;
        identity = state->pad;
        pad_set_rumble_enabled(identity, enabled);
        identity = state->pad;
        pad_queue_rumble_event(identity, 13);
        sound_play_effect(0, 0x546C, 0);
    }
    color = sel != 0 ? 5 : 10;
    val_color = enabled != 0 ? 6 : 1;
    x = state->x + 20;
    y = state->y + 366;
    text = key_config_rumble_labels[enabled != 0];
    text_render_with_page(key_config_format_rumble, 0, color, 0, x, y, val_color, text);
    if (sel != 0)
        frontend_draw_selection_highlight(x, y, 144, 1);
    return 0;
}

uint32 key_config_update(void)
{
    uint32 pad;
    KEY_CONFIG_PLAYER *state;
    KEY_CONFIG_PLAYER *control;
    uint32 row;
    uint32 sel;
    uint32 identity;
    uint32 buttons;
    uint8 *dst;
    uint32 idx;
    uint32 val;
    uint32 x;
    uint32 y;
    uint32 color;
    uint32 dir;
    uint32 requested_exit;
    uint32 first_busy;
    uint32 second_busy;
    uint32 expanded;
    uint32 font_disabled;
    uint32 packet;

    FUNCTION_MARKER(0x800DF014, "SLUS_004.02-BNS-logical-05");
    // The caller inherits the final ClearOTagR address mask in A2
    expanded = 0x00FFFFFF;
    requested_exit = 0;
    for (pad = 0; pad < 2; ++pad)
    {
        state = &key_config_players[pad];
        control = state;
        if (control->input_activated == 0)
        {
            identity = state->pad;
            if (pad_input.pressed[((identity << 1)) >> 1] != 0)
                control->input_activated = (1);
        }
        control->busy = (0);
        for (row = 0; row < 4; ++row)
        {
            sel = row == control->menu_row;
            switch (row)
            {
                case 0:
                    key_config_draw_controls(state, sel, expanded, requested_exit);
                    break;
                case 1:
                    key_config_draw_rumble(state, sel);
                    break;
                case 2:
                    if (sel != 0)
                    {
                        identity = state->pad;
                        buttons = pad_input.pressed[((identity << 1)) >> 1];
                        if ((buttons & 0x8F0) != 0)
                        {
                            game_settings.rumble[identity] = (uint8)0;
                            identity = state->pad;
                            dst = game_settings.bindings[identity];
                            for (idx = 0; idx < 8; ++idx)
                            {
                                val = key_config_default_bindings[idx];
                                dst[idx] = val;
                            }
                            control->busy = (1);
                            sound_play_effect(0, 0x4D87, 0);
                        }
                    }
                    color = sel != 0 ? 5 : 10;
                    x = control->x + 20;
                    y = control->y + 392;
                    font_disabled = frame_clock.catch_up_frame;
                    text_render_with_page(key_config_format_reset, font_disabled != 0 ? NULL : &expanded, color, 0, x, y);
                    if (font_disabled != 0)
                        expanded = 0;
                    if (sel != 0)
                    {
                        packet = frontend_draw_selection_highlight(x, y, 63, 1);
                        expanded = ((const TILE *)ui_packet_read(packet - sizeof(TILE), sizeof(TILE)))->rgbc.rgbc;
                    }
                    break;
                case 3:
                    if (sel != 0)
                    {
                        identity = state->pad;
                        buttons = pad_input.pressed[((identity << 1)) >> 1];
                        if ((buttons & 0x8F0) != 0)
                        {
                            requested_exit |= 1;
                            break;
                        }
                    }
                    color = sel != 0 ? 5 : 10;
                    x = control->x + 20;
                    y = control->y + 418;
                    font_disabled = frame_clock.catch_up_frame;
                    text_render_with_page(key_config_format_exit, font_disabled != 0 ? NULL : &expanded, color, 0, x, y);
                    if (font_disabled != 0)
                        expanded = 0;
                    if (sel != 0)
                    {
                        packet = frontend_draw_selection_highlight(x, y, 36, 1);
                        expanded = ((const TILE *)ui_packet_read(packet - sizeof(TILE), sizeof(TILE)))->rgbc.rgbc;
                    }
                    break;
            }
        }
        if (control->busy == 0)
        {
            buttons = pad_input.repeated[((pad << 1)) >> 1];
            dir = ((buttons >> 14) & 1) - ((buttons >> 12) & 1);
            if (dir != 0)
                sound_play_effect(0, 0x546C, 0);
            val = control->menu_row;
            val = game_wrap_val(0, dir + val, 3);
            control->menu_row = (val);
            expanded = 3;
        }
    }
    color = game_settings.alternate_menu_style != 0 ? 1 : 6;
    text_render_with_page(key_config_format_title, 0, color, 1, 74, 40);
    if ((pad_input.pressed[0] & 0x100) != 0)
        requested_exit = 1;
    if ((pad_input.pressed[1] & 0x100) != 0)
        requested_exit = 1;
    if (requested_exit == 0)
        return 0;
    first_busy = key_config_players[0].busy;
    second_busy = key_config_players[1].busy;
    if ((first_busy | second_busy) != 0)
        return 0;
    key_config_initialize();
    sound_play_effect(0, 0x4CEB, 0);
    return 1;
}

static uint32 key_config_draw_controls(KEY_CONFIG_PLAYER *state, uint32 sel, uint32 incoming_expanded, uint32 incoming_depth)
{
    uint32 val;
    uint32 enabled;
    uint32 idx;
    KEY_CONFIG_BINDING *row;
    uint32 expanded;
    uint32 x;
    uint32 y;
    uint32 device;
    uint32 tex_y;
    uint32 clut;
    uint32 *ordering;
    uint32 packet;

    FUNCTION_MARKER(0x800DEB30, "SLUS_004.02-BNS-logical-05");
    val = pad_get_kind(state->pad);
    state->device_kind = (val);
    state->used_bindings = (0);
    if (sel != 0)
    {
        val = pad_input.held[((state->pad << 1)) >> 1];
        state->held = (val);
        val = pad_input.repeated[((state->pad << 1)) >> 1];
        enabled = state->input_activated;
        state->repeated = (val);
        if (enabled == 0)
            state->held = (0);
        if ((uint8)state->held != 0)
            state->busy = (1);
        if (game_count_set_bits((uint8)state->held) != 1)
            state->held = (0);
        row = state->bindings;
        for (idx = 0; idx < 8; ++idx, ++row)
            key_config_update_binding(state, row);
    }
    expanded = incoming_expanded;
    row = state->bindings;
    for (idx = 0; idx < 8; ++idx, ++row)
        key_config_draw_binding(state, row, expanded, incoming_depth, &expanded);
    x = state->x + 20;
    y = state->y + 136;
    device = state->device_kind;
    tex_y = device == 9 ? 256 : 0;
    clut = device == 9 ? 0x7CE0 : 0x7CA0;
    ordering = graphics_ui_ordering_entry(0);
    packet = work_memory.packet_cursor;
    packet = spr_draw_tex_rect(ordering, packet, x, y, 144, 136, 384, tex_y, clut, 128);
    work_memory.packet_cursor = packet;
    x = state->x + 20;
    y = state->y + 340;
    text_render_with_page(key_config_format_setting, 0, sel != 0 ? 5 : 10, 0, x, y);
    if (sel != 0)
        frontend_draw_selection_highlight(x, y, 63, state->busy == 0);
    return 0;
}

#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "psx_gpu.h"
#include "actor_render.h"
#include "game_functions.h"
#include "hd.h"
#include "render_scratch.h"

static uint32 actor_render_update_part18_enabled(const ACTOR_IDENTITY *object);
static uint32 actor_render_update_facing_tex(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
static uint32 actor_render_alternate_tex_selector(const ACTOR_IDENTITY *object);
static void actor_render_clear_back_color(void);
static uint32 actor_render_extra_part_flag(uint16 model, sint32 entry);
static uint32 actor_render_upload_texs(sint32 actor, sint32 character, RESOURCE_ARCHIVE_SECTION resource, uint32 incoming_s3);

typedef struct ACTOR_MODEL_WORD_VIEW
{
    const uint32 *data;
} ACTOR_MODEL_WORD_VIEW;

typedef struct ACTOR_MODEL_TEXTURE_VIEW
{
    const uint8 *data;
} ACTOR_MODEL_TEXTURE_VIEW;

typedef enum ACTOR_TEXTURE_FIELD
{
    ACTOR_TEXTURE_GROUP_COUNT,
    ACTOR_TEXTURE_PACKET_INDEX,
    ACTOR_TEXTURE_HALFWORD
} ACTOR_TEXTURE_FIELD;

static ACTOR_MODEL_WORD_VIEW actor_render_packed_words(ACTOR_RESOURCE_INPUT stream, uint32 address, uint32 count);
static uint32 actor_render_packed_word(ACTOR_RESOURCE_INPUT stream, uint32 byte);
static uint32 actor_render_tex_val(ACTOR_RESOURCE_INPUT stream, uint32 byte, ACTOR_TEXTURE_FIELD field);
static ACTOR_MODEL_TEXTURE_VIEW actor_render_tex_input(ACTOR_RESOURCE_INPUT stream, uint32 address, uint32 size);
static inline uint8 actor_render_tex_byte(ACTOR_MODEL_TEXTURE_VIEW input, uint32 byte);
static inline uint32 actor_render_packed_lane(ACTOR_MODEL_WORD_VIEW input, uint32 word);

static uint32 actor_render_draw_force_auxiliary(const ACTOR_IDENTITY *actor, uint32 ordering, uint32 packet);
static uint32 actor_render_relocate_auxiliary(ACTOR_AUX_RESOURCE *resource, uint32 encoded_base, uint32 count);
static uint32 actor_render_emit_aux_packets(uint32 actor, ACTOR_AUX_RESOURCE *resource, uint32 ordering, uint32 packet, const uint32 *projected);

typedef struct ACTOR_STAGE_LIGHTING
{
    uint32 part_color;
    uint32 auxiliary_color;
    uint32 force_auxiliary_color;
    uint16 brightness;
    uint16 elevation;
    uint16 azimuth;
    uint16 shear_pitch;
    uint16 shear_yaw;
    uint8 light_r;
    uint8 light_g;
    uint8 light_b;
} ACTOR_STAGE_LIGHTING;

static const ACTOR_STAGE_LIGHTING actor_stage_lighting[21] = {
    {0x00808080, 0x00000000, 0x00202020, 2200, 512, 2560, 512,  2560, 200, 200, 200},
    {0x007E92B0, 0x00101836, 0x00FFFFFF, 1500, 384, 2560, 416,  2560, 180, 184, 152},
    {0x00767676, 0x001C2024, 0x00FFFFFF, 2800, 512, 2560, 512,  2560, 188, 188, 188},
    {0x0080807E, 0x000C140E, 0x00FFFFFF, 2200, 512, 2560, 512,  2560, 192, 248, 164},
    {0x00F88C78, 0x001C1010, 0x00FFFFFF, 2000, 512, 2560, 512,  2560, 234, 234, 34 },
    {0x00807E7E, 0x00000000, 0x00FFFFFF, 2200, 512, 2560, 512,  2560, 234, 220, 188},
    {0x00808080, 0x00101010, 0x00FFFFFF, 2600, 512, 2560, 512,  2560, 174, 174, 174},
    {0x00708AB0, 0x00000000, 0x00FFFFFF, 1800, 512, 2560, 32,   2560, 228, 154, 74 },
    {0x007E809C, 0x00001828, 0x00FFFFFF, 1800, 384, 2560, 384,  2560, 152, 152, 152},
    {0x00808080, 0x00161014, 0x00FFFFFF, 2200, 512, 2560, 512,  2560, 200, 200, 200},
    {0x00FE8E80, 0x00081400, 0x00FFFFFF, 1600, 512, 2560, 512,  2560, 210, 158, 62 },
    {0x00888888, 0x000E140E, 0x00FFFFFF, 1800, 704, 2752, 704,  2752, 242, 242, 242},
    {0x00808080, 0x00000000, 0x00FFFFFF, 2200, 512, 2560, 512,  2560, 200, 200, 200},
    {0x00808080, 0x00020C10, 0x00FFFFFF, 2200, 512, 320,  512,  320,  200, 200, 200},
    {0x00888888, 0x000E140E, 0x00FFFFFF, 1800, 704, 2752, 704,  2752, 242, 242, 242},
    {0x00848484, 0x00000C0C, 0x00808080, 1200, 160, 2592, 160,  2592, 200, 200, 120},
    {0x006E82A0, 0x00303030, 0x00373737, 2000, 384, 3840, 1024, 2560, 164, 168, 136},
    {0x00808080, 0x00000000, 0x003B3F46, 2200, 512, 1536, 1024, 2560, 200, 114, 80 },
    {0x00FEC0C0, 0x00000000, 0x00505050, 1300, 672, 512,  1024, 512,  128, 254, 128},
    {0x00607080, 0x00000000, 0x00303030, 2200, 384, 1280, 1024, 2560, 200, 168, 64 },
    {0x00808080, 0x00000000, 0x00808080, 2200, 512, 2560, 1024, 2560, 200, 200, 200},
};

static const ACTOR_STAGE_LIGHTING *actor_stage_lighting_profile(uint32 stage)
{
    uint32 row = stage + 1;
    return row < sizeof(actor_stage_lighting) / sizeof(actor_stage_lighting[0]) ? &actor_stage_lighting[row] : NULL;
}

static uint32 actor_render_stage_part_color(uint32 idx)
{
    FUNCTION_MARKER(0x80039E74, "SLUS_004.02");
    const ACTOR_STAGE_LIGHTING *profile = actor_stage_lighting_profile(idx);
    return profile->part_color;
}

uint32 actor_render_stage_auxiliary_color(uint32 idx)
{
    FUNCTION_MARKER(0x80039E9C, "SLUS_004.02");
    const ACTOR_STAGE_LIGHTING *profile = actor_stage_lighting_profile(idx);
    return profile->auxiliary_color;
}

static uint32 actor_render_stage_force_auxiliary_color(uint32 idx)
{
    FUNCTION_MARKER(0x80039EC4, "SLUS_004.02");
    const ACTOR_STAGE_LIGHTING *profile = actor_stage_lighting_profile(idx);
    return profile->force_auxiliary_color;
}

ACTOR_RENDER_STATE actor_render_state;
static MATRIXF actor_render_native_light;

const uint8 actor_light_pulse_orange[3] = {255, 128, 0};
const uint8 actor_light_pulse_b[3] = {192, 192, 255};

static const GEOMETRY_VERTEX actor_shadow_vertices[4] = {
    {{0xFF6A003C, 0x00000000}},
    {{0xFDDA0032, 0x00000000}},
    {{0xFD30001E, 0x00000000}},
    {{0xFC4AFFC4, 0x00000000}},
};

typedef struct
{
    uint16 x, y;
} TEXTURE_POINT;

typedef struct
{
    uint16 w, h;
} TEXTURE_SIZE;

static const uint8 actor_default_tex_selectors[55] = {
    1, 1, 2, 2, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 1, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

static const uint8 actor_alternate_tex_selectors[55] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 3, 4, 19,
};

static const TEXTURE_POINT tex_pos[52] = {
    {384, 0  },
    {400, 0  },
    {416, 0  },
    {432, 0  },
    {448, 0  },
    {464, 0  },
    {480, 0  },
    {496, 0  },
    {512, 0  },
    {528, 0  },
    {544, 0  },
    {560, 0  },
    {576, 0  },
    {592, 0  },
    {608, 0  },
    {624, 0  },
    {384, 64 },
    {400, 64 },
    {416, 64 },
    {432, 64 },
    {448, 64 },
    {464, 64 },
    {480, 64 },
    {496, 64 },
    {512, 64 },
    {528, 64 },
    {544, 64 },
    {560, 64 },
    {576, 64 },
    {592, 64 },
    {608, 64 },
    {624, 64 },
    {408, 0  },
    {424, 48 },
    {424, 0  },
    {416, 112},
    {384, 128},
    {408, 64 },
    {408, 112},
    {416, 48 },
    {400, 128},
    {416, 128},
    {456, 0  },
    {440, 64 },
    {240, 506},
    {48,  504},
    {64,  504},
    {220, 506},
    {424, 128},
    {400, 176},
    {408, 128},
    {408, 176},
};

static const TEXTURE_SIZE tex_dimensions[7] = {
    {16,  64},
    {16,  48},
    {16,  44},
    {8,   64},
    {8,   34},
    {16,  1 },
    {256, 1 },
};

static const sint8 tex_offset_profiles[2][6] = {
    {3, 4, 19, 41, 4, 42},
    {3, 4, 43, 48, 4, 42},
};

static const sint8 tex_frame_profiles[2][4] = {
    {5, 45, 47, 44},
    {5, 46, 47, 44},
};

static const sint8 tex_switch_profiles[52][4] = {
    {17, 0,  4,  0 },
    {1,  0,  4,  0 },
    {33, 2,  4,  34},
    {35, 2,  4,  18},
    {17, 0,  4,  0 },
    {36, 0,  4,  0 },
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {16, 0,  4,  0 },
    {16, 0,  4,  0 },
    {16, 0,  4,  0 },
    {36, 0,  4,  0 },
    {36, 0,  4,  0 },
    {36, 0,  4,  0 },
    {1,  0,  4,  0 },
    {-1, -1, -1, -1},
    {16, 0,  4,  0 },
    {16, 0,  4,  0 },
    {36, 0,  4,  0 },
    {1,  0,  4,  0 },
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {16, 0,  4,  0 },
    {16, 0,  4,  0 },
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {49, 1,  4,  40},
    {-1, -1, -1, -1},
    {40, 0,  4,  0 },
    {36, 0,  4,  0 },
    {51, 2,  4,  50},
    {49, 1,  4,  40},
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {40, 1,  4,  0 },
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
};

static void actor_render_reset_tex_switch(const ACTOR_IDENTITY *object)
{
    ACTOR_RENDER_ACTOR *render_object = &actor_render_state.actor[(uint32)(object - actor_identity)];
    FUNCTION_MARKER(0x80033DBC, "SLUS_004.02");
    render_object->switch_timer = (uint16)0;
    render_object->switch_state = (uint8)0;
}

static uint32 actor_render_project_point(uint32 x, uint32 y, uint32 z, uint32 *output)
{
    SVECTOR vertex;
    sint32 scr;
    sint32 depth;
    FUNCTION_MARKER(0x80036AA8, "SLUS_004.02");
    vertex.vx = (sint16)x;
    vertex.vy = (sint16)y;
    vertex.vz = (sint16)z;
    vertex.pad = 0;
    depth = gte_project_full_depth(&vertex, &scr, 0);
    *output = scr;
    return depth;
}

static void actor_render_init_tex_offsets(const ACTOR_IDENTITY *object)
{
    ACTOR_RENDER_ACTOR *render_object = &actor_render_state.actor[(uint32)(object - actor_identity)];
    const sint8 *rec;
    const TEXTURE_SIZE *size;
    uint32 idx;
    PSX_RECT rect;
    FUNCTION_MARKER(0x80033DC8, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_object = object;
    if ((sint16)identity_object->character != 17)
        return;
    rec = tex_offset_profiles[(uint32)(sint16)identity_object->model - 42];
    size = &tex_dimensions[(uint32)rec[0]];
    rect.w = size->w;
    rect.h = size->h;
    for (idx = 0; idx < 2; ++idx)
    {
        sint32 first;
        sint32 second;
        const TEXTURE_POINT *pos;
        const TEXTURE_POINT *dst;
        sint32 x;
        sint32 y;
        sint32 side;
        render_object->tex_offset[idx] = 0;
        first = rec[idx + 2];
        second = rec[idx + 4];
        pos = &tex_pos[(uint32)first];
        rect.x = pos->x;
        rect.y = pos->y;
        dst = &tex_pos[(uint32)second];
        y = (sint16)dst->y;
        side = identity_object->side;
        x = (sint16)dst->x;
        if (side)
        {
            rect.y = (sint16)((uint16)rect.y + 256);
            y += 256;
        }
        MoveImage(&rect, x, y);
    }
    return;
}

typedef char ACTOR_PACKET_LAYOUT[(sizeof(RGBC) == 4 && sizeof(POINT_T) == 8 && sizeof(POINT_CT) == 12 && sizeof(POLY_F3) == 20 && sizeof(POLY_F4) == 24 && sizeof(POLY_FT3) == 32 && sizeof(POLY_FT4) == 40 && sizeof(POLY_GT3) == 40 && sizeof(POLY_GT4) == 52) ? 1 : -1];

static const uint8 actor_extra_part_flags[53][6] = {
    {0, 0, 255, 255, 255, 255},
    {0, 0, 0,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {1, 0, 0,   0,   0,   0  },
    {1, 1, 0,   0,   0,   0  },
    {1, 1, 0,   0,   0,   0  },
    {1, 1, 1,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {1, 0, 0,   0,   0,   0  },
    {1, 0, 0,   0,   0,   0  },
    {1, 1, 0,   0,   0,   0  },
    {1, 0, 0,   0,   0,   0  },
    {1, 1, 0,   0,   0,   0  },
    {1, 1, 1,   0,   0,   0  },
    {1, 0, 0,   0,   0,   0  },
    {1, 0, 0,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {1, 1, 0,   0,   0,   0  },
    {1, 1, 0,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {1, 1, 0,   0,   0,   0  },
    {1, 1, 1,   0,   0,   0  },
    {1, 1, 0,   0,   0,   0  },
    {1, 1, 0,   0,   0,   0  },
    {1, 0, 0,   0,   0,   0  },
    {1, 0, 0,   0,   0,   0  },
    {1, 1, 1,   0,   0,   0  },
    {1, 1, 1,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {1, 1, 1,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {1, 1, 1,   1,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {1, 1, 1,   0,   0,   0  },
    {1, 1, 0,   0,   0,   0  },
    {1, 1, 0,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
    {0, 0, 0,   0,   0,   0  },
};

static const uint8 part_secondary_enabled[22] = {0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0};

static const uint8 part_model_idx[22] = {0, 1, 3, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 21, 22, 23, 24};

const uint8 actor_render_pos_map[22] = {0, 1, 11, 12, 13, 14, 15, 16, 17, 3, 4, 5, 6, 7, 8, 9, 10, 2, 18, 19, 20, 21};

static const sint16 part_packet_flags[22] = {-1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 1, 0, 0, 0, 0};

static const uint32 special_color_words[4] = {0x0C183018, 0x1E480C1E, 0x1818301E, 0x1E0C1E3C};

static const uint8 special_color_tail[2] = {0x12, 0x0C};

static const uint32 special_selector_words[2] = {0x03030302, 0x03030202};

static const uint8 special_selector_tail[2] = {0x03, 0x02};

static const uint32 special_face_words[12] = {0x0D0C0100, 0x0D020100, 0x0302010E, 0x03020F0E, 0x03100F04, 0x10110405, 0x06010003, 0x02010007, 0x02010807, 0x02090803, 0x0A090403, 0x0B040503};

static const uint8 special_face_tail[2] = {0x0A, 0x03};

static uint32 actor_render_get_tex_motion_base(const ACTOR_IDENTITY *actor)
{
    uint32 variant, identity;
    FUNCTION_MARKER(0x8006975C, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    variant = identity_actor->variant_key & 1;
    identity = identity_actor->side;
    const ACTOR_MOTION_RESOURCE_HEADER *header = actor_motion.banks[identity].header;
    return header->wire->sections[variant ? MOTION_RESOURCE_TEXTURE_MOTION_SECOND : MOTION_RESOURCE_TEXTURE_MOTION_FIRST];
}

static void actor_render_relocate_model(ACTOR_MODEL_RECORD *recs, uint32 encoded_base, uint32 count, const ACTOR_IDENTITY *object)
{
    uint32 idx;
    FUNCTION_MARKER(0x80034EE4, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_object = object;
    for (idx = 0; idx < count; ++idx)
    {
        uint32 offset;
        uint32 base = encoded_base;
        uint32 table;
        uint32 val;
        ACTOR_MODEL_RECORD *part = &recs[idx];
        uint32 *frames[41];
        uint32 *frame_words;
        ACTOR_RESOURCE_INPUT frame_input;
        for (offset = 16; offset <= 32; offset += 4)
        {
            val = model_resource_field(part, streams.word[offset / 4 - 4]);
            if (val && !(val & 0xFF000000))
            {
                model_resource_field(part, streams.word[offset / 4 - 4]) = val + encoded_base;
            }
        }
        if (idx == 2 && (sint16)identity_object->character == 20)
            base = actor_render_get_tex_motion_base(object);
        table = model_resource_field(part, streams.word[ACTOR_MODEL_FRAMES]);
        if (!table)
            continue;
        frame_input = model_resource_stream_input(part, ACTOR_MODEL_FRAMES);
        XASSERT(frame_input.data != NULL && !(table & 3) && frame_input.size >= 41 * sizeof(uint32));
        frame_words = (uint32 *)frame_input.data;
        for (offset = 0; offset < 41; ++offset)
            frames[offset] = frame_words + offset;
        val = *frames[0];
        if (val && !(val & 0xFF000000))
            *frames[0] = val + encoded_base;
        for (offset = 4; offset <= 160; offset += 4)
        {
            val = *frames[offset / 4];
            if (val && !(val & 0xFF000000))
                *frames[offset / 4] = val + base;
        }
    }
}

static uint32 actor_render_select_tex_frame(ACTOR_MODEL_RECORD *model, uint32 selection, const ACTOR_IDENTITY *actor)
{
    ACTOR_RENDER_ACTOR *render_actor = &actor_render_state.actor[(uint32)(actor - actor_identity)];
    PSX_RECT rect;
    ACTOR_MODEL_STREAM_VIEWS streams;
    uint32 table;
    uint32 val;
    uint32 idx;
    const sint8 *entry;
    const TEXTURE_SIZE *dimensions;
    const TEXTURE_POINT *dst;
    const TEXTURE_POINT *src;
    uint32 old_selection;
    sint32 dst_y;
    sint32 dst_x;
    sint32 side;
    uint32 src_y;
    FUNCTION_MARKER(0x80034844, "SLUS_004.02");
    streams = model_resource_stream_view(model);
    const ACTOR_IDENTITY *identity_actor = actor;
    table = model_stream_field(streams, ACTOR_MODEL_FRAMES);
    if (table)
    {
        ACTOR_RESOURCE_INPUT frame_input = model_resource_stream_input(model, ACTOR_MODEL_FRAMES);
        uint32 frame_offset = selection * 4;

        XASSERT(frame_input.data != NULL && frame_input.size >= sizeof(val) && frame_offset <= frame_input.size - sizeof(val));
        memcpy(&val, frame_input.data + frame_offset, sizeof(val));
        if (val)
        {
            model_stream_field(streams, ACTOR_MODEL_VERTICES) = val;
        }
    }
    if (camera_state.finish_transform_active)
        return 17;
    if ((sint16)identity_actor->character != 17)
        return 17;
    idx = (sint16)identity_actor->model;
    old_selection = render_actor->sel_frame;
    idx <<= 2;
    entry = tex_frame_profiles[(idx >> 2) - 42];
    if (old_selection == selection)
        return idx;
    render_actor->sel_frame = ((uint8)selection);
    dimensions = &tex_dimensions[(uint32)entry[0]];
    rect.w = dimensions->w;
    rect.h = dimensions->h;
    dst = &tex_pos[(uint32)entry[1]];
    src = &tex_pos[(uint32)entry[((selection - 4 < 2) ? 3 : 2)]];
    rect.x = src->x;
    src_y = src->y;
    rect.y = (sint16)src_y;
    dst_y = (sint16)dst->y;
    side = identity_actor->side;
    dst_x = (sint16)dst->x;
    if (side)
    {
        rect.y = (sint16)(src_y + 4);
        dst_y += 4;
    }
    return image_transfer_enqueue_copy(&rect, dst_x, dst_y);
}

static void actor_render_write_gte_vertices(const ACTOR_RESOURCE_INPUT *input, uint32 address, uint32 vertex_count)
{
    uint32 word_count = vertex_count * 2;
    ACTOR_MODEL_WORD_VIEW packed = {0};
    uint32 input_offset = address - input->address;

    if (input->data && !(address & 3) && input_offset <= input->size && word_count <= (input->size - input_offset) / sizeof(uint32))
        packed = (ACTOR_MODEL_WORD_VIEW){(const uint32 *)(input->data + input_offset)};
    if (!packed.data)
        packed = actor_render_packed_words(*input, address, word_count);
    uint32 lane;

    for (lane = 0; lane < word_count; ++lane)
        xport_gte_write_data(lane, packed.data ? actor_render_packed_lane(packed, lane) : actor_render_packed_word(*input, (uint32)(address + lane * 4 - input->address)));
}

static void actor_render_read_gte_triplet(const ACTOR_RESOURCE_INPUT *input, uint32 address, uint32 words[6])
{
    ACTOR_MODEL_WORD_VIEW packed = {0};
    uint32 input_offset = address - input->address;

    if (input->data && !(address & 3) && input_offset <= input->size && 6 <= (input->size - input_offset) / sizeof(uint32))
        packed = (ACTOR_MODEL_WORD_VIEW){(const uint32 *)(input->data + input_offset)};
    if (!packed.data)
        packed = actor_render_packed_words(*input, address, 6);
    uint32 lane;

    if (packed.data)
    {
        memcpy(words, packed.data, 6 * sizeof(*words));
        return;
    }
    for (lane = 0; lane < 6; ++lane)
        words[lane] = packed.data ? actor_render_packed_lane(packed, lane) : actor_render_packed_word(*input, (uint32)(address + lane * 4 - input->address));
}

static void actor_render_draw_geometry(ACTOR_MODEL_RECORD *model, ACTOR_PACKET_CURSOR packets, const WORK_ORDERING_TABLE *chain, uint32 phase, HD_ACTOR_SOURCE source)
{
    /* original signed-address overflow boundary, expressed as a workspace offset */
    enum
    {
        ACTOR_DRAW_DEPTH_OFFSET = 0x1B8,
        ACTOR_DRAW_COLOR_OFFSET = 0x294,
        ACTOR_SCRATCH_OVERFLOW_OFFSET = 0x60800000
    };

    ACTOR_DRAW_SCRATCH *scratch;
    ACTOR_RESOURCE_INPUT packet_storage = packets.storage;
    uint32 output = packet_storage.address + packets.offset;
    ACTOR_MODEL_STREAM_VIEWS streams;
    ACTOR_RESOURCE_INPUT vertex_input;
    ACTOR_RESOURCE_INPUT lighting_input;
    ACTOR_RESOURCE_INPUT stream_input;
    uint32 stream;
    uint32 count;
    uint32 packed;
    uint32 idx;
    uint32 pass;
    uint32 stage;
    uint32 half_entry;
    uint32 depth_offset = ACTOR_DRAW_DEPTH_OFFSET;
    uint32 scr_offset = 0;
    uint32 src_depth_offset;
    uint32 src_scr_offset;
    uint32 depth;
    uint32 scr;
    uint32 extra_depth;
    uint32 extra_scr;
    uint32 sum;
    uint32 first_xy;
    uint32 first_z;
    uint32 second_xy;
    uint32 third_xy;
    uint32 first_depth;
    uint32 second_depth;
    uint32 third_depth;
    uint32 color;
    uint32 color_base_offset = (ACTOR_DRAW_DEPTH_OFFSET - 2);
    uint32 shape;
    uint32 polygon;
    uint32 flags;
    uint32 first_idx;
    uint32 second_idx;
    uint32 third_idx;
    uint32 clip_idx;
    uint32 ordering_entry;
    uint32 ordering_tag;
    uint32 packet_link;
    uint32 *ordering_header;
    uint32 *packet_tag;
    POLY_FT3 *flat_triangle = NULL;
    POLY_FT4 *flat_quad = NULL;
    POLY_GT3 *gouraud_triangle = NULL;
    POLY_GT4 *gouraud_quad = NULL;
    uint32 fourth_scr;
    sint32 remaining;
    sint32 clip;
    sint32 bias;
    sint32 capture;
    FUNCTION_MARKER(0x80036CAC, "SLUS_004.02");
    streams = model_resource_stream_view(model);
    scratch = &render_workspace.actor_draw;
    vertex_input = model_resource_stream_input(model, ACTOR_MODEL_VERTICES);
    stream_input = vertex_input;
    stream = model_stream_field(streams, ACTOR_MODEL_VERTICES);
    if (!stream)
        return;
    capture = hd_capture_actor_model(source, vertex_input);
    if (stream_input.data && stream_input.size >= sizeof(depth) && (stream - stream_input.address) <= stream_input.size - sizeof(depth))
        memcpy(&depth, stream_input.data + (stream - stream_input.address), sizeof(depth));
    else
        depth = actor_render_packed_word(stream_input, (stream - stream_input.address));
    stream += 4;
    for (pass = 0; pass < 2; ++pass)
    {
        if (stream_input.data && stream_input.size >= sizeof(count) && (stream - stream_input.address) <= stream_input.size - sizeof(count))
            memcpy(&count, stream_input.data + (stream - stream_input.address), sizeof(count));
        else
            count = actor_render_packed_word(stream_input, (stream - stream_input.address));
        stream += 4;
        packed = 0;
        while (count)
        {
            if (count == 0x80000000)
            {
                xport_mips_overflow_exception(0x80036D18);
                return;
            }
            --count;
            if (!packed)
            {
                if (stream_input.data && stream_input.size >= sizeof(packed) && (stream - stream_input.address) <= stream_input.size - sizeof(packed))
                    memcpy(&packed, stream_input.data + (stream - stream_input.address), sizeof(packed));
                else
                    packed = actor_render_packed_word(stream_input, (stream - stream_input.address));
                stream += 4;
            }
            idx = packed & 255;
            packed >>= 8;
            src_depth_offset = (ACTOR_DRAW_DEPTH_OFFSET - 2) + idx;
            src_scr_offset = (uint32)-4 + idx * 2;
            depth = pass ? (sint32)actor_render_state.geometry_cache.depth[idx >> 1] : scratch->depth[(src_depth_offset - ACTOR_DRAW_DEPTH_OFFSET) >> 1].val;
            scr = pass ? actor_render_state.geometry_cache.scr[idx >> 1] : scratch->scr[src_scr_offset >> 2];
            scratch->depth[(depth_offset - ACTOR_DRAW_DEPTH_OFFSET) >> 1].bits = depth;
            scratch->scr[scr_offset >> 2] = scr;
            if ((depth_offset - (ACTOR_SCRATCH_OVERFLOW_OFFSET - 2)) < 2)
            {
                xport_mips_overflow_exception(0x80036D60);
                return;
            }
            depth_offset += 2;
            if ((scr_offset - (ACTOR_SCRATCH_OVERFLOW_OFFSET - 4)) < 4)
            {
                xport_mips_overflow_exception(0x80036D68);
                return;
            }
            scr_offset += 4;
        }
    }
    if (stream_input.data && stream_input.size >= sizeof(count) && (stream - stream_input.address) <= stream_input.size - sizeof(count))
        memcpy(&count, stream_input.data + (stream - stream_input.address), sizeof(count));
    else
        count = actor_render_packed_word(stream_input, (stream - stream_input.address));
    if ((sint32)stream > 0x7FFFFFFB)
    {
        xport_mips_overflow_exception(0x80036D7C);
        return;
    }
    stream += 4;
    if (!count)
        return;
    if ((sint32)count < -2147483645)
    {
        xport_mips_overflow_exception(0x80036D88);
        return;
    }
    remaining = (count - 3);
    if (remaining >= 0)
    {
        actor_render_write_gte_vertices(&stream_input, stream, 3);
        if ((sint32)stream > 0x7FFFFFE7)
        {
            xport_mips_overflow_exception(0x80036DAC);
            return;
        }
        stream += 24;
        xport_gte_execute(0x4A280030);
        remaining -= 3;
        for (;;)
        {
            if ((scr_offset - (ACTOR_SCRATCH_OVERFLOW_OFFSET - 12)) < 12)
            {
                xport_mips_overflow_exception(0x80036E28);
                return;
            }
            scr_offset += 12;
            if ((depth_offset - (ACTOR_SCRATCH_OVERFLOW_OFFSET - 6)) < 6)
            {
                xport_mips_overflow_exception(0x80036E2C);
                return;
            }
            depth_offset += 6;
            scratch->scr[(scr_offset - 12) >> 2] = xport_gte_read_data(12);
            if (remaining < 0)
                break;
            uint32 next_vertices[6];
            actor_render_read_gte_triplet(&stream_input, stream, next_vertices);
            scratch->scr[(scr_offset - 12) >> 2] = xport_gte_read_data(12);
            scratch->scr[(scr_offset - 8) >> 2] = xport_gte_read_data(13);
            scratch->scr[(scr_offset - 4) >> 2] = xport_gte_read_data(14);
            xport_gte_write_data(0, next_vertices[0]);
            xport_gte_write_data(1, next_vertices[1]);
            xport_gte_write_data(2, next_vertices[2]);
            xport_gte_write_data(3, next_vertices[3]);
            xport_gte_write_data(4, next_vertices[4]);
            xport_gte_write_data(5, next_vertices[5]);
            first_depth = xport_gte_read_data(17);
            second_depth = xport_gte_read_data(18);
            third_depth = xport_gte_read_data(19);
            xport_gte_execute(0x4A280030);
            scratch->depth[((depth_offset - 6) - ACTOR_DRAW_DEPTH_OFFSET) >> 1].bits = (sint32)first_depth >> 5;
            scratch->depth[((depth_offset - 4) - ACTOR_DRAW_DEPTH_OFFSET) >> 1].bits = (sint32)second_depth >> 5;
            scratch->depth[((depth_offset - 2) - ACTOR_DRAW_DEPTH_OFFSET) >> 1].bits = (sint32)third_depth >> 5;
            if ((sint32)stream > 0x7FFFFFE7)
            {
                xport_mips_overflow_exception(0x80036E20);
                return;
            }
            stream += 24;
            remaining -= 3;
        }
        scratch->scr[(scr_offset - 8) >> 2] = xport_gte_read_data(13);
        scratch->scr[(scr_offset - 4) >> 2] = xport_gte_read_data(14);
        first_depth = xport_gte_read_data(17);
        second_depth = xport_gte_read_data(18);
        third_depth = xport_gte_read_data(19);
        scratch->depth[((depth_offset - 6) - ACTOR_DRAW_DEPTH_OFFSET) >> 1].bits = (sint32)first_depth >> 5;
        scratch->depth[((depth_offset - 4) - ACTOR_DRAW_DEPTH_OFFSET) >> 1].bits = (sint32)second_depth >> 5;
        scratch->depth[((depth_offset - 2) - ACTOR_DRAW_DEPTH_OFFSET) >> 1].bits = (sint32)third_depth >> 5;
    }
    remaining += 2;
    if (remaining >= 0)
    {
        actor_render_write_gte_vertices(&stream_input, stream, remaining ? 2 : 1);
        if (remaining)
        {
            if ((sint32)stream > 0x7FFFFFEF)
            {
                xport_mips_overflow_exception(0x80036E88);
                return;
            }
            stream += 16;
            xport_gte_execute(0x4A280030);
            if ((scr_offset - (ACTOR_SCRATCH_OVERFLOW_OFFSET - 8)) < 8)
            {
                xport_mips_overflow_exception(0x80036E90);
                return;
            }
            scr_offset += 8;
            if ((depth_offset - (ACTOR_SCRATCH_OVERFLOW_OFFSET - 4)) < 4)
            {
                xport_mips_overflow_exception(0x80036E94);
                return;
            }
            depth_offset += 4;
            scratch->scr[(scr_offset - 8) >> 2] = xport_gte_read_data(12);
            scratch->scr[(scr_offset - 4) >> 2] = xport_gte_read_data(13);
            first_depth = xport_gte_read_data(17);
            second_depth = xport_gte_read_data(18);
            scratch->depth[((depth_offset - 4) - ACTOR_DRAW_DEPTH_OFFSET) >> 1].bits = (sint32)first_depth >> 5;
            scratch->depth[((depth_offset - 2) - ACTOR_DRAW_DEPTH_OFFSET) >> 1].bits = (sint32)second_depth >> 5;
        }
        else
        {
            if ((sint32)stream > 0x7FFFFFF7)
            {
                xport_mips_overflow_exception(0x80036EC0);
                return;
            }
            stream += 8;
            xport_gte_execute(0x4A180001);
            if ((scr_offset - (ACTOR_SCRATCH_OVERFLOW_OFFSET - 4)) < 4)
            {
                xport_mips_overflow_exception(0x80036EC8);
                return;
            }
            scr_offset += 4;
            if ((depth_offset - (ACTOR_SCRATCH_OVERFLOW_OFFSET - 2)) < 2)
            {
                xport_mips_overflow_exception(0x80036ECC);
                return;
            }
            depth_offset += 2;
            scratch->scr[(scr_offset - 4) >> 2] = xport_gte_read_data(14);
            scratch->depth[((depth_offset - 2) - ACTOR_DRAW_DEPTH_OFFSET) >> 1].bits = (sint32)xport_gte_read_data(19) >> 5;
        }
    }
    if (vertex_input.data && vertex_input.size >= sizeof(depth) && (model_stream_field(streams, ACTOR_MODEL_VERTICES) - vertex_input.address) <= vertex_input.size - sizeof(depth))
        memcpy(&depth, vertex_input.data + (model_stream_field(streams, ACTOR_MODEL_VERTICES) - vertex_input.address), sizeof(depth));
    else
        depth = actor_render_packed_word(vertex_input, (model_stream_field(streams, ACTOR_MODEL_VERTICES) - vertex_input.address));
    depth_offset = (ACTOR_DRAW_DEPTH_OFFSET - 2) + depth;
    if (depth >= ACTOR_SCRATCH_OVERFLOW_OFFSET - (ACTOR_DRAW_DEPTH_OFFSET - 2) && depth < 0x80000000u)
    {
        xport_mips_overflow_exception(0x80036F00);
        return;
    }
    extra_scr = depth * 2;
    scr_offset = (uint32)-4 + extra_scr;
    if (extra_scr >= ACTOR_SCRATCH_OVERFLOW_OFFSET + 4 && extra_scr < 0x80000000u)
    {
        xport_mips_overflow_exception(0x80036F04);
        return;
    }
    for (stage = 0; stage < 6; ++stage)
    {
        if (stream_input.data && stream_input.size >= sizeof(count) && (stream - stream_input.address) <= stream_input.size - sizeof(count))
            memcpy(&count, stream_input.data + (stream - stream_input.address), sizeof(count));
        else
            count = actor_render_packed_word(stream_input, (stream - stream_input.address));
        stream += 4;
        packed = 0;
        while (count)
        {
            if (stage >= 1 && stage <= 4)
            {
                if (count == 0x80000000)
                {
                    xport_mips_overflow_exception(stage <= 2 ? 0x80036FE8 : 0x80037084);
                    return;
                }
                --count;
            }
            if (!packed)
            {
                if (stream_input.data && stream_input.size >= sizeof(packed) && (stream - stream_input.address) <= stream_input.size - sizeof(packed))
                    memcpy(&packed, stream_input.data + (stream - stream_input.address), sizeof(packed));
                else
                    packed = actor_render_packed_word(stream_input, (stream - stream_input.address));
                stream += 4;
            }
            idx = packed & 255;
            half_entry = packed & 0x100;
            if (stage == 5)
            {
                if (count == 0x80000000)
                {
                    xport_mips_overflow_exception(0x8003712C);
                    return;
                }
                --count;
                if ((packed & 3) != 1)
                {
                    depth = scratch->depth[(depth_offset - ACTOR_DRAW_DEPTH_OFFSET) >> 1].val;
                    scr = scratch->scr[scr_offset >> 2];
                    depth = (sint32)depth >> 1;
                    scr = ((sint32)scr >> 1) & 0xFFFF7FFF;
                    scratch->depth[(depth_offset - ACTOR_DRAW_DEPTH_OFFSET) >> 1].bits = depth;
                    scratch->scr[scr_offset >> 2] = scr;
                }
            }
            else
            {
                pass = stage == 0 || stage == 1 || stage == 3;
                src_depth_offset = (ACTOR_DRAW_DEPTH_OFFSET - 2) + idx;
                src_scr_offset = (uint32)-4 + idx * 2;
                depth = scratch->depth[(depth_offset - ACTOR_DRAW_DEPTH_OFFSET) >> 1].val;
                if (stage <= 2)
                {
                    if (stage == 0)
                    {
                        scr = scratch->scr[scr_offset >> 2];
                        if (packed & 0x100)
                        {
                            depth = (sint32)depth >> 1;
                            scr = ((sint32)scr >> 1) & 0xFFFF7FFF;
                        }
                        extra_depth = pass ? (sint32)actor_render_state.geometry_cache.depth[idx >> 1] : scratch->depth[(src_depth_offset - ACTOR_DRAW_DEPTH_OFFSET) >> 1].val;
                        extra_scr = pass ? actor_render_state.geometry_cache.scr[idx >> 1] : scratch->scr[src_scr_offset >> 2];
                    }
                    else
                    {
                        extra_depth = pass ? (sint32)actor_render_state.geometry_cache.depth[idx >> 1] : scratch->depth[(src_depth_offset - ACTOR_DRAW_DEPTH_OFFSET) >> 1].val;
                        extra_scr = pass ? actor_render_state.geometry_cache.scr[idx >> 1] : scratch->scr[src_scr_offset >> 2];
                        scr = scratch->scr[scr_offset >> 2];
                        if (packed & 0x100)
                        {
                            depth = (sint32)depth >> 1;
                            scr = ((sint32)scr >> 1) & 0xFFFF7FFF;
                        }
                    }
                    depth += extra_depth;
                    sum = scr + extra_scr;
                    if ((~(scr ^ extra_scr) & (scr ^ sum)) & 0x80000000)
                    {
                        xport_mips_overflow_exception(stage == 0 ? (packed & 0x100 ? 0x80036F6C : 0x80036FA8) : 0x80037048);
                        return;
                    }
                    if (stage == 0)
                        actor_render_state.geometry_cache.depth[idx >> 1] = ((uint16)depth);
                    scratch->depth[(depth_offset - ACTOR_DRAW_DEPTH_OFFSET) >> 1].bits = depth;
                    if (stage == 0)
                        actor_render_state.geometry_cache.scr[idx >> 1] = sum;
                    scratch->scr[scr_offset >> 2] = sum;
                }
                else
                {
                    scr = scratch->scr[scr_offset >> 2];
                    if (packed & 0x100)
                    {
                        depth = (sint32)depth >> 1;
                        scr = ((sint32)scr >> 1) & 0xFFFF7FFF;
                        scratch->depth[(depth_offset - ACTOR_DRAW_DEPTH_OFFSET) >> 1].bits = depth;
                        scratch->scr[scr_offset >> 2] = scr;
                    }
                    if (pass)
                        actor_render_state.geometry_cache.depth[idx >> 1] = ((uint16)depth);
                    else
                        scratch->depth[(src_depth_offset - ACTOR_DRAW_DEPTH_OFFSET) >> 1].bits = depth;
                    if (pass)
                        actor_render_state.geometry_cache.scr[idx >> 1] = scr;
                    else
                        scratch->scr[src_scr_offset >> 2] = scr;
                }
            }
            if ((depth_offset - (ACTOR_SCRATCH_OVERFLOW_OFFSET - 2)) < 2)
            {
                xport_mips_overflow_exception(stage == 0 ? (half_entry ? 0x80036F80 : 0x80036FBC) : stage <= 2 ? 0x80037054 : stage <= 4 ? 0x800370E8 : 0x80037154);
                return;
            }
            depth_offset += 2;
            if ((scr_offset - (ACTOR_SCRATCH_OVERFLOW_OFFSET - 4)) < 4)
            {
                xport_mips_overflow_exception(stage == 0 ? (half_entry ? 0x80036F84 : 0x80036FC0) : stage <= 2 ? 0x80037058 : stage <= 4 ? 0x800370EC : 0x80037158);
                return;
            }
            scr_offset += 4;
            if (stage == 0)
            {
                if (count == 0x80000000)
                {
                    xport_mips_overflow_exception(half_entry ? 0x80036F88 : 0x80036FC4);
                    return;
                }
                --count;
            }
            packed >>= stage == 5 ? 2 : 9;
        }
    }
    if (phase)
    {
        hd_capture_actor_lighting(source, actor_render_state.light_color);
        color_base_offset = (ACTOR_DRAW_COLOR_OFFSET - 4);
        lighting_input = model_resource_stream_input(model, ACTOR_MODEL_LIGHTING);
        stream_input = lighting_input;
        stream = model_stream_field(streams, ACTOR_MODEL_LIGHTING) + 4;
        scr_offset = ACTOR_DRAW_COLOR_OFFSET;
        for (pass = 0; pass < 2; ++pass)
        {
            if (stream_input.data && stream_input.size >= sizeof(count) && (stream - stream_input.address) <= stream_input.size - sizeof(count))
                memcpy(&count, stream_input.data + (stream - stream_input.address), sizeof(count));
            else
                count = actor_render_packed_word(stream_input, (stream - stream_input.address));
            if ((sint32)stream > 0x7FFFFFFB)
            {
                xport_mips_overflow_exception(0x80037194);
                return;
            }
            stream += 4;
            packed = 0;
            while (count)
            {
                if (!packed)
                {
                    if (stream_input.data && stream_input.size >= sizeof(packed) && (stream - stream_input.address) <= stream_input.size - sizeof(packed))
                        memcpy(&packed, stream_input.data + (stream - stream_input.address), sizeof(packed));
                    else
                        packed = actor_render_packed_word(stream_input, (stream - stream_input.address));
                    if ((sint32)stream > 0x7FFFFFFB)
                    {
                        xport_mips_overflow_exception(0x800371B0);
                        return;
                    }
                    stream += 4;
                }
                idx = (packed & 255) * 2;
                color = pass ? actor_render_state.geometry_cache.color[idx >> 2] : scratch->color[(((ACTOR_DRAW_COLOR_OFFSET - 4) + idx) - ACTOR_DRAW_COLOR_OFFSET) >> 2];
                if (count == 0x80000000)
                {
                    xport_mips_overflow_exception(0x800371D4);
                    return;
                }
                --count;
                scratch->color[(scr_offset - ACTOR_DRAW_COLOR_OFFSET) >> 2] = color;
                if ((scr_offset - (ACTOR_SCRATCH_OVERFLOW_OFFSET - 4)) < 4)
                {
                    xport_mips_overflow_exception(0x800371DC);
                    return;
                }
                scr_offset += 4;
                packed >>= 8;
            }
        }
        if (stream_input.data && stream_input.size >= sizeof(count) && (stream - stream_input.address) <= stream_input.size - sizeof(count))
            memcpy(&count, stream_input.data + (stream - stream_input.address), sizeof(count));
        else
            count = actor_render_packed_word(stream_input, (stream - stream_input.address));
        if ((sint32)stream > 0x7FFFFFFB)
        {
            xport_mips_overflow_exception(0x800371F4);
            return;
        }
        stream += 4;
        if ((sint32)count < -2147483645)
        {
            xport_mips_overflow_exception(0x800371F8);
            return;
        }
        remaining = (count - 3);
        color = actor_render_state.light_color;
        if (remaining >= 0)
        {
            actor_render_write_gte_vertices(&stream_input, stream, 3);
            for (;;)
            {
                xport_gte_write_data(6, color);
                remaining -= 3;
                xport_gte_execute(0x4B18043F);
                if ((sint32)stream > 0x7FFFFFE7)
                {
                    xport_mips_overflow_exception(0x80037274);
                    return;
                }
                stream += 24;
                if ((scr_offset - (ACTOR_SCRATCH_OVERFLOW_OFFSET - 12)) < 12)
                {
                    xport_mips_overflow_exception(0x8003727C);
                    return;
                }
                scr_offset += 12;
                if (remaining < 0)
                    break;
                uint32 next_vertices[6];
                actor_render_read_gte_triplet(&stream_input, stream, next_vertices);
                scratch->color[((scr_offset - 12) - ACTOR_DRAW_COLOR_OFFSET) >> 2] = xport_gte_read_data(20);
                scratch->color[((scr_offset - 8) - ACTOR_DRAW_COLOR_OFFSET) >> 2] = xport_gte_read_data(21);
                scratch->color[((scr_offset - 4) - ACTOR_DRAW_COLOR_OFFSET) >> 2] = xport_gte_read_data(22);
                xport_gte_write_data(0, next_vertices[0]);
                xport_gte_write_data(1, next_vertices[1]);
                xport_gte_write_data(2, next_vertices[2]);
                xport_gte_write_data(3, next_vertices[3]);
                xport_gte_write_data(4, next_vertices[4]);
                xport_gte_write_data(5, next_vertices[5]);
            }
            scratch->color[((scr_offset - 12) - ACTOR_DRAW_COLOR_OFFSET) >> 2] = xport_gte_read_data(20);
            scratch->color[((scr_offset - 8) - ACTOR_DRAW_COLOR_OFFSET) >> 2] = xport_gte_read_data(21);
            scratch->color[((scr_offset - 4) - ACTOR_DRAW_COLOR_OFFSET) >> 2] = xport_gte_read_data(22);
        }
        remaining += 2;
        if (remaining >= 0)
        {
            actor_render_write_gte_vertices(&stream_input, stream, 1);
            xport_gte_write_data(6, color);
            if (remaining)
            {
                if ((sint32)stream > 0x7FFFFFEF)
                {
                    xport_mips_overflow_exception(0x800372AC);
                    return;
                }
                stream += 16;
                xport_gte_execute(0x4B08041B);
                if (stream_input.data && stream_input.size >= sizeof(first_xy) && (stream - 8 - stream_input.address) <= stream_input.size - sizeof(first_xy))
                    memcpy(&first_xy, stream_input.data + (stream - 8 - stream_input.address), sizeof(first_xy));
                else
                    first_xy = actor_render_packed_word(stream_input, (stream - 8 - stream_input.address));
                if (stream_input.data && stream_input.size >= sizeof(first_z) && (stream - 4 - stream_input.address) <= stream_input.size - sizeof(first_z))
                    memcpy(&first_z, stream_input.data + (stream - 4 - stream_input.address), sizeof(first_z));
                else
                    first_z = actor_render_packed_word(stream_input, (stream - 4 - stream_input.address));
                xport_gte_write_data(0, first_xy);
                xport_gte_write_data(1, first_z);
                xport_gte_write_data(6, color);
                sum = xport_gte_read_data(22);
                if ((scr_offset - (ACTOR_SCRATCH_OVERFLOW_OFFSET - 8)) < 8)
                {
                    xport_mips_overflow_exception(0x800372CC);
                    return;
                }
                scr_offset += 8;
                xport_gte_execute(0x4B08041B);
                scratch->color[((scr_offset - 8) - ACTOR_DRAW_COLOR_OFFSET) >> 2] = sum;
                scratch->color[((scr_offset - 4) - ACTOR_DRAW_COLOR_OFFSET) >> 2] = xport_gte_read_data(22);
            }
            else
            {
                if ((sint32)stream > 0x7FFFFFF7)
                {
                    xport_mips_overflow_exception(0x800372E0);
                    return;
                }
                stream += 8;
                xport_gte_execute(0x4B08041B);
                if ((scr_offset - (ACTOR_SCRATCH_OVERFLOW_OFFSET - 4)) < 4)
                {
                    xport_mips_overflow_exception(0x800372E8);
                    return;
                }
                scr_offset += 4;
                scratch->color[((scr_offset - 4) - ACTOR_DRAW_COLOR_OFFSET) >> 2] = xport_gte_read_data(22);
            }
        }
        if (lighting_input.data && lighting_input.size >= sizeof(idx) && (model_stream_field(streams, ACTOR_MODEL_LIGHTING) - lighting_input.address) <= lighting_input.size - sizeof(idx))
            memcpy(&idx, lighting_input.data + (model_stream_field(streams, ACTOR_MODEL_LIGHTING) - lighting_input.address), sizeof(idx));
        else
            idx = actor_render_packed_word(lighting_input, (model_stream_field(streams, ACTOR_MODEL_LIGHTING) - lighting_input.address));
        scr_offset = color_base_offset + idx;
        if (idx >= ACTOR_SCRATCH_OVERFLOW_OFFSET - color_base_offset && idx < 0x80000000u)
        {
            xport_mips_overflow_exception(0x80037300);
            return;
        }
        for (pass = 0; pass < 2; ++pass)
        {
            if (stream_input.data && stream_input.size >= sizeof(count) && (stream - stream_input.address) <= stream_input.size - sizeof(count))
                memcpy(&count, stream_input.data + (stream - stream_input.address), sizeof(count));
            else
                count = actor_render_packed_word(stream_input, (stream - stream_input.address));
            if ((sint32)stream > 0x7FFFFFFB)
            {
                xport_mips_overflow_exception(0x8003730C);
                return;
            }
            stream += 4;
            packed = 0;
            while (count)
            {
                if (!packed)
                {
                    if (stream_input.data && stream_input.size >= sizeof(packed) && (stream - stream_input.address) <= stream_input.size - sizeof(packed))
                        memcpy(&packed, stream_input.data + (stream - stream_input.address), sizeof(packed));
                    else
                        packed = actor_render_packed_word(stream_input, (stream - stream_input.address));
                    if ((sint32)stream > 0x7FFFFFFB)
                    {
                        xport_mips_overflow_exception(0x80037328);
                        return;
                    }
                    stream += 4;
                }
                idx = (packed & 255) * 2;
                packed >>= 8;
                src_scr_offset = (ACTOR_DRAW_COLOR_OFFSET - 4) + idx;
                color = scratch->color[(scr_offset - ACTOR_DRAW_COLOR_OFFSET) >> 2];
                if (count == 0x80000000)
                {
                    xport_mips_overflow_exception(0x80037350);
                    return;
                }
                --count;
                if (pass)
                    scratch->color[(src_scr_offset - ACTOR_DRAW_COLOR_OFFSET) >> 2] = color;
                else
                    actor_render_state.geometry_cache.color[idx >> 2] = color;
                if ((scr_offset - (ACTOR_SCRATCH_OVERFLOW_OFFSET - 4)) < 4)
                {
                    xport_mips_overflow_exception(0x8003735C);
                    return;
                }
                scr_offset += 4;
            }
        }
    }
    hd_capture_actor_scene(source, frame_clock.draw_bank, phase, chain, packets);
    stream_input = model_resource_stream_input(model, ACTOR_MODEL_POLYGONS);
    stream = model_stream_field(streams, ACTOR_MODEL_POLYGONS);
    for (shape = 0; shape < 4; ++shape)
    {
        uint32 rec_words = shape == 3 ? 3 : 2;
        ACTOR_MODEL_WORD_VIEW rec = {0};
        uint32 rec_idx = 0;
        if (stream_input.data && stream_input.size >= sizeof(count) && (stream - stream_input.address) <= stream_input.size - sizeof(count))
            memcpy(&count, stream_input.data + (stream - stream_input.address), sizeof(count));
        else
            count = actor_render_packed_word(stream_input, (stream - stream_input.address));
        if ((sint32)stream > 0x7FFFFFFB)
        {
            xport_mips_overflow_exception(shape == 0 ? 0x80037388 : shape == 1 ? 0x80037488 : shape == 2 ? 0x80037594 : 0x800376B8);
            return;
        }
        stream += 4;
        if (count <= PSX_DRAM_SIZE / sizeof(uint32) / rec_words)
        {
            uint32 word_count = count * rec_words;
            uint32 input_offset = stream - stream_input.address;

            if (stream_input.data && !(stream & 3) && input_offset <= stream_input.size && word_count <= (stream_input.size - input_offset) / sizeof(uint32))
                rec = (ACTOR_MODEL_WORD_VIEW){(const uint32 *)(stream_input.data + input_offset)};
            else
                rec = actor_render_packed_words(stream_input, stream, word_count);
        }
        while (count)
        {
            if (rec.data)
                polygon = actor_render_packed_lane(rec, rec_idx);
            else if (stream_input.data && stream_input.size >= sizeof(polygon) && (stream - stream_input.address) <= stream_input.size - sizeof(polygon))
                memcpy(&polygon, stream_input.data + (stream - stream_input.address), sizeof(polygon));
            else
                polygon = actor_render_packed_word(stream_input, (stream - stream_input.address));
            first_idx = polygon & 0x1FC;
            second_idx = (polygon >> 7) & 0x1FC;
            third_idx = (polygon >> 14) & 0x1FC;
            clip_idx = shape & 1 ? polygon >> 23 : third_idx;
            xport_gte_write_data(12, scratch->scr[first_idx >> 2]);
            xport_gte_write_data(13, scratch->scr[second_idx >> 2]);
            xport_gte_write_data(14, scratch->scr[clip_idx >> 2]);
            xport_gte_execute(0x4B400006);
            if (shape & 1)
            {
                if (rec.data)
                    flags = actor_render_packed_lane(rec, rec_idx + 1);
                else if (stream_input.data && stream_input.size >= sizeof(flags) && (stream + 4 - stream_input.address) <= stream_input.size - sizeof(flags))
                    memcpy(&flags, stream_input.data + (stream + 4 - stream_input.address), sizeof(flags));
                else
                    flags = actor_render_packed_word(stream_input, (stream + 4 - stream_input.address));
                if (shape == 1)
                    first_depth = scratch->depth[first_idx >> 2].bits;
            }
            else
            {
                first_depth = scratch->depth[first_idx >> 2].bits;
                second_depth = scratch->depth[third_idx >> 2].bits;
                flags = polygon;
            }
            --count;
            clip = xport_gte_read_data(24);
            bias = (sint32)flags >> 25;
            if ((flags & 0x1000000) && clip <= 0)
                bias = -bias;
            if (shape == 1)
                second_depth = scratch->depth[clip_idx >> 2].bits;
            if ((flags & 0x1000000) || clip > 0)
            {
                if (shape == 3)
                {
                    first_depth = scratch->depth[first_idx >> 2].bits;
                    second_depth = scratch->depth[clip_idx >> 2].bits;
                }
                sum = first_depth + second_depth - (uint32)bias;
                ordering_entry = ((sum * 2) & 0xFFC) >> 2;
                if (shape & 1)
                    fourth_scr = scratch->scr[third_idx >> 2];
                ordering_header = graphics_game_ordering_entry(chain, ordering_entry);
                ordering_tag = *ordering_header;
                packet_link = output & 0xFFFFFF;
                if (shape == 0)
                {
                    XASSERT(packet_storage.data && output - packet_storage.address <= packet_storage.size && sizeof(POLY_FT3) <= packet_storage.size - (output - packet_storage.address));
                    flat_triangle = (POLY_FT3 *)(packet_storage.data + (output - packet_storage.address));
                    packet_tag = &flat_triangle->tag;
                }
                else if (shape == 1)
                {
                    XASSERT(packet_storage.data && output - packet_storage.address <= packet_storage.size && sizeof(POLY_FT4) <= packet_storage.size - (output - packet_storage.address));
                    flat_quad = (POLY_FT4 *)(packet_storage.data + (output - packet_storage.address));
                    packet_tag = &flat_quad->tag;
                }
                else if (shape == 2)
                {
                    XASSERT(packet_storage.data && output - packet_storage.address <= packet_storage.size && sizeof(POLY_GT3) <= packet_storage.size - (output - packet_storage.address));
                    gouraud_triangle = (POLY_GT3 *)(packet_storage.data + (output - packet_storage.address));
                    packet_tag = &gouraud_triangle->tag;
                }
                else
                {
                    XASSERT(packet_storage.data && output - packet_storage.address <= packet_storage.size && sizeof(POLY_GT4) <= packet_storage.size - (output - packet_storage.address));
                    gouraud_quad = (POLY_GT4 *)(packet_storage.data + (output - packet_storage.address));
                    packet_tag = &gouraud_quad->tag;
                }
                if (phase)
                {
                    if (!(shape & 1))
                        if (rec.data)
                            packed = actor_render_packed_lane(rec, rec_idx + 1);
                        else if (stream_input.data && stream_input.size >= sizeof(packed) && (stream + 4 - stream_input.address) <= stream_input.size - sizeof(packed))
                            memcpy(&packed, stream_input.data + (stream + 4 - stream_input.address), sizeof(packed));
                        else
                            packed = actor_render_packed_word(stream_input, (stream + 4 - stream_input.address));
                    if (shape == 0)
                    {
                        idx = packed;
                        src_scr_offset = color_base_offset + idx;
                        if (idx >= ACTOR_SCRATCH_OVERFLOW_OFFSET - color_base_offset && idx < 0x80000000u)
                        {
                            xport_mips_overflow_exception(0x80037448);
                            return;
                        }
                        color = scratch->color[(src_scr_offset - ACTOR_DRAW_COLOR_OFFSET) >> 2];
                        flat_triangle->rgbc.rgbc = color | 0x24000000;
                    }
                    else if (shape == 1)
                    {
                        color = scratch->color[((color_base_offset + (flags & 0x1FC)) - ACTOR_DRAW_COLOR_OFFSET) >> 2];
                        sum = color + 0x2C000000;
                        if ((~(color ^ 0x2C000000) & (color ^ sum)) & 0x80000000)
                        {
                            xport_mips_overflow_exception(0x8003755C);
                            return;
                        }
                        flat_quad->rgbc.rgbc = sum;
                    }
                    else if (shape == 2)
                    {
                        color = scratch->color[((color_base_offset + (packed & 0x1FC)) - ACTOR_DRAW_COLOR_OFFSET) >> 2];
                        first_xy = scratch->color[((color_base_offset + ((packed >> 7) & 0x1FC)) - ACTOR_DRAW_COLOR_OFFSET) >> 2];
                        second_xy = scratch->color[((color_base_offset + (packed >> 16)) - ACTOR_DRAW_COLOR_OFFSET) >> 2];
                        sum = color + 0x34000000;
                        if ((~(color ^ 0x34000000) & (color ^ sum)) & 0x80000000)
                        {
                            xport_mips_overflow_exception(0x8003767C);
                            return;
                        }
                        gouraud_triangle->p[0].rgbc.rgbc = sum;
                        gouraud_triangle->p[1].rgbc.rgbc = first_xy;
                        gouraud_triangle->p[2].rgbc.rgbc = second_xy;
                    }
                    else
                    {
                        if (rec.data)
                            packed = actor_render_packed_lane(rec, rec_idx + 2);
                        else if (stream_input.data && stream_input.size >= sizeof(packed) && (stream + 8 - stream_input.address) <= stream_input.size - sizeof(packed))
                            memcpy(&packed, stream_input.data + (stream + 8 - stream_input.address), sizeof(packed));
                        else
                            packed = actor_render_packed_word(stream_input, (stream + 8 - stream_input.address));
                        color = scratch->color[((color_base_offset + (flags & 0x1FC)) - ACTOR_DRAW_COLOR_OFFSET) >> 2];
                        first_xy = scratch->color[((color_base_offset + (packed & 0x1FC)) - ACTOR_DRAW_COLOR_OFFSET) >> 2];
                        second_xy = scratch->color[((color_base_offset + ((packed >> 7) & 0x1FC)) - ACTOR_DRAW_COLOR_OFFSET) >> 2];
                        third_xy = scratch->color[((color_base_offset + (packed >> 16)) - ACTOR_DRAW_COLOR_OFFSET) >> 2];
                        sum = color + 0x3C000000;
                        if ((~(color ^ 0x3C000000) & (color ^ sum)) & 0x80000000)
                        {
                            xport_mips_overflow_exception(0x800377B4);
                            return;
                        }
                        gouraud_quad->p[0].rgbc.rgbc = sum;
                        gouraud_quad->p[1].rgbc.rgbc = first_xy;
                        gouraud_quad->p[2].rgbc.rgbc = second_xy;
                        gouraud_quad->p[3].rgbc.rgbc = third_xy;
                    }
                }
                if (shape == 0)
                {
                    flat_triangle->p[0].xy.xy = xport_gte_read_data(12);
                    flat_triangle->p[1].xy.xy = xport_gte_read_data(13);
                    flat_triangle->p[2].xy.xy = xport_gte_read_data(14);
                }
                else if (shape == 1)
                {
                    flat_quad->p[0].xy.xy = xport_gte_read_data(12);
                    flat_quad->p[1].xy.xy = xport_gte_read_data(13);
                    flat_quad->p[2].xy.xy = fourth_scr;
                    flat_quad->p[3].xy.xy = xport_gte_read_data(14);
                }
                else if (shape == 2)
                {
                    gouraud_triangle->p[0].xy.xy = xport_gte_read_data(12);
                    gouraud_triangle->p[1].xy.xy = xport_gte_read_data(13);
                    gouraud_triangle->p[2].xy.xy = xport_gte_read_data(14);
                }
                else
                {
                    gouraud_quad->p[0].xy.xy = xport_gte_read_data(12);
                    gouraud_quad->p[1].xy.xy = xport_gte_read_data(13);
                    gouraud_quad->p[2].xy.xy = fourth_scr;
                    gouraud_quad->p[3].xy.xy = xport_gte_read_data(14);
                }
                *packet_tag = (ordering_tag & 0xFFFFFF) | (shape == 0 ? 0x07000000 : shape == 3 ? 0x0C000000 : 0x09000000);
                *ordering_header = packet_link;
            }
            idx = rec_words * sizeof(uint32);
            if ((sint32)stream > 0x7FFFFFFF - (sint32)idx)
            {
                xport_mips_overflow_exception(shape == 0 ? 0x80037478 : shape == 1 ? 0x80037584 : shape == 2 ? 0x800376A8 : 0x800377EC);
                return;
            }
            stream += idx;
            if (rec.data)
                rec_idx += rec_words;
            idx = shape == 0 ? 32 : shape == 3 ? 52 : 40;
            if ((shape == 1 || shape == 3) && (sint32)output > 0x7FFFFFFF - (sint32)idx)
            {
                xport_mips_overflow_exception(shape == 1 ? 0x8003758C : 0x800377F4);
                return;
            }
            output += idx;
        }
    }
}

static uint32 actor_render_copy_initial_switch_tex(const ACTOR_IDENTITY *object)
{
    const sint8 *rec;
    sint32 first;
    sint32 second;
    sint32 third;
    const TEXTURE_POINT *pos;
    const TEXTURE_SIZE *size;
    const TEXTURE_POINT *dst;
    sint32 x;
    sint32 y;
    sint32 side;
    PSX_RECT rect;
    FUNCTION_MARKER(0x80033D0C, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_object = object;
    rec = tex_switch_profiles[(uint32)(sint16)identity_object->model];
    first = rec[0];
    if (first == -1)
        return 0xFFFFFFFC;
    pos = &tex_pos[(uint32)first];
    rect.x = pos->x;
    second = rec[1];
    third = rec[2];
    rect.y = pos->y;
    size = &tex_dimensions[(uint32)second];
    rect.w = size->w;
    rect.h = size->h;
    dst = &tex_pos[(uint32)third];
    y = (sint16)dst->y;
    side = identity_object->side;
    x = (sint16)dst->x;
    if (side)
    {
        rect.y = (sint16)((uint16)rect.y + 256);
        y += 256;
    }
    return MoveImage(&rect, x, y);
}

static uint32 actor_render_copy_initial_frame_tex(const ACTOR_IDENTITY *object)
{
    const sint8 *rec;
    const TEXTURE_SIZE *size;
    const TEXTURE_POINT *pos;
    const TEXTURE_POINT *dst;
    sint32 second;
    sint32 third;
    sint32 x;
    sint32 y;
    sint32 side;
    PSX_RECT rect;
    FUNCTION_MARKER(0x8003404C, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_object = object;
    if ((sint16)identity_object->character != 17)
        return 0x80090000;
    rec = tex_frame_profiles[(uint32)(sint16)identity_object->model - 42];
    size = &tex_dimensions[(uint32)rec[0]];
    rect.w = size->w;
    rect.h = size->h;
    second = rec[1];
    third = rec[2];
    pos = &tex_pos[(uint32)second];
    rect.x = pos->x;
    rect.y = pos->y;
    dst = &tex_pos[(uint32)third];
    y = (sint16)dst->y;
    side = identity_object->side;
    x = (sint16)dst->x;
    if (side)
    {
        rect.y = (sint16)((uint16)rect.y + 4);
        y += 4;
    }
    return MoveImage(&rect, x, y);
}

void actor_render_load_resources(const ACTOR_IDENTITY *object, RESOURCE_ARCHIVE_SECTION archive_src, ACTOR_MODEL_RESOURCE_SOURCE model, ACTOR_AUX_RESOURCE_SOURCE extra)
{
    uint32 archive = archive_src.address;
    const uint8 *native_data = archive_src.data;
    uint32 native_size = archive_src.size;
    sint32 character;
    uint32 actor;
    uint32 val;
    uint32 idx;
    FUNCTION_MARKER(0x80035BC0, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_object = object;
    character = (sint16)identity_object->model;
    actor = (uint32)(object - actor_identity);
    ACTOR_TRANSFORM *transform_object = &actor_transform[actor];
    if ((uint32)(character - 47) < 4)
    {
        RESOURCE_ARCHIVE_SECTION directory_src = archive_src;
        if (native_size < 36)
            directory_src.data = NULL;
        for (idx = 47; idx < 51; ++idx)
        {
            RESOURCE_ARCHIVE_SECTION member;
            member.address = resource_archive_member_address(work_resource_storage_input(), directory_src, (idx - 47));
            member.data = NULL;
            member.size = 0;
            uint32 offset = member.address - archive;
            if (native_data && native_size >= (idx - 47) * 8 + 12)
            {
                uint32 len;
                memcpy(&len, native_data + (idx - 47) * 8 + 8, sizeof(len));
                if (offset <= native_size && len <= native_size - offset)
                {
                    member.data = native_data + offset;
                    member.size = len;
                }
            }
            actor_render_upload_texs(actor, (sint32)idx, member, archive);
        }
    }
    else
    {
        actor_render_upload_texs(actor, character, archive_src, archive);
    }
    DrawSync(0);
    val = model_resource_field(&(model.recs[0]), metadata[1]) << 12;
    val = (uint32)(((uint64)val * 0x51EB851F) >> 32) >> 5;
    transform_object->motion_scale = ((uint16)val);
    transform_object->model_scale = ((uint16)val);
    actor_render_relocate_model(model.recs, model.encoded_base, ACTOR_MODEL_RECORD_COUNT, object);
    if (match_control.session.mode != 8)
        actor_render_relocate_auxiliary(extra.resource, extra.encoded_base, 18);
    actor_render_copy_initial_switch_tex(object);
    actor_render_copy_initial_frame_tex(object);
    actor_render_init_tex_offsets(object);
}

static uint32 actor_render_init_special_packets(const ACTOR_IDENTITY *object)
{
    sint32 kind;
    uint32 actor;
    uint32 row;
    ACTOR_PACKET_CURSOR outputs[2];
    ACTOR_PACKET_CURSOR *saved_cursors;
    FUNCTION_MARKER(0x800313C8, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_object = object;
    kind = (sint16)identity_object->character;
    actor = identity_object->side;
    if (kind != 4 && kind != 15)
        return 15;
    saved_cursors = work_memory.special_actor_packets[actor];
    draw_packets_copy_actor_cursors(actor, saved_cursors, saved_cursors + 1);
    for (row = 0; row < 2; ++row)
    {
        ACTOR_RESOURCE_INPUT storage = saved_cursors[row].storage;
        uint32 packet = storage.address + saved_cursors[row].offset;
        uint8 colors[18];
        uint8 selectors[10];
        uint8 black[3] = {0, 0, 0};
        const uint8 *pal[2];
        uint32 idx;
        uint32 color_offset;
        uint32 page;
        sint32 character;
        for (idx = 0; idx < 4; ++idx)
        {
            const uint32 *address = special_color_words + idx;
            uint32 upper = *address;
            uint32 val = *address;
            colors[idx * 4] = val;
            colors[idx * 4 + 1] = (val >> 8);
            colors[idx * 4 + 2] = (val >> 16);
            colors[idx * 4 + 3] = (val >> 24);
            (void)upper;
        }
        colors[16] = special_color_tail[0];
        colors[17] = special_color_tail[1];
        for (idx = 0; idx < 2; ++idx)
        {
            const uint32 *address = special_selector_words + idx;
            uint32 upper = *address;
            uint32 val = *address;
            selectors[idx * 4] = val;
            selectors[idx * 4 + 1] = (val >> 8);
            selectors[idx * 4 + 2] = (val >> 16);
            selectors[idx * 4 + 3] = (val >> 24);
            (void)upper;
        }
        selectors[8] = special_selector_tail[0];
        selectors[9] = special_selector_tail[1];
        character = (sint16)identity_object->model;
        color_offset = row * 3 + (character == 8 ? 0 : character == 9 ? 6 : 12);
        pal[0] = black;
        pal[1] = colors + color_offset;
        page = getTPage(0, 1, 512, 0) & 0xFFFF;
        for (idx = 0; idx < 10; ++idx)
        {
            XASSERT(storage.data && packet - storage.address <= storage.size && sizeof(POLY_GT4) <= storage.size - (packet - storage.address));
            POLY_GT4 *polygon = (POLY_GT4 *)(storage.data + (packet - storage.address));
            uint32 selector = selectors[idx];
            uint32 vertex;
            uint32 opcode;
            setPolyGT4(polygon);
            for (vertex = 0; vertex < 4; ++vertex)
            {
                const uint8 *color = pal[(selector >> vertex) & 1];
                setRGB0((uint8 *)polygon + vertex * sizeof(POINT_CT), color[0], color[1], color[2]);
            }
            opcode = polygon->p[0].rgbc.code;
            setUV4(polygon, 0, 0, 0, 0, 0, 0, 0, 0);
            polygon->p[1].attr = page;
            polygon->p[0].attr = 0x7FD1;
            polygon->p[0].rgbc.code = opcode | 2;
            packet += 52;
        }
        outputs[row] = saved_cursors[row];
        outputs[row].offset = packet - storage.address;
    }
    return draw_packets_set_actor_cursors(actor, outputs[0], outputs[1]);
}

static uint32 actor_render_draw_special_packets(const ACTOR_IDENTITY *actor)
{
    union
    {
        uint32 words[18];
        uint16 halves[36];
    } points;

    uint16 depths[4];
    uint8 idxs[50];
    sint32 mode;
    sint32 scale;
    sint32 angle0;
    sint32 angle1;
    sint32 c0;
    sint32 s0;
    sint32 c1;
    sint32 s1;
    uint32 packet;
    ACTOR_RESOURCE_INPUT storage;
    const WORK_ORDERING_TABLE *ordering;
    uint32 idx;
    FUNCTION_MARKER(0x8003172C, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    mode = (sint16)identity_actor->character;
    if (mode != 4)
    {
        if (mode != 15)
            return 15;
        mode = (sint16)identity_actor->motion_character;
        if (mode != 4)
            return mode;
    }
    actor_render_set_composed_gte_matrix(&camera_state.render_matrix[0].data, &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[10].world.sdk);
    geometry_project_vertices(actor_shadow_vertices, points.words + 1, depths, 4);
    scale = (sint16)depths[0] < 10 ? 200 : 2000 / (sint16)depths[0];
    angle0 = ratan2((sint16)points.halves[4] - (sint16)points.halves[2], (sint16)points.halves[5] - (sint16)points.halves[3]);
    angle1 = ratan2((sint16)points.halves[8] - (sint16)points.halves[6], (sint16)points.halves[9] - (sint16)points.halves[7]);
    c0 = rcos(((uint32)angle0 & 4095)) * scale / 4096;
    s0 = rsin(((uint32)angle0 & 4095)) * scale / 4096;
    c1 = rcos(((uint32)angle1 & 4095)) * scale / 4096;
    s1 = rsin(((uint32)angle1 & 4095)) * scale / 4096;
    points.halves[0] = (uint16)(points.halves[2] - s0);
    points.halves[1] = (uint16)(points.halves[3] - c0);
    points.halves[10] = (uint16)(points.halves[8] + s1);
    points.halves[11] = (uint16)(points.halves[9] + c1);
    for (idx = 0; idx < 6; ++idx)
    {
        uint32 upper = 12 + idx * 2;
        uint32 lower = 24 + idx * 2;
        if (idx == 3)
        {
            c0 = c1;
            s0 = s1;
        }
        points.halves[upper] = (uint16)(points.halves[idx * 2] + c0);
        points.halves[upper + 1] = (uint16)(points.halves[idx * 2 + 1] - s0);
        points.halves[lower] = (uint16)(points.halves[idx * 2] - c0);
        points.halves[lower + 1] = (uint16)(points.halves[idx * 2 + 1] + s0);
        if (idx == 0 || idx == 5)
        {
            points.halves[upper] = (uint16)(points.halves[upper] - (c0 >> 2));
            points.halves[upper + 1] = (uint16)(points.halves[upper + 1] + (s0 >> 2));
            points.halves[lower] = (uint16)(points.halves[lower] + (c0 >> 2));
            points.halves[lower + 1] = (uint16)(points.halves[lower + 1] - (s0 >> 2));
        }
    }
    points.halves[10] = (uint16)(points.halves[10] + (s0 >> 2));
    points.halves[11] = (uint16)(points.halves[11] + (c0 >> 2));
    mode = identity_actor->side;
    idx = frame_clock.draw_bank;
    storage = work_memory.special_actor_packets[(uint32)mode][idx].storage;
    packet = storage.address + work_memory.special_actor_packets[(uint32)mode][idx].offset;
    for (idx = 0; idx < 48; idx += 16)
    {
        uint32 first = special_face_words[idx / 4];
        uint32 second = special_face_words[idx / 4 + 1];
        uint32 third = special_face_words[idx / 4 + 2];
        uint32 fourth = special_face_words[idx / 4 + 3];
        uint32 byte;
        for (byte = 0; byte < 4; ++byte)
        {
            idxs[idx + byte] = (first >> (byte * 8));
            idxs[idx + byte + 4] = (second >> (byte * 8));
            idxs[idx + byte + 8] = (third >> (byte * 8));
            idxs[idx + byte + 12] = (fourth >> (byte * 8));
        }
    }
    {
        uint8 first = special_face_tail[0];
        uint8 second = special_face_tail[1];
        idxs[48] = first;
        idxs[49] = second;
    }
    ordering = work_memory.ordering_table;
    for (idx = 0; idx < 10; ++idx)
    {
        XASSERT(storage.data && packet - storage.address <= storage.size && sizeof(POLY_GT4) <= storage.size - (packet - storage.address));
        POLY_GT4 *polygon = (POLY_GT4 *)(storage.data + (packet - storage.address));
        uint32 *ordering_header;
        uint32 face = idx * 5;
        uint32 depth_entry;
        uint32 link;
        polygon->p[0].xy.x = points.halves[idxs[face] * 2];
        polygon->p[0].xy.y = points.halves[idxs[face] * 2 + 1];
        polygon->p[1].xy.x = points.halves[idxs[face + 1] * 2];
        polygon->p[1].xy.y = points.halves[idxs[face + 1] * 2 + 1];
        polygon->p[2].xy.x = points.halves[idxs[face + 2] * 2];
        polygon->p[2].xy.y = points.halves[idxs[face + 2] * 2 + 1];
        polygon->p[3].xy.x = points.halves[idxs[face + 3] * 2];
        polygon->p[3].xy.y = points.halves[idxs[face + 3] * 2 + 1];
        depth_entry = ((uint32)(sint32)(sint16)depths[idxs[face + 4]] - 8) & 1023;
        ordering_header = graphics_game_ordering_entry(ordering, depth_entry);
        link = *ordering_header;
        polygon->tag = (link & 0xFFFFFF) | 0x0C000000;
        link = *ordering_header;
        *ordering_header = (link & 0xFF000000) | (packet & 0xFFFFFF);
        HD_SPECIAL_QUAD native = {.packet = polygon, .mode = 1, .bias = 8, .command = polygon->p[0].rgbc.code, .page = polygon->p[1].attr, .clut = polygon->p[0].attr};

        hd_camera_transform(&native.camera, 1);
        hd_actor_world_transform((uint32)(actor - actor_identity), 10, &native.model);
        for (uint32 axis = 0; axis < 3; ++axis)
            ((float *)&native.relative)[axis] = native.model.t[axis];
        for (uint32 corner = 0; corner < 4; ++corner)
        {
            native.ribbon[corner] = actor_shadow_vertices[corner].vector;
            native.geometry[corner].vx = idxs[face + corner];
            native.colors[corner] = polygon->p[corner].rgbc.rgbc;
            native.uv[corner] = polygon->p[corner].uv.uv;
        }
        hd_capture_special_quad((uint32)(actor - actor_identity) * 10 + idx, &native, NULL, frame_clock.draw_bank);
        packet += 52;
    }
    return 0;
}

static uint32 actor_render_build_part_packets(ACTOR_MODEL_RECORD *recs, ACTOR_RENDER_PART *slot, sint32 idx, uint32 color, uint32 actor, uint32 buffer_idx, sint32 character)
{
    uint32 model_idx;
    uint32 first_uv;
    uint32 second_uv;
    uint32 uv_adjust = 0;
    uint32 character_offset = (uint32)character - 47;
    uint32 rec_offset;
    ACTOR_MODEL_RECORD *model_part;
    uint32 val;
    uint32 stream;
    uint32 pal;
    uint32 coords;
    uint32 pal_bytes;
    uint32 coord_bytes;
    ACTOR_MODEL_TEXTURE_VIEW tex_tables = {0};
    ACTOR_RESOURCE_INPUT tex_input;
    const uint8 *shared_tex_data = NULL;
    const uint32 dram_end = 0x80000000u + PSX_DRAM_SIZE;
    ACTOR_PACKET_CURSOR *first_table;
    ACTOR_PACKET_CURSOR *second_table;
    uint32 first_packet;
    uint32 second_packet;
    uint32 result;
    uint32 grp;
    FUNCTION_MARKER(0x80035190, "SLUS_004.02");
    model_idx = part_model_idx[(uint32)idx] + buffer_idx;
    first_uv = actor ? 0x7F000000 : 0x7E000000;
    second_uv = actor ? 0x00160000 : 0x00060000;
    if (character_offset < 4)
    {
        first_uv += character_offset * 0x00400040;
        uv_adjust = character_offset << 6;
        second_uv += uv_adjust;
    }
    rec_offset = model_idx * 56;
    model_part = &recs[model_idx];
    val = model_resource_field(model_part, streams.word[ACTOR_MODEL_VERTICES]);
    if (!val)
    {
        slot->models[1] = NULL;
        return 0;
    }
    if (buffer_idx)
    {
        uint32 eligible = part_secondary_enabled[(uint32)idx];
        if (eligible != 1)
        {
            slot->models[1] = NULL;
            return rec_offset + 16;
        }
        slot->models[1] = model_part;
    }
    else
    {
        slot->models[0] = model_part;
    }
    stream = model_resource_field(model_part, streams.word[ACTOR_MODEL_TEXTURE_PACKETS]);
    tex_input = model_resource_stream_input(model_part, ACTOR_MODEL_TEXTURE_PACKETS);
    {
        ACTOR_RESOURCE_INPUT common = work_resource_storage_input();

        if (common.data && common.address >= 0x800B0548u && common.address < 0x80200000u && common.size >= 0x80200000u - common.address && tex_input.data && tex_input.address >= 0x800B0548u && tex_input.address < 0x80200000u && tex_input.size <= 0x80200000u - tex_input.address)
        {
            const uint8 *expected = common.data - (common.address - 0x800B0548u) + (tex_input.address - 0x800B0548u);

            if (tex_input.data == expected)
                shared_tex_data = expected;
        }
    }
    first_table = work_memory.actor_primary[actor];
    second_table = first_table + 1;
    if (buffer_idx)
    {
        slot->packets[1][0] = *first_table;
        slot->packets[1][1] = *second_table;
    }
    else
    {
        slot->packets[0][0] = *first_table;
        slot->packets[0][1] = *second_table;
    }
    pal = stream + 2;
    first_packet = first_table->storage.address + first_table->offset;
    if (tex_input.data && tex_input.size >= sizeof(uint16))
    {
        uint16 len;

        memcpy(&len, tex_input.data, sizeof(len));
        val = len;
    }
    else
        val = actor_render_tex_val(tex_input, stream - tex_input.address, ACTOR_TEXTURE_HALFWORD);
    second_packet = second_table->storage.address + second_table->offset;
    pal_bytes = val;
    stream += pal_bytes;
    if (tex_input.data && stream - tex_input.address <= tex_input.size && sizeof(uint16) <= tex_input.size - (stream - tex_input.address))
    {
        uint16 len;

        memcpy(&len, tex_input.data + (stream - tex_input.address), sizeof(len));
        result = len;
    }
    else
        result = actor_render_tex_val(tex_input, stream - tex_input.address, ACTOR_TEXTURE_HALFWORD);
    coord_bytes = result;
    coords = stream + 2;
    stream += coord_bytes;
    if (tex_input.data && pal_bytes >= 2 && coord_bytes >= 2 && pal_bytes + coord_bytes <= tex_input.size)
        tex_tables = (ACTOR_MODEL_TEXTURE_VIEW){tex_input.data};
    else if (pal_bytes >= 2 && coord_bytes >= 2 && pal - 2 >= 0x80000000u && pal - 2 < dram_end && pal_bytes + coord_bytes <= dram_end - (pal - 2))
        tex_tables = actor_render_tex_input(tex_input, pal - 2, pal_bytes + coord_bytes);
    for (grp = 0; grp < 4; ++grp)
    {
        uint32 input_offset = stream - tex_input.address;
        uint32 count = tex_input.data && input_offset < tex_input.size ? tex_input.data[input_offset] : actor_render_tex_val(tex_input, stream - tex_input.address, ACTOR_TEXTURE_GROUP_COUNT);
        ++stream;
        uint32 item;
        uint32 gouraud = grp >= 2;
        uint32 quad = grp & 1;
        uint32 stride = gouraud ? (quad ? 52 : 40) : (quad ? 40 : 32);
        uint32 vertex_count = quad ? 4 : 3;
        uint32 idx_bytes = count * (quad ? 5 : 4);
        ACTOR_MODEL_TEXTURE_VIEW idxs = {0};
        uint32 idx_offset = 0;
        uint32 command = color | (gouraud ? (quad ? 0x3C000000 : 0x34000000) : (quad ? 0x2C000000 : 0x24000000));

        if (idx_bytes && tex_input.data && stream - tex_input.address <= tex_input.size && idx_bytes <= tex_input.size - (stream - tex_input.address))
        {
            idxs = (ACTOR_MODEL_TEXTURE_VIEW){tex_input.data + (stream - tex_input.address)};
            stream += idx_bytes;
        }
        else if (idx_bytes && stream >= 0x80000000u && stream < dram_end && idx_bytes <= dram_end - stream)
        {
            idxs = actor_render_tex_input(tex_input, stream, idx_bytes);
            stream += idx_bytes;
        }
        for (item = 0; item < count; ++item)
        {
            uint32 pal_idx = idxs.data ? actor_render_tex_byte(idxs, idx_offset++) : actor_render_tex_val(tex_input, (stream++ - tex_input.address), ACTOR_TEXTURE_PACKET_INDEX);
            uint32 pal_offset = 2 + pal_idx * 2;
            uint32 packed_color;

            if (tex_tables.data && pal_offset + 2 <= pal_bytes)
            {
                packed_color = actor_render_tex_byte(tex_tables, pal_offset) | ((uint32)actor_render_tex_byte(tex_tables, pal_offset + 1) << 8);
            }
            else
            {
                uint32 pal_address = pal + pal_idx * 2;
                uint32 word_offset = pal_address - tex_input.address;

                if (shared_tex_data && tex_input.size >= sizeof(uint16) && word_offset <= tex_input.size - sizeof(uint16))
                {
                    uint16 entry;

                    memcpy(&entry, shared_tex_data + word_offset, sizeof(entry));
                    packed_color = entry;
                }
                else
                {
                    packed_color = actor_render_tex_val(tex_input, (pal + pal_idx * 2 - tex_input.address), ACTOR_TEXTURE_HALFWORD);
                }
            }
            const uint32 uv_base[4] = {((packed_color & 255) << 16) + first_uv, ((packed_color & 0xFF00) << 8) + second_uv, uv_adjust, uv_adjust};
            uint32 offset;
            uint32 vertex;
            uint32 *grp_counter = &work_memory.prim_kind_count[grp];
            POINT_T *first_flat = NULL, *second_flat = NULL;
            POINT_CT *first_shaded = NULL, *second_shaded = NULL;
            RGBC *first_command = NULL, *second_command = NULL;
            if (gouraud)
            {
                XASSERT(first_table->storage.data && first_packet + 4 - first_table->storage.address <= first_table->storage.size && stride - 4 <= first_table->storage.size - (first_packet + 4 - first_table->storage.address));
                first_shaded = (POINT_CT *)(first_table->storage.data + (first_packet + 4 - first_table->storage.address));
                XASSERT(second_table->storage.data && second_packet + 4 - second_table->storage.address <= second_table->storage.size && stride - 4 <= second_table->storage.size - (second_packet + 4 - second_table->storage.address));
                second_shaded = (POINT_CT *)(second_table->storage.data + (second_packet + 4 - second_table->storage.address));
                second_shaded[0].rgbc.rgbc = command;
                first_shaded[0].rgbc.rgbc = command;
            }
            else
            {
                XASSERT(first_table->storage.data && first_packet + 4 - first_table->storage.address <= first_table->storage.size && sizeof(RGBC) <= first_table->storage.size - (first_packet + 4 - first_table->storage.address));
                first_command = (RGBC *)(first_table->storage.data + (first_packet + 4 - first_table->storage.address));
                XASSERT(second_table->storage.data && second_packet + 4 - second_table->storage.address <= second_table->storage.size && sizeof(RGBC) <= second_table->storage.size - (second_packet + 4 - second_table->storage.address));
                second_command = (RGBC *)(second_table->storage.data + (second_packet + 4 - second_table->storage.address));
                XASSERT(first_table->storage.data && first_packet + 8 - first_table->storage.address <= first_table->storage.size && stride - 8 <= first_table->storage.size - (first_packet + 8 - first_table->storage.address));
                first_flat = (POINT_T *)(first_table->storage.data + (first_packet + 8 - first_table->storage.address));
                XASSERT(second_table->storage.data && second_packet + 8 - second_table->storage.address <= second_table->storage.size && stride - 8 <= second_table->storage.size - (second_packet + 8 - second_table->storage.address));
                second_flat = (POINT_T *)(second_table->storage.data + (second_packet + 8 - second_table->storage.address));
                second_command->rgbc = command;
                first_command->rgbc = command;
            }
            if (gouraud)
            {
                for (offset = 16; offset <= (quad ? 40u : 28u); offset += 12)
                {
                    second_shaded[(offset - 4) / 12].rgbc.rgbc = color;
                    first_shaded[(offset - 4) / 12].rgbc.rgbc = color;
                }
            }
            for (vertex = 0; vertex < vertex_count; ++vertex)
            {
                uint32 coord_idx = idxs.data ? actor_render_tex_byte(idxs, idx_offset++) : actor_render_tex_val(tex_input, (stream++ - tex_input.address), ACTOR_TEXTURE_PACKET_INDEX);
                uint32 coord_offset = 2 + coord_idx * 2;
                uint32 grp_total = 0;
                if (vertex + 1 == vertex_count)
                {
                    ++work_memory.prim_total;
                    grp_total = *grp_counter;
                }
                if (tex_tables.data && coord_offset + 2 <= coord_bytes)
                {
                    val = actor_render_tex_byte(tex_tables, pal_bytes + coord_offset) | ((uint32)actor_render_tex_byte(tex_tables, pal_bytes + coord_offset + 1) << 8);
                }
                else
                {
                    uint32 coord_address = coords + coord_idx * 2;
                    uint32 word_offset = coord_address - tex_input.address;

                    if (shared_tex_data && tex_input.size >= sizeof(uint16) && word_offset <= tex_input.size - sizeof(uint16))
                    {
                        uint16 entry;

                        memcpy(&entry, shared_tex_data + word_offset, sizeof(entry));
                        val = entry;
                    }
                    else
                    {
                        val = actor_render_tex_val(tex_input, (coords + coord_idx * 2 - tex_input.address), ACTOR_TEXTURE_HALFWORD);
                    }
                }
                val += uv_base[vertex];
                if (gouraud)
                {
                    second_shaded[vertex].uv_attr = val;
                    first_shaded[vertex].uv_attr = val;
                }
                else
                {
                    second_flat[vertex].uv_attr = val;
                    first_flat[vertex].uv_attr = val;
                }
                if (vertex + 1 == vertex_count)
                    *grp_counter = grp_total + 1;
            }
            first_packet += stride;
            second_packet += stride;
            result = 0;
        }
    }
    hd_prepare_actor_mesh((HD_ACTOR_SOURCE){(uint8)actor, (uint8)idx, (uint8)buffer_idx}, model_resource_stream_input(model_part, ACTOR_MODEL_POLYGONS), tex_input, first_uv, second_uv, uv_adjust);
    hd_prepare_actor_lighting((HD_ACTOR_SOURCE){(uint8)actor, (uint8)idx, (uint8)buffer_idx}, model_resource_stream_input(model_part, ACTOR_MODEL_LIGHTING), color);
    first_table->offset = first_packet - first_table->storage.address;
    second_table->offset = second_packet - second_table->storage.address;
    return result;
}

static uint32 actor_render_init_auxiliary_packets(ACTOR_AUX_RESOURCE *resource, uint32 color, uint32 actor)
{
    const ACTOR_RESOURCE_INPUT *table = work_memory.actor_auxiliary[actor];
    uint32 first_count;
    uint32 second_count;
    uint32 row;
    FUNCTION_MARKER(0x800350E8, "SLUS_004.02");
    first_count = auxiliary_resource_field(resource, triangle_count);
    second_count = auxiliary_resource_field(resource, quad_count);
    for (row = 0; row < 2; ++row)
    {
        uint32 prev = 0;
        ACTOR_RESOURCE_INPUT storage = *table;
        uint32 packet = storage.address;
        uint32 count = first_count;
        auxiliary_resource_field(resource, packet_banks[row]) = packet;
        do
        {
            uint32 tag = prev | 0x04000000;
            prev = packet & 0x00FFFFFF;
            XASSERT(storage.data && packet - storage.address <= storage.size && sizeof(POLY_F3) <= storage.size - (packet - storage.address));
            POLY_F3 *polygon = (POLY_F3 *)(storage.data + (packet - storage.address));
            polygon->tag = tag;
            polygon->rgbc.rgbc = color | 0x21000000;
            --count;
            packet += 20;
        } while ((sint32)count > 0);
        count = second_count;
        do
        {
            uint32 tag = prev | 0x05000000;
            prev = packet & 0x00FFFFFF;
            XASSERT(storage.data && packet - storage.address <= storage.size && sizeof(POLY_F4) <= storage.size - (packet - storage.address));
            POLY_F4 *polygon = (POLY_F4 *)(storage.data + (packet - storage.address));
            polygon->tag = tag;
            polygon->rgbc.rgbc = color | 0x29000000;
            --count;
            packet += 24;
        } while ((sint32)count > 0);
        table += 1;
    }
    return 0;
}

static uint32 actor_render_init_force_auxiliary_packets(ACTOR_AUX_RESOURCE *resource, uint32 color, uint32 actor)
{
    uint32 idx;
    FUNCTION_MARKER(0x80079290, "SLUS_004.02");
    for (idx = 0; idx < 2; ++idx)
    {
        ACTOR_RESOURCE_INPUT storage = work_memory.actor_auxiliary[actor][idx];
        uint32 packet = storage.address;
        uint32 tex = (uint32)GetTPage(0, 2, 512, 0) << 16;
        uint32 link = 0;
        uint32 remaining;
        auxiliary_resource_field(resource, packet_banks[idx]) = packet;
        for (remaining = 4; remaining; --remaining)
        {
            XASSERT(storage.data && packet - storage.address <= storage.size && sizeof(POLY_GT4) <= storage.size - (packet - storage.address));
            POLY_GT4 *polygon = (POLY_GT4 *)(storage.data + (packet - storage.address));
            polygon->tag = link | 0x0C000000;
            polygon->p[0].rgbc.rgbc = 0x3E000000;
            polygon->p[1].rgbc.rgbc = color;
            polygon->p[2].rgbc.rgbc = 0;
            polygon->p[3].rgbc.rgbc = remaining == 1 || remaining == 3 ? color : 0;
            link = packet & 0xFFFFFF;
            polygon->p[0].uv_attr = 0x7FD10000;
            polygon->p[1].uv_attr = tex;
            polygon->p[2].uv_attr = 0;
            polygon->p[3].uv_attr = 0;
            packet += 52;
        }
    }
    return 0;
}

static uint32 actor_render_init_part(const ACTOR_IDENTITY *object, uint32 actor, sint32 idx, ACTOR_MODEL_RECORD *recs)
{
    ACTOR_RENDER_PART *slot;
    uint32 pos_idx;
    uint32 model_idx;
    ACTOR_POSE_MATRIX *local;
    ACTOR_POSE_NODE *pose_node;
    ACTOR_MODEL_RECORD *model_part;
    sint32 parent;
    FUNCTION_MARKER(0x80035908, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_object = object;
    slot = &actor_render_state.actor[actor].parts[idx];
    pos_idx = actor_render_pos_map[(uint32)idx];
    model_idx = part_model_idx[(uint32)idx];
    slot->enabled = 0;
    if (part_packet_flags[(uint32)idx] >= 0)
    {
        uint32 color = actor_render_stage_part_color(stage_selection.stage);
        sint32 character = (sint16)identity_object->model;
        actor_render_build_part_packets(recs, slot, idx, color, actor, 0, character);
        color = actor_render_stage_part_color(stage_selection.stage);
        character = (sint16)identity_object->model;
        actor_render_build_part_packets(recs, slot, idx, color, actor, 1, character);
        slot->enabled = 2;
    }
    if (idx >= 18 && !(actor_render_extra_part_flag(identity_object->model, idx) & 255))
        slot->enabled = 0;
    pose_node = &actor_pose_hierarchy[actor].node[pos_idx];
    slot->node = pose_node;
    model_part = &recs[model_idx];
    parent = model_resource_field(model_part, parent);
    if (parent >= 0)
    {
        ACTOR_POSE_NODE *src = actor_render_state.actor[actor].parts[parent].node;
        actor_pose_set_parent(src, pose_node);
    }
    else if (idx >= 18 && parent == -1)
    {
        slot->node = NULL;
    }
    else
    {
        pose_node = slot->node;
        actor_pose_set_parent(&actor_pose_hierarchy[actor].root, pose_node);
    }
    local = &actor_pose_frame_cache[actor].cur.matrix[pos_idx];
    local->word[5] = model_resource_field(model_part, bind_translation[0]);
    local->word[6] = model_resource_field(model_part, bind_translation[1]);
    local->word[7] = 0 - model_resource_field(model_part, bind_translation[2]);
    actor_pose_bind_render(actor, pos_idx, (sint32)local->word[5], (sint32)local->word[6], (sint32)local->word[7]);
    if (idx >= 18)
    {
        // attachment angles use this tail and the next record metadata
        return actor_pose_init_attachment(idx, object, (uint16)model_resource_field(model_part, metadata_tail), (uint16)model_resource_field(&(recs[model_idx + 1]), metadata[0]), (uint16)model_resource_field(&(recs[model_idx + 1]), metadata[1]));
    }
    return 1;
}

uint32 actor_render_reset_attributes(const ACTOR_IDENTITY *object)
{
    ACTOR_RENDER_ACTOR *render_object = &actor_render_state.actor[(uint32)(object - actor_identity)];
    uint32 idx;
    sint32 side;
    FUNCTION_MARKER(0x800347B4, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_object = object;
    for (idx = 0; idx < 2; ++idx)
    {
        uint32 val = actor_render_default_tex_selector(object) & 255;
        render_object->tex[idx].target = (uint16)val;
        render_object->tex[idx].cur = (uint16)val;
        render_object->tex[idx].step = (uint16)0;
    }
    side = identity_object->side;
    render_object->sequence_active = (uint8)0;
    render_object->sequence_frame = (uint8)0;
    render_object->sequence_state = (uint8)0;
    render_object->tex[2].cur = (uint16)0;
    render_object->tex[2].target = (uint16)0;
    render_object->tex[2].step = (uint16)0;
    actor_render_state.tex_frame[(uint32)side] = 0;
    return 0x8009BCF0;
}

uint32 actor_render_init(const ACTOR_IDENTITY *object, ACTOR_MODEL_RECORD *recs, ACTOR_AUX_RESOURCE *resource)
{
    ACTOR_RENDER_ACTOR *render_object = &actor_render_state.actor[(uint32)(object - actor_identity)];
    uint32 actor;
    uint32 idx;
    FUNCTION_MARKER(0x80035CE8, "SLUS_004.02");
    actor = (uint32)(object - actor_identity);
    hd_forget_actor(actor);
    render_object->packet_resource = resource;
    draw_packets_reset_actor(actor);
    actor_pose_set_parent(NULL, &actor_pose_hierarchy[actor].root);
    for (idx = 0; idx < 22; ++idx)
        actor_render_init_part(object, actor, idx, recs);
    if (match_control.session.mode == 8)
    {
        uint32 color = actor_render_stage_force_auxiliary_color(stage_selection.stage);
        actor_render_init_force_auxiliary_packets(resource, color, actor);
    }
    else
    {
        uint32 color = actor_render_stage_auxiliary_color(stage_selection.stage);
        actor_render_init_auxiliary_packets(resource, color, actor);
    }
    render_object->sequence_frame = (uint8)0;
    render_object->sequence_active = (uint8)0;
    actor_render_reset_tex_switch(object);
    actor_render_reset_attributes(object);
    return actor_render_init_special_packets(object);
}

static uint32 actor_render_draw_parts(const ACTOR_IDENTITY *actor)
{
    WORK_ORDERING_TABLE *chain_header;
    ACTOR_RENDER_ACTOR *render_actor = &actor_render_state.actor[(uint32)(actor - actor_identity)];
    MATRIX lighting;
    uint32 phase;
    uint32 side;
    uint32 row;
    const ACTOR_RENDER_PART *parts;
    uint32 bone;
    MATRIX *matrix;
    MATRIX *light;
    uint32 ordering;
    ACTOR_MODEL_RECORD *model;
    const WORK_ORDERING_TABLE *chain;
    ACTOR_PACKET_CURSOR output;
    uint32 result;
    FUNCTION_MARKER(0x80037924, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    phase = actor_render_state.dither_phase;
    side = identity_actor->side;
    phase = (phase ^ (phase >> 1) ^ side) & 1;
    parts = actor_render_state.actor[(uint32)(actor - actor_identity)].parts;
    for (row = 0; row < 22; ++row)
    {
        result = parts[row].enabled;
        bone = actor_render_pos_map[row];
        if (!result)
            continue;
        light = actor_render_get_light_matrix();
        matrix = &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[bone].world.sdk;
        hd_capture_actor_light_pose((uint32)(actor - actor_identity), row, light, matrix);
        hd_capture_actor_light_native((uint32)(actor - actor_identity), row, &actor_render_native_light);
        MulMatrix0(light, matrix, &lighting);
        SetLightMatrix(&lighting);
        matrix = &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[bone].camera.sdk;
        hd_capture_actor_part((uint32)(actor - actor_identity), row, matrix, parts[row].models);
        hd_capture_actor_part_pose((uint32)(actor - actor_identity), row, bone);
        SetRotMatrix(matrix);
        SetTransMatrix(matrix);
        ordering = frame_clock.draw_bank;
        model = parts[row].models[0];
        chain_header = work_memory.ordering_table;
        output = parts[row].packets[0][ordering];
        chain = chain_header;
        actor_render_draw_geometry(model, output, chain, phase, (HD_ACTOR_SOURCE){(uint8)(actor - actor_identity), (uint8)row, 0});
        model = parts[row].models[1];
        if (model)
        {
            ordering = frame_clock.draw_bank;
            chain_header = work_memory.ordering_table;
            output = parts[row].packets[1][ordering];
            chain = chain_header;
            actor_render_draw_geometry(model, output, chain, phase, (HD_ACTOR_SOURCE){(uint8)(actor - actor_identity), (uint8)row, 1});
        }
        if (bone == 11)
        {
            result = actor_render_project_point(0, 0, 0, &render_actor->scr.packed);
            render_actor->scr.depth = ((uint16)result);
        }
    }
    return 0;
}

static const uint8 tex_sequence_start[20] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 255, 255, 0};

static const uint8 tex_sequence_loop[40] = {16, 17, 18, 18, 19, 20, 20, 21, 22, 22, 23, 24, 24, 25, 26, 26, 27, 28, 28, 29, 30, 30, 31, 32, 32, 33, 34, 34, 35, 36, 36, 37, 38, 38, 39, 255, 255, 0, 0, 0};

uint32 actor_render_update_tex_animation(const ACTOR_IDENTITY *actor, REPLAY_ACTOR_TRACK track)
{
    ACTOR_RENDER_ACTOR *render_actor = &actor_render_state.actor[(uint32)(actor - actor_identity)];
    uint32 gate, state, enabled, inc, idx, val, row, raw, step, slot, selection;
    ACTOR_MODEL_RECORD *model;
    const uint8 *table;
    const ACTOR_RENDER_PART *parts;
    ACTOR_TEXTURE_CHANNEL *channel;
    sint32 character, target, cur, next, frame = 0;
    FUNCTION_MARKER(0x80034970, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    gate = round_state.pause.sim_owner;
    character = (sint16)identity_actor->character;
    if (gate)
        return 0x80090000;
    if (round_state.simulation_hold)
        return 20;
    parts = actor_render_state.actor[(uint32)(actor - actor_identity)].parts;
    if (character == 20)
    {
        state = render_actor->sequence_state;
        if (!state)
        {
            if (render_actor->sequence_active)
            {
                val = render_actor->sequence_frame;
                render_actor->sequence_frame = ((uint8)(val + 2));
                idx = render_actor->sequence_frame;
                if (tex_sequence_start[idx] == 255)
                {
                    render_actor->sequence_state = (uint8)1;
                    render_actor->sequence_frame = (uint8)0;
                    render_actor->sequence_hold = (uint8)1;
                }
            }
            else
            {
                val = render_actor->sequence_frame;
                if (val)
                    render_actor->sequence_frame = ((uint8)(val - 1));
            }
        }
        else if (state == 1)
        {
            inc = 2;
            if (render_actor->sequence_hold)
                render_actor->sequence_hold = (uint8)0;
            else
                inc = 1;
            enabled = render_actor->sequence_active;
            val = render_actor->sequence_frame;
            render_actor->sequence_frame = ((uint8)(val + inc));
            idx = render_actor->sequence_frame;
            if (tex_sequence_loop[idx] == 255)
            {
                if (enabled)
                {
                    render_actor->sequence_frame = (uint8)0;
                }
                else
                {
                    render_actor->sequence_frame = (uint8)16;
                    render_actor->sequence_state = (uint8)0;
                }
            }
        }
        table = render_actor->sequence_state ? tex_sequence_loop : tex_sequence_start;
        idx = render_actor->sequence_frame;
        val = table[idx];
        selection = replay_update_flags(track, val);
        model = parts[1].models[1];
        actor_render_select_tex_frame(model, selection, actor);
    }
    for (row = 0; row < 2; ++row)
    {
        if (character == 20 && row == 1)
        {
            channel = &render_actor->tex[2];
        }
        else
        {
            channel = &render_actor->tex[row];
        }
        target = (sint16)channel->target;
        cur = (sint16)channel->cur;
        raw = channel->cur;
        if (cur != target)
        {
            step = channel->step;
            val = cur < target ? raw + step : raw - step;
            channel->cur = ((uint16)val);
            next = (sint16)val;
            if ((cur < target && next >= target) || (target < cur && next <= target))
            {
                channel->step = (uint16)0;
                channel->cur = ((uint16)target);
            }
        }
        if (character == 20)
            continue;
        val = channel->cur;
        cur = (sint16)val;
        frame = cur - 509;
        if (cur < 513)
        {
            frame = cur >> 7;
            if (frame)
                --frame;
        }
        slot = 12;
        if (!row)
            slot = character == 17 || character == 11 ? 17 : 16;
        selection = replay_update_channel(track, frame, row);
        model = parts[slot].models[0];
        actor_render_select_tex_frame(model, selection, actor);
        if (parts[slot].models[1])
        {
            selection = replay_update_channel(track, frame, row);
            model = parts[slot].models[1];
            actor_render_select_tex_frame(model, selection, actor);
        }
    }
    if (character == 20)
    {
        val = render_actor->tex[0].cur;
        frame = (sint16)val >> 7;
        if (frame)
            --frame;
        selection = replay_update_channel(track, frame, 0);
        model = parts[19].models[0];
        return actor_render_select_tex_frame(model, selection, actor);
    }
    val = identity_actor->side;
    actor_render_state.tex_frame[val] = (uint8)frame;
    return 0x8009BCF0;
}

uint32 actor_render_reset_hit_flash(void)
{
    FUNCTION_MARKER(0x8003A120, "SLUS_004.02");
    actor_render_state.hit_flash[1] = 0;
    actor_render_state.hit_flash[0] = 0;
    return 0x8009E5F0;
}

uint32 actor_render_advance_dither(void)
{
    uint32 result;
    FUNCTION_MARKER(0x800378F8, "SLUS_004.02");
    result = frame_clock.catch_up_frame;
    if (!result)
    {
        result = actor_render_state.dither_phase + 1;
        actor_render_state.dither_phase = (uint8)result;
    }
    return result;
}

uint32 actor_render_select_light_color(uint32 idx)
{
    uint32 val;
    const ACTOR_STAGE_LIGHTING *profile;
    FUNCTION_MARKER(0x80039DDC, "SLUS_004.02");
    if (match_control.session.mode == 8 && force_script.boss_stage)
        idx = 12;
    profile = actor_stage_lighting_profile(idx);
    val = profile->part_color;
    actor_render_state.light_color = val;
    return 0x800B0000;
}

void actor_render_mark_hit_flash(const ACTOR_IDENTITY *actor)
{
    FUNCTION_MARKER(0x8003A134, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    if (match_control.session.mode == 8)
    {
        uint32 side = (uint32)identity_actor->side;
        actor_render_state.hit_flash[side] = 1;
        return;
    }
    return;
}

static void actor_render_apply_back_color(const ACTOR_IDENTITY *object, uint32 selection)
{
    uint32 mode;
    const ACTOR_STAGE_LIGHTING *profile;
    uint32 brightness;
    ACTOR_RENDER_TINT *tint;
    uint32 side;
    uint32 phase;
    uint32 product;
    uint32 intensity;
    uint32 b;
    uint32 r;
    uint32 g;
    uint32 result;
    FUNCTION_MARKER(0x8003A164, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_object = object;
    mode = match_control.session.mode;
    profile = actor_stage_lighting_profile(selection);
    brightness = profile->brightness;
    if (mode == 5)
    {
        tint = &actor_render_state.training_tint[(uint32)identity_object->side];
        if (tint->enabled)
        {
            r = tint->r;
            g = tint->g;
            b = tint->b;
            SetBackColor(r, (sint32)g, (sint32)b);
            return;
        }
    }
    side = identity_object->side;
    phase = actor_render_state.hit_flash[side];
    if (!phase)
    {
        intensity = brightness >> 4;
        SetBackColor(intensity, (sint32)intensity, (sint32)intensity);
        return;
    }
    product = (0x2000 - brightness) * ((33 - phase) << 7);
    intensity = (uint32)((sint32)product / 4096) + brightness;
    intensity = ((sint32)intensity >> 4);
    b = (phase & 1) ? intensity : brightness >> 4;
    SetBackColor(intensity, (sint32)intensity, (sint32)b);
    side = identity_object->side;
    phase = actor_render_state.hit_flash[side];
    actor_render_state.hit_flash[side] = (uint8)(phase + 1);
    side = identity_object->side;
    result = actor_render_state.hit_flash[side] < 33;
    if (!result)
        actor_render_state.hit_flash[side] = 0;
    return;
}

const MATRIXF *actor_render_get_native_light(void)
{
    return &actor_render_native_light;
}

MATRIX *actor_render_get_light_matrix(void)
{
    FUNCTION_MARKER(0x80039E38, "SLUS_004.02");
    return &actor_render_state.light_matrix;
}

uint32 actor_render_reset_light_pulse(void)
{
    FUNCTION_MARKER(0x80039EEC, "SLUS_004.02");
    actor_render_state.light_pulse_ticks = 0;
    memset(actor_render_native_light.m[1], 0, sizeof(actor_render_native_light.m[1]));
    actor_render_state.light_matrix.m[1][2] = (sint16)0;
    actor_render_state.light_matrix.m[1][1] = (sint16)0;
    actor_render_state.light_matrix.m[1][0] = (sint16)0;
    return 0x8009E5A0;
}

uint32 actor_render_advance_light_pulse(void)
{
    uint32 count;
    uint32 next;
    FUNCTION_MARKER(0x80039F84, "SLUS_004.02");
    count = actor_render_state.light_pulse_ticks;
    next = count - 1;
    if ((sint32)count > 0)
    {
        actor_render_state.light_pulse_ticks = next;
        if ((sint32)next <= 0)
        {
            memset(actor_render_native_light.m[1], 0, sizeof(actor_render_native_light.m[1]));
            actor_render_state.light_matrix.m[1][2] = (sint16)0;
            actor_render_state.light_matrix.m[1][1] = (sint16)0;
            actor_render_state.light_matrix.m[1][0] = (sint16)0;
            return 0x8009E5A0;
        }
    }
    return next;
}

uint32 actor_render_init_lighting(uint32 idx)
{
    const ACTOR_STAGE_LIGHTING *profile;
    uint32 azimuth;
    uint32 elevation;
    sint32 first;
    sint32 second;
    uint32 dir[3][3] = {
        {0, 0,            0},
        {0, 0,            0},
        {0, (uint32)-100, 0},
    };
    uint32 color[3];
    uint32 half_color[3];
    uint32 row;
    uint32 component;
    uint32 brightness;
    uint32 result;
    FUNCTION_MARKER(0x80039960, "SLUS_004.02");
    if (match_control.session.mode == 8 && force_script.boss_stage)
        idx = 12;
    profile = actor_stage_lighting_profile(idx);
    memset(&actor_render_native_light, 0, sizeof(actor_render_native_light));
    float native_azimuth = RAD12 * (float)(sint32)(profile->azimuth - 2048);
    float native_elevation = RAD12 * (float)profile->elevation;

    actor_render_native_light.m[0][0] = -cosf(native_azimuth) * cosf(native_elevation);
    actor_render_native_light.m[0][1] = -sinf(native_elevation);
    actor_render_native_light.m[0][2] = -sinf(native_azimuth) * cosf(native_elevation);
    actor_render_native_light.m[2][1] = 1.0f;
    azimuth = (profile->azimuth - 2048) & 0xFFF;
    elevation = profile->elevation & 0xFFF;
    first = rcos(azimuth);
    second = rcos(elevation);
    dir[0][0] = ((first * second) / 4096);
    elevation = profile->elevation & 0xFFF;
    dir[0][1] = rsin(elevation);
    azimuth = (profile->azimuth - 2048) & 0xFFF;
    elevation = profile->elevation & 0xFFF;
    first = rsin(azimuth);
    second = rcos(elevation);
    dir[0][2] = ((first * second) / 4096);
    color[0] = profile->light_r;
    color[1] = profile->light_g;
    color[2] = profile->light_b;
    if (idx == 17)
    {
        half_color[0] = 0;
        half_color[1] = 0;
        half_color[2] = 0;
    }
    else
    {
        half_color[0] = profile->light_r >> 1;
        half_color[1] = profile->light_g >> 1;
        half_color[2] = profile->light_b >> 1;
    }
    for (row = 0; row < 3; ++row)
    {
        uint32 x = dir[row][0];
        uint32 y = dir[row][1];
        uint32 z = dir[row][2];
        uint32 len = geometry_integer_sqrt(x * x + y * y + z * z);
        if (len)
        {
            for (component = 0; component < 3; ++component)
                dir[row][component] = ((sint32)(dir[row][component] << 12) / (sint32)len);
        }
    }
    actor_render_state.light_matrix.m[0][0] = ((uint16)(0 - (uint16)dir[0][0]));
    actor_render_state.light_matrix.m[0][2] = ((uint16)(0 - (uint16)dir[0][2]));
    actor_render_state.light_matrix.m[0][1] = ((uint16)(0 - (uint16)dir[0][1]));
    actor_render_state.light_matrix.m[1][0] = ((uint16)(0 - (uint16)dir[1][0]));
    actor_render_state.light_matrix.m[1][1] = ((uint16)(0 - (uint16)dir[1][1]));
    actor_render_state.light_matrix.m[1][2] = ((uint16)(0 - (uint16)dir[1][2]));
    actor_render_state.light_matrix.m[2][0] = ((uint16)(0 - (uint16)dir[2][0]));
    actor_render_state.light_matrix.m[2][1] = ((uint16)(0 - (uint16)dir[2][1]));
    actor_render_state.light_matrix.m[2][2] = ((uint16)(0 - (uint16)dir[2][2]));
    actor_render_state.color_matrix.m[0][0] = ((uint16)(color[0] << 4));
    actor_render_state.color_matrix.m[0][1] = (sint16)0;
    actor_render_state.color_matrix.m[0][2] = ((uint16)(half_color[0] << 4));
    actor_render_state.color_matrix.m[1][0] = ((uint16)(color[1] << 4));
    actor_render_state.color_matrix.m[1][1] = (sint16)0;
    actor_render_state.color_matrix.m[1][2] = ((uint16)(half_color[1] << 4));
    actor_render_state.color_matrix.m[2][0] = ((uint16)(color[2] << 4));
    actor_render_state.color_matrix.m[2][1] = (sint16)0;
    result = half_color[2] << 4;
    actor_render_state.color_matrix.m[2][2] = ((uint16)result);
    SetColorMatrix(&actor_render_state.color_matrix);
    brightness = profile->brightness >> 4;
    SetBackColor(brightness, (sint32)brightness, (sint32)brightness);
    return result;
}

uint32 actor_render_apply_light_pulse(const uint32 *pos)
{
    uint32 strength;
    uint32 x;
    uint32 y;
    uint32 z;
    uint32 origin;
    uint32 len;
    uint32 factor;
    uint32 result;
    FUNCTION_MARKER(0x80039FBC, "SLUS_004.02");
    strength = actor_render_state.light_pulse_ticks;
    if ((sint32)strength <= 0)
        return strength;
    x = pos[0];
    x -= actor_render_state.light_pulse_origin[0];
    y = pos[1];
    y -= actor_render_state.light_pulse_origin[1];
    origin = actor_render_state.light_pulse_origin[2];
    z = pos[2] - origin;
    VECTORF native_direction = {(float)(sint32)x, (float)(sint32)y, (float)(sint32)z};

    NormalizeVectorf(&native_direction, &native_direction);
    for (uint32 axis = 0; axis < 3; ++axis)
        actor_render_native_light.m[1][axis] = -((float *)&native_direction)[axis] * (float)strength / 48.0f;
    len = geometry_gte_sq_root(x * x + y * y + z * z);
    if (len)
    {
        factor = (0x04000000 / (sint32)len);
        factor *= actor_render_state.light_pulse_ticks;
        factor = ((sint32)factor / 48);
        x = ((sint32)(x * factor) / 16384);
        y = ((sint32)(y * factor) / 16384);
        z = ((sint32)(z * factor) / 16384);
    }
    actor_render_state.light_matrix.m[1][0] = ((uint16)(0 - (uint16)x));
    result = 0 - (uint32)(uint16)y;
    actor_render_state.light_matrix.m[1][1] = ((uint16)result);
    actor_render_state.light_matrix.m[1][2] = ((uint16)(0 - (uint16)z));
    return result;
}

uint32 actor_render_start_light_pulse(const uint32 *pos, const uint8 *color)
{
    uint32 val;
    FUNCTION_MARKER(0x80039F0C, "SLUS_004.02");
    val = pos[0];
    actor_render_state.light_pulse_origin[0] = val;
    val = pos[1];
    actor_render_state.light_pulse_origin[1] = val;
    val = pos[2];
    actor_render_state.light_pulse_origin[2] = val;
    val = color[0];
    actor_render_state.color_matrix.m[0][1] = ((uint16)(val << 4));
    val = color[1];
    actor_render_state.color_matrix.m[1][1] = ((uint16)(val << 4));
    val = color[2];
    actor_render_state.color_matrix.m[2][1] = ((uint16)(val << 4));
    SetColorMatrix(&actor_render_state.color_matrix);
    actor_render_state.light_pulse_ticks = 48;
    return 48;
}

uint32 actor_render_update_pose(const ACTOR_IDENTITY *actor, REPLAY_ACTOR_TRACK track)
{
    ACTOR_POSE_RENDER_SCRATCH *render_scratch;
    uint32 words[4];
    const ACTOR_RENDER_PART *parts;
    const CAMERA_MATRIX *render_matrix;
    uint32 row, block, idx, special, enabled, scale, src;
    ACTOR_POSE_MATRIX *pose = actor_pose_frame_cache[(uint32)(actor - actor_identity)].cur.matrix;
    ACTOR_POSE_MATRIX *src_pose, *prev_pose, *local;
    ACTOR_AUX_RESOURCE *auxiliary;
    const ACTOR_IDENTITY *opponent;
    uint32 angle, x, y;
    ACTOR_POSE_NODE *output;
    ACTOR_POSE_MATRIX *dst_matrix;
    const ACTOR_POSE_MATRIX *parent;
    uint32 mode, count;
    uint32 *proj;
    FUNCTION_MARKER(0x8003AFCC, "SLUS_004.02");
    render_scratch = &render_workspace.actor_matrices.val;
    const ACTOR_IDENTITY *identity_actor = actor;
    const ACTOR_POSE_BLEND *blend_actor = &actor_pose_blend[(uint32)(actor - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    special = (sint16)identity_actor->character == 20;
    for (block = 0; block < 2; ++block)
    {
        for (idx = 0; idx < 4; ++idx)
            words[idx] = actor_pose_root[(uint32)(actor - actor_identity)].word[block * 4 + idx];
        for (idx = 0; idx < 4; ++idx)
            actor_pose_hierarchy[(uint32)(actor - actor_identity)].root.world.word[block * 4 + idx] = words[idx];
    }
    if (!round_state.pause.owner && !round_state.simulation_hold)
    {
        actor_pose_build_matrices(&actor_pose_decode_workspace.pose, actor_pose_frame_cache[(uint32)(actor - actor_identity)].cur.sdk, NULL);
        enabled = blend_actor->mode;
        if (enabled)
            scale = (sint16)blend_actor->fraction;
        for (row = 1; row < 18; ++row)
        {
            src_pose = &pose[row];
            prev_pose = &actor_pose_frame_cache[(uint32)(actor - actor_identity)].prev[row];
            if (enabled)
            {
                actor_pose_blend_rotation(&actor_pose_frame_cache[(uint32)(actor - actor_identity)].delta[row], src_pose, scale, &render_workspace.pose);
                actor_pose_orthonormalize(&render_workspace.pose, src_pose);
            }
            for (block = 0; block < 2; ++block)
            {
                for (idx = 0; idx < 4; ++idx)
                    words[idx] = src_pose->word[block * 4 + idx];
                for (idx = 0; idx < 4; ++idx)
                    prev_pose->word[block * 4 + idx] = words[idx];
            }
        }
        if (!combat_actor->force_ai_active)
        {
            if ((sint16)identity_actor->character == 17)
            {
                opponent = actor_select_peer(actor);
                actor_render_update_facing_tex(actor, opponent);
            }
            opponent = actor_select_peer(actor);
            actor_pose_update_look(actor, opponent);
        }
    }
    {
        MATRIXF native_pose[22];

        actor_pose_render_matrices_float(actor, &actor_pose_decode_workspace.pose, native_pose);
        hd_capture_actor_pose((uint32)(actor - actor_identity), native_pose);
    }
    auxiliary = actor_render_state.actor[(uint32)(actor - actor_identity)].packet_resource;
    if (special)
    {
        x = (sint16)pose[5].half[0];
        y = (sint16)pose[5].half[1];
        angle = (0 - geometry_dir_angle12(x, y)) << 2;
    }
    for (row = 0; row < 2; ++row)
    {
        render_matrix = &camera_state.render_matrix[row];
        for (block = 0; block < 2; ++block)
        {
            for (idx = 0; idx < 3; ++idx)
                words[idx] = render_matrix->word[block * 3 + idx];
            for (idx = 0; idx < 3; ++idx)
                render_scratch->camera[row].word[block * 3 + idx] = words[idx];
        }
        words[0] = render_matrix->word[6];
        words[1] = render_matrix->word[7];
        render_scratch->camera[row].word[6] = words[0];
        render_scratch->camera[row].word[7] = words[1];
    }
    mode = match_control.session.mode;
    proj = mode != 8 ? render_workspace.auxiliary.points : NULL;
    parts = actor_render_state.actor[(uint32)(actor - actor_identity)].parts;
    for (row = 0; row < 18; ++row)
    {
        if (!parts[row].node)
            continue;
        output = &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[row];
        dst_matrix = &output->camera;
        if (special)
            local = actor_pose_update_sway(actor, row, angle, track);
        else
            local = &pose[row];
        parent = &output->parent->world;
        hd_capture_actor_bone((uint32)(actor - actor_identity), row, output->parent == &actor_pose_hierarchy[(uint32)(actor - actor_identity)].root ? -1 : (sint32)(output->parent - actor_pose_hierarchy[(uint32)(actor - actor_identity)].node), &local->sdk);
        actor_pose_compose_short(parent, local, &render_scratch->world);
        for (block = 0; block < 2; ++block)
        {
            for (idx = 0; idx < 4; ++idx)
                words[idx] = render_scratch->world.word[block * 4 + idx];
            for (idx = 0; idx < 4; ++idx)
                output->world.word[block * 4 + idx] = words[idx];
        }
        actor_pose_compose_long(&render_scratch->camera[0], &render_scratch->world, dst_matrix);
        if (mode != 8)
        {
            ACTOR_RESOURCE_INPUT input;

            src = auxiliary_resource_field(auxiliary, vertex_streams[row]);
            input = auxiliary_resource_input(auxiliary, ACTOR_AUX_VERTICES, row);
            XASSERT(input.data != NULL && input.size >= sizeof(count));
            memcpy(&count, input.data, sizeof(count));
            if (count)
            {
                actor_pose_compose_long(&render_scratch->camera[1], &render_scratch->world, &render_scratch->world);
                actor_pose_set_gte_matrix(&render_scratch->world);
                uint32 word_count = ((count + 2) / 3) * 6 + 3;
                const uint32 *vertices;

                XASSERT(!(src & 3) && input.size >= sizeof(uint32) && count <= PSX_DRAM_SIZE / (2 * sizeof(uint32)) && word_count <= (input.size - sizeof(uint32)) / sizeof(uint32));
                vertices = (const uint32 *)(input.data + sizeof(uint32));
                hd_capture_aux_vertices((uint32)(actor - actor_identity), row, (uint32)(proj - render_workspace.auxiliary.points), count, (ACTOR_RESOURCE_INPUT){input.data + sizeof(uint32), input.address + sizeof(uint32), input.size - sizeof(uint32)}, &render_scratch->world.sdk, auxiliary);
                proj = geometry_project_aux_vertices(vertices, proj, count);
            }
        }
    }
    for (row = 18; row < 22; ++row)
    {
        if (!parts[row].node)
            continue;
        actor_pose_update_attachment(actor, row);
        output = &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[row];
        dst_matrix = &output->camera;
        if (special)
            local = actor_pose_update_sway(actor, row, angle, track);
        else
            local = &pose[row];
        parent = &output->parent->world;
        hd_capture_actor_bone((uint32)(actor - actor_identity), row, output->parent == &actor_pose_hierarchy[(uint32)(actor - actor_identity)].root ? -1 : (sint32)(output->parent - actor_pose_hierarchy[(uint32)(actor - actor_identity)].node), &local->sdk);
        actor_pose_compose_short(parent, local, &render_scratch->world);
        for (block = 0; block < 2; ++block)
        {
            for (idx = 0; idx < 4; ++idx)
                words[idx] = render_scratch->world.word[block * 4 + idx];
            for (idx = 0; idx < 4; ++idx)
                output->world.word[block * 4 + idx] = words[idx];
        }
        actor_pose_compose_long(&render_scratch->camera[0], &render_scratch->world, dst_matrix);
    }
    return 0;
}

uint32 actor_render_update_frame(const ACTOR_IDENTITY *object, REPLAY_ACTOR_TRACK track)
{
    FUNCTION_MARKER(0x8003A818, "SLUS_004.02");
    hd_begin_actor((uint32)(object - actor_identity));
    actor_render_update_part18_enabled(object);
    actor_render_apply_light_pulse(&actor_pose_root[(uint32)(object - actor_identity)].word[5]);
    if (actor_routing[(uint32)(object - actor_identity)].back_color_override)
        actor_render_clear_back_color();
    else
        actor_render_apply_back_color(object, stage_selection.stage);
    return actor_motion_update_pose_frame(object, track);
}

static uint32 actor_render_update_part18_enabled(const ACTOR_IDENTITY *object)
{
    uint32 result = 15;
    FUNCTION_MARKER(0x8003615C, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_object = object;
    if ((sint16)identity_object->character == 15)
    {
        result = (sint16)identity_object->motion_character == 4;
        actor_render_state.actor[(uint32)(object - actor_identity)].parts[18].enabled = result;
    }
    return result;
}

uint32 actor_render_set_tex_target(const ACTOR_IDENTITY *object, uint32 mode, uint32 idx, uint32 val)
{
    ACTOR_RENDER_ACTOR *render_object = &actor_render_state.actor[(uint32)(object - actor_identity)];
    uint32 result;
    FUNCTION_MARKER(0x800344A4, "SLUS_004.02");
    if ((sint32)idx >= 10)
    {
        const sint8 *table;
        const TEXTURE_POINT *pos;
        const TEXTURE_SIZE *dimensions;
        const TEXTURE_POINT *dst;
        sint32 src_idx;
        sint32 dst_idx;
        sint32 dimensions_idx;
        sint32 x;
        sint32 y;
        sint32 side;
        PSX_RECT rect;
        idx -= 10;
        if ((sint32)idx >= 2)
            return 0;
        result = render_object->switch_state;
        render_object->switch_timer = ((uint16)val);
        if (result == idx)
            return result;
        table = tex_switch_profiles[(uint32)(sint16)actor_identity[(uint32)(object - actor_identity)].model];
        render_object->switch_state = ((uint8)idx);
        src_idx = table[idx + 2];
        if (src_idx == -1)
            return 0xFFFFFFFF;
        pos = &tex_pos[(uint32)src_idx];
        dst_idx = table[0];
        dimensions_idx = table[1];
        rect.x = pos->x;
        rect.y = pos->y;
        dimensions = &tex_dimensions[(uint32)dimensions_idx];
        rect.w = dimensions->w;
        rect.h = dimensions->h;
        dst = &tex_pos[(uint32)dst_idx];
        y = (sint16)dst->y;
        side = (sint16)actor_identity[(uint32)(object - actor_identity)].side;
        x = (sint16)dst->x;
        if (side)
        {
            rect.y = (sint16)((uint16)rect.y + 256);
            y += 256;
        }
        return image_transfer_enqueue_copy(&rect, x, y);
    }
    if ((sint32)idx >= 8)
        return 20;
    if ((sint16)actor_identity[(uint32)(object - actor_identity)].character == 20)
    {
        uint32 divisor;
        uint32 step;
        uint32 target;
        sint32 cur;
        if (!val)
            val = 1;
        divisor = (sint32)val < 0 ? 1 - val : val + 1;
        step = (256 / (sint32)divisor);
        render_object->tex[2].step = (uint16)0;
        if (idx == 2 || idx == 3)
        {
            target = idx == 2 ? 256 : 0;
            cur = (sint16)render_object->tex[2].cur;
            result = cur < 256;
            render_object->tex[2].target = (uint16)256;
            if (result)
                render_object->tex[2].step = ((uint16)step);
        }
        else
        {
            target = 0;
            cur = (sint16)render_object->tex[2].cur;
            result = cur;
            render_object->tex[2].target = (uint16)0;
            if (cur > 0)
                render_object->tex[2].step = ((uint16)step);
        }
        render_object->tex[0].target = ((uint16)target);
        render_object->tex[0].step = ((uint16)step);
        return result;
    }
    else
    {
        uint32 row;
        uint32 positive_divisor = val + 1;
        uint32 negative_divisor = 1 - val;
        for (row = 0; row < 2; ++row)
        {
            if ((row + 1) & mode)
            {
                uint32 target = !idx ? 0 : idx == 1 ? 512 : idx + 511;
                sint32 cur = (sint16)render_object->tex[row].cur;
                if (cur >= 513 || (sint32)target >= 513)
                {
                    render_object->tex[row].cur = ((uint16)target);
                    render_object->tex[row].step = (uint16)0;
                }
                else if (val)
                {
                    uint32 divisor = (sint32)val < 0 ? negative_divisor : positive_divisor;
                    uint32 step = (512 / (sint32)divisor);
                    render_object->tex[row].step = ((uint16)step);
                }
                render_object->tex[row].target = ((uint16)target);
            }
        }
        return 0;
    }
}

static uint32 actor_render_update_tex_offsets(const ACTOR_IDENTITY *actor, uint32 adjust)
{
    ACTOR_RENDER_ACTOR *render_actor = &actor_render_state.actor[(uint32)(actor - actor_identity)];
    PSX_RECT rect;
    uint32 row, offsets[2];
    const sint8 *entry;
    const TEXTURE_SIZE *dimensions;
    const TEXTURE_POINT *src, *dst;
    uint32 val, src_y;
    sint32 dst_x, dst_y;
    FUNCTION_MARKER(0x80033ECC, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    if ((sint16)identity_actor->character != 17)
        return 17;
    entry = tex_offset_profiles[(uint32)(sint16)identity_actor->model - 42];
    dimensions = &tex_dimensions[(uint32)entry[1]];
    rect.w = dimensions->w;
    rect.h = dimensions->h;
    offsets[0] = (sint32)adjust < 0 ? 0 : adjust;
    offsets[1] = (sint32)adjust < 0 ? adjust : 0;
    for (row = 0; row < 2; ++row)
    {
        val = (sint8)render_actor->tex_offset[row];
        if (val == offsets[row])
            continue;
        render_actor->tex_offset[row] = (uint8)offsets[row];
        src = &tex_pos[(uint32)entry[row + 4]];
        dst = &tex_pos[(uint32)entry[row + 2]];
        rect.x = src->x;
        dst_x = (sint16)dst->x;
        src_y = src->y + offsets[row] + (row ? 21 : 8);
        rect.y = (sint16)src_y;
        dst_y = (sint16)dst->y + (row ? 13 : 17);
        if (identity_actor->side)
        {
            dst_y += 256;
            rect.y = (sint16)((uint16)rect.y + 256);
        }
        image_transfer_enqueue_copy(&rect, dst_x, dst_y);
    }
    return 0;
}

uint32 actor_render_update_tex_switch(const ACTOR_IDENTITY *actor)
{
    ACTOR_RENDER_ACTOR *render_actor = &actor_render_state.actor[(uint32)(actor - actor_identity)];
    PSX_RECT rect;
    uint32 flags, special, identity, val, src_y, force, transition;
    ACTOR_ANIMATION_REFERENCE animation;
    const sint8 *table = NULL;
    const TEXTURE_SIZE *size;
    const TEXTURE_POINT *src, *dst;
    sint32 character, idx, src_idx, size_idx, dst_idx, x, y, side;
    FUNCTION_MARKER(0x80034100, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    character = (sint16)identity_actor->character;
    animation = motion_playback_actor->animation;
    identity = identity_actor->side;
    flags = (animation_record_field(actor_motion_animation_view(&animation), flags));
    special = character == 17;
    force = 0;
    if (flags & 0x40000)
    {
        force = 1;
        if (camera_state.finish_transform_active && special)
        {
            actor_render_set_tex_target(actor, 1, 3, 1);
            idx = (sint16)identity_actor->model;
            val = render_actor->sel_frame;
            table = tex_frame_profiles[(uint32)idx - 42];
            if (val != 4)
            {
                render_actor->sel_frame = (uint8)4;
                size_idx = table[0];
                size = &tex_dimensions[(uint32)size_idx];
                rect.w = size->w;
                rect.h = size->h;
                src_idx = table[3];
                dst_idx = table[1];
                src = &tex_pos[(uint32)src_idx];
                dst = &tex_pos[(uint32)dst_idx];
                rect.x = src->x;
                src_y = src->y;
                rect.y = (sint16)src_y;
                y = (sint16)dst->y;
                side = identity_actor->side;
                x = (sint16)dst->x;
                if (side)
                {
                    rect.y = (sint16)(src_y + 4);
                    y += 4;
                }
                image_transfer_enqueue_copy(&rect, x, y);
            }
        }
    }
    else if ((actor_motion_animation_action_flags(animation) & 4) && !(flags & 0x40000000))
    {
        force = 1;
    }
    if (force)
    {
        render_actor->switch_timer = (uint16)2;
        if (render_actor->switch_state != 1)
        {
            render_actor->switch_state = (uint8)1;
            idx = (sint16)identity_actor->model;
            table = tex_switch_profiles[(uint32)idx];
            src_idx = table[3];
            if (src_idx != -1)
            {
                src = &tex_pos[(uint32)src_idx];
                dst_idx = table[0];
                size_idx = table[1];
                rect.x = src->x;
                src_y = src->y;
                rect.y = (sint16)src_y;
                size = &tex_dimensions[(uint32)size_idx];
                rect.w = size->w;
                rect.h = size->h;
                dst = &tex_pos[(uint32)dst_idx];
                y = (sint16)dst->y;
                side = identity_actor->side;
                x = (sint16)dst->x;
                if (side)
                {
                    rect.y = (sint16)(src_y + 256);
                    y += 256;
                }
                image_transfer_enqueue_copy(&rect, x, y);
            }
        }
    }
    if (!(sint16)render_actor->switch_timer)
    {
        transition = render_actor->switch_state != 0;
        if (special && !actor_render_state.tex_frame[identity] && !(sint16)render_actor->tex[1].cur)
        {
            actor_render_set_tex_target(actor, 1, transition ? 0 : 3, 1);
            actor_render_state.tex_frame[identity] = 0;
        }
        if (transition)
        {
            val = ((uint32)randPSX() & 0xFE) + 1;
            transition = render_actor->switch_state;
            render_actor->switch_timer = ((uint16)val);
            if (transition)
            {
                idx = (sint16)identity_actor->model;
                render_actor->switch_state = (uint8)0;
                table = tex_switch_profiles[(uint32)idx];
                src_idx = table[2];
            }
            else
            {
                src_idx = -1;
            }
        }
        else
        {
            render_actor->switch_timer = (uint16)4;
            if (render_actor->switch_state != 1)
            {
                render_actor->switch_state = (uint8)1;
                idx = (sint16)identity_actor->model;
                table = tex_switch_profiles[(uint32)idx];
                src_idx = table[3];
            }
            else
            {
                src_idx = -1;
            }
        }
        if (src_idx != -1)
        {
            src = &tex_pos[(uint32)src_idx];
            dst_idx = table[0];
            size_idx = table[1];
            rect.x = src->x;
            src_y = src->y;
            rect.y = (sint16)src_y;
            size = &tex_dimensions[(uint32)size_idx];
            rect.w = size->w;
            rect.h = size->h;
            dst = &tex_pos[(uint32)dst_idx];
            y = (sint16)dst->y;
            side = identity_actor->side;
            x = (sint16)dst->x;
            if (side)
            {
                rect.y = (sint16)(src_y + 256);
                y += 256;
            }
            image_transfer_enqueue_copy(&rect, x, y);
        }
    }
    val = render_actor->switch_timer - 1;
    render_actor->switch_timer = ((uint16)val);
    return val;
}

uint32 actor_render_draw_actor(const ACTOR_IDENTITY *actor)
{
    WORK_ORDERING_TABLE *owner_header;
    uint32 *owner;
    uint32 packet;
    ACTOR_AUX_RESOURCE *resource;
    uint32 ordering;
    FUNCTION_MARKER(0x8003B4F8, "SLUS_004.02");
    owner_header = work_memory.ordering_table;
    owner = graphics_game_ordering_entry(owner_header, 0xFBC / 4);
    packet = *owner & 0xFFFFFF;
    if (match_control.session.mode == 8)
    {
        ordering = frame_clock.draw_bank;
        packet = actor_render_draw_force_auxiliary(actor, ordering, packet);
    }
    else
    {
        resource = actor_render_state.actor[(uint32)(actor - actor_identity)].packet_resource;
        ordering = frame_clock.draw_bank;
        packet = actor_render_emit_aux_packets((uint32)(actor - actor_identity), resource, ordering, packet, render_workspace.auxiliary.points);
    }
    actor_render_draw_parts(actor);
    if (stage_scene.floor_visible)
    {
        owner_header = work_memory.ordering_table;
        owner = graphics_game_ordering_entry(owner_header, 0xFBC / 4);
        *owner = packet;
    }
    return actor_render_draw_special_packets(actor);
}

uint32 actor_load_resources(const ACTOR_IDENTITY *actor, ACTOR_MODEL_RESOURCE_SOURCE *model_output, ACTOR_AUX_RESOURCE_SOURCE *extra_output)
{
    uint32 identity;
    uint32 slot;
    uint32 resource;
    uint32 load_required;
    uint32 model_address;
    ACTOR_MODEL_RESOURCE_SOURCE model_src;
    SOUND_HEADER_DESTINATION sound_header;
    uint32 archive;
    ACTOR_RESOURCE_INPUT archive_input;
    uint32 archive_file;
    FUNCTION_MARKER(0x80036310, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    identity = (uint32)(actor - actor_identity);
    slot = (sint16)identity_actor->model;
    XASSERT(slot < 52);
    resource = sound_actor_bank_resource(identity);
    load_required = resource_cache_changed(identity == 0 ? 1 : 2, 0);
    frame_clock_adjust_draw_hold(1);
    model_src = work_memory_get_actor_model(identity);
    model_address = model_src.encoded_base;
    sound_header = sound_actor_bank_header(identity);
    archive_input = work_memory_get_base();
    archive = archive_input.address;
    archive_file = slot * 4 + 97;
    actor_render_state.geometry_cache.scr[0] = resource_file_size(archive_file);
    if (load_required)
    {
        hd_forget_actor(identity);
        resource_queue_clear();
        {
            uint32 bytes = resource_file_size(slot * 4 + 95);

            resource_queue_add_mapped(slot * 4 + 95, (ACTOR_RESOURCE_INPUT){model_resource_load_bytes(model_src, bytes), model_address, bytes});
        }
        resource_queue_add(slot * 4 + 96, sound_header_legacy_address(sound_header.slot), sound_header.native_data, ACTOR_VAB_HEADER_BYTES);
        resource_queue_add_mapped(archive_file, archive_input);
        resource_queue_start();
        while (resource_queue_is_busy())
        {
        }
    }
    *model_output = model_src;
    *extra_output = actor_render_get_auxiliary_src(identity);
    if (load_required)
    {
        RESOURCE_ARCHIVE_SECTION sections[5];
        ACTOR_MODEL_RESOURCE_SOURCE model;
        ACTOR_AUX_RESOURCE_SOURCE extra;
        uint32 cur_identity;
        sint32 character;
        resource_archive_sections(archive, resource_file_size(archive_file), resource_file_size(archive_file) <= archive_input.size ? archive_input.data : NULL, sections, 5);
        if (sections[3].size)
            auxiliary_resource_copy_payload(*extra_output, sections[3].data, sections[3].size);
        if (identity < 2 && (sint16)identity_actor->character != 21)
            movelist_load(sections[4], identity);
        model = *model_output;
        extra = *extra_output;
        actor_render_load_resources(actor, sections[0], model, extra);
        cur_identity = (uint32)(actor - actor_identity);
        character = (sint16)identity_actor->character;
        particles_upload_actor_texs(cur_identity, character, sections[1]);
        sound_load_actor_bank(identity, resource, sound_header, sections[2]);
    }
    return frame_clock_adjust_draw_hold(0);
}

uint32 actor_render_get_stage_shear(uint32 stage, uint32 *yaw_output, uint32 *pitch_output)
{
    uint32 val;
    const ACTOR_STAGE_LIGHTING *profile;

    FUNCTION_MARKER(0x80039E44, "SLUS_004.02");
    profile = actor_stage_lighting_profile(stage);
    val = profile->shear_yaw;
    *yaw_output = val;
    val = profile->shear_pitch;
    *pitch_output = val;
    return val;
}

static ACTOR_MODEL_WORD_VIEW actor_render_packed_words(ACTOR_RESOURCE_INPUT stream, uint32 address, uint32 count)
{
    uint32 offset = address - stream.address;

    if (!count || (address & 3) || !stream.data || offset > stream.size || count > (stream.size - offset) / sizeof(uint32))
        return (ACTOR_MODEL_WORD_VIEW){0};
    return (ACTOR_MODEL_WORD_VIEW){(const uint32 *)(stream.data + offset)};
}

static uint32 actor_render_emit_aux_packets(uint32 actor, ACTOR_AUX_RESOURCE *resource, uint32 ordering, uint32 packet, const uint32 *proj)
{
    POLY_F3 *head;
    uint32 src;
    uint32 dst;
    uint32 count;
    uint32 idxs;
    ACTOR_MODEL_WORD_VIEW topology;
    uint32 topology_idx;
    ACTOR_RESOURCE_INPUT input;
    ACTOR_RESOURCE_INPUT packet_input;
    uint32 first;
    uint32 second;
    uint32 third;
    uint32 fourth;
    uint32 native_face = 0;
    FUNCTION_MARKER(0x80037B28, "SLUS_004.02");
    src = auxiliary_resource_field(resource, topology);
    input = auxiliary_resource_input(resource, ACTOR_AUX_TOPOLOGY, 0);
    ordering <<= 2;
    packet_input = auxiliary_resource_input(resource, ACTOR_AUX_PACKETS, ordering >> 2);
    dst = packet_input.address;
    if (input.data && input.size >= sizeof(count) && src - input.address <= input.size - sizeof(count))
        memcpy(&count, input.data + (src - input.address), sizeof(count));
    else
        count = actor_render_packed_word(input, src - input.address);
    src += 4;
    if (count && input.data && !(src & 3) && src - input.address <= input.size && count <= (input.size - (src - input.address)) / sizeof(uint32))
        topology = (ACTOR_MODEL_WORD_VIEW){(const uint32 *)(input.data + (src - input.address))};
    else
        topology = actor_render_packed_words(input, src, count);
    topology_idx = 0;
    XASSERT(packet_input.data && dst - packet_input.address <= packet_input.size && sizeof(POLY_F3) <= packet_input.size - (dst - packet_input.address));
    head = (POLY_F3 *)(packet_input.data + (dst - packet_input.address));
    head->tag = packet | 0x04000000;
    do
    {
        XASSERT(packet_input.data && dst - packet_input.address <= packet_input.size && sizeof(POLY_F3) <= packet_input.size - (dst - packet_input.address));
        POLY_F3 *poly = (POLY_F3 *)(packet_input.data + (dst - packet_input.address));
        idxs = topology.data ? actor_render_packed_lane(topology, topology_idx++) : actor_render_packed_word(input, src - input.address);
        --count;
        first = proj[(idxs & 0x3FC) >> 2];
        second = proj[((idxs >> 8) & 0x3FC) >> 2];
        third = proj[((idxs >> 18) & 0x3FC) >> 2];
        poly->p[0].xy = first;
        poly->p[1].xy = second;
        poly->p[2].xy = third;
        hd_capture_aux_face(actor, native_face++, 0, poly, (uint8[]){(uint8)((idxs & 0x3fc) >> 2), (uint8)(((idxs >> 8) & 0x3fc) >> 2), (uint8)(((idxs >> 18) & 0x3fc) >> 2), 0}, poly->rgbc.rgbc);
        dst += 20;
        src += 4;
    } while (count);
    if (input.data && input.size >= sizeof(count) && src - input.address <= input.size - sizeof(count))
        memcpy(&count, input.data + (src - input.address), sizeof(count));
    else
        count = actor_render_packed_word(input, src - input.address);
    src += 4;
    if (count && input.data && !(src & 3) && src - input.address <= input.size && count <= (input.size - (src - input.address)) / sizeof(uint32))
        topology = (ACTOR_MODEL_WORD_VIEW){(const uint32 *)(input.data + (src - input.address))};
    else
        topology = actor_render_packed_words(input, src, count);
    topology_idx = 0;
    do
    {
        XASSERT(packet_input.data && dst - packet_input.address <= packet_input.size && sizeof(POLY_F4) <= packet_input.size - (dst - packet_input.address));
        POLY_F4 *poly = (POLY_F4 *)(packet_input.data + (dst - packet_input.address));
        idxs = topology.data ? actor_render_packed_lane(topology, topology_idx++) : actor_render_packed_word(input, src - input.address);
        --count;
        first = proj[((idxs << 2) & 0x3FC) >> 2];
        second = proj[((idxs >> 6) & 0x3FC) >> 2];
        third = proj[((idxs >> 14) & 0x3FC) >> 2];
        fourth = proj[((idxs >> 22) & 0x3FC) >> 2];
        poly->p[0].xy = first;
        poly->p[1].xy = second;
        poly->p[2].xy = third;
        poly->p[3].xy = fourth;
        hd_capture_aux_face(actor, native_face++, 1, poly, (uint8[]){(uint8)(((idxs << 2) & 0x3fc) >> 2), (uint8)(((idxs >> 6) & 0x3fc) >> 2), (uint8)(((idxs >> 14) & 0x3fc) >> 2), (uint8)(((idxs >> 22) & 0x3fc) >> 2)}, poly->rgbc.rgbc);
        dst += 24;
        src += 4;
    } while (count);
    hd_capture_aux_end(actor);
    return (dst - 24) & 0xFFFFFF;
}

static uint32 actor_render_relocate_auxiliary(ACTOR_AUX_RESOURCE *resource, uint32 encoded_base, uint32 count)
{
    uint32 idx;
    uint32 val;
    uint32 result = 0xFF000000;
    FUNCTION_MARKER(0x80035080, "SLUS_004.02");
    for (idx = 0; idx < count; ++idx)
    {
        uint32 *address = &auxiliary_resource_field(resource, vertex_streams[idx]);
        val = *address;
        if (val && !(val & 0xFF000000))
        {
            *address = val + encoded_base;
        }
    }
    val = auxiliary_resource_field(resource, topology);
    if (val)
    {
        result = val + encoded_base;
        if (!(val & 0xFF000000))
        {
            auxiliary_resource_field(resource, topology) = result;
        }
    }
    return result;
}

static const uint8 actor_force_face_idxs[16] = {6, 7, 1, 0, 4, 7, 5, 6, 3, 0, 4, 7, 1, 0, 2, 3};

static uint32 actor_render_draw_force_auxiliary(const ACTOR_IDENTITY *actor, uint32 ordering, uint32 packet)
{
    uint32 first_x, first_z, second_x, second_z, center_x, center_z;
    uint32 x_extent, z_extent, edge, reach, width, kind, tmp;
    uint32 val, other, third, fourth, base, idx;
    uint32 native_chain = 0;
    ACTOR_FORCE_DRAW_SCRATCH *scratch = &render_workspace.force_draw;
    GEOMETRY_VERTEX *vertices = scratch->geometry.vertices;
    uint32 *scr = scratch->scr;
    ACTOR_RESOURCE_INPUT packet_input;
    ACTOR_AUX_RESOURCE *resource;
    POLY_GT4 *head;
    VECTOR rotation_input, rotation_output;
    uint32 *rotation_src = scratch->rotation_src;
    uint32 *rotation_dst = scratch->geometry.translation.pos;
    FUNCTION_MARKER(0x800793B8, "SLUS_004.02");
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    first_x = actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[17].world.word[5];
    first_z = actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[17].world.word[7];
    second_x = actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[14].world.word[5];
    second_z = actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[14].world.word[7];
    rotation_src[1] = 0;
    center_x = ((sint32)(first_x + second_x) >> 1);
    center_z = ((sint32)(first_z + second_z) >> 1);
    rotation_src[0] = center_x;
    rotation_src[2] = center_z;
    SetRotMatrix(&camera_state.matrix.data);
    rotation_input.vx = rotation_src[0];
    rotation_input.vy = rotation_src[1];
    rotation_input.vz = rotation_src[2];
    ApplyRotMatrixLV(&rotation_input, &rotation_output);
    rotation_dst[0] = rotation_output.vx;
    rotation_dst[1] = rotation_output.vy;
    rotation_dst[2] = rotation_output.vz;
    first_x -= center_x;
    val = rotation_dst[0];
    other = (camera_state.matrix.data.t[0]);
    first_z -= center_z;
    rotation_dst[0] = val + other;
    val = rotation_dst[1];
    other = (camera_state.matrix.data.t[1]);
    third = rotation_dst[2];
    fourth = (camera_state.matrix.data.t[2]);
    rotation_dst[1] = val + other;
    rotation_dst[2] = third + fourth;
    SetTransMatrix(&scratch->geometry.matrix);
    val = actor_motion_animation_identity(&motion_playback_actor->animation);
    second_x -= center_x;
    val = animation_record_field(actor_motion_animation_view(&(ACTOR_ANIMATION_REFERENCE){{val}}), action_flags);
    second_z -= center_z;
    edge = 160;
    reach = 220;
    width = 300;
    if ((val & 0x204) && (sint32)actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[2].world.word[6] >= -499)
    {
        edge = 200;
        reach = 400;
        width = 400;
        val = actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[2].world.word[5];
        other = actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[2].world.word[7];
        first_x = val - center_x;
        first_z = other - center_z;
        first_x += (sint32)first_x < 0 ? -128 : 128;
        first_z += (sint32)first_z < 0 ? -128 : 128;
        second_x = (sint32)first_x < 0 ? 64 : (uint32)-64;
        second_z = (sint32)first_z < 0 ? 64 : (uint32)-64;
    }
    x_extent = first_x - second_x;
    z_extent = first_z - second_z;
    if ((sint32)x_extent < 0)
        x_extent = 0 - x_extent;
    if ((sint32)z_extent < 0)
        z_extent = 0 - z_extent;
    if ((sint32)z_extent < (sint32)(x_extent * 2))
    {
        kind = 0;
        if (((sint32)x_extent >> 1) < (sint32)z_extent)
        {
            kind = 1;
            edge = edge * 71 / 100;
            reach = reach * 71 / 100;
            width = width * 71 / 100;
        }
        if ((sint32)first_x < (sint32)second_x)
        {
            tmp = first_x;
            first_x = second_x;
            second_x = tmp;
            tmp = first_z;
            first_z = second_z;
            second_z = tmp;
        }
        if ((sint32)x_extent < (sint32)(reach * 2))
        {
            first_x = reach;
            second_x = 0 - reach;
        }
    }
    else
    {
        kind = 2;
        if ((sint32)first_z < (sint32)second_z)
        {
            tmp = first_x;
            first_x = second_x;
            second_x = tmp;
            tmp = first_z;
            first_z = second_z;
            second_z = tmp;
        }
        if ((sint32)z_extent < (sint32)(reach * 2))
        {
            first_z = reach;
            second_z = 0 - reach;
        }
    }
    if (kind == 0)
    {
        vertices[0].words[0] = first_x - edge;
        vertices[1].vector.vz = (sint16)(first_z - width);
        vertices[1].words[0] = first_x - reach;
        vertices[3].words[0] = first_x - reach;
        vertices[3].vector.vz = (sint16)(first_z + width);
        vertices[4].vector.vz = (sint16)(second_z + width);
        vertices[6].vector.vz = (sint16)(second_z - width);
        vertices[0].vector.vz = (sint16)first_z;
        vertices[2].words[0] = first_x;
        vertices[2].vector.vz = (sint16)first_z;
        vertices[4].words[0] = second_x + reach;
        vertices[5].words[0] = second_x;
        vertices[5].vector.vz = (sint16)second_z;
        vertices[6].words[0] = second_x + reach;
        vertices[7].words[0] = second_x + edge;
        vertices[7].vector.vz = (sint16)second_z;
    }
    else if (kind == 1)
    {
        uint32 quarter = width >> 2;
        if ((sint32)first_z < 0)
        {
            vertices[0].words[0] = first_x - edge;
            vertices[0].vector.vz = (sint16)(first_z + edge);
            vertices[1].words[0] = first_x + quarter;
            vertices[1].vector.vz = (sint16)(first_z + width + width);
            vertices[3].words[0] = first_x - width;
            vertices[3].vector.vz = (sint16)(first_z - reach);
            vertices[4].words[0] = second_x + reach - quarter;
            vertices[4].vector.vz = (sint16)(second_z - width - edge);
            vertices[6].words[0] = second_x + width;
            vertices[6].vector.vz = (sint16)(second_z + reach + quarter);
            vertices[7].words[0] = second_x + edge;
            val = second_z - edge;
        }
        else
        {
            vertices[0].words[0] = first_x - edge;
            vertices[0].vector.vz = (sint16)(first_z - edge);
            vertices[1].words[0] = first_x + quarter;
            vertices[1].vector.vz = (sint16)(first_z - width - width);
            vertices[3].words[0] = first_x - width;
            vertices[3].vector.vz = (sint16)(first_z + reach);
            vertices[4].words[0] = second_x + reach - quarter;
            vertices[4].vector.vz = (sint16)(second_z + width + edge);
            vertices[6].words[0] = second_x + width;
            vertices[6].vector.vz = (sint16)(second_z - reach - quarter);
            vertices[7].words[0] = second_x + edge;
            val = second_z + edge;
        }
        vertices[2].words[0] = first_x;
        vertices[2].vector.vz = (sint16)first_z;
        vertices[5].words[0] = second_x;
        vertices[5].vector.vz = (sint16)second_z;
        vertices[7].vector.vz = (sint16)val;
    }
    else
    {
        vertices[0].vector.vz = (sint16)(first_z - edge);
        vertices[1].words[0] = first_x + width;
        vertices[3].words[0] = first_x - width;
        vertices[1].vector.vz = (sint16)(first_z - reach);
        vertices[3].vector.vz = (sint16)(first_z - reach);
        vertices[4].words[0] = second_x - width;
        vertices[6].words[0] = second_x + width;
        val = second_z + edge;
        vertices[0].words[0] = first_x;
        vertices[2].words[0] = first_x;
        vertices[2].vector.vz = (sint16)first_z;
        vertices[4].vector.vz = (sint16)(second_z + reach);
        vertices[5].words[0] = second_x;
        vertices[5].vector.vz = (sint16)second_z;
        vertices[6].vector.vz = (sint16)(second_z + reach);
        vertices[7].words[0] = second_x;
        vertices[7].vector.vz = (sint16)val;
    }
    resource = actor_render_state.actor[(uint32)(actor - actor_identity)].packet_resource;
    packet_input = auxiliary_resource_input(resource, ACTOR_AUX_PACKETS, ordering);
    base = packet_input.address;
    geometry_project_vertices(vertices, scr, scratch->depths, 8);
    XASSERT(packet_input.data && base - packet_input.address <= packet_input.size && sizeof(POLY_GT4) <= packet_input.size - (base - packet_input.address));
    head = (POLY_GT4 *)(packet_input.data + (base - packet_input.address));
    head->tag = packet | 0x0C000000;
    for (idx = 0; idx < 4; ++idx)
    {
        XASSERT(packet_input.data && base + idx * 52 - packet_input.address <= packet_input.size && sizeof(POLY_GT4) <= packet_input.size - (base + idx * 52 - packet_input.address));
        POLY_GT4 *polygon = (POLY_GT4 *)(packet_input.data + (base + idx * 52 - packet_input.address));
        val = actor_force_face_idxs[12 - idx * 4];
        val = scr[val];
        polygon->p[0].xy.xy = val;
        val = actor_force_face_idxs[12 - idx * 4 + 1];
        val = scr[val];
        polygon->p[1].xy.xy = val;
        val = actor_force_face_idxs[12 - idx * 4 + 2];
        val = scr[val];
        polygon->p[2].xy.xy = val;
        val = actor_force_face_idxs[12 - idx * 4 + 3];
        val = scr[val];
        polygon->p[3].xy.xy = val;
        HD_SPECIAL_QUAD native = {
            .relative = {(float)(sint32)center_x, 0, (float)(sint32)center_z},
              .packet = polygon, .overlay = 1, .command = polygon->p[0].rgbc.code, .page = polygon->p[1].attr, .clut = polygon->p[0].attr
        };

        hd_camera_transform(&native.camera, 0);
        IdentityMatrixf(&native.model);
        for (uint32 corner = 0; corner < 4; ++corner)
        {
            native.geometry[corner] = vertices[actor_force_face_idxs[12 - idx * 4 + corner]].vector;
            native.colors[corner] = polygon->p[corner].rgbc.rgbc;
            native.uv[corner] = polygon->p[corner].uv.uv;
        }
        hd_capture_special_quad(HD_SPECIAL_RIBBONS + (uint32)(actor - actor_identity) * 4 + idx, &native, NULL, ordering);
        const uint32 *marker = hd_special_quad_marker(HD_SPECIAL_RIBBONS + (uint32)(actor - actor_identity) * 4 + idx, ordering, gpu_packet_link((uintptr_t)polygon));

        if (marker)
        {
            polygon->tag = (polygon->tag & 0xff000000) | (idx ? native_chain : packet);
            native_chain = gpu_packet_link((uintptr_t)marker);
        }
    }
    return native_chain ? native_chain : (base + 156) & 0xFFFFFF;
}

ACTOR_MODEL_RESOURCE_SOURCE actor_render_get_model_src(uint32 idx)
{
    return work_memory_get_actor_model(idx);
}

ACTOR_AUX_RESOURCE_SOURCE actor_render_get_auxiliary_src(uint32 idx)
{
    ACTOR_AUX_RESOURCE_SOURCE src;
    FUNCTION_MARKER(0x80035EEC, "SLUS_004.02");
    if ((sint16)game_flow.scr == 6)
    {
        intro_showcase_get_auxiliary(idx, &src);
        return src;
    }
    return work_memory_actor_extra_buffer(idx);
}

void actor_render_set_composed_gte_matrix(MATRIX *left, const MATRIX *right)
{
    MATRIX rotation;
    VECTOR input;
    VECTOR output;
    uint32 val, translation;
    ACTOR_POSE_MATRIX *scratch = &render_workspace.offset20.pose;
    SetRotMatrix(left);
    input.vx = right->t[0];
    input.vy = right->t[1];
    input.vz = right->t[2];
    ApplyRotMatrixLV(&input, &output);
    scratch->word[5] = (uint32)output.vx;
    scratch->word[6] = (uint32)output.vy;
    scratch->word[7] = (uint32)output.vz;
    val = scratch->word[5];
    translation = (uint32)left->t[0];
    scratch->word[5] = val + translation;
    val = scratch->word[6];
    translation = (uint32)left->t[1];
    scratch->word[6] = val + translation;
    val = scratch->word[7];
    translation = (uint32)left->t[2];
    scratch->word[7] = val + translation;
    SetTransMatrix(&scratch->sdk);
    MulRotMatrix0(right, &rotation);
    SetRotMatrix(&rotation);
}

static uint32 actor_render_update_facing_tex(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    uint32 words[4], block, idx, x, y, z, ox, oy, oz;
    sint32 angle, adjust;
    VECTOR rotation_input, rotation_output;
    ACTOR_FACING_SCRATCH *scratch = &render_workspace.facing;
    FUNCTION_MARKER(0x800397FC, "SLUS_004.02");
    for (block = 0; block < 2; ++block)
    {
        for (idx = 0; idx < 4; ++idx)
            words[idx] = actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[2].world.word[block * 4 + idx];
        for (idx = 0; idx < 4; ++idx)
            scratch->frame.word[block * 4 + idx] = words[idx];
    }
    x = actor_pose_hierarchy[(uint32)(opponent - actor_identity)].node[2].world.word[5];
    scratch->input[0] = x;
    y = actor_pose_hierarchy[(uint32)(opponent - actor_identity)].node[2].world.word[6];
    scratch->input[1] = y;
    ox = scratch->frame.word[5];
    z = actor_pose_hierarchy[(uint32)(opponent - actor_identity)].node[2].world.word[7];
    scratch->input[0] = x - ox;
    oy = scratch->frame.word[6];
    oz = scratch->frame.word[7];
    scratch->input[2] = z;
    scratch->input[1] = y - oy;
    scratch->input[2] = z - oz;
    actor_pose_set_transposed_gte_rotation(&scratch->frame);
    rotation_input.vx = scratch->input[0];
    rotation_input.vy = scratch->input[1];
    rotation_input.vz = scratch->input[2];
    ApplyRotMatrixLV(&rotation_input, &rotation_output);
    scratch->output[0] = rotation_output.vx;
    scratch->output[1] = rotation_output.vy;
    scratch->output[2] = rotation_output.vz;
    x = scratch->output[0];
    y = scratch->output[1];
    angle = (sint16)geometry_dir_angle12(x, y);
    if (angle < 2048)
    {
        adjust = -(angle / 60);
        if (adjust < -17)
            adjust = -17;
    }
    else
    {
        adjust = -((angle - 3840) / 60);
        if (adjust > 17)
            adjust = 17;
    }
    return actor_render_update_tex_offsets(actor, adjust);
}

uint32 actor_render_default_tex_selector(const ACTOR_IDENTITY *object)
{
    uint32 idx;
    FUNCTION_MARKER(0x80036294, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_object = object;
    idx = (sint16)identity_object->model;
    return idx < 55 ? actor_default_tex_selectors[idx] : 0;
}

uint32 actor_render_set_default_tex_target(const ACTOR_IDENTITY *object, uint32 val)
{
    uint32 idx;
    FUNCTION_MARKER(0x800346FC, "SLUS_004.02");
    idx = actor_render_default_tex_selector(object) & 255;
    return actor_render_set_tex_target(object, 3, idx, val);
}

uint32 actor_render_set_alternate_tex_target(const ACTOR_IDENTITY *object, uint32 val)
{
    uint32 idx;
    FUNCTION_MARKER(0x80034744, "SLUS_004.02");
    idx = actor_render_alternate_tex_selector(object);
    return actor_render_set_tex_target(object, 3, idx, val);
}

static uint32 actor_render_alternate_tex_selector(const ACTOR_IDENTITY *object)
{
    uint32 idx;
    FUNCTION_MARKER(0x800362C4, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_object = object;
    idx = (sint16)identity_object->model;
    return idx < 55 ? actor_alternate_tex_selectors[idx] : 0;
}

uint32 actor_render_update_actors(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second, const ACTOR_IDENTITY *third)
{
    uint32 result;
    FUNCTION_MARKER(0x8002BA64, "SLUS_004.02");
    const ACTOR_COMBAT_STATE *combat_third = &actor_combat[(uint32)(third - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_second = &actor_combat[(uint32)(second - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_first = &actor_combat[(uint32)(first - actor_identity)];
    actor_render_select_light_color(stage_selection.stage);
    actor_render_advance_light_pulse();
    camera_publish_render_matrices();
    actor_render_advance_dither();
    if (combat_first->active)
        actor_render_update_frame(first, (first != &actor_identity[0] ? REPLAY_TRACK_OTHER : REPLAY_TRACK_FIRST));
    if (combat_second->active)
        actor_render_update_frame(second, (second != &actor_identity[0] ? REPLAY_TRACK_OTHER : REPLAY_TRACK_FIRST));
    result = 8;
    if (match_control.session.mode == 8)
    {
        result = combat_third->active;
        if (result)
            result = actor_render_update_frame(third, (third != &actor_identity[0] ? REPLAY_TRACK_OTHER : REPLAY_TRACK_FIRST));
    }
    return result;
}

static void actor_render_clear_back_color(void)
{
    FUNCTION_MARKER(0x8003A310, "SLUS_004.02");
    SetBackColor(0, 0, 0);
}

static uint32 actor_render_extra_part_flag(uint16 model, sint32 entry)
{
    FUNCTION_MARKER(0x80037C24, "SLUS_004.02");
    if (entry < 18)
        return 0;
    return actor_extra_part_flags[(uint32)((sint16)model + 1)][(uint32)entry - 18];
}

static uint32 actor_render_upload_texs(sint32 actor, sint32 character, RESOURCE_ARCHIVE_SECTION resource, uint32 incoming_s3)
{
    uint32 src = resource.address;
    const uint8 *native_data = resource.data;
    uint32 native_size = resource.size;
    uint32 character_offset = (uint32)character - 47;
    FUNCTION_MARKER(0x80035744, "SLUS_004.02");
    if (actor >= 2)
        return 0;
    for (;;)
    {
        TIM_RESOURCE_IMAGE tim;
        uint32 rec_origin = src;
        PSX_RECT clut;
        PSX_RECT image;
        uint32 words[4];
        uint32 idx;
        uint32 magic;
        uint32 native_rec = 0;
        uint32 clut_size = 0;
        uint32 image_size;
        uint64 consumed;
        GpuTimImage decoded;
        if (native_data && native_size >= sizeof(magic))
            memcpy(&magic, native_data, sizeof(magic));
        else
            magic = tim_read_rec_word(work_resource_storage_input(), rec_origin, TIM_RECORD_MAGIC, 0);
        if (magic != 16)
            return 16;
        if (native_data && native_size >= 8 && gpu_read_tim_body(native_data + 4, native_size - 4, &decoded))
        {
            uint32 image_bytes = decoded.pixels.w > 0 && decoded.pixels.h > 0 ? (uint32)decoded.pixels.w * (uint32)decoded.pixels.h * 2 : 0;
            uint32 clut_bytes = decoded.clut.w > 0 && decoded.clut.h > 0 ? (uint32)decoded.clut.w * (uint32)decoded.clut.h * 2 : 0;
            if (image_bytes <= native_size - (uint32)(decoded.pixel_data - native_data) && (!decoded.clut_data || clut_bytes <= native_size - (uint32)(decoded.clut_data - native_data)))
            {
                tim.mode = decoded.mode;
                tim.clut_rect = decoded.clut_data ? (PSX_RECT *)(decoded.clut_data - 8) : NULL;
                tim.img_rect = (PSX_RECT *)(decoded.pixel_data - 8);
                tim.pix_src = (TIM_PIXEL_SOURCE){decoded.pixel_data, native_size - (uint32)(decoded.pixel_data - native_data), 0};
                tim.pal_src = (TIM_PIXEL_SOURCE){decoded.clut_data, decoded.clut_data ? native_size - (uint32)(decoded.clut_data - native_data) : 0, 0};
                native_rec = 1;
            }
        }
        if (!native_rec)
        {
            ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
            uint32 offset = src - storage.address;

            XASSERT(storage.data != NULL && offset <= storage.size);
            tim_read((ACTOR_RESOURCE_INPUT){storage.data + offset, src, storage.size - offset}, &tim);
        }
        for (idx = 0; idx < 4; ++idx)
        {
            uint32 word = 0;
            if (idx >= 2 || (tim.mode & 8))
            {
                const uint8 *address = (const uint8 *)(idx < 2 ? tim.clut_rect : tim.img_rect) + (idx < 2 ? idx : idx - 2) * 4;
                memcpy(&word, address, sizeof(word));
            }
            words[idx] = word;
        }
        clut.x = (sint16)words[0];
        clut.y = (sint16)(words[0] >> 16);
        clut.w = (sint16)words[1];
        clut.h = (sint16)(words[1] >> 16);
        image.x = (sint16)words[2];
        image.y = (sint16)(words[2] >> 16);
        image.w = (sint16)words[3];
        image.h = (sint16)(words[3] >> 16);
        clut.y = (sint16)((uint16)clut.y + 504);
        image.x = (sint16)((uint16)image.x + 384);
        if (character_offset < 4)
        {
            clut.y = (sint16)((uint16)clut.y + character_offset);
            image.x = (sint16)((uint16)image.x + character_offset * 16);
        }
        if (tim.mode != 128 || (sint32)incoming_s3 >= 16)
        {
            if (actor)
                image.y = (sint16)((uint16)image.y + 256);
            DrawSync(0);
            hd_texture_image(&image, tim.mode);
            tim_upload(&image, tim.pix_src);
        }
        if (tim.mode & 8)
        {
            if (actor)
                clut.y = (sint16)((uint16)clut.y + 4);
            tim_upload(&clut, tim.pal_src);
        }
        src += 8;
        if (tim.mode & 8)
        {
            if (native_data && native_size >= 12)
                memcpy(&clut_size, native_data + 8, sizeof(clut_size));
            else
                clut_size = tim_read_rec_word(work_resource_storage_input(), rec_origin, TIM_RECORD_CLUT_SIZE, 0);
            clut_size &= 0xFFFFFFFC;
            src += clut_size;
        }
        if (native_data && (uint64)8 + clut_size + sizeof(image_size) <= native_size)
            memcpy(&image_size, native_data + 8 + clut_size, sizeof(image_size));
        else
            image_size = tim_read_rec_word(work_resource_storage_input(), rec_origin, TIM_RECORD_IMAGE_SIZE, clut_size);
        image_size &= 0xFFFFFFFC;
        src += image_size;
        consumed = (uint64)8 + clut_size + image_size;
        if (native_data && consumed <= native_size)
        {
            native_data += (uint32)consumed;
            native_size -= (uint32)consumed;
        }
        else
        {
            native_data = NULL;
            native_size = 0;
        }
    }
}

static uint32 actor_render_packed_word(ACTOR_RESOURCE_INPUT stream, uint32 byte)
{
    const uint8 *data;

    XASSERT(stream.data != NULL && byte <= stream.size && sizeof(uint32) <= stream.size - byte);
    data = stream.data + byte;
    return (uint32)data[0] | ((uint32)data[1] << 8) | ((uint32)data[2] << 16) | ((uint32)data[3] << 24);
}

static uint32 actor_render_tex_val(ACTOR_RESOURCE_INPUT stream, uint32 byte, ACTOR_TEXTURE_FIELD field)
{
    XASSERT(stream.data != NULL && byte < stream.size);
    switch (field)
    {
        case ACTOR_TEXTURE_GROUP_COUNT:
        case ACTOR_TEXTURE_PACKET_INDEX:
            return stream.data[byte];
        case ACTOR_TEXTURE_HALFWORD:
            XASSERT(sizeof(uint16) <= stream.size - byte);
            return (uint32)stream.data[byte] | ((uint32)stream.data[byte + 1] << 8);
        default:
            abort();
    }
}

static ACTOR_MODEL_TEXTURE_VIEW actor_render_tex_input(ACTOR_RESOURCE_INPUT stream, uint32 address, uint32 size)
{
    uint32 offset = address - stream.address;

    XASSERT(stream.data != NULL && offset <= stream.size && size <= stream.size - offset);
    return (ACTOR_MODEL_TEXTURE_VIEW){stream.data + offset};
}

static inline uint8 actor_render_tex_byte(ACTOR_MODEL_TEXTURE_VIEW input, uint32 byte)
{
    return input.data[byte];
}

static inline uint32 actor_render_packed_lane(ACTOR_MODEL_WORD_VIEW input, uint32 word)
{
    return input.data[word];
}

#include <stdlib.h>
#include <math.h>
#include <float.h>
#include <string.h>

#include "game_functions.h"
#include "hd.h"
#include "psx_gpu.h"
#include "particles.h"
#include "stage_scene.h"
#include "vid_psx_sampling.h"
#include "vid_shadow.h"
#include "work_memory.h"
#include "replay.h"

enum
{
    HD_BLEND_COUNT = VID_BLEND_SUBTRACT + 1,
    HD_MASK_COUNT = 8,
    HD_QUAD_SLOTS = HD_EFFECT_SLOTS + HD_PARTICLE_SLOTS + 4 + 24 + 4 + HD_SPECIAL_RIBBONS + HD_SPECIAL_FLOORS + HD_SPECIAL_PICKUPS
};

typedef struct HD_FORCE_ASSET
{
    uint16 tiles[256], pals[256];
    uint32 columns, rows, stage, boss, bucket, divisor, references, ball;
    float cosine, sine;
    VID_TEXTURE *map;
} HD_FORCE_ASSET;

typedef struct HD_FORCE_FRAME
{
    HD_FORCE_ASSET *asset;
    HD_VIEW_POSE camera;
    VECTOR position;
    float yaw, origin_yaw;
    uint32 column_shift;
    HD_FORCE_FOREGROUND_PACKETS packets;
    const uint32 *tags;
} HD_FORCE_FRAME;

typedef struct HD_EFFECT_FRAME
{
    HD_VIEW_POSE camera, projection;
    VECTORF relative;
    SVECTOR geometry[4], ribbon[4];
    const void *packet;
    const uint32 *tag;
    uint32 color, vertex_colors[4];
    float width, height;
    uint16 uv[4], page, clut;
    uint8 valid, command, bias, particle, textured, world, overlay, gouraud, line, flash, fixed_edges;
} HD_EFFECT_FRAME;

typedef struct HD_BALL_MODEL_FRAME
{
    HD_VIEW_POSE camera, model, light_base;
    MATRIX color;
    sint32 background[3];
    uint32 colors[16], flat_color, lit, exponent, overlay;
    uintptr_t packet_first[2], packet_end[2];
    const uint32 *tag;
    sint32 valid;
} HD_BALL_MODEL_FRAME;

typedef struct HD_ACTOR_PART_POSE
{
    const struct ACTOR_MODEL_RECORD *models[2];
    HD_ACTOR_EXPRESSION *source[2][110];
    uint8 drawable[2];
    HD_VIEW_POSE camera;
    MATRIXF light_base, light_world;
    uint8 light_pose_valid;
} HD_ACTOR_PART_POSE;

typedef struct HD_NATIVE_SKELETON
{
    MATRIXF root, camera, local[22];
    MATRIXF replay_root, replay_local[22];
    sint8 parent[22];
    uint32 bones, valid, precise;
    uint32 replay_step, replay_mode, replay_valid;
    float replay_bias;
} HD_NATIVE_SKELETON;

typedef struct HD_NATIVE_SKELETON_CAPTURE
{
    HD_NATIVE_SKELETON source;
    MATRIXF world[22];
    uint32 references;
} HD_NATIVE_SKELETON_CAPTURE;

typedef struct HD_WORLD_RECOVERY
{
    void *asset;
    PsxGteContext gte;
    HD_FLOOR_LIGHTING lighting;
    uint64 cells;
    sint32 origin[2], visibility[5];
    uint32 kind, layer, variant, valid;
} HD_WORLD_RECOVERY;

typedef struct HD_FRAME_SNAPSHOT
{
    HD_WORLD_RECOVERY stage_recovery;
    HD_VIEW_POSE stage_pose;
    const uint32 *stage_marker, *stage_end;
    uint64 stage_cells;
    uint32 stage_backdrop;
    HD_ACTOR_PART_POSE actor[HD_ACTORS][HD_ACTOR_PARTS];
    HD_NATIVE_SKELETON skeleton[HD_ACTORS];
    HD_NATIVE_SKELETON_CAPTURE *captured[HD_ACTORS];
} HD_FRAME_SNAPSHOT;

typedef struct HD_ACTOR_LIGHT_SOURCE
{
    MATRIXF light, color;
    MATRIXF light_base, world;
    SVECTOR normal;
    uint32 base, identity, valid;
    HD_NATIVE_SKELETON_CAPTURE *skeleton;
    uint32 bone;
} HD_ACTOR_LIGHT_SOURCE;

typedef struct HD_ACTOR_FACE_LIGHT
{
    HD_ACTOR_LIGHT_SOURCE banks[2][4], history[4];
} HD_ACTOR_FACE_LIGHT;

typedef struct HD_ACTOR_LIGHT_OPERATION
{
    SVECTOR normal;
    uint32 identity;
    uint8 kind, destination, source;
} HD_ACTOR_LIGHT_OPERATION;

typedef struct HD_ACTOR_LIGHT_PAIR
{
    HD_ACTOR_LIGHT_SOURCE sources[2];
} HD_ACTOR_LIGHT_PAIR;

typedef struct HD_ACTOR_LIGHT_TABLE
{
    HD_ACTOR_LIGHT_PAIR *pairs;
    uint32 *lookup, count, capacity;
} HD_ACTOR_LIGHT_TABLE;

typedef struct HD_ACTOR_MESH_FACE
{
    uint8 indices[4];
    uint16 uv[4], page, clut;
    uint32 flags;
    uint8 shape, untextured, command;
    uint8 colors[4];
    uint32 vertex;
} HD_ACTOR_MESH_FACE;

typedef struct HD_ACTOR_MESH
{
    HD_ACTOR_MESH_FACE *faces;
    uint32 count;
    HD_ACTOR_FACE_LIGHT *lighting;
    HD_ACTOR_LIGHT_OPERATION *light_operations;
    uint32 light_count, light_capacity;
    sint32 light_ready;
    struct HD_ACTOR_GEOMETRY *geometry;
    uint32 vertex_count;
    uint32 actor;
} HD_ACTOR_MESH;

typedef struct HD_ACTOR_FACE
{
    HD_ACTOR_SOURCE source;
    const void *packet;
    uint8 indices[4];
    uint8 quad;
    uint8 native_material;
    HD_ACTOR_MESH_FACE material;
    HD_ACTOR_LIGHT_SOURCE lighting[2][4];
    uint8 native_lighting;
    struct HD_ACTOR_GEOMETRY *geometry;
    uint32 vertex;
} HD_ACTOR_FACE;

typedef struct HD_ACTOR_FACES
{
    HD_ACTOR_FACE *data;
    uint32 count, capacity;
    sint32 failed;
} HD_ACTOR_FACES;

enum
{
    // round finish may draw the two ordinary actors before their main scene pass
    HD_ACTOR_GROUPS = 4 * HD_ACTOR_PARTS * 2
};

typedef struct HD_ACTOR_GROUP
{
    const uint32 *tag;
    uintptr_t packet_first, packet_end;
    uint32 first, count;
} HD_ACTOR_GROUP;

enum
{
    HD_ACTOR_COPY_LOCAL,
    HD_ACTOR_COPY_SHARED,
    HD_ACTOR_PROJECT,
    HD_ACTOR_HALF,
    HD_ACTOR_ADD_LOCAL,
    HD_ACTOR_ADD_SHARED,
    HD_ACTOR_STORE_LOCAL,
    HD_ACTOR_STORE_SHARED
};

typedef struct HD_ACTOR_VERTEX_OPERATION
{
    uint8 kind, destination, source, half;
    uint32 vertex;
} HD_ACTOR_VERTEX_OPERATION;

typedef struct HD_ACTOR_POINT_BLOCK
{
    uint32 first, count;
    struct HD_ACTOR_POINT_BLOCK *next;
} HD_ACTOR_POINT_BLOCK;

typedef struct HD_ACTOR_GEOMETRY
{
    HD_ACTOR_POINT_BLOCK *block;
    uint32 references, actor;
} HD_ACTOR_GEOMETRY;

struct HD_ACTOR_PROGRAM
{
    ACTOR_RESOURCE_INPUT input;
    HD_ACTOR_VERTEX_OPERATION *operations;
    SVECTOR *vertices;
    uint32 count, capacity, vertex_count, references;
    float radius;
    sint32 result;
    HD_ACTOR_POINT_BLOCK *points;
};

typedef struct HD_ACTOR_SOURCE_POSE
{
    HD_VIEW_POSE view;
    uint32 references;
    float radius;
    struct HD_ACTOR_SOURCE_POSE *next;
} HD_ACTOR_SOURCE_POSE;

typedef struct HD_ACTOR_INFLUENCE
{
    HD_ACTOR_PROGRAM *program;
    HD_ACTOR_SOURCE_POSE *pose;
    uint32 vertex;
    float weight;
} HD_ACTOR_INFLUENCE;

struct HD_ACTOR_EXPRESSION
{
    HD_ACTOR_INFLUENCE *influences;
    uint32 count, capacity, references;
    VECTORF projected;
    HD_ACTOR_EXPRESSION *next;
};

typedef struct HD_ACTOR_GPU_PAIR
{
    const void *before, *current;
    uint32 first, count;
} HD_ACTOR_GPU_PAIR;

typedef struct HD_ACTOR_PAIR_TABLE
{
    HD_ACTOR_GPU_PAIR *pairs;
    uint32 *lookup;
    uint32 count, capacity;
} HD_ACTOR_PAIR_TABLE;

enum
{
    HD_VRAM_BLOCK = GPU_RENDER_TEXTURE_BLOCK,
    HD_VRAM_BLOCK_ROWS = GPU_VRAM_HEIGHT / HD_VRAM_BLOCK
};

typedef struct HD_FLOOR_RANGE
{
    uint32 first, count;
    uint16 page;
} HD_FLOOR_RANGE;

typedef struct HD_FLOOR_ASSET
{
    const void *grid, *tiles, *uv, *layers;
    uint32 rows, columns, layer_count, flip, references;
    STAGE_GRID_GEOMETRY recovery_grid;
    STAGE_FLOOR_TILE recovery_tiles[STAGE_GRID_QUAD_WORDS];
    STAGE_UV_QUAD recovery_uv[4];
    uint8 recovery_layers[STAGE_GRID_QUAD_WORDS];
    uint8 recovery_curve[1024];
    uint32 recovery_curve_valid;
    VID_GEOMETRY *vertices;
    VID_INDEX *indices;
    HD_FLOOR_RANGE *ranges;
    uint64 sampled[HD_VRAM_BLOCK_ROWS];
    struct HD_FLOOR_ASSET *next;
} HD_FLOOR_ASSET;

typedef struct HD_FLOOR_FRAME
{
    HD_VIEW_POSE camera;
    HD_FLOOR_ASSET *asset;
    PsxGteContext gte;
    uint32 variant, deferred;
    uint32 origin_x, origin_z;
    sint32 failed;
    uint32 native_count, layer_count;
    const uint32 *tags;
    uintptr_t packet_first[2], packet_end[2];
    HD_FLOOR_LIGHTING lighting;
} HD_FLOOR_FRAME;

typedef struct HD_ORDERED_DRAW
{
    GpuDrawPrimitive primitive;
    sint32 interpolated;
    sint32 anchor;
    uint32 native_stage;
    uint32 native_first, native_count;
    sint32 native_offset[2];
    uint32 actor_vertex[3];
    sint32 native_actor;
    uint32 actor_color[3];
    sint32 native_lighting;
    uint32 actor_index[3], native_half;
    sint32 indexed_actor;
    uint32 native_floor;
    float native_near[2];
    uint32 native_force;
    uint32 native_effect;
    uint32 native_ball;
    uint32 native_glyph;
    uint32 native_shadow, actor, whole_character;
} HD_ORDERED_DRAW;

typedef struct HD_UI_RANGE
{
    uintptr_t first, end;
    sint32 anchor;
} HD_UI_RANGE;

enum
{
    HD_UI_SPAN_DRAWABLE = 2
};

typedef struct HD_WIDE_ORDERING
{
    const uint32 *tail;
    uintptr_t *packets;
    uint32 count, capacity;
    uint32 stage_count;
    sint32 sorted;
} HD_WIDE_ORDERING;

typedef struct HD_PACKET_SOURCE
{
    const void *packet;
    uint32 index;
} HD_PACKET_SOURCE;

enum
{
    HD_DRAW_RETAINED_COLOR = 64
};

typedef struct HD_SOFTWARE_FRAME
{
    GpuRenderList *list;
    uint32 rebuild_scene, draw_bank;
    uint64 sampled[HD_VRAM_BLOCK_ROWS], drawn[HD_VRAM_BLOCK_ROWS];
} HD_SOFTWARE_FRAME;

typedef struct HD_STAGE_MESH HD_STAGE_MESH;

typedef struct HD_SHADOW_BOUNDS
{
    float low[3], high[3];
} HD_SHADOW_BOUNDS;

typedef struct HD_ORDERING_SNAPSHOT
{
    HD_ORDERED_DRAW *data;
    uint32 count, capacity, native_commands, replacements, texture_version;
    sint32 mask_test, retained_ui;
    sint32 match;
    uint64 sampled[HD_VRAM_BLOCK_ROWS], drawn[HD_VRAM_BLOCK_ROWS];
    uint64 software_sampled[HD_VRAM_BLOCK_ROWS];
    sint32 failed;
    HD_VIEW_POSE stage_pose[2];
    HD_STAGE_MESH *stage_mesh;
    const uint32 *stage_marker, *stage_end;
    uint64 stage_cells;
    uint32 stage_backdrop;
    sint32 stage_inside;
    HD_ACTOR_PAIR_TABLE actor_vertices, actor_poses;
    HD_ACTOR_PAIR_TABLE actor_skeletons;
    VID_TEXTURE *actor_skeleton_image;
    uint32 actor_skeleton_capacity;
    VID_TEXTURE *actor_leaves, *actor_pose_image;
    uint32 actor_leaf_capacity, actor_pose_capacity, actor_leaf_count;
    VID_MATERIAL *actor_materials[HD_MASK_COUNT][HD_BLEND_COUNT];
    HD_ACTOR_LIGHT_TABLE actor_colors;
    VID_TEXTURE *actor_color_image;
    uint32 actor_color_capacity;
    HD_ACTOR_PAIR_TABLE actor_geometries;
    VID_TEXTURE *actor_bindings[HD_ACTORS];
    uint32 actor_binding_capacity[HD_ACTORS];
    uint32 actor_first[HD_ACTORS][2], actor_count[HD_ACTORS][2];
    uint32 caster_first[HD_ACTORS], caster_count[HD_ACTORS];
    VID_INDEX *actor_indices;
    uint32 actor_index_capacity, actor_index_count;
    MATRIXF shadow_light, shadow_projection;
    HD_VIEW_POSE observing_pose[2];
    HD_SHADOW_BOUNDS *shadow_bounds;
    uint32 shadow_bound_capacity;
    uint32 shadow_color, shadow_source, shadow_valid;
    VID_MATERIAL *caster_materials[HD_ACTORS];
    VID_MATERIAL *indexed_actor_materials[HD_ACTORS][HD_MASK_COUNT][HD_BLEND_COUNT];
    VID_MATERIAL *shadow_materials[HD_ACTORS][HD_MASK_COUNT][HD_BLEND_COUNT];
    HD_VIEW_POSE floor_pose[2];
    HD_FLOOR_LIGHTING floor_lighting[2];
    HD_FLOOR_ASSET *floor_asset;
    uint32 floor_variant;
    uint32 floor_count, floor_layer_count, floor_origin[2];
    const uint32 *floor_tags;
    uintptr_t floor_packet_first[2], floor_packet_end[2];
    VID_GEOMETRY *floor_mesh;
    VID_INDEX *floor_indices;
    HD_ACTOR_GROUP actor_groups[HD_ACTOR_GROUPS];
    uint32 actor_group_count;
    HD_UI_PRIMITIVE *glyphs;
    uint32 glyph_count, glyph_capacity, glyph_gpu_capacity;
    VID_GEOMETRY *glyph_mesh;
    VID_INDEX *glyph_indices;
    VID_MATERIAL *glyph_materials[HD_MASK_COUNT][HD_BLEND_COUNT];
    HD_BALL_MODEL_FRAME ball_model[2];
    VID_MATERIAL *ball_materials[2][HD_MASK_COUNT];
    HD_EFFECT_FRAME effects[2][HD_QUAD_SLOTS];
    VID_GEOMETRY *effect_mesh;
    VID_INDEX *effect_indices;
    uint32 effect_index_capacity, effect_index_count;
    VID_TEXTURE *effect_pose_image;
    uint32 effect_pose_capacity;
    VID_MATERIAL *effect_materials[2][HD_MASK_COUNT][HD_BLEND_COUNT];
    HD_FORCE_FRAME force[2];
    VID_MATERIAL *force_materials[HD_MASK_COUNT];
} HD_ORDERING_SNAPSHOT;

typedef struct HD_ORDERING_RANGE
{
    uint32 first, count, blend, mask;
    uint32 native_stage;
    uint32 stp;
    sint32 native_actor;
    sint32 native_floor;
    uint32 native_force;
    uint32 native_effect;
    uint32 native_ball;
    uint32 native_glyph;
} HD_ORDERING_RANGE;

typedef struct HD_STAGE_FACE
{
    uint32 vertex;
    uint32 cell;
    STAGE_POLYGON polygon;
} HD_STAGE_FACE;

typedef struct HD_STAGE_RANGE
{
    uint32 first, count, cell;
    uint16 page, page_effect, textured;
} HD_STAGE_RANGE;

struct HD_STAGE_MESH
{
    VID_GEOMETRY *vertices;
    VID_INDEX *indices;
    GEOMETRY_VERTEX *recovery_vertices;
    uint32 vertex_count;
    HD_STAGE_RANGE *ranges;
    uint32 range_count, index_count;
    uint64 sampled[HD_VRAM_BLOCK_ROWS];
    HD_STAGE_FACE *faces;
    uint32 face_count;
    uint32 references;
};

static VID_TEXTURE *hd_vram;
static uint32 hd_vram_version;
static HD_FRAME_SNAPSHOT hd_snapshots[2];
static uint32 hd_current_snapshot;
static sint32 hd_capturing;
static sint32 hd_has_history;
static sint32 hd_has_ordering;
static sint32 hd_history_reseed;
static sint32 hd_horizontal_padding;
static HD_UI_RANGE hd_ui_ranges[2][16];
static uint32 hd_ui_range_count[2];
static HD_WIDE_ORDERING hd_wide_ordering[2];
static HD_WIDE_ORDERING *hd_current_wide;
static uint32 hd_wide_stage[2][STAGE_POLYGON_PACKET_LIMIT][sizeof(POLY_FT4) / sizeof(uint32)];
static HD_ACTOR_SOURCE_STATE hd_actor_source_state;
static HD_ACTOR_PROGRAM *hd_actor_programs[HD_ACTORS][HD_ACTOR_PARTS][2];
static HD_ACTOR_PROGRAM *hd_aux_programs[HD_ACTORS][18];
static uint32 hd_aux_face_first[HD_ACTORS];
static HD_ACTOR_MESH hd_actor_meshes[HD_ACTORS][HD_ACTOR_PARTS][2];
static HD_ACTOR_LIGHT_SOURCE hd_actor_local_colors[91], hd_actor_shared_colors[128];
static uint32 hd_actor_light_serial;
static HD_ACTOR_EXPRESSION *hd_actor_free_expressions;
static HD_ACTOR_SOURCE_POSE *hd_actor_free_poses;
static HD_ACTOR_POINT_BLOCK *hd_actor_free_points;
static VID_TEXTURE *hd_actor_points_image;
static uint32 hd_actor_points_count, hd_actor_points_capacity;
static VID_SHADER *hd_actor_shader;
static VID_SHADER *hd_indexed_actor_shader;
static VID_GEOMETRY *hd_actor_geometry[HD_ACTORS];
static uint32 hd_actor_geometry_count[HD_ACTORS], hd_actor_geometry_capacity[HD_ACTORS];
static HD_ACTOR_POINT_BLOCK *hd_actor_free_vertices[HD_ACTORS];
static uint32 *hd_actor_match_slots;
static uint8 *hd_actor_matched;
static uint32 hd_actor_match_capacity;
static HD_ACTOR_FACES hd_actor_faces[2];
static HD_ACTOR_GROUP hd_actor_groups[2][HD_ACTOR_GROUPS];
static uint32 hd_actor_group_count[2];
static uint32 hd_actor_tags[2][HD_ACTOR_GROUPS];
static HD_FLOOR_FRAME hd_floor_frames[2];
static HD_FLOOR_ASSET *hd_floor_assets;

typedef struct HD_WORLD_ENTRY
{
    HD_WORLD_RECOVERY source;
    const uint32 *marker;
    uint16 page, page_effect;
} HD_WORLD_ENTRY;

typedef struct HD_WORLD_BANK
{
    const uint32 *tail;
    HD_WORLD_ENTRY entries[STAGE_GRID_QUAD_WORDS + 1];
    uint32 count;
} HD_WORLD_BANK;

static HD_WORLD_BANK hd_world_banks[2];

static uint32 hd_floor_tags[2][STAGE_GRID_QUAD_WORDS];
static VID_TEXTURE *hd_floor_curve;
static sint32 hd_floor_curve_ready;
static VID_SHADER *hd_floor_shader[2];
static VID_MATERIAL *hd_floor_materials[2][HD_MASK_COUNT];
static VID_TARGET *hd_character_shadow;
static VID_SHADER *hd_character_shadow_shader;
static MATRIXF hd_shadow_light;
static uint32 hd_shadow_color, hd_shadow_source;
static float hd_shadow_span, hd_shadow_depth_span;
static HD_FORCE_ASSET *hd_force_asset;
static HD_FORCE_FRAME hd_force_frames[2];
static uint32 hd_force_tags[2][2];
static VID_GEOMETRY *hd_force_mesh;
static VID_INDEX *hd_force_indices;
static uint32 hd_force_mesh_tiles;
static VID_SHADER *hd_force_shader;
static HD_EFFECT_FRAME hd_effect_frames[2][HD_QUAD_SLOTS];
static uint32 hd_effect_tags[2][HD_QUAD_SLOTS];
static VID_SHADER *hd_effect_shader;
static HD_BALL_MODEL_FRAME hd_ball_model_frames[2];
static uint32 hd_ball_model_tags[2];
static VID_GEOMETRY *hd_ball_model_mesh;
static VID_INDEX *hd_ball_model_indices;
static VID_TEXTURE *hd_ball_model_points;
static VID_SHADER *hd_ball_model_shader;
static HD_UI_PRIMITIVE *hd_glyph_sources;
static uint32 hd_glyph_source_capacity, hd_glyph_source_count, hd_glyph_source_dead;
static VID_SHADER *hd_glyph_shader;
static HD_ORDERING_SNAPSHOT hd_ordering[2];
static HD_SOFTWARE_FRAME *hd_software;
static GpuRenderList *hd_software_capture;
static uint32 hd_software_head, hd_software_count, hd_software_capacity;
static HD_PACKET_SOURCE *hd_packet_sources;
static size_t hd_packet_source_capacity;
static VID_SHADER *hd_ordering_shader;
static HD_STAGE_MESH *hd_stage_mesh;
static VID_SHADER *hd_stage_shader;
static VID_MATERIAL *hd_ordering_materials[HD_MASK_COUNT][HD_BLEND_COUNT];
static VID_MATERIAL *hd_stage_materials[2][HD_MASK_COUNT];
static VID_TARGET *hd_masked_target;
static VID_TARGET *hd_retained_ui_target;
static VID_MATERIAL *hd_retained_ui_material;
static VID_GEOMETRY *hd_retained_ui_mesh;
static PSX_RECT hd_retained_ui_rect;
static sint32 hd_retained_ui_ready, hd_retained_ui_mesh_stale;
static VID_GEOMETRY *hd_ordering_mesh;
static uint32 hd_ordering_mesh_capacity;
static HD_ORDERING_RANGE *hd_ordering_ranges;
static uint32 hd_ordering_range_capacity;
static void hd_join_observed_draw(HD_ORDERED_DRAW *draw);
static sint32 hd_defer_world_packets(GpuRenderList *list, uint32 bank);
static void hd_clear_world_bank(uint32 bank);
static void hd_retain_world_entry(uint32 bank, const uint32 *marker, uint16 page, uint16 page_effect, const HD_WORLD_RECOVERY *source);
static void hd_capture_view(HD_VIEW_POSE *pose, const MATRIX *rotation, const MATRIX *translation);
static void hd_actor_draw_source(HD_ORDERED_DRAW *draw, const HD_ACTOR_FACE *face, uint32 half, const GpuRasterState *raster);

typedef struct HD_TEXTURE_IMAGE
{
    PSX_RECT words;
    uint8 depth;
} HD_TEXTURE_IMAGE;

static HD_TEXTURE_IMAGE *hd_texture_images;
static uint32 hd_texture_image_count, hd_texture_image_capacity;

void hd_texture_image(const PSX_RECT *words, uint32 mode)
{
    uint32 depth = mode & 3;

    if (!words || depth > 2 || words->x < 0 || words->y < 0 || words->w <= 0 || words->h <= 0 || words->x + words->w > GPU_VRAM_WIDTH || words->y + words->h > GPU_VRAM_HEIGHT)
        return;
    for (uint32 i = 0; i < hd_texture_image_count; ++i)
        if (!memcmp(&hd_texture_images[i].words, words, sizeof(*words)))
        {
            HD_TEXTURE_IMAGE image = {*words, (uint8)depth};

            memmove(hd_texture_images + i, hd_texture_images + i + 1, (hd_texture_image_count - i - 1) * sizeof(*hd_texture_images));
            hd_texture_images[hd_texture_image_count - 1] = image;
            return;
        }
    if (hd_texture_image_count == hd_texture_image_capacity)
    {
        uint32 capacity = hd_texture_image_capacity ? hd_texture_image_capacity * 2 : 64;
        HD_TEXTURE_IMAGE *images;

        if (capacity < hd_texture_image_capacity || capacity > SIZE_MAX / sizeof(*images) || !(images = realloc(hd_texture_images, (size_t)capacity * sizeof(*images))))
            abort();
        hd_texture_images = images;
        hd_texture_image_capacity = capacity;
    }
    hd_texture_images[hd_texture_image_count++] = (HD_TEXTURE_IMAGE){*words, (uint8)depth};
}

static void hd_sample_vertex(VID_VERTEX16 *vertex, uint16 page, uint16 uv)
{
    uint32 depth = (page >> 7) & 3;

    if (depth > 2)
        return;
    sint32 shift = depth < 2 ? 2 - depth : 0;
    sint32 page_x = (page & 15) * 64, page_y = ((page >> 4) & 1) * 256;
    sint32 u = uv & 255, v = uv >> 8;

    for (uint32 i = hd_texture_image_count; i; --i)
    {
        const HD_TEXTURE_IMAGE *image = &hd_texture_images[i - 1];
        sint32 left = (image->words.x - page_x) * (1 << shift), top = image->words.y - page_y;
        sint32 right = left + image->words.w * (1 << shift), bottom = top + image->words.h;

        if (image->depth != depth || u < left || u >= right || v < top || v >= bottom)
            continue;
        left = left < 0 ? 0 : left;
        top = top < 0 ? 0 : top;
        right = right > 256 ? 256 : right;
        bottom = bottom > 256 ? 256 : bottom;
        vertex->rect[0] = (uint16)(left | (top << 8));
        vertex->rect[1] = (uint16)((right - left - 1) | ((bottom - top - 1) << 8));
        vertex->tex[3] = 1;
        return;
    }
}

static HD_UI_PRIMITIVE *hd_find_glyph(const void *packet, sint32 insert)
{
    if (!hd_glyph_source_capacity)
        return NULL;
    size_t hash = ((uintptr_t)packet >> 2) * 0x9e3779b9u;
    uint32 mask = hd_glyph_source_capacity - 1, at = (uint32)(hash ^ (hash >> 16)) & mask;
    HD_UI_PRIMITIVE *dead = NULL;

    while (hd_glyph_sources[at].packet)
    {
        HD_UI_PRIMITIVE *source = &hd_glyph_sources[at];

        if (source->packet == packet)
            return source;
        if (source->packet == (const void *)1 && !dead)
            dead = source;
        at = (at + 1) & mask;
    }
    return insert ? (dead ? dead : &hd_glyph_sources[at]) : NULL;
}

static void hd_remove_glyph(HD_UI_PRIMITIVE *source)
{
    if (!source || !source->packet || source->packet == (const void *)1)
        return;
    source->packet = (const void *)1;
    --hd_glyph_source_count;
    ++hd_glyph_source_dead;
}

void hd_ui_packet_write(const void *packet, size_t bytes)
{
    uintptr_t first = (uintptr_t)packet, end = first + bytes;

    if (!bytes || !hd_glyph_source_count)
        return;
    if (end < first)
        abort();
    if (bytes > 512)
    {
        for (uint32 i = 0; i < hd_glyph_source_capacity; ++i)
        {
            HD_UI_PRIMITIVE *source = &hd_glyph_sources[i];
            uintptr_t address = (uintptr_t)source->packet;

            if (address > 1 && address < end && first - (first > address ? address : first) < source->bytes)
                hd_remove_glyph(source);
        }
    }
    else
    {
        uintptr_t at = first > sizeof(POLY_GT4) - 4 ? first - (sizeof(POLY_GT4) - 4) : 0;

        for (; at < end; at += 4)
        {
            HD_UI_PRIMITIVE *source = hd_find_glyph((const void *)at, 0);

            if (source && (at >= first || first - at < source->bytes))
                hd_remove_glyph(source);
        }
    }
}

static float hd_ui_text_x, hd_ui_text_y, hd_ui_text_motion_x, hd_ui_text_motion_y;
static uint16 hd_ui_sample_rect[2];
static uint8 hd_ui_sample_flags;

void hd_ui_backdrop_region(uint16 uv, uint16 width, uint16 height, uint32 repeat_axes)
{
    if (!width || !height || (uv & 255) + width > 256 || (uv >> 8) + height > 256 || repeat_axes > 3)
        abort();
    hd_ui_sample_rect[0] = uv;
    hd_ui_sample_rect[1] = (uint16)((width - 1) | ((height - 1) << 8));
    hd_ui_sample_flags = (uint8)(1 | (repeat_axes << 1));
}

void hd_ui_backdrop_end(void)
{
    hd_ui_sample_flags = 0;
}

void hd_ui_anchor_project(HD_UI_ANCHOR *anchor, const MATRIX *camera, const VECTOR *position)
{
    float point[3];
    const sint32 world[3] = {position->vx, position->vy, position->vz};
    sint32 center_x, center_y;

    HD_VIEW_POSE view;

    hd_capture_view(&view, camera, camera);
    VECTORF source = {(float)world[0], (float)world[1], (float)world[2]}, transformed;

    RotTransf(&view.transform, &source, &transformed);
    memcpy(point, &transformed, sizeof(point));
    ReadGeomOffset(&center_x, &center_y);
    float focal = (float)ReadGeomScreen();
    float scale = point[2] <= focal * 0.5f ? 2.0f : focal / point[2];

    anchor->x = center_x + point[0] * scale;
    anchor->y = center_y + point[1] * scale;
}

void hd_ui_translate(float x, float y, float motion_x, float motion_y)
{
    hd_ui_text_x = x;
    hd_ui_text_y = y;
    hd_ui_text_motion_x = motion_x;
    hd_ui_text_motion_y = motion_y;
}

void hd_ui_text_offset(float x, float y, float motion_y)
{
    hd_ui_translate(x, y, 0.0f, motion_y);
}

void hd_ui_vertices_motion(const void *packet, const float before[4][2], const float current[4][2])
{
    HD_UI_PRIMITIVE *source = hd_find_glyph(packet, 0);

    if (!source || source->count < 2)
        abort();
    for (uint32 corner = 0; corner < source->count; ++corner)
        for (uint32 axis = 0; axis < 2; ++axis)
        {
            source->xy[corner][axis] = current[corner][axis];
            source->corner_motion[corner][axis] = before[corner][axis] - current[corner][axis];
        }
}

void hd_capture_ui_marker(const HD_UI_PRIMITIVE *source, uint32 *ordering)
{
    if (!hd_capturing)
        return;
    if (source->bytes != sizeof(uint32))
        abort();
    hd_ui_packet_write(source->packet, sizeof(uint32));
    hd_capture_ui_primitive(source);
    AddPrim(ordering, (void *)source->packet);
}

void hd_capture_ui_primitive(const HD_UI_PRIMITIVE *primitive)
{
    const void *packet = primitive->packet;

    if (!packet || ((uintptr_t)packet & 3) || primitive->count < 2 || primitive->count > 4 || !primitive->bytes || primitive->bytes > sizeof(POLY_GT4))
        abort();
    if (((uint64)hd_glyph_source_count + hd_glyph_source_dead + 1) * 2 >= hd_glyph_source_capacity)
    {
        uint32 old_capacity = hd_glyph_source_capacity, capacity = old_capacity ? old_capacity * 2 : 512;
        HD_UI_PRIMITIVE *old = hd_glyph_sources;

        if (capacity < old_capacity || capacity > SIZE_MAX / sizeof(*old))
            abort();
        HD_UI_PRIMITIVE *data = calloc(capacity, sizeof(*data));

        if (!data)
            abort();
        hd_glyph_sources = data;
        hd_glyph_source_capacity = capacity;
        hd_glyph_source_dead = 0;
        for (uint32 i = 0; i < old_capacity; ++i)
            if ((uintptr_t)old[i].packet > 1)
                *hd_find_glyph(old[i].packet, 1) = old[i];
        free(old);
    }
    HD_UI_PRIMITIVE *source = hd_find_glyph(packet, 1);

    if (source->packet != packet)
    {
        ++hd_glyph_source_count;
        if (source->packet)
            --hd_glyph_source_dead;
    }
    *source = *primitive;
    for (uint32 corner = 0; corner < source->count; ++corner)
    {
        source->xy[corner][0] += hd_ui_text_x;
        source->xy[corner][1] += hd_ui_text_y;
    }
    source->translation_motion[0] = hd_ui_text_motion_x;
    source->translation_motion[1] = hd_ui_text_motion_y;
    source->sample_flags = hd_ui_sample_flags;
    memcpy(source->sample_rect, hd_ui_sample_rect, sizeof(source->sample_rect));
}

void hd_capture_ui_rectangle(const void *packet, uint32 bytes, uint32 color, uint32 xy, uint32 size, uint32 uv, uint16 page, uint32 textured)
{
    HD_UI_PRIMITIVE source = {.packet = packet, .bytes = bytes, .count = 4, .page = page, .clut = (uint16)(uv >> 16), .page_explicit = 0, .flags = (uint8)(((color >> 24) & 3) | (textured ? GPU_DRAW_TEXTURE : 0))};
    float x = (sint16)xy, y = (sint16)(xy >> 16);
    uint32 width = size & 1023, height = (size >> 16) & 511;

    for (uint32 corner = 0; corner < 4; ++corner)
    {
        float dx = (corner & 1) ? (float)width : 0.0f, dy = (corner & 2) ? (float)height : 0.0f;

        source.xy[corner][0] = x + dx;
        source.xy[corner][1] = y + dy;
        source.uv[corner][0] = (float)(uv & 255) + dx;
        source.uv[corner][1] = (float)((uv >> 8) & 255) + dy;
        source.colors[corner] = color;
    }
    hd_capture_ui_primitive(&source);
}

void hd_capture_ui_polygon(const void *packet, uint32 bytes, uint32 count, const uint32 *colors, const uint32 *xy, const uint32 *uv, uint16 page, uint16 clut)
{
    HD_UI_PRIMITIVE source = {.packet = packet, .bytes = bytes, .count = (uint8)count, .page = page, .clut = clut, .page_explicit = uv != NULL, .flags = (uint8)(((colors[0] >> 24) & 3) | (uv ? GPU_DRAW_TEXTURE : 0))};

    XASSERT(count >= 2 && count <= 4);
    for (uint32 corner = 0; corner < count; ++corner)
    {
        source.xy[corner][0] = (sint16)xy[corner];
        source.xy[corner][1] = (sint16)(xy[corner] >> 16);
        source.colors[corner] = colors[corner];
        if (uv)
        {
            source.uv[corner][0] = (float)(uv[corner] & 255);
            source.uv[corner][1] = (float)((uv[corner] >> 8) & 255);
        }
    }
    hd_capture_ui_primitive(&source);
}

void hd_capture_ui_glyph(const void *packet, sint16 x, sint16 y, uint16 width, uint16 height, uint16 uv, uint16 page, uint16 clut)
{
    HD_UI_PRIMITIVE source = {.packet = packet, .bytes = sizeof(SPRT), .count = 4, .page = page, .clut = clut, .page_explicit = 1, .flags = GPU_DRAW_TEXTURE | GPU_DRAW_RAW};

    for (uint32 corner = 0; corner < 4; ++corner)
    {
        uint32 dx = (corner & 1) ? width : 0, dy = (corner & 2) ? height : 0;

        source.xy[corner][0] = x + (float)dx;
        source.xy[corner][1] = y + (float)dy;
        source.uv[corner][0] = (uv & 255) + (float)dx;
        source.uv[corner][1] = (uv >> 8) + (float)dy;
        source.colors[corner] = 0xffffff;
    }
    hd_capture_ui_primitive(&source);
}

static void hd_release_force_asset(HD_FORCE_ASSET *asset)
{
    if (!asset || --asset->references)
        return;
    vid_tex_free(asset->map);
    free(asset);
}

static void hd_clear_force_frame(HD_FORCE_FRAME *frame)
{
    hd_release_force_asset(frame->asset);
    *frame = (HD_FORCE_FRAME){0};
}

static void hd_prepare_tilemap(const HD_FORCE_FOREGROUND_SOURCE *source, uint32 ball)
{
    if (source->columns < 3 || !source->rows || source->rows > (ball ? 8u : 5u) || source->columns > (ball ? 256u : 80u) / source->rows || !source->scroll_divisor || source->cosine == 0.0f)
        abort();
    HD_FORCE_ASSET *asset = calloc(1, sizeof(*asset));

    if (!asset)
        abort();
    asset->ball = ball;
    asset->columns = source->columns;
    asset->rows = source->rows;
    asset->stage = source->stage;
    asset->boss = source->boss;
    asset->bucket = source->bucket;
    asset->divisor = source->scroll_divisor;
    asset->cosine = source->cosine;
    asset->sine = source->sine;
    asset->references = 1;
    uint32 cells = source->columns * source->rows;

    memcpy(asset->tiles, source->tiles, cells * sizeof(uint16));
    memcpy(asset->pals, source->pals, cells * sizeof(uint16));
    asset->map = vid_tex_create_fmt(source->columns, source->rows, VID_RGBA16UI);
    if (!asset->map)
        abort();
    uint16 *data = (uint16 *)vid_tex_data(asset->map);

    for (uint32 i = 0; i < cells; ++i)
    {
        data[i * 4] = asset->tiles[i];
        data[i * 4 + 1] = asset->pals[i];
        data[i * 4 + 2] = data[i * 4 + 3] = 0;
    }
    vid_tex_commit(asset->map);
    vid_tex_static(asset->map);
    hd_release_force_asset(hd_force_asset);
    hd_force_asset = asset;
}

void hd_prepare_force_foreground(const HD_FORCE_FOREGROUND_SOURCE *source)
{
    hd_prepare_tilemap(source, 0);
}

void hd_prepare_ball_background(const uint16 *tiles, const uint16 *pals, uint32 world_scale)
{
    const HD_FORCE_FOREGROUND_SOURCE source = {.tiles = tiles, .pals = pals, .columns = 32, .rows = 8, .bucket = 0xFC0 / 4, .scroll_divisor = world_scale, .cosine = 1.0f};

    hd_prepare_tilemap(&source, 1);
}

static sint32 hd_actor_image(VID_TEXTURE **image, uint32 *capacity, uint32 required, uint32 format)
{
    uint32 count = *capacity ? *capacity : 256;

    while (count < required && count < (1u << 24))
        count *= 2;
    if (count < required)
        return 0;
    if (!*image || count > *capacity)
    {
        VID_TEXTURE *replacement = vid_tex_create_fmt(256, count / 256, format);

        if (!replacement)
            return 0;
        if (*image)
            memcpy(vid_tex_data(replacement), vid_tex_data(*image), (size_t)*capacity * 4 * (format == VID_RGBA16UI ? sizeof(uint16) : sizeof(float)));
        vid_tex_commit(replacement);
        vid_tex_free(*image);
        *image = replacement;
        *capacity = count;
    }
    return 1;
}

static sint32 hd_actor_data_image(VID_TEXTURE **image, uint32 *capacity, uint32 required)
{
    return hd_actor_image(image, capacity, required, VID_RGBA32F);
}

static void hd_actor_free_block(HD_ACTOR_POINT_BLOCK *block, HD_ACTOR_POINT_BLOCK **free_blocks, uint32 *used)
{
    if (!block)
        return;
    HD_ACTOR_POINT_BLOCK **link = free_blocks;

    while (*link && (*link)->first < block->first)
        link = &(*link)->next;
    block->next = *link;
    *link = block;
    for (HD_ACTOR_POINT_BLOCK *at = *free_blocks; at && at->next;)
    {
        HD_ACTOR_POINT_BLOCK *next = at->next;

        if (at->first + at->count == next->first)
        {
            at->count += next->count;
            at->next = next->next;
            free(next);
        }
        else
        {
            at = next;
        }
    }
    for (link = free_blocks; *link; link = &(*link)->next)
        if ((*link)->first + (*link)->count == *used)
        {
            block = *link;
            *used = block->first;
            *link = block->next;
            free(block);
            break;
        }
}

static HD_ACTOR_POINT_BLOCK *hd_actor_allocate_block(HD_ACTOR_POINT_BLOCK **free_blocks, uint32 *used, uint32 count)
{
    HD_ACTOR_POINT_BLOCK **link = free_blocks;
    HD_ACTOR_POINT_BLOCK *block;

    while (*link && (*link)->count < count)
        link = &(*link)->next;
    if (*link && (*link)->count == count)
    {
        block = *link;
        *link = block->next;
    }
    else
    {
        block = malloc(sizeof(*block));
        if (!block)
            return NULL;
        block->count = count;
        if (*link)
        {
            block->first = (*link)->first;
            (*link)->first += count;
            (*link)->count -= count;
        }
        else
        {
            if (count > UINT32_MAX - *used)
            {
                free(block);
                return NULL;
            }
            block->first = *used;
            *used += count;
        }
    }
    block->next = NULL;
    return block;
}

static void hd_actor_free_point_block(HD_ACTOR_POINT_BLOCK *block)
{
    hd_actor_free_block(block, &hd_actor_free_points, &hd_actor_points_count);
}

static void hd_actor_release_geometry(HD_ACTOR_GEOMETRY *geometry)
{
    if (!geometry || --geometry->references)
        return;
    hd_actor_free_block(geometry->block, &hd_actor_free_vertices[geometry->actor], &hd_actor_geometry_count[geometry->actor]);
    free(geometry);
}

static void hd_actor_release_light(HD_ACTOR_LIGHT_SOURCE *light);
static void hd_actor_set_light(HD_ACTOR_LIGHT_SOURCE *destination, const HD_ACTOR_LIGHT_SOURCE *source);
static void hd_actor_free_lighting(HD_ACTOR_MESH *mesh);

static void hd_actor_clear_faces(HD_ACTOR_FACES *faces)
{
    for (uint32 i = 0; i < faces->count; ++i)
    {
        hd_actor_release_geometry(faces->data[i].geometry);
        for (uint32 endpoint = 0; endpoint < 2; ++endpoint)
            for (uint32 corner = 0; corner < 4; ++corner)
                hd_actor_release_light(&faces->data[i].lighting[endpoint][corner]);
    }
    faces->count = 0;
    faces->failed = 0;
}

static sint32 hd_actor_resident_points(HD_ACTOR_PROGRAM *program)
{
    if (program->points)
        return 1;
    uint32 count = program->vertex_count;
    HD_ACTOR_POINT_BLOCK *block = hd_actor_allocate_block(&hd_actor_free_points, &hd_actor_points_count, count);

    if (!block)
        return 0;
    if (!hd_actor_image(&hd_actor_points_image, &hd_actor_points_capacity, block->first + count, VID_RGBA16UI))
    {
        hd_actor_free_point_block(block);
        return 0;
    }
    uint16 *data = (uint16 *)vid_tex_data(hd_actor_points_image);

    for (uint32 i = 0; i < count; ++i)
    {
        const SVECTOR *point = &program->vertices[i];
        uint16 vertex[4] = {(uint16)point->vx, (uint16)point->vy, (uint16)point->vz, 1};

        memcpy(data + (block->first + i) * 4, vertex, sizeof(vertex));
    }
    uint32 first = block->first / 256, end = (block->first + count + 255) / 256;

    vid_tex_commit_rows(hd_actor_points_image, first, end - first);
    program->points = block;
    return 1;
}

static size_t hd_actor_pair_hash(const void *before, const void *current)
{
    uintptr_t a = (uintptr_t)before >> 3, b = (uintptr_t)current >> 3;
    uintptr_t hash = a * (uintptr_t)0x9e3779b9u + b * (uintptr_t)0x85ebca6bu;

    return (size_t)(hash ^ (hash >> 16));
}

static uint32 hd_actor_pair(HD_ACTOR_PAIR_TABLE *table, const void *before, const void *current)
{
    if (table->count >= table->capacity / 2)
    {
        uint32 capacity = table->capacity ? table->capacity * 2 : 256;
        HD_ACTOR_GPU_PAIR *pairs;
        uint32 *lookup;

        if (capacity <= table->capacity || (size_t)capacity > SIZE_MAX / sizeof(*pairs) || !(lookup = calloc(capacity, sizeof(*lookup))))
            return UINT32_MAX;
        pairs = realloc(table->pairs, (capacity / 2) * sizeof(*pairs));
        if (!pairs)
        {
            free(lookup);
            return UINT32_MAX;
        }
        table->pairs = pairs;
        free(table->lookup);
        table->lookup = lookup;
        table->capacity = capacity;
        for (uint32 i = 0; i < table->count; ++i)
        {
            uint32 slot = (uint32)hd_actor_pair_hash(pairs[i].before, pairs[i].current) & (capacity - 1);

            while (lookup[slot])
                slot = (slot + 1) & (capacity - 1);
            lookup[slot] = i + 1;
        }
    }
    uint32 slot = (uint32)hd_actor_pair_hash(before, current) & (table->capacity - 1);

    while (table->lookup[slot])
    {
        uint32 i = table->lookup[slot] - 1;

        if (table->pairs[i].before == before && table->pairs[i].current == current)
            return i;
        slot = (slot + 1) & (table->capacity - 1);
    }
    uint32 index = table->count++;

    table->pairs[index] = (HD_ACTOR_GPU_PAIR){before, current, 0, 0};
    table->lookup[slot] = index + 1;
    return index;
}

static uint32 hd_actor_light_hash(const HD_ACTOR_LIGHT_PAIR *pair)
{
    const uint8 *bytes = (const uint8 *)pair;
    uint32 hash = 2166136261u;

    for (size_t i = 0; i < sizeof(*pair); i += sizeof(uint32))
    {
        uint32 word;

        memcpy(&word, bytes + i, sizeof(word));
        hash = (hash ^ word) * 16777619u;
        hash ^= hash >> 16;
    }
    return hash;
}

static uint32 hd_actor_bind_color(HD_ORDERING_SNAPSHOT *ordering, const HD_ACTOR_LIGHT_SOURCE *before, const HD_ACTOR_LIGHT_SOURCE *current)
{
    HD_ACTOR_LIGHT_TABLE *table = &ordering->actor_colors;
    HD_ACTOR_LIGHT_PAIR pair = {
        {before->identity == current->identity ? *before : *current, *current}
    };

    if (table->count >= table->capacity / 2)
    {
        uint32 capacity = table->capacity ? table->capacity * 2 : 256;
        HD_ACTOR_LIGHT_PAIR *pairs;
        uint32 *lookup;

        if (capacity <= table->capacity || (size_t)capacity > SIZE_MAX / sizeof(*pairs) || !(lookup = calloc(capacity, sizeof(*lookup))))
            goto failed;
        pairs = realloc(table->pairs, (capacity / 2) * sizeof(*pairs));
        if (!pairs)
        {
            free(lookup);
            goto failed;
        }
        table->pairs = pairs;
        free(table->lookup);
        table->lookup = lookup;
        table->capacity = capacity;
        for (uint32 i = 0; i < table->count; ++i)
        {
            uint32 slot = hd_actor_light_hash(&pairs[i]) & (capacity - 1);

            while (lookup[slot])
                slot = (slot + 1) & (capacity - 1);
            lookup[slot] = i + 1;
        }
    }
    uint32 slot = hd_actor_light_hash(&pair) & (table->capacity - 1);

    while (table->lookup[slot])
    {
        uint32 index = table->lookup[slot] - 1;

        if (!memcmp(&table->pairs[index], &pair, sizeof(pair)))
            return index;
        slot = (slot + 1) & (table->capacity - 1);
    }
    uint32 index = table->count++;

    table->pairs[index] = pair;
    for (uint32 endpoint = 0; endpoint < 2; ++endpoint)
        if (pair.sources[endpoint].skeleton)
            ++pair.sources[endpoint].skeleton->references;
    table->lookup[slot] = index + 1;
    return index;
failed:
    ordering->failed = 1;
    return 0;
}

void hd_actor_release_program(HD_ACTOR_PROGRAM *program)
{
    if (!program || --program->references)
        return;
    hd_actor_free_point_block(program->points);
    free(program->operations);
    free(program->vertices);
    free(program);
}

static void hd_release_skeleton(HD_NATIVE_SKELETON_CAPTURE *capture)
{
    if (capture && !--capture->references)
        free(capture);
}

static void hd_actor_release_light(HD_ACTOR_LIGHT_SOURCE *light)
{
    hd_release_skeleton(light->skeleton);
    light->skeleton = NULL;
}

static void hd_actor_set_light(HD_ACTOR_LIGHT_SOURCE *destination, const HD_ACTOR_LIGHT_SOURCE *source)
{
    HD_ACTOR_LIGHT_SOURCE value = *source;

    if (value.skeleton)
        ++value.skeleton->references;
    hd_actor_release_light(destination);
    *destination = value;
}

static void hd_actor_free_lighting(HD_ACTOR_MESH *mesh)
{
    if (!mesh->lighting)
        return;
    for (uint32 i = 0; i < mesh->count; ++i)
        for (uint32 corner = 0; corner < 4; ++corner)
        {
            for (uint32 bank = 0; bank < 2; ++bank)
                hd_actor_release_light(&mesh->lighting[i].banks[bank][corner]);
            hd_actor_release_light(&mesh->lighting[i].history[corner]);
        }
    free(mesh->lighting);
    mesh->lighting = NULL;
}

static void hd_clear_skeleton(HD_FRAME_SNAPSHOT *frame, uint32 actor)
{
    hd_release_skeleton(frame->captured[actor]);
    frame->captured[actor] = NULL;
    memset(&frame->skeleton[actor], 0, sizeof(frame->skeleton[actor]));
}

static void hd_actor_release_pose(HD_ACTOR_SOURCE_POSE *pose)
{
    if (!pose || --pose->references)
        return;
    hd_release_skeleton(pose->view.skeleton);
    pose->view.skeleton = NULL;
    pose->next = hd_actor_free_poses;
    hd_actor_free_poses = pose;
}

static void hd_actor_release_expression(HD_ACTOR_EXPRESSION *expression)
{
    if (!expression || --expression->references)
        return;
    for (uint32 i = 0; i < expression->count; ++i)
    {
        hd_actor_release_program(expression->influences[i].program);
        hd_actor_release_pose(expression->influences[i].pose);
    }
    expression->count = 0;
    expression->next = hd_actor_free_expressions;
    hd_actor_free_expressions = expression;
}

static void hd_actor_set_expression(HD_ACTOR_EXPRESSION **output, HD_ACTOR_EXPRESSION *expression)
{
    if (expression)
        ++expression->references;
    hd_actor_release_expression(*output);
    *output = expression;
}

static void hd_actor_clear_gpu(HD_ORDERING_SNAPSHOT *ordering)
{
    for (uint32 i = 0; i < ordering->actor_geometries.count; ++i)
        hd_actor_release_geometry((HD_ACTOR_GEOMETRY *)ordering->actor_geometries.pairs[i].before);
    ordering->actor_geometries.count = 0;
    if (ordering->actor_geometries.lookup)
        memset(ordering->actor_geometries.lookup, 0, ordering->actor_geometries.capacity * sizeof(uint32));
    for (uint32 i = 0; i < ordering->actor_colors.count; ++i)
        for (uint32 endpoint = 0; endpoint < 2; ++endpoint)
            hd_actor_release_light(&ordering->actor_colors.pairs[i].sources[endpoint]);
    ordering->actor_colors.count = 0;
    if (ordering->actor_colors.lookup)
        memset(ordering->actor_colors.lookup, 0, ordering->actor_colors.capacity * sizeof(uint32));
    for (uint32 i = 0; i < ordering->actor_vertices.count; ++i)
    {
        hd_actor_release_expression((HD_ACTOR_EXPRESSION *)ordering->actor_vertices.pairs[i].before);
        hd_actor_release_expression((HD_ACTOR_EXPRESSION *)ordering->actor_vertices.pairs[i].current);
    }
    ordering->actor_vertices.count = ordering->actor_poses.count = 0;
    memset(ordering->actor_count, 0, sizeof(ordering->actor_count));
    ordering->shadow_valid = 0;
    if (ordering->actor_vertices.lookup)
        memset(ordering->actor_vertices.lookup, 0, ordering->actor_vertices.capacity * sizeof(uint32));
    if (ordering->actor_poses.lookup)
        memset(ordering->actor_poses.lookup, 0, ordering->actor_poses.capacity * sizeof(uint32));
}

static uint32 hd_actor_bind_vertex(HD_ORDERING_SNAPSHOT *ordering, HD_ACTOR_EXPRESSION *before, HD_ACTOR_EXPRESSION *current)
{
    uint32 count = ordering->actor_vertices.count;
    uint32 index = hd_actor_pair(&ordering->actor_vertices, before, current);

    if (index == UINT32_MAX)
    {
        ordering->failed = 1;
        return 0;
    }
    if (index == count)
    {
        if (before)
            ++before->references;
        if (current)
            ++current->references;
    }
    return index;
}

static sint32 hd_actor_match_vertex(const HD_ACTOR_EXPRESSION *before, const HD_ACTOR_EXPRESSION *current)
{
    uint32 count = current ? current->count : 0;

    if (!before || before->count != count)
        return 0;
    if (count > hd_actor_match_capacity)
    {
        if ((size_t)count > SIZE_MAX / sizeof(uint32))
            return -1;
        uint32 *slots = realloc(hd_actor_match_slots, count * sizeof(*slots));

        if (!slots)
            return -1;
        hd_actor_match_slots = slots;
        uint8 *matched = realloc(hd_actor_matched, count);

        if (!matched)
            return -1;
        hd_actor_matched = matched;
        hd_actor_match_capacity = count;
    }
    memset(hd_actor_matched, 0, count);
    for (uint32 i = 0; i < count; ++i)
        hd_actor_match_slots[i] = UINT32_MAX;
    for (uint32 pass = 0; pass < 2; ++pass)
        for (uint32 i = 0; i < count; ++i)
        {
            const HD_ACTOR_INFLUENCE *now = &current->influences[i];

            if (hd_actor_match_slots[i] != UINT32_MAX)
                continue;
            for (uint32 old = 0; old < count; ++old)
            {
                const HD_ACTOR_INFLUENCE *previous = &before->influences[old];

                if (!hd_actor_matched[old] && previous->program == now->program && previous->vertex == now->vertex && previous->weight == now->weight && (pass || previous->pose == now->pose))
                {
                    hd_actor_matched[old] = 1;
                    hd_actor_match_slots[i] = old;
                    break;
                }
            }
        }
    for (uint32 i = 0; i < count; ++i)
        if (hd_actor_match_slots[i] == UINT32_MAX)
            return 0;
    return 1;
}

static sint32 hd_actor_prepare_indices(HD_ORDERING_SNAPSHOT *ordering)
{
    uint32 count = 0;

    memset(ordering->actor_count, 0, sizeof(ordering->actor_count));
    memset(ordering->caster_count, 0, sizeof(ordering->caster_count));
    for (uint32 i = 0; i < ordering->count; ++i)
        if (ordering->data[i].indexed_actor)
        {
            uint32 added = ordering->data[i].native_count + (ordering->data[i].native_shadow ? 0 : 6);

            if (count > UINT32_MAX - added)
                return 0;
            count += added;
        }
    if (!count)
    {
        ordering->actor_index_count = 0;
        return 1;
    }
    if (count > ordering->actor_index_capacity)
    {
        VID_INDEX *replacement = vid_index_create(count);

        if (!replacement)
            return 0;
        vid_index_free(ordering->actor_indices);
        ordering->actor_indices = replacement;
        ordering->actor_index_capacity = count;
        ordering->actor_index_count = 0;
    }
    uint32 *indices = vid_index_data(ordering->actor_indices);
    uint32 next = 0;
    sint32 changed = ordering->actor_index_count != count;

    if (!indices)
        return 0;
    for (uint32 actor = 0; actor < HD_ACTORS; ++actor)
    {
        uint32 old_capacity = ordering->actor_binding_capacity[actor];

        if (!hd_actor_data_image(&ordering->actor_bindings[actor], &ordering->actor_binding_capacity[actor], hd_actor_geometry_count[actor]))
            return 0;
        float *bindings = (float *)vid_tex_data(ordering->actor_bindings[actor]);
        uint32 first = ordering->actor_binding_capacity[actor], end = 0;

        for (uint32 shadow = 0; shadow < 2; ++shadow)
        {
            ordering->actor_first[actor][shadow] = next;
            for (uint32 i = 0; i < ordering->count; ++i)
            {
                HD_ORDERED_DRAW *draw = &ordering->data[i];

                if (!draw->indexed_actor || draw->actor != actor || draw->native_shadow != shadow)
                    continue;
                draw->native_first = next;
                ordering->actor_count[actor][shadow] += draw->native_count;
                for (uint32 corner = 0; corner < 3; ++corner)
                {
                    uint32 index = draw->actor_index[corner];
                    const HD_ACTOR_GPU_PAIR *vertex = &ordering->actor_vertices.pairs[draw->actor_vertex[corner]];
                    float record[4] = {(float)vertex->first, (float)vertex->count, (float)draw->actor_color[corner], 0.0f};

                    uint32 selected = draw->native_half && corner ? 3 - corner : corner;
                    uint32 element = draw->actor_index[selected];

                    changed = changed || indices[next] != element;
                    indices[next++] = element;
                    if (old_capacity != ordering->actor_binding_capacity[actor] || memcmp(bindings + index * 4, record, sizeof(record)))
                    {
                        memcpy(bindings + index * 4, record, sizeof(record));
                        uint32 row = index / 256;

                        if (row < first)
                            first = row;
                        if (row + 1 > end)
                            end = row + 1;
                    }
                }
                if (draw->native_count == 6)
                    for (uint32 corner = 0; corner < 3; ++corner)
                    {
                        uint32 element = indices[draw->native_first + (corner ? 3 - corner : corner)];

                        changed = changed || indices[next] != element;
                        indices[next++] = element;
                    }
            }
        }
        if (first < end)
            vid_tex_commit_rows(ordering->actor_bindings[actor], first, end - first);
    }
    for (uint32 actor = 0; actor < HD_ACTORS; ++actor)
    {
        ordering->caster_first[actor] = next;
        for (uint32 i = 0; i < ordering->count; ++i)
        {
            const HD_ORDERED_DRAW *draw = &ordering->data[i];

            if (!draw->indexed_actor || draw->native_shadow || draw->actor != actor)
                continue;
            for (uint32 corner = 0; corner < 6; ++corner)
            {
                uint32 selected = corner < draw->native_count ? corner : corner == 3 ? 0 : 6 - corner;
                uint32 element = indices[draw->native_first + selected];

                changed = changed || indices[next] != element;
                indices[next++] = element;
            }
            ordering->caster_count[actor] += 6;
        }
    }
    if (changed)
        vid_index_commit(ordering->actor_indices, next);
    ordering->actor_index_count = next;
    return 1;
}

static sint32 hd_actor_prepare_skeletons(HD_ORDERING_SNAPSHOT *ordering);

static sint32 hd_actor_prepare_gpu(HD_ORDERING_SNAPSHOT *ordering)
{
    uint32 count = 0;

    if (!ordering->actor_vertices.count)
        return 1;
    for (uint32 i = 0; i < ordering->actor_vertices.count; ++i)
    {
        const HD_ACTOR_EXPRESSION *current = ordering->actor_vertices.pairs[i].current;
        uint32 size = current ? current->count : 0;

        if (size > UINT32_MAX - count)
            return 0;
        count += size;
    }
    uint32 old_capacity = ordering->actor_leaf_capacity;

    if (!hd_actor_data_image(&ordering->actor_leaves, &ordering->actor_leaf_capacity, count) || !hd_actor_image(&hd_actor_points_image, &hd_actor_points_capacity, 1, VID_RGBA16UI))
        return 0;
    sint32 changed = old_capacity != ordering->actor_leaf_capacity || ordering->actor_leaf_count != count;
    float *data = (float *)vid_tex_data(ordering->actor_leaves);
    uint32 first = 0;

    for (uint32 i = 0; i < ordering->actor_vertices.count; ++i)
    {
        HD_ACTOR_GPU_PAIR *binding = &ordering->actor_vertices.pairs[i];
        const HD_ACTOR_EXPRESSION *before = binding->before, *current = binding->current;
        sint32 continuous = hd_actor_match_vertex(before, current);

        if (continuous < 0)
            return 0;
        binding->first = first;
        binding->count = current ? current->count : 0;
        for (uint32 leaf = 0; leaf < binding->count; ++leaf)
        {
            const HD_ACTOR_INFLUENCE *now = &current->influences[leaf];
            const HD_ACTOR_SOURCE_POSE *previous = continuous ? before->influences[hd_actor_match_slots[leaf]].pose : now->pose;
            uint32 pose = hd_actor_pair(&ordering->actor_poses, previous, now->pose);

            if (pose == UINT32_MAX || !hd_actor_resident_points(now->program))
                return 0;
            float record[4] = {(float)(now->program->points->first + now->vertex), (float)pose, now->weight, 0.0f};

            changed = changed || memcmp(data + first * 4, record, sizeof(record)) != 0;
            memcpy(data + first++ * 4, record, sizeof(record));
        }
    }
    if (changed && count)
        vid_tex_commit_rows(ordering->actor_leaves, 0, (count + 255) / 256);
    ordering->actor_leaf_count = count;
    if (ordering->actor_poses.count > UINT32_MAX / 5)
        return 0;
    return hd_actor_data_image(&ordering->actor_pose_image, &ordering->actor_pose_capacity, ordering->actor_poses.count * 5) && ordering->actor_colors.count <= UINT32_MAX / 9 && hd_actor_data_image(&ordering->actor_color_image, &ordering->actor_color_capacity, ordering->actor_colors.count * 9) && hd_actor_prepare_indices(ordering) && hd_actor_prepare_skeletons(ordering);
}

void hd_actor_clear_source(HD_ACTOR_SOURCE_STATE *state)
{
    for (uint32 i = 0; i < 110; ++i)
        hd_actor_set_expression(&state->local[i], NULL);
    for (uint32 i = 0; i < 128; ++i)
        hd_actor_set_expression(&state->shared[i], NULL);
}

static void hd_actor_clear_snapshot(HD_ACTOR_PART_POSE *pose)
{
    for (uint32 model = 0; model < 2; ++model)
        for (uint32 vertex = 0; vertex < 110; ++vertex)
            hd_actor_set_expression(&pose->source[model][vertex], NULL);
}

static void hd_release_floor_asset(HD_FLOOR_ASSET *asset)
{
    if (!asset || --asset->references)
        return;
    vid_mesh_free(asset->vertices);
    vid_index_free(asset->indices);
    free(asset->ranges);
    free(asset);
}

static sint32 hd_prepare_effect_buffers(HD_ORDERING_SNAPSHOT *ordering)
{
    sint32 any = 0;

    for (uint32 slot = 0; slot < HD_QUAD_SLOTS; ++slot)
        any |= ordering->effects[1][slot].valid;
    if (!any)
    {
        ordering->effect_index_count = 0;
        return 1;
    }
    if (!ordering->effect_mesh)
        ordering->effect_mesh = vid_mesh_create_16(HD_QUAD_SLOTS * 4);
    uint32 count = 0;
    for (uint32 i = 0; i < ordering->count; ++i)
        count += ordering->data[i].native_effect != 0;
    if (count > UINT32_MAX / 6)
        return 0;
    if (count * 6 > ordering->effect_index_capacity)
    {
        VID_INDEX *replacement = vid_index_create(count * 6);
        if (!replacement)
            return 0;
        vid_index_free(ordering->effect_indices);
        ordering->effect_indices = replacement;
        ordering->effect_index_capacity = count * 6;
        ordering->effect_index_count = 0;
    }
    if (!count)
        ordering->effect_index_count = 0;
    if (count)
    {
        static const uint32 corners[6] = {0, 1, 2, 1, 3, 2};
        uint32 *indices = vid_index_data(ordering->effect_indices), next = 0;
        sint32 changed = ordering->effect_index_count != count * 6;
        for (uint32 i = 0; i < ordering->count; ++i)
        {
            HD_ORDERED_DRAW *draw = &ordering->data[i];
            if (!draw->native_effect)
                continue;
            draw->native_first = next;
            for (uint32 corner = 0; corner < 6; ++corner)
            {
                uint32 index = (draw->native_effect - 1) * 4 + corners[corner];
                changed = changed || indices[next] != index;
                indices[next++] = index;
            }
        }
        if (changed)
            vid_index_commit(ordering->effect_indices, next);
        ordering->effect_index_count = next;
    }
    if (!ordering->effect_mesh)
        return 0;
    VID_VERTEX16 *vertices = vid_mesh_data_16(ordering->effect_mesh);
    uint32 first = HD_QUAD_SLOTS * 4, end = 0;

    if (!vertices)
        return 0;
    for (uint32 slot = 0; slot < HD_QUAD_SLOTS; ++slot)
    {
        const HD_EFFECT_FRAME *before = &ordering->effects[0][slot], *current = &ordering->effects[1][slot];

        if (!current->valid)
            continue;
        for (uint32 corner = 0; corner < 4; ++corner)
        {
            uint32 color = current->gouraud ? current->vertex_colors[corner] : current->color;
            VID_VERTEX16 vertex = {
                .pos = {current->geometry[corner].vx, current->geometry[corner].vy, current->geometry[corner].vz, (sint16)slot},
                  .n = {before->geometry[corner].vx, before->geometry[corner].vy, before->geometry[corner].vz, 0},
                  .uv = {(sint16)(current->uv[corner] & 255), (sint16)(current->uv[corner] >> 8)},
                  .color = {(uint8)color, (uint8)(color >> 8), (uint8)(color >> 16), 255},
                  .tex = {current->page, current->clut, (uint16)((current->command & 1) | (current->textured ? GPU_DRAW_TEXTURE : 0)), 0}
            };
            if (current->textured)
            {
                hd_sample_vertex(&vertex, current->page, current->uv[0]);
                uint32 left = 255, top = 255, right = 0, bottom = 0;

                for (uint32 point = 0; point < 4; ++point)
                {
                    uint32 u = current->uv[point] & 255, v = current->uv[point] >> 8;

                    if (u < left)
                        left = u;
                    if (u > right)
                        right = u;
                    if (v < top)
                        top = v;
                    if (v > bottom)
                        bottom = v;
                }
                uint32 image_left = vertex.rect[0] & 255, image_top = vertex.rect[0] >> 8;
                uint32 image_right = image_left + (vertex.rect[1] & 255), image_bottom = image_top + (vertex.rect[1] >> 8);

                if (!vertex.tex[3] || left < image_left || top < image_top || right > image_right || bottom > image_bottom)
                {
                    // an overlapping upload must not clamp the rest of the source quad
                    vertex.rect[0] = (uint16)(left | (top << 8));
                    vertex.rect[1] = (uint16)((right - left) | ((bottom - top) << 8));
                    vertex.tex[3] = 1;
                }
            }
            uint32 index = slot * 4 + corner;

            if (memcmp(vertices + index, &vertex, sizeof(vertex)))
            {
                vertices[index] = vertex;
                if (index < first)
                    first = index;
                if (index + 1 > end)
                    end = index + 1;
            }
        }
    }
    if (first < end)
        vid_mesh_commit_range(ordering->effect_mesh, first, end - first);
    return 1;
}

static sint32 hd_prepare_glyph_buffers(HD_ORDERING_SNAPSHOT *ordering)
{
    uint32 count = ordering->glyph_count;

    if (!count)
        return 1;
    if (count > UINT32_MAX / 6)
        return 0;
    if (count > ordering->glyph_gpu_capacity)
    {
        uint32 capacity = ordering->glyph_gpu_capacity ? ordering->glyph_gpu_capacity : 64;

        while (capacity < count && capacity <= UINT32_MAX / 12)
            capacity *= 2;
        if (capacity < count)
            capacity = count;
        VID_GEOMETRY *mesh = vid_mesh_create_2d(capacity * 4);
        VID_INDEX *index = vid_index_create(capacity * 6);

        if (!mesh || !index)
        {
            vid_mesh_free(mesh);
            vid_index_free(index);
            return 0;
        }
        uint32 *indices = vid_index_data(index);
        static const uint32 corners[6] = {0, 1, 2, 1, 3, 2};

        for (uint32 i = 0; i < capacity; ++i)
            for (uint32 corner = 0; corner < 6; ++corner)
                indices[i * 6 + corner] = i * 4 + corners[corner];
        vid_index_commit(index, capacity * 6);
        vid_index_static(index);
        vid_mesh_free(ordering->glyph_mesh);
        vid_index_free(ordering->glyph_indices);
        ordering->glyph_mesh = mesh;
        ordering->glyph_indices = index;
        ordering->glyph_gpu_capacity = capacity;
    }
    VID_VERTEX2D *vertices = vid_mesh_data_2d(ordering->glyph_mesh);
    uint32 first = count * 4, end = 0;

    if (!vertices)
        return 0;
    for (uint32 i = 0; i < count; ++i)
    {
        const HD_UI_PRIMITIVE *glyph = &ordering->glyphs[i];

        for (uint32 corner = 0; corner < 4; ++corner)
        {
            uint32 source_corner = glyph->count == 2 ? corner & 1 : corner < glyph->count ? corner : glyph->count - 1;
            uint32 color = glyph->colors[source_corner];
            VID_VERTEX2D vertex = {
                .pos = {glyph->xy[source_corner][0], glyph->xy[source_corner][1], glyph->corner_motion[source_corner][0], glyph->corner_motion[source_corner][1]},
                  .uv = {glyph->uv[source_corner][0], glyph->uv[source_corner][1]},
                  .alpha = 1.0f, .color = {(uint8)color, (uint8)(color >> 8), (uint8)(color >> 16), 255},
                  .tex = {glyph->page, glyph->clut, glyph->flags & (GPU_DRAW_RAW | GPU_DRAW_TEXTURE), 0}
            };

            if (glyph->count == 2)
            {
                uint32 other = source_corner ^ 1;
                uint32 other_color = glyph->colors[other];

                vertex.pos[2] = glyph->xy[other][0];
                vertex.pos[3] = glyph->xy[other][1];
                vertex.rect[0] = (uint16)other_color;
                vertex.rect[1] = (uint16)((other_color >> 16) & 255);
                vertex.tex[2] |= 8;
                vertex.uv[0] = glyph->corner_motion[0][0];
                vertex.uv[1] = glyph->corner_motion[0][1];
            }
            else if (glyph->sample_flags && (glyph->flags & GPU_DRAW_TEXTURE))
            {
                vertex.tex[3] = glyph->sample_flags;
                memcpy(vertex.rect, glyph->sample_rect, sizeof(vertex.rect));
            }
            uint32 index = i * 4 + corner;

            if (memcmp(vertices + index, &vertex, sizeof(vertex)))
            {
                vertices[index] = vertex;
                if (index < first)
                    first = index;
                if (index + 1 > end)
                    end = index + 1;
            }
        }
    }
    if (first < end)
        vid_mesh_commit_range(ordering->glyph_mesh, first, end - first);
    return 1;
}

static void hd_release_stage_mesh(HD_STAGE_MESH *mesh)
{
    if (!mesh || --mesh->references)
        return;
    vid_mesh_free(mesh->vertices);
    vid_index_free(mesh->indices);
    free(mesh->ranges);
    free(mesh->recovery_vertices);
    free(mesh->faces);
    free(mesh);
}

static uint16 hd_convert_vram_word(uint16 word)
{
    return (uint16)((word & 31) << 11 | (word & 0x3E0) << 1 | (word & 0x7C00) >> 9 | word >> 15);
}

static sint32 hd_capture_vram(HD_ORDERING_SNAPSHOT *ordering)
{
    uint32 version = gpu_vram_version();
    sint32 created = hd_vram == NULL;

    if (created)
        hd_vram = vid_tex_create_fmt(GPU_VRAM_WIDTH, GPU_VRAM_HEIGHT, VID_RGBA5551);
    if (!hd_vram)
        return 0;
    if (created || hd_vram_version != version)
    {
        uint16 *pixels = (uint16 *)vid_tex_data(hd_vram);

        if (!pixels)
            return 0;
        for (uint32 index = 0; index < GPU_VRAM_WIDTH * GPU_VRAM_HEIGHT; ++index)
            pixels[index] = hd_convert_vram_word(VRAM[index]);
        vid_tex_commit(hd_vram);
        hd_vram_version = version;
    }
    ordering->texture_version = hd_vram_version;
    return 1;
}

static HD_PACKET_SOURCE *hd_packet_source(const void *packet)
{
    size_t mask = hd_packet_source_capacity - 1;
    size_t hash = ((uintptr_t)packet >> 2) * 0x9e3779b9u;
    size_t index = (hash ^ (hash >> 16)) & mask;

    while (hd_packet_sources[index].packet && hd_packet_sources[index].packet != packet)
        index = (index + 1) & mask;
    return &hd_packet_sources[index];
}

static sint32 hd_index_packet_sources(void)
{
    const HD_ACTOR_FACES *actors = &hd_actor_faces[hd_current_snapshot];
    const HD_FLOOR_FRAME *floor = &hd_floor_frames[hd_current_snapshot];
    if (actors->failed || floor->failed)
        return 0;
    size_t count = 2 * (size_t)actors->count;

    if (count > hd_packet_source_capacity)
    {
        size_t capacity = hd_packet_source_capacity ? hd_packet_source_capacity : 512;
        HD_PACKET_SOURCE *data;

        while (capacity < count && capacity <= SIZE_MAX / sizeof(*data) / 2)
            capacity *= 2;
        if (capacity < count || !(data = realloc(hd_packet_sources, capacity * sizeof(*data))))
            return 0;
        hd_packet_sources = data;
        hd_packet_source_capacity = capacity;
    }
    if (hd_packet_source_capacity)
        memset(hd_packet_sources, 0, hd_packet_source_capacity * sizeof(*hd_packet_sources));
    for (uint32 i = 0; !actors->failed && i < actors->count; ++i)
    {
        const void *packet = actors->data[i].packet;
        if (packet)
            *hd_packet_source(packet) = (HD_PACKET_SOURCE){packet, i};
    }
    return 1;
}

static void hd_mark_vram(uint64 *rows, sint32 x0, sint32 y0, sint32 x1, sint32 y1)
{
    uint64 columns;

    x0 = x0 < 0 ? 0 : x0;
    x1 = x1 > GPU_VRAM_WIDTH ? GPU_VRAM_WIDTH : x1;
    y0 = y0 < 0 ? 0 : y0;
    y1 = y1 > GPU_VRAM_HEIGHT ? GPU_VRAM_HEIGHT : y1;
    if (x0 >= x1 || y0 >= y1)
        return;
    columns = (UINT64_MAX << (x0 / HD_VRAM_BLOCK)) & (UINT64_MAX >> (63 - (x1 - 1) / HD_VRAM_BLOCK));
    for (sint32 row = y0 / HD_VRAM_BLOCK; row <= (y1 - 1) / HD_VRAM_BLOCK; ++row)
        rows[row] |= columns;
}

static void hd_mark_texture(uint64 *rows, sint32 x, sint32 y, sint32 width, sint32 height)
{
    hd_mark_vram(rows, x, y, x + width, y + height);
    hd_mark_vram(rows, 0, y, x + width - GPU_VRAM_WIDTH, y + height);
}

static uint32 hd_texel_group(sint32 texel, uint32 mask, uint32 offset)
{
    uint32 index = ((uint32)texel & 255u) / 8u;

    return 1u << ((index & ~mask) | offset);
}

static uint32 hd_sampled_texel_groups(const GpuDrawPrimitive *draw, sint32 vertical, uint32 *software)
{
    sint32 first = vertical ? draw->vertex[0].v : draw->vertex[0].u;
    sint32 last = first;
    uint32 shift = vertical ? 5u : 0u;
    uint32 mask = (draw->texture_window >> shift) & 31u;
    uint32 offset = (draw->texture_window >> (shift + 10)) & mask;
    uint32 groups = 0;

    for (uint32 i = 1; i < draw->count; ++i)
    {
        sint32 texel = vertical ? draw->vertex[i].v : draw->vertex[i].u;

        first = texel < first ? texel : first;
        last = texel > last ? texel : last;
    }
    sint32 start = first & ~7, end = last & ~7;
    if (end - start >= 248)
    {
        start = 0;
        end = 248;
    }
    for (sint32 group = start; group <= end; group += 8)
        groups |= hd_texel_group(group, mask, offset);
    // allow the software rasterizer's quantized interpolation at an edge
    *software = groups | hd_texel_group(first - 1, mask, offset) | hd_texel_group(last + 1, mask, offset);
    return groups;
}

static void hd_mark_draw_vram(HD_ORDERING_SNAPSHOT *ordering, const GpuDrawPrimitive *draw)
{
    const sint32 *clip = draw->clip;
    sint32 software_draw = (draw->flags & GPU_DRAW_OBSERVE_ONLY) == 0;

    if (software_draw)
        hd_mark_vram(ordering->drawn, clip[0], clip[1], clip[2], clip[3]);
    if (draw->flags & GPU_DRAW_TEXTURE)
    {
        if (!software_draw)
        {
            VID_VERTEX16 sample = {0};
            uint16 uv = (uint8)draw->vertex[0].u | ((uint16)(uint8)draw->vertex[0].v << 8);

            hd_sample_vertex(&sample, draw->page, uv);
            if (sample.tex[3] & 1)
            {
                uint32 depth = (draw->page >> 7) & 3, shift = depth < 2 ? 2 - depth : 0;
                uint32 left = sample.rect[0] & 255, top = sample.rect[0] >> 8;
                uint32 width = (sample.rect[1] & 255) + 1, height = (sample.rect[1] >> 8) + 1;
                uint32 word_x = (draw->page & 15) * 64 + (left >> shift);
                uint32 word_y = ((draw->page >> 4) & 1) * 256 + top;
                uint32 word_width = ((left + width + (1u << shift) - 1) >> shift) - (left >> shift);

                hd_mark_texture(ordering->sampled, word_x, word_y, word_width, height);
            }
        }
        uint32 mode = (draw->page >> 7) & 3u;
        uint32 x = (draw->page & 15u) * 64;
        uint32 y = ((draw->page >> 4) & 1u) * 256;
        uint32 packed_shift = mode < 2 ? 2 - mode : 0;
        uint32 software_x, software_y;
        uint32 horizontal = hd_sampled_texel_groups(draw, 0, &software_x);
        uint32 vertical = hd_sampled_texel_groups(draw, 1, &software_y);
        uint64 columns = 0, software_columns = 0;

        for (uint32 group = 0; software_x; ++group, horizontal >>= 1, software_x >>= 1)
        {
            uint32 word = (x + ((group * 8) >> packed_shift)) & (GPU_VRAM_WIDTH - 1);
            uint64 column = UINT64_C(1) << (word / HD_VRAM_BLOCK);

            if (horizontal & 1)
                columns |= column;
            if (software_x & 1)
                software_columns |= column;
        }
        for (uint32 group = 0; software_y; ++group, vertical >>= 1, software_y >>= 1)
        {
            uint32 row = (y + group * 8) / HD_VRAM_BLOCK;

            if (vertical & 1)
                ordering->sampled[row] |= columns;
            if (software_draw && (software_y & 1))
                ordering->software_sampled[row] |= software_columns;
        }
        if (mode < 2)
        {
            x = (draw->clut & 63u) * 16;
            y = (draw->clut >> 6) & 511u;
            hd_mark_texture(ordering->sampled, x, y, mode ? 256 : 16, 1);
            if (software_draw)
                hd_mark_texture(ordering->software_sampled, x, y, mode ? 256 : 16, 1);
        }
    }
}

static void hd_mark_static_face_samples(HD_ORDERING_SNAPSHOT *coverage, const VID_VERTEX16 *vertices, uint32 count)
{
    GpuDrawPrimitive draw = {.count = count, .flags = GPU_DRAW_TEXTURE | GPU_DRAW_OBSERVE_ONLY, .page = vertices[0].tex[0], .clut = vertices[0].tex[1]};

    if (!(vertices[0].tex[2] & GPU_DRAW_TEXTURE))
        return;
    for (uint32 corner = 0; corner < count; ++corner)
    {
        draw.vertex[corner].u = vertices[corner].uv[0] / 2;
        draw.vertex[corner].v = vertices[corner].uv[1] / 2;
    }
    hd_mark_draw_vram(coverage, &draw);
}

static sint32 hd_vram_overlaps(const uint64 *first, const uint64 *second)
{
    for (uint32 row = 0; row < HD_VRAM_BLOCK_ROWS; ++row)
        if (first[row] & second[row])
            return 1;
    return 0;
}

static void hd_replay_oldest_software(void)
{
    GpuRenderList *list = hd_software[hd_software_head].list;

    hd_software_head = (hd_software_head + 1) % hd_software_capacity;
    --hd_software_count;
    if (!gpu_render_list_replay(list))
        abort();
}

void hd_restore_software(void)
{
    if (!hd_software_count)
        return;
    while (hd_software_count)
        hd_replay_oldest_software();
    gpu_set_vram_barrier(NULL);
}

static sint32 hd_capture_retained_ui(sint32 first_row)
{
    PSX_RECT scanout, rect;
    sint32 width, height;

    if (!gpu_get_scanout_rect(&scanout) || scanout.w <= 0 || scanout.h <= 0)
        return 0;
    rect = scanout;
    if (first_row != FRAME_RETAIN_UI_FULL)
    {
        sint32 y = first_row - 1;
        sint32 bottom = render_viewport.y + render_viewport.h;

        if (y < render_viewport.y || y >= bottom)
            return 0;
        rect = (PSX_RECT){render_viewport.x, (sint16)y, render_viewport.w, (sint16)(bottom - y)};
    }
    vid_resize(&width, &height);
    const VID_RECT viewport = vid_best_fit(width, height);
    width = (rect.w * viewport.w + scanout.w - 1) / scanout.w;
    height = (rect.h * viewport.h + scanout.h - 1) / scanout.h;
    if (width <= 0 || height <= 0)
        return 0;
    if (!hd_retained_ui_target)
        hd_retained_ui_target = vid_target_create_masked();
    if (!hd_retained_ui_target || !hd_prepare_character_shadows(0, 1.0f) || !vid_begin(0.0f, 0.0f, 0.0f))
        return 0;
    if (!vid_target_select_offscreen_size(hd_retained_ui_target, width, height))
    {
        vid_cancel();
        return 0;
    }
    vid_viewport((VID_RECT){0, 0, width, height});
    if (!hd_ordering_submit(0, (VID_RECT){rect.x, rect.y, rect.w, rect.h}, 1.0f, 0))
    {
        vid_cancel();
        return 0;
    }
    if (!vid_end())
        return 0;
    hd_retained_ui_mesh_stale = 1;
    hd_retained_ui_rect = rect;
    return 1;
}

static void hd_replace_software_scene(uint32 rebuild_scene, uint32 draw_bank)
{
    uint32 i = hd_software_count;

    while (i)
    {
        uint32 at = (hd_software_head + --i) % hd_software_capacity;
        HD_SOFTWARE_FRAME replaced = hd_software[at];

        if (replaced.rebuild_scene != rebuild_scene)
            return;
        if (replaced.draw_bank != draw_bank)
            continue;
        for (uint32 next = i + 1; next < hd_software_count; ++next)
        {
            uint32 index = (hd_software_head + next) % hd_software_capacity;

            hd_software[at] = hd_software[index];
            at = index;
        }
        hd_software[at] = replaced;
        --hd_software_count;
        return;
    }
}

static sint32 hd_reserve_software_frame(void)
{
    uint32 capacity;
    HD_SOFTWARE_FRAME *frames;

    if (hd_software_count < hd_software_capacity)
        return 1;
    capacity = hd_software_capacity ? hd_software_capacity * 2 : 8;
    if (capacity <= hd_software_capacity || capacity > SIZE_MAX / sizeof(*frames))
        return 0;
    frames = calloc(capacity, sizeof(*frames));
    if (!frames)
        return 0;
    for (uint32 i = 0; i < hd_software_count; ++i)
        frames[i] = hd_software[(hd_software_head + i) % hd_software_capacity];
    free(hd_software);
    hd_software = frames;
    hd_software_head = 0;
    hd_software_capacity = capacity;
    return 1;
}

static void hd_mark_transfer(uint64 *rows, const PSX_RECT *area)
{
    sint32 x, y, width, height;

    if (!area || area->w <= 0 || area->h <= 0)
        return;
    x = (uint16)area->x & (GPU_VRAM_WIDTH - 1);
    y = (uint16)area->y & (GPU_VRAM_HEIGHT - 1);
    width = area->w > GPU_VRAM_WIDTH ? GPU_VRAM_WIDTH : area->w;
    height = area->h > GPU_VRAM_HEIGHT ? GPU_VRAM_HEIGHT : area->h;
    hd_mark_texture(rows, x, y, width, height);
    hd_mark_texture(rows, x, 0, width, y + height - GPU_VRAM_HEIGHT);
}

static void hd_software_vram_barrier(const PSX_RECT *read, const PSX_RECT *write)
{
    uint64 sampled[HD_VRAM_BLOCK_ROWS] = {0};
    uint64 drawn[HD_VRAM_BLOCK_ROWS] = {0};

    if (!hd_software_count)
        return;
    if (!read && !write)
    {
        hd_restore_software();
        return;
    }
    hd_mark_transfer(sampled, read);
    hd_mark_transfer(drawn, write);
    for (uint32 i = 0; i < hd_software_count; ++i)
    {
        const HD_SOFTWARE_FRAME *frame = &hd_software[(hd_software_head + i) % hd_software_capacity];

        if (hd_vram_overlaps(frame->drawn, sampled) || hd_vram_overlaps(frame->drawn, drawn))
        {
            hd_restore_software();
            return;
        }
    }
    for (uint32 i = 0; i < hd_software_count; ++i)
    {
        const HD_SOFTWARE_FRAME *frame = &hd_software[(hd_software_head + i) % hd_software_capacity];

        for (uint32 row = 0; row < HD_VRAM_BLOCK_ROWS; ++row)
        {
            uint64 changed = frame->sampled[row] & drawn[row];

            for (uint32 column = 0; changed; ++column, changed >>= 1)
            {
                if ((changed & 1) && !gpu_render_list_preserve_texture(frame->list, column * HD_VRAM_BLOCK, row * HD_VRAM_BLOCK))
                {
                    hd_restore_software();
                    return;
                }
            }
        }
    }
}

static sint32 hd_reserve_ordered_draws(HD_ORDERING_SNAPSHOT *ordering, uint32 count)
{
    if (count > UINT32_MAX - ordering->count)
        return 0;
    uint32 required = ordering->count + count;

    if (required > ordering->capacity)
    {
        uint32 capacity = ordering->capacity > UINT32_MAX / 2 ? required : ordering->capacity * 2;
        HD_ORDERED_DRAW *data;

        if (capacity < 512)
            capacity = 512;
        if (capacity < required)
            capacity = required;
        if ((size_t)capacity > SIZE_MAX / sizeof(*data) || !(data = realloc(ordering->data, capacity * sizeof(*data))))
            return 0;
        ordering->data = data;
        ordering->capacity = capacity;
    }
    return 1;
}

static void hd_observe_stage_boundary(void *context, const uint32 *tag)
{
    HD_ORDERING_SNAPSHOT *ordering = context;
    const HD_STAGE_MESH *mesh = ordering->stage_mesh;
    GpuRasterState raster;

    const HD_UI_PRIMITIVE *glyph = hd_find_glyph(tag, 0);
    if (glyph)
    {
        if (ordering->failed || !hd_reserve_ordered_draws(ordering, 1))
        {
            ordering->failed = 1;
            return;
        }
        if (ordering->glyph_count == ordering->glyph_capacity)
        {
            uint32 capacity = ordering->glyph_capacity ? ordering->glyph_capacity * 2 : 64;
            HD_UI_PRIMITIVE *data;

            if (capacity < ordering->glyph_capacity || capacity > SIZE_MAX / sizeof(*data) || !(data = realloc(ordering->glyphs, capacity * sizeof(*data))))
            {
                ordering->failed = 1;
                return;
            }
            ordering->glyphs = data;
            ordering->glyph_capacity = capacity;
        }
        uint32 index = ordering->glyph_count++;
        HD_ORDERED_DRAW *draw = &ordering->data[ordering->count++];

        ordering->glyphs[index] = *glyph;
        gpu_export_raster(&raster);
        ordering->glyphs[index].page = glyph->page_explicit ? glyph->page : (uint16)raster.draw_mode;
        *draw = (HD_ORDERED_DRAW){
            .native_glyph = index + 1, .anchor = glyph->anchor, .native_offset = {raster.offset[0], raster.offset[1]},
                      .primitive = {.count = glyph->count, .page = ordering->glyphs[index].page, .clut = glyph->clut, .flags = GPU_DRAW_OBSERVE_ONLY | glyph->flags, .texture_window = raster.texture_window, .mask = (uint8)((raster.draw_flags >> 11) & 3)}
        };
        for (uint32 corner = 0; corner < 4; ++corner)
        {
            draw->primitive.vertex[corner].u = (sint32)glyph->uv[corner][0];
            draw->primitive.vertex[corner].v = (sint32)glyph->uv[corner][1];
        }
        for (uint32 edge = 0; edge < 4; ++edge)
            draw->primitive.clip[edge] = (sint32)raster.area[edge] + (edge >= 2);
        for (uint32 i = 0; i < hd_ui_range_count[hd_current_snapshot]; ++i)
        {
            const HD_UI_RANGE *range = &hd_ui_ranges[hd_current_snapshot][i];

            if ((uintptr_t)tag >= range->first && (uintptr_t)tag < range->end)
            {
                draw->anchor = range->anchor;
                break;
            }
        }
        hd_mark_draw_vram(ordering, &draw->primitive);
        ordering->mask_test |= (draw->primitive.mask & 2) != 0;
        return;
    }

    if (ordering->ball_model[1].valid && tag == ordering->ball_model[1].tag)
    {
        if (ordering->failed || !hd_reserve_ordered_draws(ordering, 1))
        {
            ordering->failed = 1;
            return;
        }
        gpu_export_raster(&raster);
        HD_ORDERED_DRAW *draw = &ordering->data[ordering->count++];

        *draw = (HD_ORDERED_DRAW){
            .native_ball = 1, .native_offset = {raster.offset[0], raster.offset[1]},
                 .primitive = {.count = 3, .flags = GPU_DRAW_OBSERVE_ONLY, .mask = (uint8)((raster.draw_flags >> 11) & 3)}
        };
        for (uint32 edge = 0; edge < 4; ++edge)
            draw->primitive.clip[edge] = (sint32)raster.area[edge] + (edge >= 2);
        ordering->mask_test |= (draw->primitive.mask & 2) != 0;
        return;
    }

    for (uint32 slot = 0; slot < HD_QUAD_SLOTS; ++slot)
    {
        const HD_EFFECT_FRAME *effect = &ordering->effects[1][slot];

        if (!effect->valid || tag != effect->tag)
            continue;
        if (ordering->failed || !hd_reserve_ordered_draws(ordering, 1))
        {
            ordering->failed = 1;
            return;
        }
        gpu_export_raster(&raster);
        HD_ORDERED_DRAW *draw = &ordering->data[ordering->count++];

        *draw = (HD_ORDERED_DRAW){
            .native_effect = slot + 1, .native_offset = {raster.offset[0], raster.offset[1]},
                   .primitive = {.count = 4, .flags = GPU_DRAW_OBSERVE_ONLY | (effect->textured ? GPU_DRAW_TEXTURE : 0) | ((effect->command & 2) ? GPU_DRAW_BLEND : 0), .page = effect->textured ? effect->page : (uint16)raster.draw_mode, .clut = effect->clut, .texture_window = raster.texture_window, .mask = (uint8)((raster.draw_flags >> 11) & 3)}
        };
        for (uint32 corner = 0; corner < 4; ++corner)
        {
            draw->primitive.vertex[corner].u = effect->uv[corner] & 255;
            draw->primitive.vertex[corner].v = effect->uv[corner] >> 8;
        }
        for (uint32 edge = 0; edge < 4; ++edge)
            draw->primitive.clip[edge] = (sint32)raster.area[edge] + (edge >= 2);
        hd_mark_draw_vram(ordering, &draw->primitive);
        ordering->mask_test |= (draw->primitive.mask & 2) != 0;
        return;
    }

    const HD_FORCE_FRAME *foreground = &ordering->force[1];
    if (foreground->asset && (tag == foreground->tags || tag == foreground->tags + 1))
    {
        const HD_FORCE_ASSET *asset = foreground->asset;
        uint32 kind = tag == foreground->tags ? 1 : asset->stage == 3 ? 3 : 2;

        if (ordering->failed || !hd_reserve_ordered_draws(ordering, 2))
        {
            ordering->failed = 1;
            return;
        }
        gpu_export_raster(&raster);
        do
        {
            HD_ORDERED_DRAW *draw = &ordering->data[ordering->count++];

            *draw = (HD_ORDERED_DRAW){
                .native_force = kind, .native_offset = {raster.offset[0], raster.offset[1]},
                     .primitive = {.count = 3, .flags = GPU_DRAW_OBSERVE_ONLY | (kind == 2 ? GPU_DRAW_TEXTURE : 0), .texture_window = raster.texture_window, .mask = (uint8)((raster.draw_flags >> 11) & 3)}
            };
            for (uint32 edge = 0; edge < 4; ++edge)
                draw->primitive.clip[edge] = (sint32)raster.area[edge] + (edge >= 2);
            ordering->mask_test |= (draw->primitive.mask & 2) != 0;
            if (kind == 2)
                for (uint32 i = 0; i < asset->columns * asset->rows; ++i)
                {
                    uint32 tile = asset->tiles[i];
                    sint32 u = asset->ball ? (sint32)((tile & 7) << 5) : (sint32)((tile & 3) << 6);
                    sint32 v = asset->ball ? (sint32)((tile << 2) & 0xe0) : (sint32)((tile << 4) & 0xc0);
                    sint32 edge = asset->ball ? 31 : 63;
                    GpuDrawPrimitive sampled = draw->primitive;

                    sampled.count = 4;
                    sampled.page = (uint16)((tile >> 8) & 31);
                    sampled.clut = asset->pals[i];
                    sampled.vertex[0].u = sampled.vertex[2].u = u;
                    sampled.vertex[1].u = sampled.vertex[3].u = u + edge;
                    sampled.vertex[0].v = sampled.vertex[1].v = v;
                    sampled.vertex[2].v = sampled.vertex[3].v = v + edge;
                    hd_mark_draw_vram(ordering, &sampled);
                }
            kind = kind == 3 ? 2 : 0;
        } while (kind);
        return;
    }

    for (uint32 group_index = 0; group_index < ordering->actor_group_count; ++group_index)
    {
        const HD_ACTOR_GROUP *group = &ordering->actor_groups[group_index];

        if (tag != group->tag)
            continue;
        if (ordering->failed || !hd_reserve_ordered_draws(ordering, group->count * 2))
        {
            ordering->failed = 1;
            return;
        }
        gpu_export_raster(&raster);
        for (uint32 i = group->count; i; --i)
        {
            const HD_ACTOR_FACE *face = &hd_actor_faces[hd_current_snapshot].data[group->first + i - 1];

            for (uint32 half = 0; half < (face->quad ? 2u : 1u); ++half)
            {
                HD_ORDERED_DRAW *draw = &ordering->data[ordering->count++];

                *draw = (HD_ORDERED_DRAW){
                    .primitive = {.count = 3, .flags = GPU_DRAW_TEXTURE | GPU_DRAW_OBSERVE_ONLY, .texture_window = raster.texture_window, .mask = (uint8)((raster.draw_flags >> 11) & 3)}
                };
                for (uint32 edge = 0; edge < 4; ++edge)
                    draw->primitive.clip[edge] = (sint32)raster.area[edge] + (edge >= 2);
                hd_actor_draw_source(draw, face, half, &raster);
                draw->whole_character = 1;
                hd_mark_draw_vram(ordering, &draw->primitive);
                ordering->mask_test |= (draw->primitive.mask & 2) != 0;
            }
        }
        return;
    }

    uintptr_t address = (uintptr_t)tag, first = (uintptr_t)ordering->floor_tags;
    if (ordering->floor_count && address >= first && address - first < ordering->floor_layer_count * sizeof(uint32) && !((address - first) & 3))
    {
        uint32 layer = (uint32)((address - first) / sizeof(uint32));

        HD_FLOOR_ASSET *asset = ordering->floor_asset;
        if (!asset || !hd_reserve_ordered_draws(ordering, 1))
        {
            ordering->failed = 1;
            return;
        }
        const HD_FLOOR_RANGE *range = &asset->ranges[ordering->floor_variant * asset->layer_count + layer];

        gpu_export_raster(&raster);
        if (range->count)
        {
            HD_ORDERED_DRAW *draw = &ordering->data[ordering->count++];

            *draw = (HD_ORDERED_DRAW){
                .native_floor = 1, .native_first = range->first, .native_count = range->count, .native_offset = {raster.offset[0], raster.offset[1]},
                           .primitive = {.count = 3, .flags = GPU_DRAW_TEXTURE | GPU_DRAW_OBSERVE_ONLY, .texture_window = raster.texture_window, .mask = (uint8)((raster.draw_flags >> 11) & 3)}
            };
            for (uint32 edge = 0; edge < 4; ++edge)
                draw->primitive.clip[edge] = (sint32)raster.area[edge] + (edge >= 2);
        }
        for (uint32 row = 0; row < HD_VRAM_BLOCK_ROWS; ++row)
            ordering->sampled[row] |= asset->sampled[row];
        ordering->mask_test |= (raster.draw_flags & (1u << 12)) != 0;
        return;
    }

    if (tag == ordering->stage_end)
    {
        ordering->stage_inside = 0;
        return;
    }
    if (tag != ordering->stage_marker || ordering->failed || !mesh)
        return;
    ordering->stage_inside = 1;
    if (!hd_reserve_ordered_draws(ordering, mesh->range_count))
    {
        ordering->failed = 1;
        return;
    }
    gpu_export_raster(&raster);
    for (uint32 i = 0; i < mesh->range_count; ++i)
    {
        const HD_STAGE_RANGE *range = &mesh->ranges[i];

        // these bits are authored scene gates, not camera visibility
        if (!(ordering->stage_cells & (UINT64_C(1) << range->cell)))
            continue;
        HD_ORDERED_DRAW *draw = &ordering->data[ordering->count++];

        *draw = (HD_ORDERED_DRAW){
            .native_stage = 1, .native_first = range->first, .native_count = range->count, .native_offset = {raster.offset[0], raster.offset[1]},
                       .primitive = {.count = 3, .flags = GPU_DRAW_OBSERVE_ONLY | (range->textured ? GPU_DRAW_TEXTURE : 0), .texture_window = raster.texture_window, .mask = (uint8)((raster.draw_flags >> 11) & 3)}
        };
    }
    for (uint32 row = 0; row < HD_VRAM_BLOCK_ROWS; ++row)
        ordering->sampled[row] |= mesh->sampled[row];
    ordering->mask_test |= (raster.draw_flags & (1u << 12)) != 0;
}

static void hd_observe_primitive(void *context, const GpuDrawPrimitive *primitive)
{
    HD_ORDERING_SNAPSHOT *ordering = context;

    if (!primitive)
    {
        ++ordering->native_commands;
        return;
    }
    if (ordering->failed)
        return;
    uintptr_t floor_packet = (uintptr_t)gpu_draw_observer_source(NULL);

    if (hd_find_glyph((const void *)floor_packet, 0))
    {
        hd_mark_draw_vram(ordering, primitive);
        ordering->mask_test |= (primitive->mask & 2) != 0;
        return;
    }

    if (ordering->ball_model[1].valid)
        for (uint32 span = 0; span < 2; ++span)
            if (floor_packet >= ordering->ball_model[1].packet_first[span] && floor_packet < ordering->ball_model[1].packet_end[span])
            {
                ordering->mask_test |= (primitive->mask & 2) != 0;
                return;
            }

    for (uint32 slot = 0; slot < HD_QUAD_SLOTS; ++slot)
        if (ordering->effects[1][slot].valid && floor_packet == (uintptr_t)ordering->effects[1][slot].packet)
        {
            hd_mark_draw_vram(ordering, primitive);
            ordering->mask_test |= (primitive->mask & 2) != 0;
            return;
        }

    if (ordering->force[1].asset)
        for (uint32 range = 0; range < 4; ++range)
        {
            uintptr_t first = (uintptr_t)ordering->force[1].packets.data[range];

            if (floor_packet >= first && floor_packet - first < ordering->force[1].packets.bytes[range])
            {
                hd_mark_draw_vram(ordering, primitive);
                ordering->mask_test |= (primitive->mask & 2) != 0;
                return;
            }
        }

    for (uint32 i = 0; i < ordering->actor_group_count; ++i)
        if (floor_packet >= ordering->actor_groups[i].packet_first && floor_packet < ordering->actor_groups[i].packet_end)
        {
            hd_mark_draw_vram(ordering, primitive);
            ordering->mask_test |= (primitive->mask & 2) != 0;
            return;
        }

    for (uint32 range = 0; ordering->floor_count && range < 2; ++range)
        if (floor_packet >= ordering->floor_packet_first[range] && floor_packet < ordering->floor_packet_end[range])
        {
            hd_mark_draw_vram(ordering, primitive);
            ordering->mask_test |= (primitive->mask & 2) != 0;
            return;
        }
    if (ordering->stage_inside)
    {
        hd_mark_draw_vram(ordering, primitive);
        ordering->mask_test |= (primitive->mask & 2) != 0;
        return;
    }
    if (!hd_reserve_ordered_draws(ordering, 1))
    {
        ordering->failed = 1;
        return;
    }
    HD_ORDERED_DRAW *draw = &ordering->data[ordering->count++];
    *draw = (HD_ORDERED_DRAW){.primitive = *primitive};
    uintptr_t packet = (uintptr_t)gpu_draw_observer_source(NULL);
    for (uint32 i = 0; i < hd_ui_range_count[hd_current_snapshot]; ++i)
    {
        const HD_UI_RANGE *range = &hd_ui_ranges[hd_current_snapshot][i];

        if (packet >= range->first && packet < range->end)
        {
            draw->anchor = range->anchor;
            break;
        }
    }
    hd_join_observed_draw(draw);
    if (draw->native_shadow)
        --ordering->count;
    hd_mark_draw_vram(ordering, primitive);
    ordering->mask_test |= (primitive->mask & 2) != 0;
    ordering->replacements += draw->interpolated != 0;
}

void hd_capture_ordering_begin(void)
{
    if (hd_capturing)
    {
        HD_ORDERING_SNAPSHOT *ordering = &hd_ordering[hd_current_snapshot];

        ordering->count = 0;
        ordering->glyph_count = 0;
        ordering->native_commands = 0;
        ordering->mask_test = 0;
        ordering->retained_ui = 0;
        ordering->match = 0;
        ordering->replacements = 0;
        hd_clear_force_frame(&ordering->force[0]);
        hd_clear_force_frame(&ordering->force[1]);
        ordering->force[1] = hd_force_frames[hd_current_snapshot];
        ordering->force[0] = hd_force_frames[hd_current_snapshot ^ hd_has_history];
        if (!ordering->force[0].asset || ordering->force[0].asset != ordering->force[1].asset || (ordering->force[1].asset && ordering->force[1].asset->ball && (ordering->force[0].origin_yaw != ordering->force[1].origin_yaw || ordering->force[0].column_shift != ordering->force[1].column_shift)))
            ordering->force[0] = ordering->force[1];
        if (ordering->force[0].asset)
            ++ordering->force[0].asset->references;
        if (ordering->force[1].asset)
            ++ordering->force[1].asset->references;
        ordering->ball_model[1] = hd_ball_model_frames[hd_current_snapshot];
        ordering->ball_model[0] = hd_ball_model_frames[hd_current_snapshot ^ hd_has_history];
        if (!ordering->ball_model[0].valid || ordering->ball_model[0].overlay != ordering->ball_model[1].overlay)
            ordering->ball_model[0] = ordering->ball_model[1];
        memcpy(ordering->effects[1], hd_effect_frames[hd_current_snapshot], sizeof(ordering->effects[1]));
        memcpy(ordering->effects[0], hd_effect_frames[hd_current_snapshot ^ hd_has_history], sizeof(ordering->effects[0]));
        for (uint32 slot = 0; slot < HD_QUAD_SLOTS; ++slot)
            if (!ordering->effects[0][slot].valid)
                ordering->effects[0][slot] = ordering->effects[1][slot];
        ordering->actor_group_count = hd_actor_group_count[hd_current_snapshot];
        memcpy(ordering->actor_groups, hd_actor_groups[hd_current_snapshot], ordering->actor_group_count * sizeof(HD_ACTOR_GROUP));
        hd_actor_clear_gpu(ordering);
        const HD_FLOOR_FRAME *floor = &hd_floor_frames[hd_current_snapshot];
        const HD_FLOOR_FRAME *old_floor = &hd_floor_frames[hd_current_snapshot ^ hd_has_history];

        ordering->floor_count = floor->native_count;
        ordering->floor_layer_count = floor->layer_count;
        ordering->floor_tags = floor->tags;
        memcpy(ordering->floor_packet_first, floor->packet_first, sizeof(floor->packet_first));
        memcpy(ordering->floor_packet_end, floor->packet_end, sizeof(floor->packet_end));
        ordering->floor_origin[0] = floor->origin_x;
        ordering->floor_origin[1] = floor->origin_z;
        ordering->floor_pose[1] = floor->camera;
        ordering->floor_pose[0] = old_floor->native_count && !old_floor->failed ? old_floor->camera : floor->camera;
        ordering->floor_lighting[1] = floor->lighting;
        ordering->floor_lighting[0] = old_floor->native_count && !old_floor->failed && old_floor->lighting.mode == floor->lighting.mode ? old_floor->lighting : floor->lighting;
        hd_release_floor_asset(ordering->floor_asset);
        ordering->floor_asset = floor->asset;
        if (ordering->floor_asset)
            ++ordering->floor_asset->references;
        ordering->floor_variant = floor->variant;
        ordering->floor_mesh = floor->asset ? floor->asset->vertices : NULL;
        ordering->floor_indices = floor->asset ? floor->asset->indices : NULL;
        ordering->stage_pose[0] = hd_snapshots[hd_current_snapshot ^ hd_has_history].stage_pose;
        ordering->stage_pose[1] = hd_snapshots[hd_current_snapshot].stage_pose;
        ordering->stage_marker = hd_snapshots[hd_current_snapshot].stage_marker;
        ordering->stage_end = hd_snapshots[hd_current_snapshot].stage_end;
        ordering->stage_cells = hd_snapshots[hd_current_snapshot].stage_cells;
        ordering->stage_backdrop = hd_snapshots[hd_current_snapshot].stage_backdrop;
        ordering->shadow_light = hd_shadow_light;
        ordering->shadow_color = hd_shadow_color;
        ordering->shadow_source = hd_shadow_source;
        ordering->shadow_valid = 0;
        memset(ordering->observing_pose, 0, sizeof(ordering->observing_pose));
        for (uint32 actor = 0; actor < HD_ACTORS && !ordering->observing_pose[1].focal; ++actor)
        {
            const HD_FRAME_SNAPSHOT *now = &hd_snapshots[hd_current_snapshot];
            const HD_FRAME_SNAPSHOT *old = &hd_snapshots[hd_current_snapshot ^ hd_has_history];

            if (!now->skeleton[actor].valid)
                continue;
            for (uint32 part = 0; part < HD_ACTOR_PARTS; ++part)
                if (now->actor[actor][part].camera.focal)
                {
                    ordering->observing_pose[1] = now->actor[actor][part].camera;
                    ordering->observing_pose[1].transform = now->skeleton[actor].camera;
                    ordering->observing_pose[0] = ordering->observing_pose[1];
                    if (old->skeleton[actor].valid)
                        ordering->observing_pose[0].transform = old->skeleton[actor].camera;
                    break;
                }
        }
        ordering->stage_inside = 0;
        hd_release_stage_mesh(ordering->stage_mesh);
        ordering->stage_mesh = hd_stage_mesh;
        if (ordering->stage_mesh)
            ++ordering->stage_mesh->references;
        memset(ordering->sampled, 0, sizeof(ordering->sampled));
        memset(ordering->software_sampled, 0, sizeof(ordering->software_sampled));
        memset(ordering->drawn, 0, sizeof(ordering->drawn));
        ordering->failed = !hd_index_packet_sources();
        gpu_set_draw_observer(hd_observe_primitive, ordering);
        gpu_set_linked_tag_observer(hd_observe_stage_boundary, ordering);
        gpu_observe_vram_fills(1);
    }
}

void hd_capture_ordering_end(void)
{
    if (hd_capturing)
    {
        HD_ORDERING_SNAPSHOT *ordering = &hd_ordering[hd_current_snapshot];

        gpu_set_draw_observer(NULL, NULL);
        gpu_set_linked_tag_observer(NULL, NULL);
        if (!ordering->failed)
            ordering->failed = !hd_actor_prepare_gpu(ordering);
        if (!ordering->failed)
            ordering->failed = !hd_prepare_effect_buffers(ordering);
        if (!ordering->failed)
            ordering->failed = !hd_prepare_glyph_buffers(ordering);
        if (!ordering->failed && ordering->count)
            ordering->failed = !hd_capture_vram(ordering);
    }
}

void hd_begin_ordering(uint32 *tail, uint32 bank)
{
    hd_clear_world_bank(bank);
    hd_world_banks[bank].tail = tail;
    hd_current_wide = &hd_wide_ordering[bank];
    hd_current_wide->tail = tail;
    hd_current_wide->count = 0;
    hd_current_wide->stage_count = 0;
    hd_current_wide->sorted = 0;
}

sint32 hd_mark_wide_polygon(const void *packet)
{
    HD_WIDE_ORDERING *ordering = hd_current_wide;

    if (ordering->count == ordering->capacity)
    {
        uint32 capacity = ordering->capacity ? ordering->capacity * 2 : 64;
        uintptr_t *packets;

        if (capacity <= ordering->capacity || capacity > SIZE_MAX / sizeof(*packets) || !(packets = realloc(ordering->packets, capacity * sizeof(*packets))))
            return 0;
        ordering->packets = packets;
        ordering->capacity = capacity;
    }
    ordering->packets[ordering->count++] = (uintptr_t)packet;
    return 1;
}

uint32 *hd_wide_stage_packet(void)
{
    uint32 *count = &hd_current_wide->stage_count;
    uint32 bank = (uint32)(hd_current_wide - hd_wide_ordering);

    if (*count == STAGE_POLYGON_PACKET_LIMIT || (!*count && !gpu_register_packet_range(hd_wide_stage, sizeof(hd_wide_stage))))
        return NULL;
    uint32 *packet = hd_wide_stage[bank][*count];
    if (!hd_mark_wide_polygon(packet))
        return NULL;
    ++*count;
    return packet;
}

static int hd_compare_packet_address(const void *first, const void *second)
{
    uintptr_t a = *(const uintptr_t *)first, b = *(const uintptr_t *)second;

    return (a > b) - (a < b);
}

static sint32 hd_only_observe_polygon(void *context, const void *packet)
{
    const HD_WIDE_ORDERING *ordering = context;
    uintptr_t address = (uintptr_t)packet;

    uint32 first = 0;
    uint32 end = ordering->count;

    while (first < end)
    {
        uint32 middle = first + (end - first) / 2;
        uintptr_t candidate = ordering->packets[middle];

        if (candidate == address)
            return 1;
        if (candidate < address)
            first = middle + 1;
        else
            end = middle;
    }
    return 0;
}

void hd_submit_ordering(uint32 *tail, sint32 capture, uint32 rebuild_scene, uint32 draw_bank, sint32 retained_ui_y)
{
    sint32 suspended = 0, world_bank = -1;

    for (uint32 bank = 0; bank < 2; ++bank)
        if (hd_world_banks[bank].tail == tail)
            world_bank = (sint32)bank;
    sint32 seed = retained_ui_y < 0 && !xport_is_headless();

    hd_capturing = capture || seed;
    hd_capture_ordering_begin();
    if (capture)
        hd_ordering[hd_current_snapshot].match = rebuild_scene == FRAME_REBUILD_MATCH;
    if (capture && retained_ui_y > 0)
    {
        hd_ordering[hd_current_snapshot].retained_ui = hd_retained_ui_ready;
    }
    else if (!retained_ui_y)
    {
        hd_retained_ui_ready = 0;
    }
    if ((capture || (world_bank >= 0 && hd_world_banks[world_bank].count)) && !xport_is_headless())
    {
        if (!hd_software_capture)
            hd_software_capture = gpu_render_list_create();
        suspended = gpu_render_list_suspend(hd_software_capture);
        if (suspended && world_bank >= 0 && !hd_defer_world_packets(hd_software_capture, (uint32)world_bank))
            abort();
    }
    for (uint32 i = 0; i < 2; ++i)
    {
        HD_WIDE_ORDERING *ordering = &hd_wide_ordering[i];

        if (ordering->tail != tail || !ordering->count)
            continue;
        if (!ordering->sorted)
        {
            qsortPSX(ordering->packets, ordering->count, sizeof(*ordering->packets), hd_compare_packet_address);
            ordering->sorted = 1;
        }
        gpu_set_draw_only_filter(hd_only_observe_polygon, ordering);
        break;
    }
    DrawOTag(tail);
    gpu_set_draw_only_filter(NULL, NULL);
    if (suspended && gpu_render_list_end(hd_software_capture))
    {
        const HD_ORDERING_SNAPSHOT *ordering = &hd_ordering[hd_current_snapshot];

        for (uint32 i = 0; i < hd_software_count; ++i)
        {
            const HD_SOFTWARE_FRAME *earlier = &hd_software[(hd_software_head + i) % hd_software_capacity];

            if (hd_vram_overlaps(earlier->drawn, ordering->sampled))
            {
                hd_restore_software();
                break;
            }
        }
        if (!capture)
        {
            hd_restore_software();
            if (!gpu_render_list_replay(hd_software_capture))
                abort();
        }
        else if (ordering->failed || ordering->native_commands || hd_vram_overlaps(ordering->sampled, ordering->drawn))
        {
            hd_restore_software();
            if (!gpu_render_list_replay(hd_software_capture))
                abort();
        }
        else if (ordering->count)
        {
            if (rebuild_scene)
                hd_replace_software_scene(rebuild_scene, draw_bank);
            if (hd_reserve_software_frame())
            {
                HD_SOFTWARE_FRAME *frame = &hd_software[(hd_software_head + hd_software_count) % hd_software_capacity];
                GpuRenderList *available = frame->list;

                frame->list = hd_software_capture;
                hd_software_capture = available;
                frame->rebuild_scene = rebuild_scene;
                frame->draw_bank = draw_bank;
                memcpy(frame->sampled, ordering->software_sampled, sizeof(frame->sampled));
                memcpy(frame->drawn, ordering->drawn, sizeof(frame->drawn));
                if (!hd_software_count)
                    gpu_set_vram_barrier(hd_software_vram_barrier);
                ++hd_software_count;
            }
            else
            {
                hd_restore_software();
                if (!gpu_render_list_replay(hd_software_capture))
                    abort();
            }
        }
    }
    hd_capture_ordering_end();
    if (seed)
        hd_retained_ui_ready = hd_capture_retained_ui(-retained_ui_y);
    hd_capturing = capture;
    hd_has_ordering = capture;
}

void hd_reseed_snapshots(void)
{
    hd_has_history = 0;
    hd_history_reseed = 1;
}

static sint32 hd_padding_for_size(sint32 width, sint32 height, sint32 logical_width)
{
    sint64 extra = (sint64)width * 3 - (sint64)height * 4;

    return extra > 0 && height > 0 && logical_width > 0 ? (sint32)(extra * logical_width / ((sint64)height * 8)) : 0;
}

sint32 hd_world_padding(void)
{
    return hd_capturing ? hd_horizontal_padding : 0;
}

static void hd_record_ui_range(uintptr_t first, uintptr_t end, sint32 anchor)
{
    uint32 *count = &hd_ui_range_count[hd_current_snapshot];

    if (hd_capturing && *count < sizeof(hd_ui_ranges[0]) / sizeof(hd_ui_ranges[0][0]))
        hd_ui_ranges[hd_current_snapshot][(*count)++] = (HD_UI_RANGE){first, end, anchor};
}

void hd_anchor_ui(uint32 first, uint32 end, uint32 side)
{
    const UI_PACKET_BANK *bank = work_memory.ui_packet_bank;

    if (first >= end || !bank || end > bank->size)
        return;
    uintptr_t base = (uintptr_t)bank->words;
    hd_record_ui_range(base + first, base + end, side ? 1 : -1);
}

void hd_span_drawable(const void *packet)
{
    uintptr_t first = (uintptr_t)packet;

    hd_record_ui_range(first, first + sizeof(uint32), HD_UI_SPAN_DRAWABLE);
}

void hd_reset_snapshots(void)
{
    for (uint32 frame = 0; frame < 2; ++frame)
        for (uint32 actor = 0; actor < HD_ACTORS; ++actor)
            for (uint32 part = 0; part < HD_ACTOR_PARTS; ++part)
                hd_actor_clear_snapshot(&hd_snapshots[frame].actor[actor][part]);
    hd_actor_clear_source(&hd_actor_source_state);
    for (uint32 i = 0; i < 91; ++i)
        hd_actor_release_light(&hd_actor_local_colors[i]);
    for (uint32 i = 0; i < 128; ++i)
        hd_actor_release_light(&hd_actor_shared_colors[i]);
    memset(hd_actor_local_colors, 0, sizeof(hd_actor_local_colors));
    memset(hd_actor_shared_colors, 0, sizeof(hd_actor_shared_colors));
    for (uint32 frame = 0; frame < 2; ++frame)
        for (uint32 actor = 0; actor < HD_ACTORS; ++actor)
            hd_clear_skeleton(&hd_snapshots[frame], actor);
    memset(hd_snapshots, 0, sizeof(hd_snapshots));
    memset(hd_effect_frames, 0, sizeof(hd_effect_frames));
    memset(hd_ball_model_frames, 0, sizeof(hd_ball_model_frames));
    hd_forget_stage();
    for (uint32 i = 0; i < 2; ++i)
    {
        hd_actor_clear_gpu(&hd_ordering[i]);
        hd_clear_force_frame(&hd_force_frames[i]);
        memset(hd_ordering[i].effects, 0, sizeof(hd_ordering[i].effects));
        hd_clear_force_frame(&hd_ordering[i].force[0]);
        hd_clear_force_frame(&hd_ordering[i].force[1]);
        hd_release_stage_mesh(hd_ordering[i].stage_mesh);
        hd_ordering[i].stage_mesh = NULL;
        hd_actor_clear_faces(&hd_actor_faces[i]);
        hd_actor_group_count[i] = 0;
        hd_ordering[i].count = 0;
        hd_ordering[i].floor_count = 0;
        hd_ordering[i].native_commands = 0;
        hd_ordering[i].mask_test = 0;
        hd_ordering[i].failed = 0;
    }
    hd_current_snapshot = 0;
    hd_capturing = 0;
    hd_has_history = 0;
    hd_has_ordering = 0;
    hd_history_reseed = 0;
    hd_ui_range_count[0] = hd_ui_range_count[1] = 0;
    hd_horizontal_padding = 0;
}

void hd_step_begin(sint32 capture)
{
    if (!capture)
    {
        if (hd_capturing)
            hd_reset_snapshots();
        return;
    }
    hd_has_history = hd_capturing && !hd_history_reseed;
    hd_history_reseed = 0;
    hd_capturing = 1;
    hd_current_snapshot ^= 1;
    hd_clear_force_frame(&hd_force_frames[hd_current_snapshot]);
    hd_ball_model_frames[hd_current_snapshot].valid = 0;
    memset(hd_effect_frames[hd_current_snapshot], 0, sizeof(hd_effect_frames[hd_current_snapshot]));
    hd_ui_range_count[hd_current_snapshot] = 0;
    sint32 width, height;
    vid_resize(&width, &height);
    hd_horizontal_padding = hd_padding_for_size(width, height, render_viewport.w);
    for (uint32 actor = 0; actor < HD_ACTORS; ++actor)
        for (uint32 part = 0; part < HD_ACTOR_PARTS; ++part)
            hd_actor_clear_snapshot(&hd_snapshots[hd_current_snapshot].actor[actor][part]);
    for (uint32 actor = 0; actor < HD_ACTORS; ++actor)
        hd_clear_skeleton(&hd_snapshots[hd_current_snapshot], actor);
    memset(&hd_snapshots[hd_current_snapshot], 0, sizeof(hd_snapshots[0]));
    hd_actor_clear_faces(&hd_actor_faces[hd_current_snapshot]);
    hd_actor_group_count[hd_current_snapshot] = 0;
    hd_ordering[hd_current_snapshot].count = 0;
    hd_ordering[hd_current_snapshot].native_commands = 0;
    hd_ordering[hd_current_snapshot].mask_test = 0;
    hd_ordering[hd_current_snapshot].failed = 0;
    hd_release_floor_asset(hd_floor_frames[hd_current_snapshot].asset);
    hd_floor_frames[hd_current_snapshot].asset = NULL;
    hd_floor_frames[hd_current_snapshot].native_count = 0;
    hd_floor_frames[hd_current_snapshot].failed = 0;
    hd_floor_frames[hd_current_snapshot].camera.focal = 0.0f;
}

void hd_forget_stage(void)
{
    while (hd_floor_assets)
    {
        HD_FLOOR_ASSET *asset = hd_floor_assets;

        hd_floor_assets = asset->next;
        hd_release_floor_asset(asset);
    }
    for (uint32 i = 0; i < 2; ++i)
    {
        hd_snapshots[i].stage_pose = (HD_VIEW_POSE){0};
        hd_snapshots[i].stage_marker = NULL;
        hd_snapshots[i].stage_end = NULL;
        hd_snapshots[i].stage_cells = 0;
        hd_release_floor_asset(hd_floor_frames[i].asset);
        hd_floor_frames[i].asset = NULL;
        hd_floor_frames[i].native_count = 0;
        hd_floor_frames[i].failed = 0;
        hd_floor_frames[i].camera.focal = 0.0f;
    }
}

void hd_begin_actor(uint32 actor)
{
    XASSERT(actor < HD_ACTORS);
    hd_clear_skeleton(&hd_snapshots[hd_current_snapshot], actor);
    if (!hd_capturing)
        return;
    HD_ACTOR_FACES *faces = &hd_actor_faces[hd_current_snapshot];

    for (uint32 group = 0; group < hd_actor_group_count[hd_current_snapshot]; ++group)
    {
        HD_ACTOR_GROUP *captured = &hd_actor_groups[hd_current_snapshot][group];

        if (captured->count && faces->data[captured->first].source.actor == actor)
            captured->count = 0;
    }
    for (uint32 face = 0; face < faces->count; ++face)
        if (faces->data[face].source.actor == actor)
            faces->data[face].packet = NULL;
    for (uint32 part = 0; part < HD_ACTOR_PARTS; ++part)
    {
        HD_ACTOR_PART_POSE *pose = &hd_snapshots[hd_current_snapshot].actor[actor][part];

        hd_actor_clear_snapshot(pose);
        memset(pose, 0, sizeof(*pose));
    }
}

void hd_forget_actor(uint32 actor)
{
    XASSERT(actor < HD_ACTORS);
    for (uint32 face = 0; face < 10; ++face)
        hd_restart_special_quad(actor * 10 + face);
    for (uint32 face = 0; face < 4; ++face)
        hd_restart_special_quad(HD_SPECIAL_RIBBONS + actor * 4 + face);
    for (uint32 bone = 0; bone < 18; ++bone)
    {
        hd_actor_release_program(hd_aux_programs[actor][bone]);
        hd_aux_programs[actor][bone] = NULL;
    }
    for (uint32 i = 0; i < 2; ++i)
    {
        hd_clear_skeleton(&hd_snapshots[i], actor);
        for (uint32 part = 0; part < HD_ACTOR_PARTS; ++part)
            hd_actor_clear_snapshot(&hd_snapshots[i].actor[actor][part]);
        memset(hd_snapshots[i].actor[actor], 0, sizeof(hd_snapshots[i].actor[actor]));
    }
    for (uint32 part = 0; part < HD_ACTOR_PARTS; ++part)
        for (uint32 model = 0; model < 2; ++model)
        {
            hd_actor_release_program(hd_actor_programs[actor][part][model]);
            hd_actor_programs[actor][part][model] = NULL;
            hd_actor_release_geometry(hd_actor_meshes[actor][part][model].geometry);
            free(hd_actor_meshes[actor][part][model].faces);
            hd_actor_free_lighting(&hd_actor_meshes[actor][part][model]);
            free(hd_actor_meshes[actor][part][model].light_operations);
            hd_actor_meshes[actor][part][model] = (HD_ACTOR_MESH){0};
        }
    HD_ACTOR_FACES *faces = &hd_actor_faces[hd_current_snapshot];
    for (uint32 i = 0; i < faces->count; ++i)
        if (faces->data[i].source.actor == actor)
        {
            faces->failed = 1;
            break;
        }
}

static void hd_capture_view(HD_VIEW_POSE *pose, const MATRIX *rotation, const MATRIX *translation)
{
    sint32 center_x, center_y;

    pose->native_actor = 0;
    pose->skeleton = NULL;

    for (uint32 i = 0; i < 3; ++i)
    {
        for (uint32 j = 0; j < 3; ++j)
            pose->transform.m[i][j] = (float)rotation->m[i][j] / ONE;
        pose->transform.t[i] = (float)translation->t[i];
    }
    if (rotation == &camera_state.matrix.data && translation == rotation)
        hd_camera_transform(&pose->transform, 0);
    else if (rotation == &camera_state.render_matrix[0].data && translation == rotation)
        hd_camera_transform(&pose->transform, 1);
    ReadGeomOffset(&center_x, &center_y);
    pose->center_x = (float)center_x;
    pose->center_y = (float)center_y;
    pose->focal = (float)ReadGeomScreen();
    // the gte projection quotient saturates below half the focal length
    pose->near_z = pose->focal * 0.5f;
}

static void hd_capture_native_view(HD_VIEW_POSE *pose, const MATRIXF *transform)
{
    sint32 x, y;

    memset(pose, 0, sizeof(*pose));
    pose->transform = *transform;
    ReadGeomOffset(&x, &y);
    pose->center_x = (float)x;
    pose->center_y = (float)y;
    pose->focal = (float)ReadGeomScreen();
    pose->near_z = pose->focal * 0.5f;
}

static void hd_matrix_input(MATRIXF *out, const MATRIX *input)
{
    for (uint32 row = 0; row < 3; ++row)
    {
        for (uint32 column = 0; column < 3; ++column)
            out->m[row][column] = (float)input->m[row][column] / ONE;
        out->t[row] = (float)input->t[row];
    }
}

void hd_camera_transform(MATRIXF *out, sint32 actor_view)
{
    const CAMERA_POSE *pose = &camera_state.transform;
    VECTORF angles = {RAD12 * ((float)(sint16)((uint16)pose->data.pitch << 4) / 16.0f), RAD12 * ((float)(sint16)((uint16)pose->data.yaw << 4) / 16.0f), -RAD12 * ((float)(sint16)((uint16)pose->data.roll << 4) / 16.0f)};
    VECTORF offset = {-(float)pose->data.pos.x, -(float)pose->data.pos.y, -(float)pose->data.pos.z}, translation;

    VECTORF position;

    if (camera_render_pose(&angles, &position))
        offset = (VECTORF){-position.vx, -position.vy, -position.vz};

    IdentityMatrixf(out);
    RotMatrixf(&angles, out);
    for (uint32 column = 0; column < 3; ++column)
        out->m[1][column] *= actor_view == 2 ? 20.0f / 12.0f : 7122.0f / ONE;
    ApplyMatrixf(out, &offset, &translation);
    TransMatrixf(out, &translation);
    if (actor_view == 2)
        memset(out->t, 0, sizeof(out->t));
    if (actor_view == 1 && camera_state.finish_transform_active)
        out->t[2] -= 2618.0f;
}

void hd_capture_actor_root(uint32 actor, const uint16 angles[3], const MATRIX *root)
{
    XASSERT(actor < HD_ACTORS);
    HD_NATIVE_SKELETON *skeleton = &hd_snapshots[hd_current_snapshot].skeleton[actor];
    VECTORF rotation = {RAD12 * ((float)(sint16)angles[0] / 16.0f), RAD12 * ((float)(sint16)angles[1] / 16.0f), RAD12 * ((float)(sint16)angles[2] / 16.0f)};
    VECTORF translation = {(float)root->t[0], (float)root->t[1], (float)root->t[2]};

    IdentityMatrixf(&skeleton->root);
    RotMatrixf(&rotation, &skeleton->root);
    TransMatrixf(&skeleton->root, &translation);
    hd_camera_transform(&skeleton->camera, 1);
    skeleton->valid = 1;
}

void hd_capture_actor_bone(uint32 actor, uint32 bone, sint32 parent, const MATRIX *local)
{
    XASSERT(actor < HD_ACTORS && bone < 22 && parent >= -1 && parent < (sint32)bone);
    HD_NATIVE_SKELETON *skeleton = &hd_snapshots[hd_current_snapshot].skeleton[actor];

    if (!skeleton->precise)
        hd_matrix_input(&skeleton->local[bone], local);
    for (uint32 axis = 0; axis < 3; ++axis)
        skeleton->local[bone].t[axis] = (float)local->t[axis];
    const HD_NATIVE_SKELETON *previous = &hd_snapshots[hd_current_snapshot ^ 1].skeleton[actor];

    if ((round_state.pause.owner || round_state.simulation_hold) && previous->valid && (previous->bones & ((uint32)1 << bone)))
        skeleton->local[bone] = previous->local[bone];
    skeleton->parent[bone] = (sint8)parent;
    skeleton->bones |= (uint32)1 << bone;
}

void hd_capture_actor_pose(uint32 actor, const MATRIXF local[22])
{
    XASSERT(actor < HD_ACTORS);
    HD_NATIVE_SKELETON *skeleton = &hd_snapshots[hd_current_snapshot].skeleton[actor];

    memcpy(skeleton->local, local, sizeof(skeleton->local));
    skeleton->precise = 1;
}

void hd_capture_actor_rotation(uint32 actor, uint32 bone, const MATRIXF *rotation)
{
    XASSERT(actor < HD_ACTORS && bone < 22);
    memcpy(hd_snapshots[hd_current_snapshot].skeleton[actor].local[bone].m, rotation->m, sizeof(rotation->m));
}

static void hd_native_world(const HD_NATIVE_SKELETON *skeleton, MATRIXF world[22])
{
    for (uint32 bone = 0; bone < 22; ++bone)
        if (skeleton->bones & ((uint32)1 << bone))
        {
            sint32 parent = skeleton->parent[bone];

            XASSERT(parent < 0 || (skeleton->bones & ((uint32)1 << parent)));
            CompMatrixf(parent < 0 ? &skeleton->root : &world[parent], &skeleton->local[bone], &world[bone]);
        }
}

void hd_actor_world_transform(uint32 actor, uint32 bone, MATRIXF *out)
{
    HD_FRAME_SNAPSHOT *frame = &hd_snapshots[hd_current_snapshot];

    XASSERT(actor < HD_ACTORS && bone < 22 && frame->skeleton[actor].valid);
    if (frame->captured[actor])
        *out = frame->captured[actor]->world[bone];
    else
    {
        MATRIXF world[22];

        hd_native_world(&frame->skeleton[actor], world);
        *out = world[bone];
    }
}

void hd_capture_actor_part_pose(uint32 actor, uint32 part, uint32 bone)
{
    XASSERT(actor < HD_ACTORS && part < HD_ACTOR_PARTS && bone < 22);
    HD_NATIVE_SKELETON *skeleton = &hd_snapshots[hd_current_snapshot].skeleton[actor];

    if (!skeleton->valid || !(skeleton->bones & ((uint32)1 << bone)))
        abort();
    HD_FRAME_SNAPSHOT *frame = &hd_snapshots[hd_current_snapshot];
    HD_NATIVE_SKELETON_CAPTURE *capture = frame->captured[actor];

    if (!capture)
    {
        const HD_NATIVE_SKELETON *previous = &hd_snapshots[hd_current_snapshot ^ 1].skeleton[actor];
        uint32 step = replay_control.play_step;

        skeleton->replay_step = step;
        skeleton->replay_mode = replay_control.mode;
        if (replay_control.mode == 1 && previous->replay_mode == 1 && previous->replay_step + 1 == step && hd_has_history && previous->valid)
        {
            // retain distinct recorded endpoints across the duplicate half-step
            sint32 odd = (step & 1) && previous->replay_valid && previous->replay_step + 1 == step;

            skeleton->replay_root = odd ? previous->replay_root : previous->root;
            memcpy(skeleton->replay_local, odd ? previous->replay_local : previous->local, sizeof(skeleton->replay_local));
            skeleton->replay_valid = 1;
            skeleton->replay_bias = odd ? 0.5f : 0.0f;
        }
        capture = malloc(sizeof(*capture));
        if (!capture)
            abort();
        capture->source = *skeleton;
        capture->references = 1;
        hd_native_world(skeleton, capture->world);
        frame->captured[actor] = capture;
    }
    HD_VIEW_POSE *pose = &frame->actor[actor][part].camera;

    CompMatrixf(&capture->source.camera, &capture->world[bone], &pose->transform);
    frame->actor[actor][part].light_world = capture->world[bone];
    pose->skeleton = capture;
    pose->native_actor = 1;
    pose->actor = (uint8)actor;
    pose->bone = (uint8)bone;
}

void hd_restart_effect(uint32 slot)
{
    if (slot >= HD_EFFECT_SLOTS)
        abort();
    hd_effect_frames[0][slot].valid = 0;
    hd_effect_frames[1][slot].valid = 0;
}

void hd_restart_particle(uint32 slot)
{
    if (slot >= HD_PARTICLE_SLOTS)
        abort();
    hd_effect_frames[0][HD_EFFECT_SLOTS + slot].valid = 0;
    hd_effect_frames[1][HD_EFFECT_SLOTS + slot].valid = 0;
}

void hd_capture_particle(uint32 slot, const PARTICLE *particle, const MATRIX *camera, const POLY_FT4 *packet, uint32 bank, uint32 flags)
{
    if (!hd_capturing)
        return;
    if (slot >= HD_PARTICLE_SLOTS || bank >= 2 || !gpu_register_packet_range(hd_effect_tags, sizeof(hd_effect_tags)))
        abort();
    slot += HD_EFFECT_SLOTS;
    HD_EFFECT_FRAME *effect = &hd_effect_frames[hd_current_snapshot][slot];

    if (effect->valid)
        abort();
    hd_capture_view(&effect->camera, camera, camera);
    effect->projection = effect->camera;
    effect->relative = (VECTORF){(float)particle->pos.x / 128.0f, (float)particle->pos.y / 128.0f, (float)particle->pos.z / 128.0f};
    effect->width = (float)(sint16)particle->width;
    effect->height = (float)(sint16)particle->height;
    effect->particle = (flags & 2) ? 2 : 1;
    effect->packet = packet;
    effect->tag = &hd_effect_tags[bank][slot];
    effect->command = packet->rgbc.code;
    effect->textured = 1;
    uint32 u = (uint32)((sint16)particle->u % 64) * 4;
    uint32 v = (uint32)((sint16)particle->v % 256);
    uint32 page = ((particle->blend_mode & 3) << 5) | ((particle->v & 0x100) >> 4) | ((particle->u & 0x3ff) >> 6);
    uint32 color = 128;

    if ((sint16)particle->blend_mode == 1)
    {
        sint32 age = (sint16)particle->age - (sint16)particle->duration + 10;

        if (age > 0)
            color = (uint8)(0u - 128u - (uint32)(age * 39321 / 4096));
    }
    effect->color = color | (color << 8) | (color << 16);
    effect->page = (uint16)page;
    effect->clut = (uint16)((particle->clut_y << 6) | ((particle->clut_x >> 4) & 63));
    for (uint32 corner = 0; corner < 4; ++corner)
    {
        uint32 side = (corner & 1) ^ ((sint16)particle->flip_u != 0);
        uint8 tex_u = (uint8)(u + (side ? (uint8)particle->width - 1 : 0));
        uint8 tex_v = (uint8)(v + ((corner & 2) ? (uint8)particle->height - 1 : 0));

        effect->uv[corner] = tex_u | ((uint16)tex_v << 8);
        effect->geometry[corner] = (SVECTOR){(corner & 1) ? 1 : -1, (corner & 2) ? 1 : -1, 0, 0};
    }
    const MATRIXF *view = &effect->camera.transform;
    float depth = view->m[2][0] * effect->relative.vx + view->m[2][1] * effect->relative.vy + view->m[2][2] * effect->relative.vz + view->t[2];
    sint32 quarter = (sint32)(depth < 0.0f ? 0.0f : depth > 65535.0f ? 65535.0f : depth) / 4;
    uint32 bucket = (flags & 2) ? 1 : ((uint32)((quarter - 110) >> 3) & 1023);

    effect->valid = 1;
    hd_effect_tags[bank][slot] = 0;
    AddPrim(graphics_game_ordering_entry(work_memory.ordering_table, bucket), &hd_effect_tags[bank][slot]);
}

void hd_restart_special_quad(uint32 slot)
{
    if (slot >= HD_SPECIAL_RIBBONS + HD_SPECIAL_FLOORS + HD_SPECIAL_PICKUPS)
        abort();
    slot += HD_EFFECT_SLOTS + HD_PARTICLE_SLOTS + 4 + 24 + 4;
    hd_effect_frames[0][slot].valid = hd_effect_frames[1][slot].valid = 0;
}

const uint32 *hd_special_quad_marker(uint32 slot, uint32 bank, uint32 original_link)
{
    if (!hd_capturing)
        return NULL;
    if (slot >= HD_SPECIAL_RIBBONS + HD_SPECIAL_FLOORS + HD_SPECIAL_PICKUPS || bank >= 2)
        abort();
    slot += HD_EFFECT_SLOTS + HD_PARTICLE_SLOTS + 4 + 24 + 4;
    HD_EFFECT_FRAME *effect = &hd_effect_frames[hd_current_snapshot][slot];

    if (!effect->valid)
        abort();
    hd_effect_tags[bank][slot] = original_link & 0xffffff;
    effect->tag = &hd_effect_tags[bank][slot];
    return effect->tag;
}

void hd_capture_special_quad(uint32 slot, const HD_SPECIAL_QUAD *source, uint32 *ordering, uint32 bank)
{
    hd_ui_packet_write(source->packet, source->mode == 2 ? sizeof(POLY_FT4) : sizeof(POLY_GT4));
    if (!hd_capturing)
        return;
    if (slot >= HD_SPECIAL_RIBBONS + HD_SPECIAL_FLOORS + HD_SPECIAL_PICKUPS || bank >= 2 || !gpu_register_packet_range(hd_effect_tags, sizeof(hd_effect_tags)))
        abort();
    slot += HD_EFFECT_SLOTS + HD_PARTICLE_SLOTS + 4 + 24 + 4;
    HD_EFFECT_FRAME *effect = &hd_effect_frames[hd_current_snapshot][slot];

    // round finish may rewrite the same ribbon packet before its final traversal
    if (effect->valid && (ordering || source->mode != 1 || effect->packet != source->packet))
        abort();
    hd_capture_native_view(&effect->camera, &source->camera);
    hd_capture_native_view(&effect->projection, &source->model);
    effect->relative = (VECTORF){(float)source->relative.vx, (float)source->relative.vy, (float)source->relative.vz};
    effect->world = source->mode == 0;
    effect->overlay = source->overlay;
    effect->particle = source->mode == 1 ? 4 : source->mode == 2 ? 5 : 0;
    effect->gouraud = 1;
    effect->textured = 1;
    effect->command = source->command;
    effect->bias = source->bias;
    effect->page = source->page;
    effect->clut = source->clut;
    memcpy(effect->geometry, source->geometry, sizeof(effect->geometry));
    memcpy(effect->ribbon, source->ribbon, sizeof(effect->ribbon));
    memcpy(effect->uv, source->uv, sizeof(effect->uv));
    memcpy(effect->vertex_colors, source->colors, sizeof(effect->vertex_colors));
    effect->packet = source->packet;
    effect->tag = ordering ? &hd_effect_tags[bank][slot] : (const uint32 *)source->packet;
    effect->valid = 1;
    if (ordering)
    {
        hd_effect_tags[bank][slot] = 0;
        AddPrim(ordering, &hd_effect_tags[bank][slot]);
    }
}

void hd_capture_ball_flash(const MATRIX *camera, const VECTOR *position, const HD_BALL_FLASH_EDGE edges[4], const POLY_G3 *packets, uint32 bank, uint32 fixed_edges, uint32 *ordering)
{
    if (!hd_capturing)
        return;
    if (bank >= 2 || !gpu_register_packet_range(hd_effect_tags, sizeof(hd_effect_tags)))
        abort();
    for (uint32 index = 0; index < 4; ++index)
    {
        uint32 slot = HD_EFFECT_SLOTS + HD_PARTICLE_SLOTS + 4 + 24 + index;
        HD_EFFECT_FRAME *effect = &hd_effect_frames[hd_current_snapshot][slot];
        const POLY_G3 *packet = &packets[index];

        if (effect->valid)
            abort();
        hd_capture_view(&effect->camera, camera, camera);
        effect->projection = effect->camera;
        effect->relative = (VECTORF){(float)position->vx, (float)position->vy, (float)position->vz};
        effect->geometry[1] = (SVECTOR){edges[index].first_x, edges[index].y, 0, 0};
        effect->geometry[2] = effect->geometry[3] = (SVECTOR){edges[index].second_x, edges[index].y, 0, 0};
        for (uint32 corner = 0; corner < 4; ++corner)
            effect->vertex_colors[corner] = packet->p[corner < 3 ? corner : 2].rgbc.rgbc & 0xffffff;
        effect->packet = packet;
        effect->tag = &hd_effect_tags[bank][slot];
        effect->command = packet->p[0].rgbc.code;
        effect->overlay = effect->gouraud = effect->valid = effect->flash = 1;
        effect->fixed_edges = fixed_edges != 0;
        hd_effect_tags[bank][slot] = 0;
        AddPrim(ordering, &hd_effect_tags[bank][slot]);
    }
}

void hd_capture_ball_court(const GEOMETRY_VERTEX vertices[2][18], const MATRIX *camera, const MATRIXF *model, const POLY_G4 *quads, const LINE_G2 (*lines)[2], uint32 bank)
{
    if (!hd_capturing)
        return;
    if (bank >= 2 || !gpu_register_packet_range(hd_effect_tags, sizeof(hd_effect_tags)))
        abort();
    uint32 first = HD_EFFECT_SLOTS + HD_PARTICLE_SLOTS + 4;

    for (uint32 item = 0; item < 24; ++item)
    {
        uint32 slot = first + item, strip = item < 8 ? item : (item - 8) / 2;
        HD_EFFECT_FRAME *effect = &hd_effect_frames[hd_current_snapshot][slot];

        if (effect->valid)
            abort();
        hd_capture_view(&effect->camera, camera, camera);
        hd_capture_native_view(&effect->projection, model);
        effect->relative = (VECTORF){(float)model->t[0], (float)model->t[1], (float)model->t[2]};
        effect->world = effect->overlay = effect->gouraud = effect->valid = 1;
        effect->line = item >= 8;
        effect->tag = &hd_effect_tags[bank][slot];
        if (item < 8)
        {
            const POLY_G4 *packet = &quads[strip];

            effect->packet = packet;
            effect->command = packet->p[0].rgbc.code;
            for (uint32 corner = 0; corner < 4; ++corner)
            {
                effect->geometry[corner] = vertices[0][strip * 2 + corner].vector;
                effect->vertex_colors[corner] = packet->p[corner].rgbc.rgbc & 0xffffff;
            }
        }
        else
        {
            uint32 side = (item - 8) & 1;
            const LINE_G2 *packet = &lines[strip][side];

            effect->packet = packet;
            effect->command = packet->p[0].rgbc.code;
            for (uint32 corner = 0; corner < 4; ++corner)
            {
                uint32 endpoint = corner & 1;

                effect->geometry[corner] = vertices[1][strip * 2 + (side ? 0 : 1) + endpoint * 2].vector;
                effect->vertex_colors[corner] = packet->p[endpoint].rgbc.rgbc & 0xffffff;
            }
        }
        hd_effect_tags[bank][slot] = 0;
    }
    uint32 *ordering = graphics_game_ordering_entry(work_memory.ordering_table, 0xFD8 / 4);

    for (uint32 item = 8; item; --item)
        AddPrim(ordering, &hd_effect_tags[bank][first + item - 1]);
    for (uint32 item = 24; item > 8; --item)
        AddPrim(ordering, &hd_effect_tags[bank][first + item - 1]);
}

void hd_capture_ball_shadow(uint32 quad, const GEOMETRY_VERTEX *vertices, const MATRIX *camera, const MATRIXF *model, const POLY_F4 *material, uint32 bank)
{
    if (!hd_capturing)
        return;
    if (quad >= 4 || bank >= 2 || !gpu_register_packet_range(hd_effect_tags, sizeof(hd_effect_tags)))
        abort();
    uint32 slot = HD_EFFECT_SLOTS + HD_PARTICLE_SLOTS + quad;
    HD_EFFECT_FRAME *effect = &hd_effect_frames[hd_current_snapshot][slot];

    if (effect->valid)
        abort();
    hd_capture_view(&effect->camera, camera, camera);
    hd_capture_native_view(&effect->projection, model);
    effect->relative = (VECTORF){(float)model->t[0], (float)model->t[1], (float)model->t[2]};
    for (uint32 corner = 0; corner < 4; ++corner)
        effect->geometry[corner] = vertices[corner].vector;
    effect->packet = material;
    effect->tag = &hd_effect_tags[bank][slot];
    effect->command = material->rgbc.code;
    effect->color = material->rgbc.r | ((uint32)material->rgbc.g << 8) | ((uint32)material->rgbc.b << 16);
    effect->world = effect->overlay = effect->valid = 1;
    hd_effect_tags[bank][slot] = 0;
    AddPrim(graphics_game_ordering_entry(work_memory.ordering_table, 0xFBC / 4), &hd_effect_tags[bank][slot]);
}

static void hd_prepare_ball_model(const HD_BALL_MODEL_SOURCE *source)
{
    if (hd_ball_model_mesh)
        return;
    hd_ball_model_mesh = vid_mesh_create_16(176);
    hd_ball_model_indices = vid_index_create(240);
    hd_ball_model_points = vid_tex_create_fmt(42, 1, VID_RGBA16UI);
    if (!hd_ball_model_mesh || !hd_ball_model_indices || !hd_ball_model_points)
        abort();
    uint16 *points = (uint16 *)vid_tex_data(hd_ball_model_points);

    for (uint32 i = 0; i < 42; ++i)
    {
        const SVECTOR *point = &source->vertices[i].vector;

        points[i * 4] = (uint16)point->vx;
        points[i * 4 + 1] = (uint16)point->vy;
        points[i * 4 + 2] = (uint16)point->vz;
        points[i * 4 + 3] = 0;
    }
    VID_VERTEX16 *vertices = vid_mesh_data_16(hd_ball_model_mesh);
    uint32 *indices = vid_index_data(hd_ball_model_indices);
    uint32 vertex = 0, index = 0;
    static const uint32 corners[6] = {0, 1, 2, 1, 3, 2};

    for (uint32 pass = 0; pass < 2; ++pass)
    {
        const uint8(*faces)[4] = pass ? source->triangles : source->quads;
        uint32 count = pass ? 16 : 32, size = pass ? 3 : 4;

        for (uint32 face = 0; face < count; ++face)
        {
            for (uint32 corner = 0; corner < size; ++corner)
            {
                uint32 point = faces[face][corner];

                if (point >= 42 || faces[face][0] >= 42 || faces[face][1] >= 42 || faces[face][2] >= 42)
                    abort();
                const SVECTOR *position = &source->vertices[point].vector, *normal = &source->normals[point];

                vertices[vertex + corner] = (VID_VERTEX16){
                    .pos = {position->vx,   position->vy,   position->vz,   1                                    },
                      .n = {normal->vx,     normal->vy,     normal->vz,     0                                    },
                      .tex = {faces[face][0], faces[face][1], faces[face][2], (uint16)((face & 7) + (pass ? 0 : 8))}
                };
            }
            for (uint32 corner = 0; corner < (pass ? 3u : 6u); ++corner)
                indices[index++] = vertex + corners[corner];
            vertex += size;
        }
    }
    vid_mesh_commit(hd_ball_model_mesh);
    vid_mesh_static(hd_ball_model_mesh);
    vid_index_commit(hd_ball_model_indices, index);
    vid_index_static(hd_ball_model_indices);
    vid_tex_commit(hd_ball_model_points);
    vid_tex_static(hd_ball_model_points);
}

void hd_capture_ball_model(const HD_BALL_MODEL_SOURCE *source, uint32 *ordering, const void *triangles, const void *quads, uint32 bank)
{
    if (!hd_capturing)
        return;
    if (bank >= 2 || !gpu_register_packet_range(hd_ball_model_tags, sizeof(hd_ball_model_tags)))
        abort();
    HD_BALL_MODEL_FRAME *frame = &hd_ball_model_frames[hd_current_snapshot];

    if (frame->valid)
        abort();
    hd_prepare_ball_model(source);
    hd_capture_native_view(&frame->camera, &source->camera);
    hd_capture_native_view(&frame->model, &source->model);
    hd_capture_native_view(&frame->light_base, &source->light_base);
    frame->color = source->color;
    memcpy(frame->background, source->background, sizeof(frame->background));
    memcpy(frame->colors, source->colors, sizeof(frame->colors));
    frame->flat_color = source->flat_color;
    frame->lit = source->lit;
    frame->exponent = source->exponent;
    frame->overlay = source->overlay;
    frame->packet_first[0] = (uintptr_t)triangles;
    frame->packet_end[0] = frame->packet_first[0] + 16 * sizeof(POLY_G3);
    frame->packet_first[1] = (uintptr_t)quads;
    frame->packet_end[1] = frame->packet_first[1] + 32 * sizeof(POLY_G4);
    frame->tag = &hd_ball_model_tags[bank];
    frame->valid = 1;
    hd_ball_model_tags[bank] = 0;
    AddPrim(ordering, &hd_ball_model_tags[bank]);
}

void hd_capture_effect(uint32 slot, const SVECTOR *geometry, const MATRIXF *camera, const MATRIXF *projection, const VECTORF *relative, const POLY_FT4 *material, uint32 bank, uint32 flags)
{
    if (!hd_capturing)
        return;
    if (slot >= HD_EFFECT_SLOTS || bank >= 2 || !gpu_register_packet_range(hd_effect_tags, sizeof(hd_effect_tags)))
        abort();
    HD_EFFECT_FRAME *effect = &hd_effect_frames[hd_current_snapshot][slot];

    if (effect->valid)
        abort();
    hd_capture_native_view(&effect->camera, camera);
    hd_capture_native_view(&effect->projection, projection);
    memset(effect->camera.transform.t, 0, sizeof(effect->camera.transform.t));
    memset(effect->projection.transform.t, 0, sizeof(effect->projection.transform.t));
    effect->relative = (VECTORF){(float)relative->vx, (float)relative->vy, (float)relative->vz};
    memcpy(effect->geometry, geometry, sizeof(effect->geometry));
    effect->packet = material;
    effect->tag = &hd_effect_tags[bank][slot];
    effect->command = material->rgbc.code;
    effect->textured = 1;
    effect->color = material->rgbc.r | ((uint32)material->rgbc.g << 8) | ((uint32)material->rgbc.b << 16);
    effect->page = material->p[1].attr;
    effect->clut = material->p[0].attr;
    effect->bias = (flags & 0x20) ? 5 : 0;
    for (uint32 corner = 0; corner < 4; ++corner)
        effect->uv[corner] = material->p[corner].uv.uv;
    const MATRIXF *view = &effect->camera.transform, *local = &effect->projection.transform;
    float depth = view->m[2][0] * relative->vx + view->m[2][1] * relative->vy + view->m[2][2] * relative->vz + local->m[2][0] * geometry[1].vx + local->m[2][1] * geometry[1].vy + local->m[2][2] * geometry[1].vz;
    uint32 bucket = (uint32)(depth < 0.0f ? 0.0f : depth > 65535.0f ? 65535.0f : depth) >> 5;

    bucket &= 1023;
    if (bucket < effect->bias)
        return;
    effect->valid = 1;
    hd_effect_tags[bank][slot] = 0;
    AddPrim(graphics_game_ordering_entry(work_memory.ordering_table, bucket - effect->bias), &hd_effect_tags[bank][slot]);
}

void hd_capture_force_foreground(const MATRIX *camera, const VECTOR *position, uint32 bank, const HD_FORCE_FOREGROUND_PACKETS *packets)
{
    if (!hd_capturing)
        return;
    if (!hd_force_asset || bank >= 2 || !gpu_register_packet_range(hd_force_tags, sizeof(hd_force_tags)))
        abort();
    HD_FORCE_FRAME *frame = &hd_force_frames[hd_current_snapshot];

    if (frame->asset)
        abort();
    hd_clear_force_frame(frame);
    frame->asset = hd_force_asset;
    ++frame->asset->references;
    hd_capture_view(&frame->camera, camera, camera);
    frame->position = (VECTOR){.vx = position->vx, .vy = position->vy, .vz = position->vz};
    frame->packets = *packets;
    frame->tags = hd_force_tags[bank];
    if (frame->asset->stage == 3 || frame->asset->boss || frame->asset->ball)
    {
        hd_force_tags[bank][0] = 0;
        AddPrim(graphics_game_ordering_entry(work_memory.ordering_table, frame->asset->ball ? 0xFF8 / 4 : frame->asset->bucket + 1), &hd_force_tags[bank][0]);
    }
    if (!frame->asset->boss)
    {
        hd_force_tags[bank][1] = 0;
        AddPrim(graphics_game_ordering_entry(work_memory.ordering_table, frame->asset->bucket), &hd_force_tags[bank][1]);
    }
}

void hd_capture_ball_background(const MATRIX *camera, const VECTOR *position, sint32 yaw, sint32 origin_yaw, uint32 column_shift, uint32 bank, const HD_FORCE_FOREGROUND_PACKETS *packets)
{
    hd_capture_force_foreground(camera, position, bank, packets);
    if (!hd_capturing)
        return;
    HD_FORCE_FRAME *frame = &hd_force_frames[hd_current_snapshot];

    if (!frame->asset->ball)
        abort();
    frame->yaw = (float)yaw;
    frame->origin_yaw = (float)origin_yaw;
    frame->column_shift = column_shift;
}

void hd_capture_stage(const MATRIX *rotation, const MATRIX *translation)
{
    if (hd_capturing)
    {
        hd_capture_view(&hd_snapshots[hd_current_snapshot].stage_pose, rotation, translation);
        psx_gte_save_context(&hd_snapshots[hd_current_snapshot].stage_recovery.gte);
    }
}

sint32 hd_skip_software_world(void)
{
    return hd_capturing && xport_hd && !xport_is_headless();
}

void hd_capture_stage_recovery(sint32 x, sint32 z, sint32 yaw, uint32 spacing, uint32 field_of_view)
{
    if (!hd_skip_software_world() || !hd_stage_mesh)
        return;
    HD_FRAME_SNAPSHOT *frame = &hd_snapshots[hd_current_snapshot];
    HD_WORLD_RECOVERY *source = &frame->stage_recovery;
    uint16 page = 0, page_effect = 0;

    source->visibility[0] = x;
    source->visibility[1] = z;
    source->visibility[2] = yaw;
    source->visibility[3] = (sint32)spacing;
    source->visibility[4] = (sint32)field_of_view;
    source->valid = 1;
    source->asset = hd_stage_mesh;
    source->cells = frame->stage_cells;
    for (uint32 i = 0; i < hd_stage_mesh->range_count; ++i)
        if ((source->cells & (UINT64_C(1) << hd_stage_mesh->ranges[i].cell)) && hd_stage_mesh->ranges[i].page_effect)
        {
            page = hd_stage_mesh->ranges[i].page;
            page_effect = 1;
        }
    hd_retain_world_entry(frame_clock.draw_bank, frame->stage_marker, page, page_effect, source);
}

void hd_set_shadow_light(uint32 yaw, uint32 pitch, uint32 color)
{
    MATRIXF rotation;
    VECTORF angles = {0.0f, -RAD12 * (float)(sint16)yaw, -RAD12 * (float)(sint16)pitch};
    VECTORF direction, right, up, axis = {0.0f, 1.0f, 0.0f};

    IdentityMatrixf(&rotation);
    RotMatrixf(&angles, &rotation);
    direction = (VECTORF){rotation.m[0][0], rotation.m[1][0], rotation.m[2][0]};
    if (direction.vy < 0.0f)
    {
        direction.vx = -direction.vx;
        direction.vy = -direction.vy;
        direction.vz = -direction.vz;
    }
    XASSERT(direction.vy > 0.0f);
    if (fabsf(direction.vy) > 0.99f)
        axis = (VECTORF){0.0f, 0.0f, 1.0f};
    OuterProductf(&axis, &direction, &right);
    NormalizeVectorf(&right, &right);
    OuterProductf(&direction, &right, &up);
    IdentityMatrixf(&hd_shadow_light);
    for (uint32 column = 0; column < 3; ++column)
    {
        hd_shadow_light.m[0][column] = ((float *)&right)[column];
        hd_shadow_light.m[1][column] = ((float *)&up)[column];
        hd_shadow_light.m[2][column] = ((float *)&direction)[column];
    }
    hd_shadow_color = color;
    hd_shadow_source = 1;
    hd_shadow_span = hd_shadow_depth_span = 0.0f;
}

void hd_capture_stage_native(sint32 yaw, const VECTORF *relative)
{
    if (!hd_capturing)
        return;
    const CAMERA_POSE *pose = &camera_state.transform;
    VECTORF angles = {RAD12 * ((float)(sint16)((uint16)pose->data.pitch << 4) / 16.0f), RAD12 * ((float)(sint16)((uint16)pose->data.yaw << 4) / 16.0f), -RAD12 * ((float)(sint16)((uint16)pose->data.roll << 4) / 16.0f)};
    MATRIXF camera, rotation;
    VECTORF translation;
    HD_VIEW_POSE *view = &hd_snapshots[hd_current_snapshot].stage_pose;

    IdentityMatrixf(&camera);
    RotMatrixf(&angles, &camera);
    for (uint32 column = 0; column < 3; ++column)
        camera.m[1][column] *= 20.0f / 12.0f;
    IdentityMatrixf(&rotation);
    RotMatrixYf(-RAD12 * yaw, &rotation);
    MulMatrix0f(&camera, &rotation, &view->transform);
    ApplyMatrixf(&camera, relative, &translation);
    TransMatrixf(&view->transform, &translation);
}

void hd_capture_stage_group(const uint32 *marker, const uint32 *end, const uint32 *cells, uint32 backdrop)
{
    if (!hd_capturing)
        return;
    HD_FRAME_SNAPSHOT *frame = &hd_snapshots[hd_current_snapshot];

    XASSERT(backdrop <= 1);
    frame->stage_backdrop = backdrop;
    frame->stage_marker = marker;
    frame->stage_end = end;
    frame->stage_cells = 0;
    for (uint32 cell = 0; cell < STAGE_INSTANCE_CAPACITY; ++cell)
        if ((sint32)cells[cell] > 0)
            frame->stage_cells |= UINT64_C(1) << cell;
}

void hd_prepare_stage(const STAGE_INSTANCE *instances, uint32 count)
{
    uint32 faces = 0, vertices = 0;

    hd_release_stage_mesh(hd_stage_mesh);
    hd_stage_mesh = NULL;
    for (uint32 pass = 0; pass < 2; ++pass)
    {
        for (uint32 instance = 0; instance < count; ++instance)
        {
            const STAGE_INSTANCE *object = &instances[instance];
            const uint8 *source = object->polygons.data;
            uint32 available = object->polygons.size;

            for (uint32 i = 0; i < object->polygon_count; ++i)
            {
                STAGE_POLYGON polygon;
                uint32 bytes = stage_scene_decode_polygon(source, available, &polygon);

                if (!bytes)
                    break;
                if (!pass)
                {
                    if (faces == UINT32_MAX || vertices > UINT32_MAX - polygon.vertex_count)
                        abort();
                    ++faces;
                    vertices += polygon.vertex_count;
                }
                else
                {
                    VID_VERTEX16 *output = vid_mesh_data_16(hd_stage_mesh->vertices);

                    if (object->cell >= STAGE_INSTANCE_CAPACITY)
                        abort();
                    hd_stage_mesh->faces[faces] = (HD_STAGE_FACE){.vertex = vertices, .cell = object->cell, .polygon = polygon};
                    ++faces;
                    for (uint32 corner = 0; corner < polygon.vertex_count; ++corner)
                    {
                        if (polygon.vertex[corner] >= object->vertex_count)
                            abort();
                        const SVECTOR *point = &object->vertices[polygon.vertex[corner]].vector;
                        uint16 uv = polygon.uv[corner];

                        output[vertices + corner] = (VID_VERTEX16){
                            .pos = {point->vx, point->vy, point->vz, 1},
                            .uv = {(sint16)((uv & 255u) * 2 + 1), (sint16)((uv >> 8) * 2 + 1)},
                            .color = {(uint8)polygon.color, (uint8)(polygon.color >> 8), (uint8)(polygon.color >> 16), 255},
                            .tex = {polygon.tpage, polygon.clut, polygon.textured ? GPU_DRAW_TEXTURE : 0, 0},
                        };
                        if (polygon.textured)
                            hd_sample_vertex(&output[vertices + corner], polygon.tpage, polygon.uv[0]);
                    }
                    vertices += polygon.vertex_count;
                }
                source += bytes;
                available -= bytes;
            }
        }
        if (!pass)
        {
            if (!faces)
                return;
            hd_stage_mesh = calloc(1, sizeof(*hd_stage_mesh));
            if (!hd_stage_mesh)
                abort();
            hd_stage_mesh->references = 1;
            if ((size_t)faces > SIZE_MAX / sizeof(*hd_stage_mesh->faces))
                abort();
            hd_stage_mesh->faces = calloc(faces, sizeof(*hd_stage_mesh->faces));
            hd_stage_mesh->vertices = vid_mesh_create_16(vertices);
            if (!hd_stage_mesh->faces || !hd_stage_mesh->vertices)
                abort();
            hd_stage_mesh->face_count = faces;
            faces = vertices = 0;
        }
    }
    HD_STAGE_MESH *mesh = hd_stage_mesh;

    mesh->vertex_count = vertices;
    mesh->recovery_vertices = calloc((size_t)vertices + 3, sizeof(*mesh->recovery_vertices));
    if (!mesh->recovery_vertices)
        abort();
    const VID_VERTEX16 *source_vertices = vid_mesh_data_16(mesh->vertices);

    for (uint32 vertex = 0; vertex < vertices; ++vertex)
        memcpy(mesh->recovery_vertices[vertex].words, source_vertices[vertex].pos, sizeof(mesh->recovery_vertices[vertex]));

    if (mesh->face_count > UINT32_MAX / 12)
        abort();
    mesh->ranges = calloc(mesh->face_count, sizeof(*mesh->ranges));
    mesh->indices = vid_index_create(mesh->face_count * 12);
    if (!mesh->ranges || !mesh->indices)
        abort();
    uint32 *indices = vid_index_data(mesh->indices);
    static const uint8 triangle[6] = {0, 1, 2, 2, 1, 3};

    for (uint32 i = mesh->face_count; i; --i)
    {
        const HD_STAGE_FACE *face = &mesh->faces[i - 1];
        const STAGE_POLYGON *polygon = &face->polygon;
        HD_STAGE_RANGE *range = mesh->range_count ? &mesh->ranges[mesh->range_count - 1] : NULL;

        if (!range || range->cell != face->cell || range->textured != polygon->textured)
        {
            range = &mesh->ranges[mesh->range_count++];
            *range = (HD_STAGE_RANGE){.first = mesh->index_count, .cell = face->cell, .textured = polygon->textured};
        }
        // the original backdrop is two-sided; hardware removes the opposite winding
        for (uint32 half = 0; half < (polygon->vertex_count == 4 ? 2u : 1u); ++half)
            for (uint32 side = 0; side < 2; ++side)
                for (uint32 corner = 0; corner < 3; ++corner)
                {
                    uint32 selected = side && corner ? 3 - corner : corner;

                    indices[mesh->index_count++] = face->vertex + triangle[half * 3 + selected];
                    ++range->count;
                }
        if (polygon->textured)
        {
            range->page = polygon->tpage;
            range->page_effect = 1;
        }
    }
    HD_ORDERING_SNAPSHOT *coverage = calloc(1, sizeof(*coverage));

    if (!coverage)
        abort();
    for (uint32 face = 0; face < mesh->face_count; ++face)
        hd_mark_static_face_samples(coverage, source_vertices + mesh->faces[face].vertex, mesh->faces[face].polygon.vertex_count);
    memcpy(mesh->sampled, coverage->sampled, sizeof(mesh->sampled));
    free(coverage);
    vid_index_commit(mesh->indices, mesh->index_count);
    vid_index_static(mesh->indices);
    vid_mesh_commit(mesh->vertices);
    vid_mesh_static(mesh->vertices);
}

sint32 hd_capture_floor(const MATRIX *camera, uint32 origin_x, uint32 origin_z)
{
    HD_FLOOR_FRAME *floor = &hd_floor_frames[hd_current_snapshot];

    if (!hd_capturing)
        return 0;
    if (floor->camera.focal > 0.0f)
    {
        floor->failed = 1;
        return 0;
    }
    hd_capture_view(&floor->camera, camera, camera);
    psx_gte_save_context(&floor->gte);
    floor->origin_x = origin_x;
    floor->origin_z = origin_z;
    return 1;
}

typedef struct HD_FLOOR_SOURCE
{
    const STAGE_GRID_GEOMETRY *grid;
    const STAGE_FLOOR_TILE *tiles;
    const STAGE_UV_QUAD *uv;
    const uint8 *layers;
    uint32 rows, columns, layer_count, flip, pitch, threshold;
    uintptr_t packet_first[2], packet_end[2];
} HD_FLOOR_SOURCE;

static uint32 hd_build_floor_variant(const HD_FLOOR_SOURCE *scene, uint32 cell_x, uint32 cell_z, VID_VERTEX16 *vertices, uint8 *layers)
{
    uint32 face = 0, z = cell_z;

    for (uint32 row = 0; row < scene->rows; ++row)
    {
        uint32 x = cell_x;

        for (uint32 column = 0; column < scene->columns; ++column, ++face)
        {
            uint32 quad = scene->grid->quads[row * 10 + column];
            uint32 attributes = scene->tiles[z * 10 + x].attributes;
            const STAGE_UV_QUAD *uv = &scene->uv[attributes >> 30];
            uint32 flip = scene->flip ? (attributes >> 25) & 3 : 0, fields[4];
            uint32 layer = scene->layers[z * 10 + x];

            if (layer >= scene->layer_count)
                return 0;
            layers[face] = (uint8)layer;
            for (uint32 corner = 0; corner < 4; ++corner)
            {
                fields[corner] = (attributes & 0xffff) + uv->vertex[corner ^ flip].uv;
                if (!corner)
                    fields[corner] |= scene->tiles[z * 10 + x].pal;
                else if (corner == 1)
                    fields[corner] |= attributes & 0x39ff0000;
            }
            for (uint32 corner = 0; corner < 4; ++corner)
            {
                uint32 index = (quad >> (corner * 8)) & 255;

                if (index >= scene->grid->vertex_count)
                    return 0;
                const STAGE_GRID_VERTEX *point = &scene->grid->vertices[index];
                uint16 texel = (uint16)fields[corner];

                vertices[face * 4 + corner] = (VID_VERTEX16){
                    .pos = {point->x, 0, point->z, 1},
                    .uv = {(sint16)((texel & 255) * 2 + 1), (sint16)((texel >> 8) * 2 + 1)},
                    .tex = {(uint16)(fields[1] >> 16), (uint16)(fields[0] >> 16), GPU_DRAW_TEXTURE, 0},
                };
                VID_VERTEX16 *vertex = &vertices[face * 4 + corner];
                uint32 origin_u = attributes & 255, origin_v = (attributes >> 8) & 255;

                if (origin_u <= 192 && origin_v <= 192)
                {
                    vertex->rect[0] = (uint16)(origin_u | (origin_v << 8));
                    vertex->rect[1] = 63 | (63 << 8);
                    vertex->tex[3] = 7;
                }
                else
                {
                    hd_sample_vertex(vertex, (uint16)(fields[1] >> 16), (uint16)fields[0]);
                }
            }
            if (++x == scene->columns)
                x = 0;
        }
        z = z ? z - 1 : scene->rows - 1;
    }
    return face;
}

static HD_FLOOR_ASSET *hd_floor_asset(const HD_FLOOR_SOURCE *scene)
{
    for (HD_FLOOR_ASSET *asset = hd_floor_assets; asset; asset = asset->next)
        if (asset->grid == scene->grid && asset->tiles == scene->tiles && asset->uv == scene->uv && asset->layers == scene->layers && asset->rows == scene->rows && asset->columns == scene->columns && asset->layer_count == scene->layer_count && asset->flip == scene->flip)
            return asset;
    uint32 faces = scene->rows * scene->columns, variants = faces;
    HD_FLOOR_ASSET *asset = calloc(1, sizeof(*asset));

    if (!asset)
        return NULL;
    *asset = (HD_FLOOR_ASSET){.grid = scene->grid, .tiles = scene->tiles, .uv = scene->uv, .layers = scene->layers, .rows = scene->rows, .columns = scene->columns, .layer_count = scene->layer_count, .flip = scene->flip, .references = 1};
    asset->recovery_grid = *scene->grid;
    memcpy(asset->recovery_tiles, scene->tiles, sizeof(asset->recovery_tiles));
    memcpy(asset->recovery_uv, scene->uv, sizeof(asset->recovery_uv));
    memcpy(asset->recovery_layers, scene->layers, sizeof(asset->recovery_layers));
    asset->vertices = vid_mesh_create_16(variants * faces * 4);
    asset->indices = vid_index_create(variants * faces * 12);
    asset->ranges = calloc((size_t)variants * scene->layer_count, sizeof(*asset->ranges));
    if (!asset->vertices || !asset->indices || !asset->ranges)
        goto failed;
    VID_VERTEX16 *vertices = vid_mesh_data_16(asset->vertices);
    uint32 *indices = vid_index_data(asset->indices), used = 0;
    static const uint8 triangle[6] = {0, 1, 2, 2, 1, 3};

    for (uint32 variant = 0; variant < variants; ++variant)
    {
        uint8 layers[STAGE_GRID_QUAD_WORDS];
        uint32 base = variant * faces * 4;

        if (hd_build_floor_variant(scene, variant % scene->columns, variant / scene->columns, vertices + base, layers) != faces)
            goto failed;
        for (uint32 layer = 0; layer < scene->layer_count; ++layer)
        {
            HD_FLOOR_RANGE *range = &asset->ranges[variant * scene->layer_count + layer];

            range->first = used;
            for (uint32 i = faces; i; --i)
                if (layers[i - 1] == layer)
                {
                    range->page = vertices[base + (i - 1) * 4].tex[0];
                    for (uint32 side = 0; side < 2; ++side)
                        for (uint32 corner = 0; corner < 6; ++corner)
                        {
                            uint32 selected = side && corner % 3 ? corner / 3 * 3 + 3 - corner % 3 : corner;

                            indices[used++] = base + (i - 1) * 4 + triangle[selected];
                        }
                }
            range->count = used - range->first;
        }
    }
    HD_ORDERING_SNAPSHOT *coverage = calloc(1, sizeof(*coverage));

    if (!coverage)
        goto failed;
    for (uint32 face = 0; face < faces; ++face)
        hd_mark_static_face_samples(coverage, vertices + face * 4, 4);
    memcpy(asset->sampled, coverage->sampled, sizeof(asset->sampled));
    free(coverage);
    vid_mesh_commit(asset->vertices);
    vid_mesh_static(asset->vertices);
    vid_index_commit(asset->indices, used);
    vid_index_static(asset->indices);
    asset->next = hd_floor_assets;
    hd_floor_assets = asset;
    return asset;
failed:
    hd_release_floor_asset(asset);
    return NULL;
}

static void hd_capture_floor_source(const HD_FLOOR_SOURCE *scene, uint32 cell_x, uint32 cell_z, uint32 bank, const HD_FLOOR_LIGHTING *lighting, const uint8 *attenuation)
{
    HD_FLOOR_FRAME *floor = &hd_floor_frames[hd_current_snapshot];

    if (!hd_capturing || floor->failed || !scene->rows || !scene->columns)
        return;
    if (scene->rows > 10 || scene->columns > 10 || cell_x >= scene->columns || cell_z >= scene->rows || bank >= 2 || !scene->layer_count || scene->layer_count > STAGE_GRID_QUAD_WORDS || scene->grid->vertex_count > STAGE_GRID_OUTPUT_WORDS || lighting->mode < 0 || lighting->mode > 5 || (!lighting->mode && lighting->amplitude && lighting->scale <= 0) || !gpu_register_packet_range(hd_floor_tags, sizeof(hd_floor_tags)))
        goto failed;
    if (!hd_floor_curve)
    {
        hd_floor_curve = vid_tex_create_fmt(256, 4, VID_R8UI);
        if (!hd_floor_curve)
            goto failed;
        memset(vid_tex_data(hd_floor_curve), 0, 1024);
        vid_tex_commit(hd_floor_curve);
    }
    if (attenuation && !hd_floor_curve_ready)
    {
        memcpy(vid_tex_data(hd_floor_curve), attenuation, 1024);
        vid_tex_commit(hd_floor_curve);
        hd_floor_curve_ready = 1;
    }
    HD_FLOOR_ASSET *asset = hd_floor_asset(scene);

    if (!asset)
        goto failed;
    hd_release_floor_asset(floor->asset);
    floor->asset = asset;
    ++asset->references;
    floor->variant = cell_z * scene->columns + cell_x;
    floor->deferred = hd_skip_software_world();
    if (attenuation && !asset->recovery_curve_valid)
    {
        memcpy(asset->recovery_curve, attenuation, sizeof(asset->recovery_curve));
        asset->recovery_curve_valid = 1;
    }
    floor->native_count = scene->rows * scene->columns;
    floor->layer_count = scene->layer_count;
    floor->lighting = *lighting;
    floor->tags = hd_floor_tags[bank];
    memcpy(floor->packet_first, scene->packet_first, sizeof(floor->packet_first));
    memcpy(floor->packet_end, scene->packet_end, sizeof(floor->packet_end));
    for (uint32 layer = 0; layer < scene->layer_count; ++layer)
        if (asset->ranges[floor->variant * scene->layer_count + layer].count)
        {
            hd_floor_tags[bank][layer] = 0;
            AddPrim(graphics_game_ordering_entry(work_memory.ordering_table, 1021 - layer), &hd_floor_tags[bank][layer]);
            if (floor->deferred)
            {
                HD_WORLD_RECOVERY source = {
                    .asset = asset, .gte = floor->gte, .lighting = *lighting, .origin = {(sint32)floor->origin_x,  (sint32)floor->origin_z},
                               .visibility = {(sint32)scene->threshold, (sint32)scene->pitch   },
                               .kind = scene->flip ? 1u : 2u, .layer = layer, .variant = floor->variant, .valid = 1
                };
                const HD_FLOOR_RANGE *range = &asset->ranges[floor->variant * asset->layer_count + layer];

                hd_retain_world_entry(bank, &hd_floor_tags[bank][layer], range->page, 1, &source);
            }
        }
    return;
failed:
    floor->native_count = 0;
    floor->failed = 1;
}

static uint32 *hd_recovery_packets;
static size_t hd_recovery_packet_capacity;

static uint32 *hd_world_packet_storage(size_t words)
{
    if (words > hd_recovery_packet_capacity)
    {
        if (words > SIZE_MAX / sizeof(uint32))
            return NULL;
        uint32 *packets = realloc(hd_recovery_packets, words * sizeof(uint32));

        if (!packets)
            return NULL;
        hd_recovery_packets = packets;
        hd_recovery_packet_capacity = words;
    }
    return hd_recovery_packets;
}

static void hd_recovery_project(const GEOMETRY_VERTEX *vertices, uint32 count, uint32 *screen, uint16 *depth)
{
    for (uint32 first = 0; first < count; first += 3)
    {
        uint32 group = count - first < 3 ? count - first : 3;

        for (uint32 vertex = 0; vertex < 3; ++vertex)
        {
            const GEOMETRY_VERTEX *point = &vertices[first + (vertex < group ? vertex : group - 1)];

            xport_gte_write_data(vertex * 2, point->words[0]);
            xport_gte_write_data(vertex * 2 + 1, point->words[1]);
        }
        xport_gte_execute(0x4a280030);
        for (uint32 vertex = 0; vertex < group; ++vertex)
        {
            screen[first + vertex] = xport_gte_read_data(12 + vertex);
            depth[first + vertex] = (uint16)xport_gte_read_data(17 + vertex);
        }
    }
}

static uint8 hd_recovery_floor_shade(const HD_WORLD_RECOVERY *source, const HD_FLOOR_ASSET *asset, sint32 x, sint32 z, uint16 depth)
{
    const HD_FLOOR_LIGHTING *light = &source->lighting;
    uint32 value = (uint32)light->fallback;

    if (!light->mode)
    {
        if (!light->amplitude)
            return 128;
        uint32 distance = (uint32)depth - (uint32)light->distance;

        if ((sint32)distance < 0)
            distance = 0;
        sint32 index = (sint32)(distance * (uint32)light->scale) >> 16;

        if (index >= 1024)
            index = 1023;
        XASSERT(index >= 0 && asset->recovery_curve_valid);
        value = (uint32)(((sint32)((uint32)asset->recovery_curve[index] * (uint32)light->amplitude) >> 7) + 128);
        return (uint8)((sint32)value < 0 ? 0 : value > 254 ? 254 : value);
    }
    if (light->mode == 5)
        return (uint8)value;
    uint32 world_x = (uint32)source->origin[0] + (uint32)x, world_z = (uint32)source->origin[1] + (uint32)z;

    value = 0;
    for (uint32 emitter = 0; emitter < (light->mode == 1 ? 2u : 1u); ++emitter)
    {
        sint32 target_x = light->emitter[emitter][0], target_z = light->emitter[emitter][1];

        if (light->mode == 2)
        {
            target_x = (sint32)((uint32)light->emitter[0][0] + (uint32)light->emitter[1][0]) / 2;
            target_z = (sint32)((uint32)light->emitter[0][1] + (uint32)light->emitter[1][1]) / 2;
        }
        else if (light->mode == 3 || light->mode == 4)
        {
            target_x = light->emitter[2][0];
            target_z = light->emitter[2][1];
        }
        uint32 dx = (uint32)target_x - world_x, dz = (uint32)target_z - world_z;
        uint32 denominator = dx * dx + dz * dz;

        if (!denominator)
            denominator = 1;
        value += (uint32)((sint64)light->scale / (sint32)denominator);
    }
    if (light->mode == 2)
        return (uint8)((sint32)value > light->limit ? light->limit : (sint32)value);
    return (uint8)((sint32)value >= 255 ? 254 : value);
}

typedef struct HD_INTRO_RECOVERY_PACKETS
{
    POLY_FT4 base[STAGE_GRID_QUAD_WORDS], split[STAGE_INTRO_SPLIT_PACKETS];
    POLY_FT4 emitted[STAGE_GRID_QUAD_WORDS + STAGE_INTRO_SPLIT_PACKETS];
    uint32 layers[STAGE_GRID_QUAD_WORDS + STAGE_INTRO_SPLIT_PACKETS], count;
} HD_INTRO_RECOVERY_PACKETS;

static void hd_recovery_intro_emit(void *context, uint32 layer, const POLY_FT4 *packet)
{
    HD_INTRO_RECOVERY_PACKETS *owner = context;

    XASSERT(owner->count < STAGE_GRID_QUAD_WORDS + STAGE_INTRO_SPLIT_PACKETS);
    owner->layers[owner->count] = layer;
    owner->emitted[owner->count++] = *packet;
}

static sint32 hd_prepare_world_packets(const void *data, size_t bytes, const uint32 **packets, size_t *words)
{
    if (bytes != sizeof(HD_WORLD_RECOVERY))
        return 0;
    const HD_WORLD_RECOVERY *source = data;
    PsxGteContext caller;
    sint32 result = 0;

    psx_gte_save_context(&caller);
    psx_gte_restore_context(&source->gte);
    *words = 0;
    if (!source->kind)
    {
        const HD_STAGE_MESH *mesh = source->asset;
        uint32 *screen = malloc((size_t)mesh->vertex_count * sizeof(uint32));
        uint16 *depth = malloc((size_t)mesh->vertex_count * sizeof(uint16));
        uint32 selected[STAGE_POLYGON_PACKET_LIMIT], count = 0, cells[36];
        uint32 *output = hd_world_packet_storage(STAGE_POLYGON_PACKET_LIMIT * 10);

        if (!screen || !depth || !output)
        {
            free(screen);
            free(depth);
            goto done;
        }
        stage_scene_recovery_cells((uint32)source->visibility[4], source->visibility[2], source->visibility[0], source->visibility[1], (uint32)source->visibility[3], cells);
        hd_recovery_project(mesh->recovery_vertices, mesh->vertex_count, screen, depth);
        for (uint32 face_index = 0; face_index < mesh->face_count && count < STAGE_POLYGON_PACKET_LIMIT; ++face_index)
        {
            const HD_STAGE_FACE *face = &mesh->faces[face_index];
            const STAGE_POLYGON *polygon = &face->polygon;

            if ((sint32)cells[face->cell] <= 0 || !(source->cells & (UINT64_C(1) << face->cell)))
                continue;
            sint32 left = (sint16)screen[face->vertex], right = left;
            uint32 negative = 1;

            for (uint32 corner = 0; corner < polygon->vertex_count; ++corner)
            {
                uint32 point = screen[face->vertex + corner];
                sint32 x = (sint16)point;

                if ((sint32)point >= 0)
                    negative = 0;
                left = x < left ? x : left;
                right = x > right ? x : right;
            }
            if ((polygon->vertex_count == 4 && negative) || left >= 368 || right < 0)
                continue;
            selected[count++] = face_index;
        }
        while (count)
        {
            const HD_STAGE_FACE *face = &mesh->faces[selected[--count]];
            const STAGE_POLYGON *polygon = &face->polygon;
            uint32 *packet = output + *words;
            uint32 length = polygon->textured ? polygon->vertex_count == 4 ? 9 : 7 : 5;

            packet[0] = length << 24;
            packet[1] = (polygon->textured ? polygon->vertex_count == 4 ? 0x2c000000 : 0x24000000 : 0x28000000) | polygon->color;
            for (uint32 corner = 0; corner < polygon->vertex_count; ++corner)
            {
                packet[2 + corner * (polygon->textured ? 2 : 1)] = screen[face->vertex + corner];
                if (polygon->textured)
                    packet[3 + corner * 2] = polygon->uv[corner] | (corner == 0 ? (uint32)polygon->clut << 16 : corner == 1 ? (uint32)polygon->tpage << 16 : 0);
            }
            *words += length + 1;
        }
        free(screen);
        free(depth);
        *packets = output;
        result = 1;
    }
    else
    {
        const HD_FLOOR_ASSET *asset = source->asset;
        HD_FLOOR_SOURCE scene = {.grid = &asset->recovery_grid, .tiles = asset->recovery_tiles, .uv = asset->recovery_uv, .layers = asset->recovery_layers, .rows = asset->rows, .columns = asset->columns, .layer_count = asset->layer_count, .flip = asset->flip};
        VID_VERTEX16 vertices[STAGE_GRID_QUAD_WORDS * 4];
        GEOMETRY_VERTEX points[STAGE_GRID_OUTPUT_WORDS];
        uint32 screen[STAGE_GRID_OUTPUT_WORDS];
        uint16 depth[STAGE_GRID_OUTPUT_WORDS];
        uint8 layers[STAGE_GRID_QUAD_WORDS];
        uint32 *output = hd_world_packet_storage(STAGE_GRID_QUAD_WORDS * 13);
        uint32 count = hd_build_floor_variant(&scene, source->variant % asset->columns, source->variant / asset->columns, vertices, layers);

        if (!output || !count)
            goto done;
        for (uint32 point = 0; point < scene.grid->vertex_count; ++point)
        {
            const STAGE_GRID_VERTEX *vertex = &scene.grid->vertices[point];

            points[point] = (GEOMETRY_VERTEX){
                .vector = {vertex->x, 0, vertex->z, 0}
            };
        }
        hd_recovery_project(points, scene.grid->vertex_count, screen, depth);
        if (source->kind == 2)
        {
            HD_INTRO_RECOVERY_PACKETS *owner = calloc(1, sizeof(*owner));

            output = hd_world_packet_storage((STAGE_GRID_QUAD_WORDS + STAGE_INTRO_SPLIT_PACKETS) * 10);
            if (!owner || !output)
            {
                free(owner);
                goto done;
            }
            for (uint32 i = 0; i < STAGE_GRID_QUAD_WORDS + STAGE_INTRO_SPLIT_PACKETS; ++i)
            {
                POLY_FT4 *packet = i < STAGE_GRID_QUAD_WORDS ? &owner->base[i] : &owner->split[i - STAGE_GRID_QUAD_WORDS];

                SetPolyFT4(packet);
                setRGB0(packet, 103, 103, 103);
            }
            stage_intro_floor_packets(scene.grid, scene.tiles, scene.uv, scene.layers, source->variant % asset->columns, source->variant / asset->columns, screen, depth, (uint32)source->visibility[1], (uint32)source->visibility[0], owner->base, owner->split, hd_recovery_intro_emit, owner);
            for (uint32 i = owner->count; i;)
                if (owner->layers[--i] == source->layer)
                {
                    memcpy(output + *words, &owner->emitted[i], sizeof(POLY_FT4));
                    output[*words] = 9u << 24;
                    *words += 10;
                }
            free(owner);
            *packets = output;
            result = 1;
            goto done;
        }
        for (uint32 face = count; face;)
        {
            --face;
            if (layers[face] != source->layer)
                continue;
            uint32 quad = scene.grid->quads[(face / scene.columns) * 10 + face % scene.columns];
            uint32 index[4], visible_x = 0, visible_y = 0, valid = 1;

            for (uint32 corner = 0; corner < 4; ++corner)
            {
                index[corner] = (quad >> (corner * 8)) & 255;
                uint32 point = screen[index[corner]];

                valid &= depth[index[corner]] != 0;
                visible_x |= (uint16)point < 368;
                visible_y |= (sint16)(point >> 16) >= 0 && (sint16)(point >> 16) < 480;
            }
            if (!valid || !visible_x || !visible_y)
                continue;
            uint32 *packet = output + *words;

            packet[0] = 12u << 24;
            for (uint32 corner = 0; corner < 4; ++corner)
            {
                const VID_VERTEX16 *vertex = &vertices[face * 4 + corner];
                uint32 shade = hd_recovery_floor_shade(source, asset, vertex->pos[0], vertex->pos[2], depth[index[corner]]);

                packet[1 + corner * 3] = shade * 0x10101u | (corner ? 0 : 0x3c000000);
                packet[2 + corner * 3] = screen[index[corner]];
                packet[3 + corner * 3] = (uint16)(vertex->uv[0] / 2) | ((uint32)(uint16)(vertex->uv[1] / 2) << 8) | (corner == 0 ? (uint32)vertex->tex[1] << 16 : corner == 1 ? (uint32)vertex->tex[0] << 16 : 0);
            }
            *words += 13;
        }
        *packets = output;
        result = 1;
    }
done:
    psx_gte_restore_context(&caller);
    return result;
}

static void hd_release_world_source(const void *data, size_t bytes)
{
    if (bytes != sizeof(HD_WORLD_RECOVERY))
        abort();
    const HD_WORLD_RECOVERY *source = data;

    if (source->kind)
        hd_release_floor_asset(source->asset);
    else
        hd_release_stage_mesh(source->asset);
}

static void hd_retain_world_entry(uint32 bank, const uint32 *marker, uint16 page, uint16 page_effect, const HD_WORLD_RECOVERY *source)
{
    HD_WORLD_BANK *owner = &hd_world_banks[bank];

    XASSERT(bank < 2 && owner->count < STAGE_GRID_QUAD_WORDS + 1);
    for (uint32 i = 0; i < owner->count; ++i)
        if (owner->entries[i].marker == marker)
        {
            hd_release_world_source(&owner->entries[i].source, sizeof(*source));
            owner->entries[i] = owner->entries[--owner->count];
            break;
        }
    owner->entries[owner->count++] = (HD_WORLD_ENTRY){*source, marker, page, page_effect};
    if (source->kind)
        ++((HD_FLOOR_ASSET *)source->asset)->references;
    else
        ++((HD_STAGE_MESH *)source->asset)->references;
}

static void hd_clear_world_bank(uint32 bank)
{
    HD_WORLD_BANK *owner = &hd_world_banks[bank];

    for (uint32 i = 0; i < owner->count; ++i)
        hd_release_world_source(&owner->entries[i].source, sizeof(owner->entries[i].source));
    *owner = (HD_WORLD_BANK){0};
}

static sint32 hd_defer_world_packets(GpuRenderList *list, uint32 bank)
{
    HD_WORLD_BANK *owner = &hd_world_banks[bank];

    for (uint32 i = 0; i < owner->count; ++i)
    {
        const HD_WORLD_ENTRY *entry = &owner->entries[i];
        const HD_WORLD_RECOVERY *source = &entry->source;

        if (!gpu_render_list_defer_packets(list, entry->marker, entry->page, entry->page_effect, source, sizeof(*source), hd_prepare_world_packets, hd_release_world_source))
            return 0;
        if (source->kind)
            ++((HD_FLOOR_ASSET *)source->asset)->references;
        else
            ++((HD_STAGE_MESH *)source->asset)->references;
    }
    return 1;
}

void hd_capture_floor_scene(const STAGE_SCENE_STATE *scene, uint32 cell_x, uint32 cell_z, uint32 bank, const HD_FLOOR_LIGHTING *lighting, const uint8 *attenuation)
{
    XASSERT(bank < 2);
    HD_FLOOR_SOURCE source = {
        .grid = &scene->grid, .tiles = &scene->floor.tiles[0][0], .uv = scene->uv, .layers = &scene->cell_layer[0][0], .rows = scene->rows, .columns = scene->columns, .layer_count = scene->layer_count, .flip = 1, .packet_first = {(uintptr_t)scene->floor_packets.match[bank],                           0},
                                  .packet_end = {(uintptr_t)(scene->floor_packets.match[bank] + STAGE_GRID_QUAD_WORDS), 0}
    };

    hd_capture_floor_source(&source, cell_x, cell_z, bank, lighting, attenuation);
}

void hd_capture_intro_floor(const STAGE_SCENE_STATE *scene, const STAGE_FLOOR_TILE *tiles, uint32 cell_x, uint32 cell_z, uint32 bank, uint32 pitch, uint32 threshold)
{
    XASSERT(bank < 2);
    HD_FLOOR_SOURCE source = {
        .grid = &scene->grid, .tiles = tiles, .uv = scene->intro_grid.uv, .layers = &scene->intro_grid.cell_layer[0][0], .rows = 10, .columns = 10, .pitch = pitch, .threshold = threshold, .packet_first = {(uintptr_t)scene->floor_packets.intro[bank],                           (uintptr_t)scene->floor_packets.intro_split[bank]                              },
                                  .packet_end = {(uintptr_t)(scene->floor_packets.intro[bank] + STAGE_GRID_QUAD_WORDS), (uintptr_t)(scene->floor_packets.intro_split[bank] + STAGE_INTRO_SPLIT_PACKETS)}
    };
    const HD_FLOOR_LIGHTING lighting = {.mode = 5, .fallback = 103};

    for (uint32 i = 0; i < 100; ++i)
        if (source.layer_count <= source.layers[i])
            source.layer_count = (uint32)source.layers[i] + 1;
    hd_capture_floor_source(&source, cell_x, cell_z, bank, &lighting, NULL);
}

void hd_capture_actor_part(uint32 actor, uint32 part, const MATRIX *camera, struct ACTOR_MODEL_RECORD *const models[2])
{
    HD_ACTOR_PART_POSE *pose = &hd_snapshots[hd_current_snapshot].actor[actor][part];

    for (uint32 i = 0; i < 2; ++i)
        pose->models[i] = models[i];
    hd_capture_view(&pose->camera, camera, camera);
}

void hd_capture_actor_light_pose(uint32 actor, uint32 part, const MATRIX *light, const MATRIX *world)
{
    HD_ACTOR_PART_POSE *pose = &hd_snapshots[hd_current_snapshot].actor[actor][part];

    hd_matrix_input(&pose->light_base, light);
    hd_matrix_input(&pose->light_world, world);
    pose->light_pose_valid = 1;
}

void hd_capture_actor_light_native(uint32 actor, uint32 part, const MATRIXF *light)
{
    hd_snapshots[hd_current_snapshot].actor[actor][part].light_base = *light;
}

static sint32 hd_actor_word(ACTOR_RESOURCE_INPUT *input, uint32 *value)
{
    if (input->size < sizeof(*value))
        return 0;
    memcpy(value, input->data, sizeof(*value));
    input->data += sizeof(*value);
    input->size -= sizeof(*value);
    return 1;
}

static sint32 hd_actor_lane(ACTOR_RESOURCE_INPUT *input, uint32 width, uint32 *packed, uint32 *lane)
{
    if (!*packed && !hd_actor_word(input, packed))
        return 0;
    *lane = *packed & ((1u << width) - 1u);
    *packed >>= width;
    return 1;
}

static VECTORF hd_actor_half(VECTORF point)
{
    return (VECTORF){point.vx * 0.5f, point.vy * 0.5f, point.vz * 0.5f};
}

static VECTORF hd_project_point(const HD_VIEW_POSE *view, const VECTORF *source)
{
    VECTORF point;
    float scale;

    RotTransf(&view->transform, source, &point);
    scale = point.vz <= view->near_z ? 2.0f : view->focal / point.vz;
    return (VECTORF){view->center_x + point.vx * scale, view->center_y + point.vy * scale, point.vz < 0.0f ? 0.0f : point.vz};
}

static sint32 hd_actor_operation(HD_ACTOR_PROGRAM *program, uint32 kind, uint32 destination, uint32 source, uint32 half, uint32 vertex)
{
    if (program->count == program->capacity)
    {
        uint32 capacity = program->capacity ? program->capacity * 2 : 32;
        HD_ACTOR_VERTEX_OPERATION *operations;

        if (capacity <= program->capacity || (size_t)capacity > SIZE_MAX / sizeof(*operations) || !(operations = realloc(program->operations, capacity * sizeof(*operations))))
            return 0;
        program->operations = operations;
        program->capacity = capacity;
    }
    program->operations[program->count++] = (HD_ACTOR_VERTEX_OPERATION){(uint8)kind, (uint8)destination, (uint8)source, (uint8)half, vertex};
    return 1;
}

HD_ACTOR_PROGRAM *hd_actor_compile_vertices(ACTOR_RESOURCE_INPUT input)
{
    HD_ACTOR_PROGRAM *program = calloc(1, sizeof(*program));
    uint32 next = 0, offset, count;

    if (!program)
        return NULL;
    program->references = 1;
    program->input = input;
    if (!input.data || !hd_actor_word(&input, &offset))
        goto invalid;
    for (uint32 group = 0; group < 2; ++group)
    {
        uint32 packed = 0;

        if (!hd_actor_word(&input, &count) || count > 110 - next)
            goto invalid;
        for (uint32 i = 0; i < count; ++i)
        {
            uint32 lane, slot;

            if (!hd_actor_lane(&input, 8, &packed, &lane))
                goto invalid;
            slot = group ? lane >> 1 : (lane >> 1) - 1;
            if (slot >= (group ? 128u : 110u) || !hd_actor_operation(program, group ? HD_ACTOR_COPY_SHARED : HD_ACTOR_COPY_LOCAL, next++, slot, 0, 0))
                goto invalid;
        }
    }
    if (!hd_actor_word(&input, &count) || count > 110 - next || count > input.size / sizeof(SVECTOR))
        goto invalid;
    if (!count)
    {
        program->result = HD_ACTOR_EMPTY;
        return program;
    }
    program->vertices = malloc(count * sizeof(*program->vertices));
    if (!program->vertices)
        goto invalid;
    program->vertex_count = count;
    memcpy(program->vertices, input.data, count * sizeof(*program->vertices));
    for (uint32 i = 0; i < count; ++i)
    {
        const SVECTOR *point = &program->vertices[i];
        float radius = sqrtf((float)point->vx * point->vx + (float)point->vy * point->vy + (float)point->vz * point->vz);

        if (radius > program->radius)
            program->radius = radius;
    }
    input.data += count * sizeof(*program->vertices);
    input.size -= count * sizeof(*program->vertices);
    for (uint32 i = 0; i < count; ++i)
        if (!hd_actor_operation(program, HD_ACTOR_PROJECT, next++, 0, 0, i))
            goto invalid;
    next = (offset >> 1) - 1;
    for (uint32 stage = 0; stage < 6; ++stage)
    {
        uint32 packed = 0;

        if (!hd_actor_word(&input, &count) || (count && (next >= 110 || count > 110 - next)))
            goto invalid;
        for (uint32 i = 0; i < count; ++i, ++next)
        {
            uint32 lane, slot;

            if (!hd_actor_lane(&input, stage == 5 ? 2 : 9, &packed, &lane))
                goto invalid;
            if (stage == 5)
            {
                if (lane != 1 && !hd_actor_operation(program, HD_ACTOR_HALF, next, 0, 0, 0))
                    goto invalid;
                continue;
            }
            slot = (lane & 255) >> 1;
            if (stage == 2 || stage == 4)
                --slot;
            if (slot >= (stage == 2 || stage == 4 ? 110u : 128u))
                goto invalid;
            if (stage <= 2)
            {
                if (!hd_actor_operation(program, stage == 2 ? HD_ACTOR_ADD_LOCAL : HD_ACTOR_ADD_SHARED, next, slot, (lane & 0x100) != 0, 0))
                    goto invalid;
            }
            else if ((lane & 0x100) && !hd_actor_operation(program, HD_ACTOR_HALF, next, 0, 0, 0))
            {
                goto invalid;
            }
            if ((stage == 0 || stage >= 3) && !hd_actor_operation(program, stage == 4 ? HD_ACTOR_STORE_LOCAL : HD_ACTOR_STORE_SHARED, next, slot, 0, 0))
                goto invalid;
        }
    }
    program->result = HD_ACTOR_DRAWABLE;
    return program;
invalid:
    hd_actor_release_program(program);
    return NULL;
}

static HD_ACTOR_EXPRESSION *hd_actor_new_expression(uint32 capacity)
{
    HD_ACTOR_EXPRESSION *expression = hd_actor_free_expressions;

    if (expression)
        hd_actor_free_expressions = expression->next;
    else
        expression = calloc(1, sizeof(*expression));
    if (!expression)
        abort();
    if (capacity > expression->capacity)
    {
        HD_ACTOR_INFLUENCE *influences;

        if ((size_t)capacity > SIZE_MAX / sizeof(*influences) || !(influences = realloc(expression->influences, capacity * sizeof(*influences))))
            abort();
        expression->influences = influences;
        expression->capacity = capacity;
    }
    expression->references = 1;
    expression->count = 0;
    expression->projected = (VECTORF){0};
    expression->next = NULL;
    return expression;
}

static void hd_actor_influence(HD_ACTOR_EXPRESSION *expression, HD_ACTOR_INFLUENCE influence)
{
    for (uint32 i = 0; i < expression->count; ++i)
    {
        HD_ACTOR_INFLUENCE *previous = &expression->influences[i];

        if (previous->program == influence.program && previous->pose == influence.pose && previous->vertex == influence.vertex)
        {
            previous->weight += influence.weight;
            return;
        }
    }
    ++influence.program->references;
    ++influence.pose->references;
    expression->influences[expression->count++] = influence;
}

static HD_ACTOR_EXPRESSION *hd_actor_blend_source(const HD_ACTOR_EXPRESSION *left, const HD_ACTOR_EXPRESSION *right, sint32 half, sint32 reference)
{
    uint32 left_count = left ? left->count : 0, right_count = right ? right->count : 0;

    if (left_count > UINT32_MAX - right_count)
        abort();
    if (!left_count && !right_count)
        return NULL;
    HD_ACTOR_EXPRESSION *expression = hd_actor_new_expression(left_count + right_count);
    if (reference)
    {
        VECTORF a = left ? left->projected : (VECTORF){0};
        VECTORF b = right ? right->projected : (VECTORF){0};

        if (half)
            a = hd_actor_half(a);
        expression->projected = (VECTORF){a.vx + b.vx, a.vy + b.vy, a.vz + b.vz};
    }
    for (uint32 side = 0; side < 2; ++side)
    {
        const HD_ACTOR_EXPRESSION *source = side ? right : left;

        for (uint32 i = 0; source && i < source->count; ++i)
        {
            HD_ACTOR_INFLUENCE influence = source->influences[i];

            if (!side && half)
                influence.weight *= 0.5f;
            hd_actor_influence(expression, influence);
        }
    }
    return expression;
}

sint32 hd_actor_execute_vertices(HD_ACTOR_SOURCE_STATE *state, HD_ACTOR_PROGRAM *program, const HD_VIEW_POSE *view, HD_ACTOR_PROJECTION *projection)
{
    HD_ACTOR_SOURCE_POSE *pose = NULL;

    if (!program)
        return HD_ACTOR_INVALID;
    if (program->vertex_count)
    {
        pose = hd_actor_free_poses;
        if (pose)
            hd_actor_free_poses = pose->next;
        else
            pose = malloc(sizeof(*pose));
        if (!pose)
            abort();
        pose->view = *view;
        if (view->skeleton)
            ++view->skeleton->references;
        pose->references = 1;
        pose->radius = program->radius;
        pose->next = NULL;
    }
    for (uint32 i = 0; i < program->count; ++i)
    {
        const HD_ACTOR_VERTEX_OPERATION *operation = &program->operations[i];
        HD_ACTOR_EXPRESSION **destination = &state->local[operation->destination];
        HD_ACTOR_EXPRESSION *expression;

        switch (operation->kind)
        {
            case HD_ACTOR_COPY_LOCAL:
                hd_actor_set_expression(destination, state->local[operation->source]);
                break;
            case HD_ACTOR_COPY_SHARED:
                hd_actor_set_expression(destination, state->shared[operation->source]);
                break;
            case HD_ACTOR_PROJECT:
            {
                const SVECTOR *point = &program->vertices[operation->vertex];

                expression = hd_actor_new_expression(1);
                hd_actor_influence(expression, (HD_ACTOR_INFLUENCE){program, pose, operation->vertex, 1.0f});
                if (projection)
                    expression->projected = hd_project_point(view, &(VECTORF){point->vx, point->vy, point->vz});
                hd_actor_set_expression(destination, expression);
                hd_actor_release_expression(expression);
                break;
            }
            case HD_ACTOR_HALF:
            case HD_ACTOR_ADD_LOCAL:
            case HD_ACTOR_ADD_SHARED:
                expression = hd_actor_blend_source(*destination, operation->kind == HD_ACTOR_ADD_LOCAL ? state->local[operation->source] : operation->kind == HD_ACTOR_ADD_SHARED ? state->shared[operation->source] : NULL, operation->kind == HD_ACTOR_HALF || operation->half, projection != NULL);
                hd_actor_set_expression(destination, expression);
                hd_actor_release_expression(expression);
                break;
            case HD_ACTOR_STORE_LOCAL:
                hd_actor_set_expression(&state->local[operation->source], *destination);
                break;
            case HD_ACTOR_STORE_SHARED:
                hd_actor_set_expression(&state->shared[operation->source], *destination);
                break;
            default:
                abort();
        }
    }
    hd_actor_release_pose(pose);
    if (projection)
    {
        for (uint32 i = 0; i < 110; ++i)
            projection->local[i] = state->local[i] ? state->local[i]->projected : (VECTORF){0};
        for (uint32 i = 0; i < 128; ++i)
            projection->shared[i] = state->shared[i] ? state->shared[i]->projected : (VECTORF){0};
    }
    return program->result;
}

static VECTORF hd_actor_evaluate_expression(const HD_ACTOR_EXPRESSION *expression)
{
    VECTORF result = {0};

    for (uint32 i = 0; expression && i < expression->count; ++i)
    {
        const HD_ACTOR_INFLUENCE *influence = &expression->influences[i];
        const SVECTOR *point = &influence->program->vertices[influence->vertex];
        VECTORF projected = hd_project_point(&influence->pose->view, &(VECTORF){point->vx, point->vy, point->vz});

        result.vx += projected.vx * influence->weight;
        result.vy += projected.vy * influence->weight;
        result.vz += projected.vz * influence->weight;
    }
    return result;
}

void hd_actor_evaluate_source(const HD_ACTOR_SOURCE_STATE *state, HD_ACTOR_PROJECTION *projection)
{
    for (uint32 i = 0; i < 110; ++i)
        projection->local[i] = hd_actor_evaluate_expression(state->local[i]);
    for (uint32 i = 0; i < 128; ++i)
        projection->shared[i] = hd_actor_evaluate_expression(state->shared[i]);
}

sint32 hd_actor_project_vertices(HD_ACTOR_PROJECTION *projection, ACTOR_RESOURCE_INPUT input, const HD_VIEW_POSE *pose)
{
    const uint32 local_count = sizeof(projection->local) / sizeof(projection->local[0]);
    uint32 offset, count;
    uint32 next = 0;

    if (!input.data || !hd_actor_word(&input, &offset))
        return HD_ACTOR_INVALID;
    // copy vertices from the preceding model or the shared geometry cache
    for (uint32 group = 0; group < 2; ++group)
    {
        uint32 packed = 0;

        if (!hd_actor_word(&input, &count) || count > local_count - next)
            return HD_ACTOR_INVALID;
        for (uint32 i = 0; i < count; ++i)
        {
            uint32 lane;

            if (!hd_actor_lane(&input, 8, &packed, &lane))
                return HD_ACTOR_INVALID;
            if (group)
                projection->local[next++] = projection->shared[lane >> 1];
            else
            {
                uint32 source = (lane >> 1) - 1;

                if (source >= local_count)
                    return HD_ACTOR_INVALID;
                projection->local[next++] = projection->local[source];
            }
        }
    }
    if (!hd_actor_word(&input, &count) || count > local_count - next || count > input.size / sizeof(SVECTOR))
        return HD_ACTOR_INVALID;
    if (!count)
        return HD_ACTOR_EMPTY;
    for (uint32 i = 0; i < count; ++i)
    {
        SVECTOR vertex;
        memcpy(&vertex, input.data, sizeof(vertex));
        input.data += sizeof(vertex);
        input.size -= sizeof(vertex);
        projection->local[next++] = hd_project_point(pose, &(VECTORF){vertex.vx, vertex.vy, vertex.vz});
    }
    // apply the original projected vertex blends and cache writes
    next = (offset >> 1) - 1;
    for (uint32 stage = 0; stage < 6; ++stage)
    {
        uint32 packed = 0;

        if (!hd_actor_word(&input, &count) || (count && (next >= local_count || count > local_count - next)))
            return HD_ACTOR_INVALID;
        for (uint32 i = 0; i < count; ++i, ++next)
        {
            uint32 lane;
            uint32 slot;
            VECTORF *point = &projection->local[next];
            VECTORF result = *point;

            if (!hd_actor_lane(&input, stage == 5 ? 2 : 9, &packed, &lane))
                return HD_ACTOR_INVALID;
            if (stage == 5)
            {
                if (lane != 1)
                    *point = hd_actor_half(*point);
                continue;
            }
            if (lane & 0x100)
                result = hd_actor_half(result);
            slot = (lane & 255) >> 1;
            if (stage == 2 || stage == 4)
            {
                --slot;
                if (slot >= local_count)
                    return HD_ACTOR_INVALID;
            }
            if (stage <= 2)
            {
                VECTORF source = stage == 2 ? projection->local[slot] : projection->shared[slot];

                result = (VECTORF){result.vx + source.vx, result.vy + source.vy, result.vz + source.vz};
            }
            *point = result;
            if (stage == 0 || stage == 3)
                projection->shared[slot] = *point;
            else if (stage == 4)
                projection->local[slot] = *point;
        }
    }
    return HD_ACTOR_DRAWABLE;
}

static uint16 hd_actor_halfword(const uint8 *data)
{
    uint16 value;

    memcpy(&value, data, sizeof(value));
    return value;
}

void hd_prepare_actor_mesh(HD_ACTOR_SOURCE source, ACTOR_RESOURCE_INPUT polygons, ACTOR_RESOURCE_INPUT textures, uint32 first_uv, uint32 second_uv, uint32 uv_adjust)
{
    HD_ACTOR_MESH *mesh = &hd_actor_meshes[source.actor][source.part][source.model];
    uint32 counts[4], starts[4], offset = 0, total = 0;

    hd_actor_release_geometry(mesh->geometry);
    free(mesh->faces);
    hd_actor_free_lighting(mesh);
    free(mesh->light_operations);
    *mesh = (HD_ACTOR_MESH){.actor = source.actor};
    if (!polygons.data || !textures.data || textures.size < 4)
        return;
    for (uint32 shape = 0; shape < 4; ++shape)
    {
        uint32 words = shape == 3 ? 3 : 2;

        if (offset > polygons.size || polygons.size - offset < sizeof(uint32))
            return;
        memcpy(&counts[shape], polygons.data + offset, sizeof(uint32));
        offset += sizeof(uint32);
        starts[shape] = offset;
        if (counts[shape] > (polygons.size - offset) / (words * sizeof(uint32)) || counts[shape] > UINT32_MAX - total)
            return;
        offset += counts[shape] * words * sizeof(uint32);
        total += counts[shape];
    }
    if ((size_t)total > SIZE_MAX / sizeof(*mesh->faces))
        return;
    uint32 palettes = hd_actor_halfword(textures.data);

    if (palettes < 2 || palettes > textures.size - 2)
        return;
    uint32 coordinates = hd_actor_halfword(textures.data + palettes);

    if (coordinates < 2 || coordinates > textures.size - palettes)
        return;
    HD_ACTOR_MESH_FACE *faces = total ? calloc(total, sizeof(*faces)) : NULL;

    if (total && !faces)
        return;
    offset = palettes + coordinates;
    uint32 face = 0, vertices = 0;

    for (uint32 shape = 0; shape < 4; ++shape)
    {
        uint32 corners = shape & 1 ? 4 : 3;
        uint32 words = shape == 3 ? 3 : 2;

        if (offset >= textures.size || textures.data[offset++] != counts[shape] || counts[shape] > (textures.size - offset) / (corners + 1))
            goto invalid;
        for (uint32 i = 0; i < counts[shape]; ++i, ++face)
        {
            HD_ACTOR_MESH_FACE *output = &faces[face];
            uint32 record[3] = {0};

            memcpy(record, polygons.data + starts[shape] + i * words * sizeof(uint32), words * sizeof(uint32));
            output->shape = (uint8)shape;
            if (vertices > UINT32_MAX - corners)
                goto invalid;
            output->vertex = vertices;
            vertices += corners;
            output->indices[0] = (record[0] & 0x1fc) >> 2;
            output->indices[1] = ((record[0] >> 7) & 0x1fc) >> 2;
            output->indices[2] = ((record[0] >> 14) & 0x1fc) >> 2;
            output->indices[3] = shape & 1 ? (uint8)((record[0] >> 23) >> 2) : output->indices[2];
            output->flags = record[shape & 1 ? 1 : 0];
            uint32 color_offsets[4];

            if (shape == 0)
            {
                for (uint32 j = 0; j < 4; ++j)
                    color_offsets[j] = record[1];
            }
            else if (shape == 1)
            {
                for (uint32 j = 0; j < 4; ++j)
                    color_offsets[j] = record[1] & 0x1fc;
            }
            else
            {
                uint32 colors = record[shape == 3 ? 2 : 1];
                uint32 start = shape == 3;

                color_offsets[0] = record[1] & 0x1fc;
                color_offsets[start] = colors & 0x1fc;
                color_offsets[start + 1] = (colors >> 7) & 0x1fc;
                color_offsets[start + 2] = colors >> 16;
            }
            for (uint32 j = 0; j < corners; ++j)
            {
                if (output->indices[j] >= 110)
                    goto invalid;
                uint32 color = color_offsets[j];

                output->colors[j] = color >= 4 && color <= 91 * 4 && !(color & 3) ? (uint8)(color / 4 - 1) : 255;
            }
            uint32 palette = 2 + textures.data[offset++] * 2;

            if (palette > palettes || palettes - palette < 2)
                goto invalid;
            uint32 material = hd_actor_halfword(textures.data + palette);
            uint32 bases[4] = {((material & 255) << 16) + first_uv, ((material & 0xff00) << 8) + second_uv, uv_adjust, uv_adjust};

            for (uint32 j = 0; j < corners; ++j)
            {
                uint32 uv = 2 + textures.data[offset++] * 2;

                if (uv > coordinates || coordinates - uv < 2)
                    goto invalid;
                uint32 value = hd_actor_halfword(textures.data + palettes + uv) + bases[j];

                output->uv[j] = (uint16)value;
                if (!j)
                    output->clut = (uint16)(value >> 16);
                else if (j == 1)
                    output->page = (uint16)(value >> 16);
            }
        }
    }
    mesh->faces = faces;
    mesh->count = total;
    mesh->vertex_count = vertices;
    return;
invalid:
    free(faces);
}

static sint32 hd_actor_light_operation(HD_ACTOR_MESH *mesh, uint32 kind, uint32 destination, uint32 source, const SVECTOR *normal)
{
    if (mesh->light_count == mesh->light_capacity)
    {
        uint32 capacity = mesh->light_capacity ? mesh->light_capacity * 2 : 32;
        HD_ACTOR_LIGHT_OPERATION *operations;

        if (capacity <= mesh->light_capacity || (size_t)capacity > SIZE_MAX / sizeof(*operations) || !(operations = realloc(mesh->light_operations, capacity * sizeof(*operations))))
            return 0;
        mesh->light_operations = operations;
        mesh->light_capacity = capacity;
    }
    HD_ACTOR_LIGHT_OPERATION *operation = &mesh->light_operations[mesh->light_count++];

    *operation = (HD_ACTOR_LIGHT_OPERATION){.kind = (uint8)kind, .destination = (uint8)destination, .source = (uint8)source};
    if (normal)
    {
        if (hd_actor_light_serial == UINT32_MAX)
            return 0;
        operation->normal = *normal;
        operation->normal.pad = 0;
        operation->identity = ++hd_actor_light_serial;
    }
    return 1;
}

void hd_prepare_actor_lighting(HD_ACTOR_SOURCE source, ACTOR_RESOURCE_INPUT input, uint32 color)
{
    HD_ACTOR_MESH *mesh = &hd_actor_meshes[source.actor][source.part][source.model];
    uint32 offset, count, next = 0;

    mesh->light_ready = 0;
    mesh->light_count = 0;
    if (!input.data || !hd_actor_word(&input, &offset) || offset < 4 || offset & 3)
        return;
    for (uint32 group = 0; group < 2; ++group)
    {
        uint32 packed = 0;

        if (!hd_actor_word(&input, &count) || count > 91 - next)
            return;
        for (uint32 i = 0; i < count; ++i)
        {
            uint32 lane;

            if (!hd_actor_lane(&input, 8, &packed, &lane))
                return;
            uint32 slot = group ? lane >> 1 : (lane >> 1) - 1;

            if (slot >= (group ? 128u : 91u) || !hd_actor_light_operation(mesh, group ? HD_ACTOR_COPY_SHARED : HD_ACTOR_COPY_LOCAL, next++, slot, NULL))
                return;
        }
    }
    if (!hd_actor_word(&input, &count) || count > 91 - next || count > input.size / sizeof(SVECTOR))
        return;
    for (uint32 i = 0; i < count; ++i)
    {
        SVECTOR normal;

        memcpy(&normal, input.data, sizeof(normal));
        input.data += sizeof(normal);
        input.size -= sizeof(normal);
        if (!hd_actor_light_operation(mesh, HD_ACTOR_PROJECT, next++, 0, &normal))
            return;
    }
    next = offset / 4 - 1;
    for (uint32 group = 0; group < 2; ++group)
    {
        uint32 packed = 0;

        if (next > 91 || !hd_actor_word(&input, &count) || count > 91 - next)
            return;
        for (uint32 i = 0; i < count; ++i)
        {
            uint32 lane;

            if (!hd_actor_lane(&input, 8, &packed, &lane))
                return;
            uint32 slot = group ? (lane >> 1) - 1 : lane >> 1;

            if (slot >= (group ? 91u : 128u) || !hd_actor_light_operation(mesh, group ? HD_ACTOR_STORE_LOCAL : HD_ACTOR_STORE_SHARED, slot, next++, NULL))
                return;
        }
    }
    for (uint32 i = 0; i < mesh->count; ++i)
        for (uint32 j = 0; j < ((mesh->faces[i].shape & 1) ? 4u : 3u); ++j)
            if (mesh->faces[i].colors[j] >= 91)
                return;
    if ((size_t)mesh->count > SIZE_MAX / sizeof(*mesh->lighting))
        return;
    if (!mesh->lighting && mesh->count && !(mesh->lighting = calloc(mesh->count, sizeof(*mesh->lighting))))
        return;
    HD_ACTOR_LIGHT_SOURCE initial = {.base = color & 0xffffff, .valid = 1};

    for (uint32 i = 0; i < mesh->count; ++i)
        for (uint32 j = 0; j < 4; ++j)
        {
            hd_actor_set_light(&mesh->lighting[i].banks[0][j], &initial);
            hd_actor_set_light(&mesh->lighting[i].banks[1][j], &initial);
            hd_actor_set_light(&mesh->lighting[i].history[j], &initial);
        }
    mesh->light_ready = 1;
}

void hd_capture_actor_lighting(HD_ACTOR_SOURCE source, uint32 color)
{
    const HD_ACTOR_MESH *mesh = &hd_actor_meshes[source.actor][source.part][source.model];
    HD_ACTOR_LIGHT_SOURCE light = {.base = color & 0xffffff, .valid = 1};

    if (!mesh->light_ready)
    {
        hd_actor_faces[hd_current_snapshot].failed = 1;
        return;
    }
    MATRIX input;

    ReadLightMatrix(&input);
    hd_matrix_input(&light.light, &input);
    ReadColorMatrix(&input);
    hd_matrix_input(&light.color, &input);
    const HD_ACTOR_PART_POSE *pose = &hd_snapshots[hd_current_snapshot].actor[source.actor][source.part];

    if (pose->light_pose_valid)
    {
        light.light_base = pose->light_base;
        light.world = pose->light_world;
        light.skeleton = pose->camera.skeleton;
        light.bone = pose->camera.bone;
        MulMatrix0f(&light.light_base, &light.world, &light.light);
    }
    else
    {
        light.light_base = light.light;
        for (uint32 i = 0; i < 3; ++i)
            light.world.m[i][i] = 1.0f;
    }
    for (uint32 i = 0; i < mesh->light_count; ++i)
    {
        const HD_ACTOR_LIGHT_OPERATION *operation = &mesh->light_operations[i];
        HD_ACTOR_LIGHT_SOURCE *output = operation->kind == HD_ACTOR_STORE_SHARED ? &hd_actor_shared_colors[operation->destination] : &hd_actor_local_colors[operation->destination];
        const HD_ACTOR_LIGHT_SOURCE *input = operation->kind == HD_ACTOR_COPY_SHARED ? &hd_actor_shared_colors[operation->source] : &hd_actor_local_colors[operation->source];

        if (operation->kind == HD_ACTOR_PROJECT)
        {
            hd_actor_set_light(output, &light);
            output->normal = operation->normal;
            output->identity = operation->identity;
        }
        else
        {
            hd_actor_set_light(output, input);
            if (!output->valid)
            {
                hd_actor_faces[hd_current_snapshot].failed = 1;
                return;
            }
        }
    }
}

void hd_capture_actor_face_lighting(HD_ACTOR_SOURCE source, uint32 face, uint32 bank, uint32 update)
{
    HD_ACTOR_MESH *mesh = &hd_actor_meshes[source.actor][source.part][source.model];
    HD_ACTOR_FACES *faces = &hd_actor_faces[hd_current_snapshot];

    if (!mesh->light_ready || face >= mesh->count || bank >= 2)
    {
        faces->failed = 1;
        return;
    }
    HD_ACTOR_FACE_LIGHT *lighting = &mesh->lighting[face];

    for (uint32 j = 0; j < ((mesh->faces[face].shape & 1) ? 4u : 3u); ++j)
    {
        if (update)
        {
            const HD_ACTOR_LIGHT_SOURCE *input = &hd_actor_local_colors[mesh->faces[face].colors[j]];

            if (!input->valid)
            {
                faces->failed = 1;
                return;
            }
            hd_actor_set_light(&lighting->banks[bank][j], input);
        }
    }
    if (!hd_capturing || faces->failed || !faces->count)
        return;
    HD_ACTOR_FACE *output = &faces->data[faces->count - 1];

    for (uint32 j = 0; j < ((mesh->faces[face].shape & 1) ? 4u : 3u); ++j)
    {
        hd_actor_set_light(&output->lighting[1][j], &lighting->banks[bank][j]);
        hd_actor_set_light(&output->lighting[0][j], hd_has_history ? &lighting->history[j] : &output->lighting[1][j]);
        hd_actor_set_light(&lighting->history[j], &output->lighting[1][j]);
    }
    output->native_lighting = 1;
}

void hd_capture_actor_scene(HD_ACTOR_SOURCE source, uint32 bank, uint32 update, const WORK_ORDERING_TABLE *ordering, ACTOR_PACKET_CURSOR packets)
{
    const HD_ACTOR_MESH *mesh = &hd_actor_meshes[source.actor][source.part][source.model];
    HD_ACTOR_FACES *faces = &hd_actor_faces[hd_current_snapshot];
    uint32 first = faces->count;

    for (uint32 face = 0; face < mesh->count; ++face)
    {
        if (hd_capturing)
            hd_capture_actor_mesh_face(source, face, NULL);
        hd_capture_actor_face_lighting(source, face, bank, update);
        if (faces->failed)
            return;
    }
    uint64 bytes = 0;

    for (uint32 face = 0; face < mesh->count; ++face)
    {
        uint32 shape = mesh->faces[face].shape;

        bytes += shape == 0 ? 32 : shape == 3 ? 52 : 40;
    }
    if (packets.storage.data && packets.offset <= packets.storage.size && bytes <= packets.storage.size - packets.offset)
        hd_ui_packet_write(packets.storage.data + packets.offset, (size_t)bytes);
    if (!hd_capturing || !mesh->count)
        return;
    uint32 *count = &hd_actor_group_count[hd_current_snapshot];

    if (bank >= 2 || *count == HD_ACTOR_GROUPS || !packets.storage.data || packets.offset > packets.storage.size || bytes > packets.storage.size - packets.offset || !gpu_register_packet_range(hd_actor_tags, sizeof(hd_actor_tags)))
    {
        faces->failed = 1;
        return;
    }
    uint32 *tag = &hd_actor_tags[bank][*count];
    uintptr_t begin = (uintptr_t)(packets.storage.data + packets.offset);

    hd_actor_groups[hd_current_snapshot][(*count)++] = (HD_ACTOR_GROUP){tag, begin, begin + (size_t)bytes, first, faces->count - first};
    const HD_VIEW_POSE *camera = &hd_snapshots[hd_current_snapshot].actor[source.actor][source.part].camera;
    uint32 key = ((uint32)(sint32)camera->transform.t[2] >> 5) & 1023;

    *tag = 0;
    AddPrim(graphics_game_ordering_entry(ordering, key), tag);
}

static sint32 hd_actor_resident_geometry(HD_ACTOR_MESH *mesh)
{
    if (mesh->geometry)
        return 1;
    HD_ACTOR_GEOMETRY *geometry = calloc(1, sizeof(*geometry));

    if (!geometry)
        return 0;
    uint32 actor = mesh->actor;

    geometry->references = 1;
    geometry->actor = actor;
    geometry->block = hd_actor_allocate_block(&hd_actor_free_vertices[actor], &hd_actor_geometry_count[actor], mesh->vertex_count);
    if (!geometry->block)
    {
        free(geometry);
        return 0;
    }
    uint32 capacity = hd_actor_geometry_capacity[actor] ? hd_actor_geometry_capacity[actor] : 256;

    while (capacity < hd_actor_geometry_count[actor] && capacity < (1u << 24))
        capacity *= 2;
    if (capacity < hd_actor_geometry_count[actor])
        goto failed;
    if (!hd_actor_geometry[actor] || capacity > hd_actor_geometry_capacity[actor])
    {
        VID_GEOMETRY *replacement = vid_mesh_create_16(capacity);

        if (!replacement)
            goto failed;
        if (hd_actor_geometry[actor])
            memcpy(vid_mesh_data_16(replacement), vid_mesh_data_16(hd_actor_geometry[actor]), (size_t)hd_actor_geometry_capacity[actor] * sizeof(VID_VERTEX16));
        vid_mesh_commit(replacement);
        vid_mesh_free(hd_actor_geometry[actor]);
        hd_actor_geometry[actor] = replacement;
        hd_actor_geometry_capacity[actor] = capacity;
    }
    VID_VERTEX16 *vertices = vid_mesh_data_16(hd_actor_geometry[actor]) + geometry->block->first;

    for (uint32 i = 0; i < mesh->count; ++i)
    {
        const HD_ACTOR_MESH_FACE *face = &mesh->faces[i];

        for (uint32 corner = 0; corner < ((face->shape & 1) ? 4u : 3u); ++corner)
        {
            uint16 uv = face->uv[corner];

            vertices[face->vertex + corner] = (VID_VERTEX16){
                .pos = {(sint16)face->indices[corner], (sint16)face->colors[corner], 0, 0},
                .uv = {(sint16)((uv & 255) * 2 + 1), (sint16)((uv >> 8) * 2 + 1)},
                .tex = {face->page, face->clut, face->untextured ? 0 : GPU_DRAW_TEXTURE, 0},
                .extra = {(float)((sint32)face->flags >> 25), (float)(geometry->block->first + face->vertex), (float)(face->shape & 1), (face->flags & 0x1000000) ? 1.0f : 0.0f},
            };
            if (!face->untextured)
                hd_sample_vertex(&vertices[face->vertex + corner], face->page, face->uv[0]);
        }
    }
    vid_mesh_commit_range(hd_actor_geometry[actor], geometry->block->first, geometry->block->count);
    mesh->geometry = geometry;
    return 1;
failed:
    hd_actor_release_geometry(geometry);
    return 0;
}

void hd_capture_aux_vertices(uint32 actor, uint32 bone, uint32 first, uint32 count, ACTOR_RESOURCE_INPUT input, const MATRIX *pose, const void *owner)
{
    if (!hd_capturing)
        return;
    uint32 rounded = (count + 2) / 3 * 3;

    if (actor >= HD_ACTORS || bone >= 18 || first > 87 || rounded > 87 - first || (size_t)rounded * sizeof(SVECTOR) > input.size)
        abort();
    HD_ACTOR_PROGRAM **cached = &hd_aux_programs[actor][bone];

    if (*cached && ((*cached)->input.data != input.data || (*cached)->vertex_count != rounded))
    {
        hd_actor_release_program(*cached);
        *cached = NULL;
    }
    if (!*cached)
    {
        HD_ACTOR_PROGRAM *program = calloc(1, sizeof(*program));

        if (!program || !(program->vertices = malloc((size_t)rounded * sizeof(SVECTOR))))
            abort();
        program->input = input;
        program->vertex_count = rounded;
        program->references = 1;
        program->result = HD_ACTOR_DRAWABLE;
        memcpy(program->vertices, input.data, (size_t)rounded * sizeof(SVECTOR));
        *cached = program;
    }
    HD_ACTOR_SOURCE_POSE *captured = hd_actor_free_poses;

    if (captured)
        hd_actor_free_poses = captured->next;
    else
        captured = malloc(sizeof(*captured));
    if (!captured)
        abort();
    hd_capture_view(&captured->view, pose, pose);
    captured->references = 1;
    captured->radius = 0.0f;
    captured->next = NULL;
    HD_ACTOR_PART_POSE *part = &hd_snapshots[hd_current_snapshot].actor[actor][22];

    part->camera = captured->view;
    part->models[0] = (const struct ACTOR_MODEL_RECORD *)owner;
    part->drawable[0] = 1;
    for (uint32 vertex = 0; vertex < rounded; ++vertex)
    {
        HD_ACTOR_EXPRESSION *expression = hd_actor_new_expression(1);

        hd_actor_influence(expression, (HD_ACTOR_INFLUENCE){*cached, captured, vertex, 1.0f});
        hd_actor_set_expression(&part->source[0][first + vertex], expression);
        hd_actor_release_expression(expression);
    }
    hd_actor_release_pose(captured);
}

void hd_capture_aux_face(uint32 actor, uint32 index, uint32 quad, const void *packet, const uint8 indices[4], uint32 color)
{
    hd_ui_packet_write(packet, quad ? sizeof(POLY_F4) : sizeof(POLY_F3));
    if (!hd_capturing)
        return;
    HD_ACTOR_SOURCE source = {(uint8)actor, 22, 0};
    HD_ACTOR_MESH *mesh = &hd_actor_meshes[actor][22][0];
    mesh->actor = actor;
    HD_ACTOR_FACES *capture = &hd_actor_faces[hd_current_snapshot];

    if (!index)
        hd_aux_face_first[actor] = capture->count;
    if (index == mesh->count)
    {
        HD_ACTOR_MESH_FACE *faces = realloc(mesh->faces, ((size_t)index + 1) * sizeof(*faces));

        if (!faces || mesh->geometry)
            abort();
        mesh->faces = faces;
        HD_ACTOR_MESH_FACE *face = &faces[index];

        *face = (HD_ACTOR_MESH_FACE){.shape = (uint8)quad, .untextured = 1, .command = (uint8)(color >> 24), .flags = 0x1000000, .vertex = mesh->vertex_count};
        memcpy(face->indices, indices, quad ? 4 : 3);
        mesh->vertex_count += quad ? 4 : 3;
        ++mesh->count;
    }
    if (index >= mesh->count || mesh->faces[index].shape != quad || memcmp(mesh->faces[index].indices, indices, quad ? 4 : 3))
        abort();
    hd_capture_actor_face(source, quad, packet, indices);
    if (capture->failed)
        return;
    HD_ACTOR_FACE *face = &capture->data[capture->count - 1];

    face->material = mesh->faces[index];
    face->native_material = face->native_lighting = 1;
    for (uint32 corner = 0; corner < (quad ? 4u : 3u); ++corner)
        face->lighting[0][corner] = face->lighting[1][corner] = (HD_ACTOR_LIGHT_SOURCE){.base = color, .valid = 1};
}

void hd_capture_aux_end(uint32 actor)
{
    if (!hd_capturing)
        return;
    HD_ACTOR_MESH *mesh = &hd_actor_meshes[actor][22][0];
    HD_ACTOR_FACES *capture = &hd_actor_faces[hd_current_snapshot];

    if (!hd_actor_resident_geometry(mesh))
    {
        capture->failed = 1;
        return;
    }
    for (uint32 i = hd_aux_face_first[actor]; i < capture->count; ++i)
    {
        HD_ACTOR_FACE *face = &capture->data[i];

        face->geometry = mesh->geometry;
        face->vertex = mesh->geometry->block->first + face->material.vertex;
        ++mesh->geometry->references;
    }
}

void hd_capture_actor_mesh_face(HD_ACTOR_SOURCE source, uint32 face, const void *packet)
{
    HD_ACTOR_MESH *mesh = &hd_actor_meshes[source.actor][source.part][source.model];
    HD_ACTOR_FACES *capture = &hd_actor_faces[hd_current_snapshot];

    if (face >= mesh->count)
    {
        capture->failed = 1;
        return;
    }
    const HD_ACTOR_MESH_FACE *material = &mesh->faces[face];
    uint32 count = capture->count;

    hd_capture_actor_face(source, material->shape & 1, packet, material->indices);
    if (capture->count != count)
    {
        capture->data[count].native_material = 1;
        capture->data[count].material = *material;
        if (mesh->light_ready)
        {
            if (!hd_actor_resident_geometry(mesh))
            {
                capture->failed = 1;
                return;
            }
            capture->data[count].geometry = mesh->geometry;
            capture->data[count].vertex = mesh->geometry->block->first + material->vertex;
            ++mesh->geometry->references;
        }
    }
}

sint32 hd_capture_actor_model(HD_ACTOR_SOURCE source, ACTOR_RESOURCE_INPUT vertices)
{
    HD_ACTOR_FACES *faces = &hd_actor_faces[hd_current_snapshot];
    HD_ACTOR_PART_POSE *part = &hd_snapshots[hd_current_snapshot].actor[source.actor][source.part];
    sint32 result;

    if (!hd_capturing || faces->failed)
        return 0;
    if (part->drawable[source.model])
    {
        faces->failed = 1;
        return 0;
    }
    HD_ACTOR_PROGRAM **cached = &hd_actor_programs[source.actor][source.part][source.model];

    if (*cached && ((*cached)->input.data != vertices.data || (*cached)->input.size != vertices.size))
    {
        hd_actor_release_program(*cached);
        *cached = NULL;
    }
    if (!*cached)
        *cached = hd_actor_compile_vertices(vertices);
    result = hd_actor_execute_vertices(&hd_actor_source_state, *cached, &part->camera, NULL);
    if (result != HD_ACTOR_DRAWABLE)
    {
        faces->failed = result == HD_ACTOR_INVALID;
        return 0;
    }
    for (uint32 vertex = 0; vertex < 110; ++vertex)
        hd_actor_set_expression(&part->source[source.model][vertex], hd_actor_source_state.local[vertex]);
    part->drawable[source.model] = 1;
    return 1;
}

void hd_capture_actor_face(HD_ACTOR_SOURCE source, uint32 quad, const void *packet, const uint8 indices[4])
{
    HD_ACTOR_FACES *faces = &hd_actor_faces[hd_current_snapshot];
    HD_ACTOR_FACE *face;
    uint32 corners = quad ? 4 : 3;

    if (faces->failed)
        return;
    for (uint32 i = 0; i < corners; ++i)
        if (indices[i] >= sizeof(hd_actor_source_state.local) / sizeof(hd_actor_source_state.local[0]))
        {
            faces->failed = 1;
            return;
        }
    if (faces->count == faces->capacity)
    {
        uint32 capacity = faces->capacity ? faces->capacity * 2 : 256;
        HD_ACTOR_FACE *data;

        if (capacity <= faces->capacity || capacity > SIZE_MAX / sizeof(*data) || !(data = realloc(faces->data, capacity * sizeof(*data))))
        {
            faces->failed = 1;
            return;
        }
        faces->capacity = capacity;
        faces->data = data;
    }
    face = &faces->data[faces->count++];
    *face = (HD_ACTOR_FACE){.source = source, .packet = packet, .quad = (uint8)quad};
    memcpy(face->indices, indices, corners);
}

static void hd_actor_draw_source(HD_ORDERED_DRAW *draw, const HD_ACTOR_FACE *face, uint32 half, const GpuRasterState *raster)
{
    uint32 previous = hd_current_snapshot ^ hd_has_history;

    HD_ACTOR_SOURCE model = face->source;
    const HD_ACTOR_PART_POSE *now = &hd_snapshots[hd_current_snapshot].actor[model.actor][model.part];
    const HD_ACTOR_PART_POSE *old = &hd_snapshots[previous].actor[model.actor][model.part];
    const HD_ACTOR_PART_POSE *before = now;

    if (half && !face->quad)
        return;
    if (!hd_actor_faces[previous].failed && old->drawable[model.model] && old->models[model.model] == now->models[model.model])
        before = old;
    draw->native_actor = 1;
    draw->native_shadow = model.part == 22;
    draw->actor = model.actor;
    draw->native_near[0] = before->camera.near_z;
    draw->native_near[1] = now->camera.near_z;
    if (face->native_lighting)
    {
        draw->native_lighting = 1;
        for (uint32 i = 0; i < 3; ++i)
            draw->actor_color[i] = hd_actor_bind_color(&hd_ordering[hd_current_snapshot], &face->lighting[0][i + half], &face->lighting[1][i + half]);
    }
    if (face->geometry && face->native_lighting)
    {
        HD_ACTOR_PAIR_TABLE *geometries = &hd_ordering[hd_current_snapshot].actor_geometries;
        uint32 count = geometries->count;
        uint32 index = hd_actor_pair(geometries, face->geometry, NULL);

        if (index == UINT32_MAX)
        {
            hd_ordering[hd_current_snapshot].failed = 1;
            return;
        }
        if (index == count)
            ++face->geometry->references;
        draw->indexed_actor = 1;
        draw->native_half = half;
        draw->native_count = (face->material.flags & 0x1000000) ? 6 : 3;
        for (uint32 i = 0; i < 3; ++i)
            draw->actor_index[i] = face->vertex + i + half;
    }
    if (face->native_material)
    {
        if (face->material.untextured)
        {
            draw->primitive.flags &= ~(GPU_DRAW_TEXTURE | GPU_DRAW_RAW | GPU_DRAW_BLEND);
            draw->primitive.flags |= (face->material.command & 2) ? GPU_DRAW_BLEND : 0;
        }
        draw->primitive.page = face->material.untextured ? (uint16)raster->draw_mode : face->material.page;
        draw->primitive.clut = face->material.clut;
        for (uint32 i = 0; i < 3; ++i)
        {
            uint16 uv = face->material.uv[i + half];

            draw->primitive.vertex[i].u = uv & 255;
            draw->primitive.vertex[i].v = uv >> 8;
        }
    }
    memcpy(draw->native_offset, raster->offset, sizeof(draw->native_offset));
    for (uint32 i = 0; i < 3; ++i)
    {
        uint32 vertex = face->indices[i + half];

        draw->actor_vertex[i] = hd_actor_bind_vertex(&hd_ordering[hd_current_snapshot], before->source[model.model][vertex], now->source[model.model][vertex]);
    }
    draw->interpolated = 1;
}

static void hd_join_observed_draw(HD_ORDERED_DRAW *draw)
{
    const HD_PACKET_SOURCE *source;
    uint32 half;
    const void *packet = gpu_draw_observer_source(&half);
    GpuRasterState raster;

    if (!packet || !hd_packet_source_capacity || draw->primitive.count != 3 || half > 1)
        return;
    source = hd_packet_source(packet);
    if (!source->packet)
        return;
    const HD_ACTOR_FACE *face = &hd_actor_faces[hd_current_snapshot].data[source->index];

    if (face->source.part == 22)
    {
        draw->native_shadow = 1;
        return;
    }
    gpu_export_raster(&raster);
    hd_actor_draw_source(draw, face, half, &raster);
}

static const char hd_ordering_vertex_shader[] = "layout(location=0) in vec4 aPos;\n"
                                                "layout(location=1) in vec2 aUV;\n"
                                                "layout(location=2) in vec4 aColor;\n"
                                                "layout(location=3) in vec4 aNormal;\n"
                                                "layout(location=4) in vec4 aExtra;\n"
                                                "uniform vec4 uDraw[1];\n"
                                                "out vec2 vUV; out vec4 vColor; out float vDepth; out vec2 vFog;\n"
                                                "out vec2 vRaster; out float vRasterW; flat out vec4 vClip; flat out uvec4 vPrimitive; flat out uvec3 vSample;\n"
                                                "void main() {\n"
                                                "    vSample=uvec3(0u);\n"
                                                "    vec2 pos = (aPos.xy - uDraw[0].xy) / uDraw[0].zw;\n"
                                                "    gl_Position = vec4(pos.x * 2.0 - 1.0, 1.0 - pos.y * 2.0, 0.0, 1.0);\n"
                                                "    vUV = aUV; vColor = aColor; vDepth = 0.0; vFog = vec2(0.0);\n"
                                                "    vRaster = aPos.xy; vRasterW = 1.0; vClip = aNormal; vPrimitive = uvec4(aExtra);\n"
                                                "}\n";

static const char hd_stage_vertex_shader[] = "layout(location=0) in vec4 aPos;\n"
                                             "layout(location=1) in vec2 aUV;\n"
                                             "layout(location=2) in vec4 aColor;\n"
                                             "layout(location=5) in uvec4 aTex; layout(location=6) in uvec2 aSampleRect;\n"
                                             "uniform vec4 uDraw[7];\n"
                                             "out vec2 vUV; out vec4 vColor; out float vDepth; out vec2 vFog;\n"
                                             "out vec2 vRaster; out float vRasterW; flat out vec4 vClip; flat out uvec4 vPrimitive; flat out uvec3 vSample;\n"
                                             "void main() {\n"
                                             "    vSample=uvec3(aSampleRect,aTex.w);\n"
                                             "    vec3 camera = vec3(dot(uDraw[1].xyz,aPos.xyz)+uDraw[1].w,\n"
                                             "        dot(uDraw[2].xyz,aPos.xyz)+uDraw[2].w, dot(uDraw[3].xyz,aPos.xyz)+uDraw[3].w);\n"
                                             "    vec2 p = (uDraw[4].x * camera.xy + (uDraw[4].yz-uDraw[0].xy)*camera.z) / uDraw[0].zw;\n"
                                             "    float nearZ = uDraw[4].w, farZ = uDraw[5].x;\n"
                                             "    float depth = ((farZ+nearZ)*camera.z-2.0*farZ*nearZ/uDraw[5].y)/(farZ-nearZ);\n"
                                             "    gl_Position = vec4(2.0*p.x-camera.z,camera.z-2.0*p.y,depth,camera.z);\n"
                                             "    vUV = aUV * 0.5; vColor = vec4(aColor.rgb / ((aTex.z & 4u) != 0u ? 128.0 : 255.0),1.0);\n"
                                             "    vDepth = camera.z; vFog = vec2(0.0); vRaster = vec2(0.0); vRasterW = 1.0; vClip = vec4(-1.0,-1.0,1.0,1.0);\n"
                                             "    vPrimitive = uvec4(aTex.xy,uint(uDraw[6].x),aTex.z | (uint(uDraw[6].y)<<4));\n"
                                             "}\n";

#define HD_ACTOR_SHADER_FUNCTIONS \
    "vec4 actorData(highp sampler2D image, uint index) {\n" \
    "    uint width = uint(textureSize(image,0).x);\n" \
    "    return texelFetch(image,ivec2(int(index%width),int(index/width)),0);\n" \
    "}\n" \
    "vec3 actorNormal(vec4 binding,vec3 normal);\n" \
    "vec3 actorLight(uint index) {\n" \
    "    uint first=index*9u;\n" \
    "    vec4 normal=actorData(uAux3,first);\n" \
    "    vec3 base=actorData(uAux3,first+1u).rgb;\n" \
    "    if (normal.w==0.0) return base/128.0;\n" \
    "    vec4 skeleton=actorData(uAux3,first+8u);if(skeleton.x>0.0)normal.xyz=actorNormal(skeleton,normal.xyz);\n" \
    "    vec3 light=clamp(vec3(dot(actorData(uAux3,first+2u).xyz,normal.xyz),\n" \
    "        dot(actorData(uAux3,first+3u).xyz,normal.xyz),dot(actorData(uAux3,first+4u).xyz,normal.xyz)),0.0,32767.0);\n" \
    "    vec4 r=actorData(uAux3,first+5u),g=actorData(uAux3,first+6u),b=actorData(uAux3,first+7u);\n" \
    "    vec3 intensity=clamp(vec3(dot(r.xyz,light)+r.w,dot(g.xyz,light)+g.w,dot(b.xyz,light)+b.w),0.0,32767.0);\n" \
    "    return clamp(base*intensity/4096.0,0.0,255.0)/128.0;\n" \
    "}\n" \
    "vec3 actorPoint(uint index) {\n" \
    "    uint width=uint(textureSize(uAux0,0).x);\n" \
    "    ivec3 bits=ivec3(texelFetch(uAux0,ivec2(int(index%width),int(index/width)),0).xyz);\n" \
    "    return vec3((bits<<16)>>16);\n" \
    "}\n" \
    "vec4 actorSlerp(vec4 a,vec4 b,float phase) {\n" \
    "    float cosine=dot(a,b); if(cosine<0.0){b=-b;cosine=-cosine;}\n" \
    "    if(cosine>0.9995)return normalize(mix(a,b,phase));\n" \
    "    float angle=acos(clamp(cosine,-1.0,1.0));\n" \
    "    return (sin((1.0-phase)*angle)*a+sin(phase*angle)*b)/sin(angle);\n" \
    "}\n" \
    "vec3 actorTransform(uint first,uint transform,vec3 point,bool position) {\n" \
    "    uint a=first+transform*5u,b=a+120u;float physical=uDraw[4].w;\n" \
    "    float phase=transform==1u?physical:physical*actorData(uAux5,first+121u).w+actorData(uAux5,first+122u).w;\n" \
    "    vec4 q=actorSlerp(actorData(uAux5,a),actorData(uAux5,b),phase);\n" \
    "    vec3 p=vec3(dot(mix(actorData(uAux5,a+1u),actorData(uAux5,b+1u),phase).xyz,point),\n" \
    "        dot(mix(actorData(uAux5,a+2u),actorData(uAux5,b+2u),phase).xyz,point),\n" \
    "        dot(mix(actorData(uAux5,a+3u),actorData(uAux5,b+3u),phase).xyz,point));\n" \
    "    return p+2.0*cross(q.xyz,cross(q.xyz,p)+q.w*p)+(position?mix(actorData(uAux5,a+4u),actorData(uAux5,b+4u),transform<2u?physical:phase).xyz:vec3(0.0));\n" \
    "}\n" \
    "vec3 actorLocal(uint first,uint transform,vec3 point){return actorTransform(first,transform,point,true);}\n" \
    "vec3 actorNormal(vec4 binding,vec3 normal){\n" \
    "    uint first=uint(binding.x-1.0)*240u;int bone=int(binding.y);\n" \
    "    for(int depth=0;depth<22;++depth){\n" \
    "        if(bone<0)break;\n" \
    "        normal=actorTransform(first,uint(bone)+2u,normal,false);\n" \
    "        bone=int(actorData(uAux5,first+120u+(uint(bone)+2u)*5u+4u).w);\n" \
    "    }\n" \
    "    return actorTransform(first,0u,normal,false);\n" \
    "}\n" \
    "vec3 actorCamera(vec4 binding,vec3 point) {\n" \
    "    uint first=uint(binding.x-1.0)*240u;int bone=int(binding.y);\n" \
    "    for(int depth=0;depth<22;++depth){\n" \
    "        if(bone<0)break;\n" \
    "        point=actorLocal(first,uint(bone)+2u,point);\n" \
    "        bone=int(actorData(uAux5,first+120u+(uint(bone)+2u)*5u+4u).w);\n" \
    "    }\n" \
    "    return actorLocal(first,1u,actorLocal(first,0u,point));\n" \
    "}\n" \
    "vec3 actorProject(uint first,uint count) {\n" \
    "    vec3 projected = vec3(0.0);\n" \
    "    for (uint i=0u; i<count; ++i) {\n" \
    "        vec4 leaf = actorData(uAux1,first+i);\n" \
    "        vec3 point = actorPoint(uint(leaf.x));\n" \
    "        uint pose = uint(leaf.y)*5u;\n" \
    "        vec4 r0 = actorData(uAux2,pose), r1 = actorData(uAux2,pose+1u), r2 = actorData(uAux2,pose+2u);\n" \
    "        vec4 projection = actorData(uAux2,pose+3u);\n" \
    "        vec3 camera = vec3(dot(r0.xyz,point)+r0.w,dot(r1.xyz,point)+r1.w,dot(r2.xyz,point)+r2.w);\n" \
    "        vec4 skeleton=actorData(uAux2,pose+4u);\n" \
    "        if(skeleton.x>0.0)camera=actorCamera(skeleton,point);\n" \
    "        float scale = camera.z<=projection.w ? 2.0 : projection.x/camera.z;\n" \
    "        projected += vec3(projection.yz+camera.xy*scale,max(camera.z,0.0))*leaf.z;\n" \
    "    }\n" \
    "    return projected;\n" \
    "}\n"

static const char hd_actor_vertex_shader[] = "layout(location=0) in vec4 aPos;\n"
                                             "layout(location=1) in vec2 aUV;\n"
                                             "layout(location=2) in vec4 aColor;\n"
                                             "layout(location=3) in vec4 aNormal;\n"
                                             "layout(location=4) in vec4 aExtra;\n"
                                             "uniform vec4 uDraw[5];\n"
                                             "uniform highp usampler2D uAux0; uniform highp sampler2D uAux1; uniform highp sampler2D uAux2;\n"
                                             "uniform highp sampler2D uAux3; uniform highp sampler2D uAux5;\n"
                                             "out vec2 vUV; out vec4 vColor; out float vDepth; out vec2 vFog;\n"
                                             "out vec2 vRaster; out float vRasterW; flat out vec4 vClip; flat out uvec4 vPrimitive; flat out uvec3 vSample;\n" HD_ACTOR_SHADER_FUNCTIONS "void main() {\n"
                                             "    vSample=uvec3(0u);\n"
                                             "    vec3 projected=actorProject(uint(aPos.x),uint(aPos.y));\n"
                                             "    vec2 raster = projected.xy+aPos.zw;\n"
                                             "    vec2 pos = (raster-uDraw[0].xy)/uDraw[0].zw;\n"
                                             "    float clipW = max(projected.z,1.0);\n"
                                             "    gl_Position = vec4((pos.x*2.0-1.0)*clipW,(1.0-pos.y*2.0)*clipW,0.0,clipW);\n"
                                             "    vUV=aUV; vColor=aColor; vDepth=projected.z; vFog=vec2(0.0);\n"
                                             "    if (aColor.g<0.0) vColor=vec4(actorLight(uint(aColor.r)),aColor.a);\n"
                                             "    vRaster=raster*clipW; vRasterW=clipW; vClip=aNormal; vPrimitive=uvec4(aExtra);\n"
                                             "}\n";

static const char hd_indexed_actor_vertex_shader[] = "layout(location=1) in vec2 aUV; layout(location=4) in vec4 aExtra;\n"
                                                     "layout(location=5) in uvec4 aTex; layout(location=6) in uvec2 aSampleRect;\n"
                                                     "uniform vec4 uDraw[5];\n"
                                                     "uniform highp usampler2D uAux0; uniform highp sampler2D uAux1; uniform highp sampler2D uAux2;\n"
                                                     "uniform highp sampler2D uAux3; uniform highp sampler2D uAux4; uniform highp sampler2D uAux5;\n"
                                                     "out vec2 vUV; out vec4 vColor; out float vDepth; out vec2 vFog;\n"
                                                     "out vec2 vRaster; out float vRasterW; flat out vec4 vClip; flat out uvec4 vPrimitive; flat out uvec3 vSample;\n"
                                                     "flat out vec4 vActorFace;\n" HD_ACTOR_SHADER_FUNCTIONS "void main() {\n"
                                                     "    vSample=uvec3(aSampleRect,aTex.w);\n"
                                                     "    vec4 binding=actorData(uAux4,uint(gl_VertexID));\n"
                                                     "    vec3 projected=actorProject(uint(binding.x),uint(binding.y));\n"
                                                     "    vec2 raster=projected.xy+uDraw[2].xy;\n"
                                                     "    vec2 pos=(raster-uDraw[0].xy)/uDraw[0].zw;\n"
                                                     "    float clipW=max(projected.z,1.0);\n"
                                                     "    float nearZ=uDraw[4].x,farZ=uDraw[4].y;\n"
                                                     "    float depth=((farZ+nearZ)*projected.z-2.0*farZ*nearZ)/(farZ-nearZ);\n"
                                                     "    gl_Position=vec4((pos.x*2.0-1.0)*clipW,(1.0-pos.y*2.0)*clipW,depth,clipW);\n"
                                                     "    float bias=aExtra.x;\n"
                                                     "    if(aExtra.w>0.0 && bias!=0.0) {\n"
                                                     "        uint first=uint(aExtra.y);\n"
                                                     "        vec4 b0=actorData(uAux4,first),b1=actorData(uAux4,first+1u);\n"
                                                     "        vec4 b2=actorData(uAux4,first+(aExtra.z>0.0?3u:2u));\n"
                                                     "        vec2 p0=actorProject(uint(b0.x),uint(b0.y)).xy,p1=actorProject(uint(b1.x),uint(b1.y)).xy;\n"
                                                     "        vec2 p2=actorProject(uint(b2.x),uint(b2.y)).xy;\n"
                                                     "        float facing=(p1.x-p0.x)*(p2.y-p0.y)-(p1.y-p0.y)*(p2.x-p0.x);\n"
                                                     "        if(facing<=0.0)bias=-bias;\n"
                                                     "    }\n"
                                                     "    vActorFace=vec4(nearZ,farZ,bias,1.0);\n"
                                                     "    vUV=aUV*0.5; vColor=vec4(uDraw[3].w>0.0?vec3(1.0):actorLight(uint(binding.z)),uDraw[3].z);\n"
                                                     "    if ((aTex.z&4u)==0u) vColor.rgb*=128.0/255.0;\n"
                                                     "    vDepth=projected.z; vFog=vec2(0.0);\n"
                                                     "    vRaster=raster*clipW; vRasterW=clipW; vClip=uDraw[1];\n"
                                                     "    vPrimitive=uvec4(aTex.xy,uint(uDraw[3].x),aTex.z|(uint(uDraw[3].y)<<4));\n"
                                                     "}\n";

static const char hd_character_shadow_vertex_shader[] = "layout(location=1) in vec2 aUV;layout(location=5) in uvec4 aTex;layout(location=6) in uvec2 aSampleRect;\n"
                                                        "uniform vec4 uDraw[12];\n"
                                                        "uniform highp usampler2D uAux0;uniform highp sampler2D uAux1;uniform highp sampler2D uAux2;\n"
                                                        "uniform highp sampler2D uAux3;uniform highp sampler2D uAux4;uniform highp sampler2D uAux5;\n"
                                                        "out vec2 vUV;out vec4 vColor;out float vDepth;out vec2 vFog;\n"
                                                        "out vec2 vRaster;out float vRasterW;flat out vec4 vClip;flat out uvec4 vPrimitive;flat out uvec3 vSample;\n" HD_ACTOR_SHADER_FUNCTIONS "void main(){\n"
                                                        "    vec4 binding=actorData(uAux4,uint(gl_VertexID));\n"
                                                        "    vec3 projected=actorProject(uint(binding.x),uint(binding.y));\n"
                                                        "    float scale=projected.z<=uDraw[0].w?2.0:uDraw[0].x/projected.z;\n"
                                                        "    vec3 camera=vec3((projected.xy-uDraw[0].yz)/scale,projected.z);\n"
                                                        "    vec3 world=vec3(dot(uDraw[5].xyz,camera)+uDraw[5].w,dot(uDraw[6].xyz,camera)+uDraw[6].w,dot(uDraw[7].xyz,camera)+uDraw[7].w);\n"
                                                        "    vec3 shadow=vec3(dot(uDraw[8].xyz,world)+uDraw[8].w,dot(uDraw[9].xyz,world)+uDraw[9].w,dot(uDraw[10].xyz,world)+uDraw[10].w);\n"
                                                        "    gl_Position=vec4(shadow*2.0-1.0,1.0);\n"
                                                        "    vUV=aUV*.5;vColor=vec4(1.0);vDepth=projected.z;vFog=vec2(0.0);\n"
                                                        "    vRaster=vec2(0.0);vRasterW=1.0;vClip=vec4(-1.0,-1.0,1.0,1.0);\n"
                                                        "    vPrimitive=uvec4(aTex.xy,uint(uDraw[11].x),aTex.z);vSample=uvec3(aSampleRect,aTex.w);\n"
                                                        "}\n";

#undef HD_ACTOR_SHADER_FUNCTIONS

static const char hd_floor_vertex_shader[] = "layout(location=0) in vec4 aPos; layout(location=1) in vec2 aUV;\n"
                                             "layout(location=5) in uvec4 aTex; layout(location=6) in uvec2 aSampleRect; uniform vec4 uDraw[15]; uniform highp usampler2D uAux0;\n"
                                             "out vec3 vWorld;out vec2 vUV; out vec4 vColor; out float vDepth; out vec2 vFog;\n"
                                             "out vec2 vRaster; out float vRasterW; flat out vec4 vClip; flat out uvec4 vPrimitive; flat out uvec3 vSample;\n"
                                             "float floorLight(vec2 world,float depth) {\n"
                                             "    int mode=int(uDraw[8].x); float scale=uDraw[8].z;\n"
                                             "    if (mode==0) {\n"
                                             "        if (uDraw[8].w==0.0) return 128.0;\n"
                                             "        int index=min(1023,int(max(clamp(depth,0.0,65535.0)-uDraw[8].y,0.0)*scale/65536.0));\n"
                                             "        float curve=float(texelFetch(uAux0,ivec2(index%256,index/256),0).r);\n"
                                             "        return clamp(floor(curve*uDraw[8].w/128.0)+128.0,0.0,254.0);\n"
                                             "    }\n"
                                             "    vec2 d0=world-uDraw[9].xy,d1=world-uDraw[9].zw,d2=world-uDraw[10].xy;\n"
                                             "    if (mode==1) return min(254.0,trunc(scale/max(dot(d0,d0),1.0))+trunc(scale/max(dot(d1,d1),1.0)));\n"
                                             "    if (mode==2) {\n"
                                             "        vec2 d=world-(uDraw[9].xy+uDraw[9].zw)*0.5;\n"
                                             "        return min(uDraw[10].z,trunc(scale/max(dot(d,d),1.0)));\n"
                                             "    }\n"
                                             "    if (mode==3 || mode==4) return min(254.0,trunc(scale/max(dot(d2,d2),1.0)));\n"
                                             "    return uDraw[10].w;\n"
                                             "}\n"
                                             "void main() {\n"
                                             "    vSample=uvec3(aSampleRect,aTex.w);\n"
                                             "    vec3 world=aPos.xyz+vec3(uDraw[5].x,0.0,uDraw[5].y);\n"
                                             "    vWorld=world;\n"
                                             "    vec3 camera=vec3(dot(uDraw[1].xyz,world)+uDraw[1].w,\n"
                                             "        dot(uDraw[2].xyz,world)+uDraw[2].w,dot(uDraw[3].xyz,world)+uDraw[3].w);\n"
                                             "    vec2 numerator=camera.xy*uDraw[4].x+(uDraw[4].yz+uDraw[7].xy)*camera.z;\n"
                                             "    vec2 clip=vec2(2.0*(numerator.x-uDraw[0].x*camera.z)/uDraw[0].z-camera.z,\n"
                                             "        camera.z-2.0*(numerator.y-uDraw[0].y*camera.z)/uDraw[0].w);\n"
                                             "    float nearZ=uDraw[4].w,farZ=uDraw[5].z;\n"
                                             "    gl_Position=vec4(clip,((farZ+nearZ)*camera.z-2.0*farZ*nearZ)/(farZ-nearZ),camera.z);\n"
                                             "    vUV=aUV*0.5; vColor=vec4(vec3(floorLight(world.xz,camera.z)/128.0),1.0);\n"
                                             "    vDepth=camera.z; vFog=vec2(0.0); vRaster=numerator; vRasterW=camera.z; vClip=uDraw[6];\n"
                                             "    vPrimitive=uvec4(aTex.xy,uint(uDraw[7].z),aTex.z|(uint(uDraw[7].w)<<4));\n"
                                             "}\n";

static const char hd_effect_vertex_shader[] = "layout(location=0) in vec4 aPos;\n"
                                              "layout(location=1) in vec2 aUV;\n"
                                              "layout(location=2) in vec4 aColor;\n"
                                              "layout(location=3) in vec4 aNormal;\n"
                                              "layout(location=5) in uvec4 aTex; layout(location=6) in uvec2 aSampleRect;\n"
                                              "flat out vec4 vActorFace;\n"
                                              "uniform vec4 uDraw[4]; uniform highp sampler2D uAux0; vec4 eDraw[28];\n"
                                              "out vec2 vUV; out vec4 vColor; out float vDepth; out vec2 vFog;\n"
                                              "out vec2 vRaster; out float vRasterW; flat out vec4 vClip; flat out uvec4 vPrimitive; flat out uvec3 vSample;\n"
                                              "vec3 effectWorld(vec3 source) {\n"
                                              "    vec3 world=vec3(dot(eDraw[4].xyz,source),dot(eDraw[5].xyz,source),dot(eDraw[6].xyz,source))+eDraw[8].xyz;\n"
                                              "    return vec3(dot(eDraw[1].xyz,world)+eDraw[1].w,dot(eDraw[2].xyz,world)+eDraw[2].w,dot(eDraw[3].xyz,world)+eDraw[3].w);\n"
                                              "}\n"
                                              "vec3 ribbonCamera(uint point) { return effectWorld(mix(eDraw[24u+point].xyz,eDraw[20u+point].xyz,eDraw[8].w)); }\n"
                                              "vec2 ribbonScreen(vec3 point) {return eDraw[7].yz+point.xy*(point.z<=eDraw[7].w?2.0:eDraw[7].x/point.z); }\n"
                                              "vec2 ribbonPoint(uint index,out float z) {\n"
                                              "    vec3 p[4];vec2 s[4];for(uint i=0u;i<4u;++i){p[i]=ribbonCamera(i);s[i]=ribbonScreen(p[i]);}\n"
                                              "    float scale=p[0].z<320.0?200.0:64000.0/min(p[0].z,65535.0);\n"
                                              "    vec2 d0=s[1]-s[0],d1=s[3]-s[2];\n"
                                              "    vec2 sc0=length(d0)>0.0?normalize(d0)*scale:vec2(0.0,scale);\n"
                                              "    vec2 sc1=length(d1)>0.0?normalize(d1)*scale:vec2(0.0,scale);\n"
                                              "    uint center=index%6u;vec2 sc=center<3u?sc0:sc1;\n"
                                              "    vec2 position=center==0u?s[0]-sc0:center==5u?s[3]+sc1*(index<6u?1.25:1.0):s[center-1u];\n"
                                              "    z=p[center==0u?0u:center==5u?3u:center-1u].z;\n"
                                              "    if(index>=6u){vec2 side=vec2(sc.y,-sc.x)*(index<12u?1.0:-1.0);position+=side*((center==0u||center==5u)?0.75:1.0);}\n"
                                              "    return position;\n"
                                              "}\n"
                                              "void main() {\n"
                                              "    for(uint row=0u;row<28u;++row){uint index=uint(aPos.w)*28u+row;eDraw[row]=texelFetch(uAux0,ivec2(int(index%256u),int(index/256u)),0); }\n"
                                              "    eDraw[0]=uDraw[0];eDraw[9]=uDraw[1];eDraw[10]=uDraw[2];eDraw[11].x=uDraw[3].x;\n"
                                              "    vSample=uvec3(aSampleRect,aTex.w);\n"
                                              "    vec3 source=mix(aNormal.xyz,aPos.xyz,eDraw[8].w),relative=eDraw[8].xyz;\n"
                                              "    vec3 camera=vec3(dot(eDraw[1].xyz,relative)+dot(eDraw[4].xyz,source),\n"
                                              "        dot(eDraw[2].xyz,relative)+dot(eDraw[5].xyz,source),\n"
                                              "        dot(eDraw[3].xyz,relative)+dot(eDraw[6].xyz,source));\n"
                                              "    vec2 size=vec2(0.0);\n"
                                              "    if (eDraw[12].z>0.0 && eDraw[12].z<3.0) {\n"
                                              "        camera=vec3(dot(eDraw[1].xyz,relative)+eDraw[1].w,\n"
                                              "            dot(eDraw[2].xyz,relative)+eDraw[2].w,dot(eDraw[3].xyz,relative)+eDraw[3].w);\n"
                                              "        size=clamp(eDraw[12].xy*vec2(11787.0,11787.0*1780.0/1024.0)/max(camera.z,eDraw[7].w),\n"
                                              "            vec2(0.0),vec2(368.0,480.0));\n"
                                              "    }\n"
                                              "    if (eDraw[12].z==3.0) {\n"
                                              "        vec3 world=vec3(dot(eDraw[4].xyz,source),dot(eDraw[5].xyz,source),dot(eDraw[6].xyz,source))+relative;\n"
                                              "        camera=vec3(dot(eDraw[1].xyz,world)+eDraw[1].w,dot(eDraw[2].xyz,world)+eDraw[2].w,\n"
                                              "            dot(eDraw[3].xyz,world)+eDraw[3].w);\n"
                                              "    }\n"
                                              "    vec3 lineColor=aColor.rgb; bool visible=true; vec2 linePosition=vec2(0.0);\n"
                                              "    if (eDraw[13].x>0.0) {\n"
                                              "        vec3 a=effectWorld(mix(eDraw[16].xyz,eDraw[14].xyz,eDraw[8].w));\n"
                                              "        vec3 b=effectWorld(mix(eDraw[17].xyz,eDraw[15].xyz,eDraw[8].w));\n"
                                              "        vec3 ca=eDraw[18].rgb,cb=eDraw[19].rgb; float nearZ=eDraw[7].w;\n"
                                              "        visible=max(a.z,b.z)>=nearZ;\n"
                                              "        if (a.z<nearZ && b.z>=nearZ) {float t=(nearZ-a.z)/(b.z-a.z);a=mix(a,b,t);ca=mix(ca,cb,t);}\n"
                                              "        if (b.z<nearZ && a.z>=nearZ) {float t=(nearZ-b.z)/(a.z-b.z);b=mix(b,a,t);cb=mix(cb,ca,t);}\n"
                                              "        vec2 pa=eDraw[7].yz+eDraw[10].xy+a.xy*eDraw[7].x/max(a.z,nearZ);\n"
                                              "        vec2 pb=eDraw[7].yz+eDraw[10].xy+b.xy*eDraw[7].x/max(b.z,nearZ);\n"
                                              "        vec2 delta=pb-pa; float distance=length(delta);vec2 direction=distance>0.0?delta/distance:vec2(1.0,0.0);\n"
                                              "        vec2 normal=vec2(-direction.y,direction.x); uint corner=uint(gl_VertexID)&3u;\n"
                                              "        float endpoint=float(corner&1u),side=float((corner>>1u)&1u)*2.0-1.0;\n"
                                              "        linePosition=mix(pa,pb,endpoint)+vec2(0.5)+normal*side*0.5+direction*(endpoint-0.5);\n"
                                              "        vec3 slope=distance>0.0?(cb-ca)/distance:vec3(0.0);\n"
                                              "        lineColor=mix(ca-slope*0.5,cb+slope*0.5,endpoint);camera=mix(a,b,endpoint);\n"
                                              "    }\n"
                                              "    vec2 numerator=camera.xy*eDraw[7].x+(eDraw[7].yz+eDraw[10].xy+source.xy*size*0.5)*camera.z;\n"
                                              "    if (eDraw[13].x>0.0) numerator=linePosition*camera.z;\n"
                                              "    vec2 clip=(numerator-eDraw[0].xy*camera.z)/eDraw[0].zw;\n"
                                              "    float nearZ=eDraw[7].w,farZ=65536.0;\n"
                                              "    float depth=farZ*(camera.z-nearZ)/(farZ-nearZ);\n"
                                              "    gl_Position=vec4(clip.x*2.0-camera.z,camera.z-clip.y*2.0,depth*2.0-camera.z,camera.z);\n"
                                              "    if (!visible) gl_Position=vec4(2.0,2.0,0.0,1.0);\n"
                                              "    vUV=aUV; vColor=vec4(lineColor/((aTex.z&4u)!=0u?128.0:255.0),eDraw[11].x);\n"
                                              "    if ((aTex.z&5u)==5u) vColor.rgb=vec3(1.0);\n"
                                              "    vActorFace=vec4(nearZ,farZ,eDraw[11].y,1.0);\n"
                                              "    vDepth=camera.z; vFog=vec2(0.0); vRaster=numerator; vRasterW=camera.z; vClip=eDraw[9];\n"
                                              "    if (eDraw[13].z>0.0) {\n"
                                              "        vec3 origin=vec3(dot(eDraw[1].xyz,relative)+eDraw[1].w,\n"
                                              "            dot(eDraw[2].xyz,relative)+eDraw[2].w,dot(eDraw[3].xyz,relative)+eDraw[3].w);\n"
                                              "        float factor=origin.z<=nearZ?2.0:eDraw[7].x/origin.z;\n"
                                              "        vec2 apex=eDraw[7].yz+origin.xy*factor; uint corner=uint(gl_VertexID)&3u;\n"
                                              "        vec2 position=corner==0u?apex:vec2((eDraw[13].w>0.0?0.0:apex.x)+aPos.x,aPos.y);\n"
                                              "        position+=eDraw[10].xy; vec2 screen=(position-eDraw[0].xy)/eDraw[0].zw;\n"
                                              "        gl_Position=vec4(screen.x*2.0-1.0,1.0-screen.y*2.0,0.0,1.0);\n"
                                              "        vDepth=nearZ; vRaster=position; vRasterW=1.0;\n"
                                              "    }\n"
                                              "    if (eDraw[12].z==4.0 || eDraw[12].z==5.0) {\n"
                                              "        vec2 position;float z;\n"
                                              "        if(eDraw[12].z==4.0) position=ribbonPoint(uint(aPos.x),z);\n"
                                              "        else {vec3 anchor=vec3(dot(eDraw[1].xyz,relative)+eDraw[1].w,dot(eDraw[2].xyz,relative)+eDraw[2].w,dot(eDraw[3].xyz,relative)+eDraw[3].w);\n"
                                              "            z=anchor.z;vec2 extent=vec2(358400.0,716800.0)/max(clamp(z,0.0,65535.0),4.0);\n"
                                              "            position=ribbonScreen(anchor)+vec2(source.x*extent.x*0.5,-extent.y-source.y*extent.x*0.5);\n"
                                              "            if(aPos.z==0.0)position.y=ribbonScreen(anchor).y+(source.y<0.0?-2.0:-1.0)*extent.y;\n"
                                              "        }\n"
                                              "        position+=eDraw[10].xy;vec2 screen=(position-eDraw[0].xy)/eDraw[0].zw;\n"
                                              "        gl_Position=vec4(screen.x*2.0-1.0,1.0-screen.y*2.0,0.0,1.0);\n"
                                              "        vDepth=max(z,eDraw[7].w);vRaster=position;vRasterW=1.0;\n"
                                              "    }\n"
                                              "    vPrimitive=uvec4(aTex.xy,uint(eDraw[10].z),(aTex.z&4u)|(uint(eDraw[10].w)<<4u));\n"
                                              "}\n";

static const char hd_glyph_vertex_shader[] = "layout(location=0) in vec4 aPos; layout(location=1) in vec2 aUV; layout(location=2) in vec4 aColor;\n"
                                             "layout(location=4) in float aAlpha; layout(location=5) in uvec4 aTex; layout(location=6) in uvec2 aRect; uniform vec4 uDraw[5];\n"
                                             "out vec2 vUV; out vec4 vColor; out float vDepth; out vec2 vFog;\n"
                                             "out vec2 vRaster; out float vRasterW; flat out vec4 vClip; flat out uvec4 vPrimitive; flat out uvec3 vSample;\n"
                                             "void main() {\n"
                                             "    vSample=uvec3(aRect,aTex.w);\n"
                                             "    vec2 local=aPos.xy+((aTex.z&8u)==0u?aPos.zw*(1.0-uDraw[3].w):vec2(0.0));\n"
                                             "    vec2 position=vec2(local.x*uDraw[3].x+uDraw[3].y,local.y)+uDraw[2].xy+uDraw[4].xy; vec3 color=aColor.rgb;\n"
                                             "    if ((aTex.z&8u)!=0u) {\n"
                                             "        uint corner=uint(gl_VertexID)&3u;float endpoint=float(corner&1u),side=float((corner>>1u)&1u)*2.0-1.0;\n"
                                             "        vec2 first=aPos.xy+(endpoint==0.0?aUV*(1.0-uDraw[3].w):vec2(0.0));\n"
                                             "        vec2 last=aPos.zw+(endpoint==0.0?vec2(0.0):aUV*(1.0-uDraw[3].w));\n"
                                             "        position=vec2(first.x*uDraw[3].x+uDraw[3].y,first.y)+uDraw[2].xy+uDraw[4].xy;\n"
                                             "        vec2 other=vec2(last.x*uDraw[3].x+uDraw[3].y,last.y)+uDraw[2].xy+uDraw[4].xy;\n"
                                             "        vec2 delta=(other-position)*(endpoint==0.0?1.0:-1.0);float distance=length(delta);\n"
                                             "        vec2 direction=distance>0.0?delta/distance:vec2(1.0,0.0),normal=vec2(-direction.y,direction.x);\n"
                                             "        vec3 otherColor=vec3(float(aRect.x&255u),float(aRect.x>>8u),float(aRect.y&255u));\n"
                                             "        color=distance>0.0?color-(otherColor-color)*0.5/distance:(endpoint==0.0?color:otherColor);\n"
                                             "        position+=vec2(0.5)+normal*side*0.5+direction*(endpoint-0.5);\n"
                                             "    }\n"
                                             "    vec2 clip=(position-uDraw[0].xy)/uDraw[0].zw;\n"
                                             "    gl_Position=vec4(clip.x*2.0-1.0,1.0-clip.y*2.0,0.0,1.0);\n"
                                             "    if ((aTex.z&5u)==5u) color=vec3(128.0);\n"
                                             "    vUV=aUV; vColor=vec4(color/((aTex.z&4u)!=0u?128.0:255.0),aAlpha*uDraw[3].z); vDepth=0.0; vFog=vec2(0.0);\n"
                                             "    vRaster=position;vRasterW=1.0;vClip=uDraw[1];\n"
                                             "    vPrimitive=uvec4(aTex.xy,uint(uDraw[2].w),(aTex.z&4u)|(uint(uDraw[2].z)<<4u));\n"
                                             "}\n";

static const char hd_ball_model_vertex_shader[] = "layout(location=0) in vec4 aPos; layout(location=3) in vec4 aNormal;\n"
                                                  "layout(location=5) in uvec4 aTex; layout(location=6) in uvec2 aSampleRect; uniform highp usampler2D uAux0; uniform vec4 uDraw[36];\n"
                                                  "out vec2 vUV; out vec4 vColor; out float vDepth; out vec2 vFog;\n"
                                                  "out vec2 vRaster; out float vRasterW; flat out vec4 vClip; flat out uvec4 vPrimitive; flat out uvec3 vSample; flat out vec4 vActorFace;\n"
                                                  "vec3 viewPoint(vec3 source) {\n"
                                                  "    vec3 world=vec3(dot(uDraw[4].xyz,source)+uDraw[4].w,dot(uDraw[5].xyz,source)+uDraw[5].w,dot(uDraw[6].xyz,source)+uDraw[6].w);\n"
                                                  "    return vec3(dot(uDraw[1].xyz,world)+uDraw[1].w,dot(uDraw[2].xyz,world)+uDraw[2].w,dot(uDraw[3].xyz,world)+uDraw[3].w);\n"
                                                  "}\n"
                                                  "vec3 point(uint index) {ivec3 bits=ivec3(texelFetch(uAux0,ivec2(int(index),0),0).xyz);return vec3((bits<<16)>>16);}\n"
                                                  "void main() {\n"
                                                  "    vSample=uvec3(0u);\n"
                                                  "    vec3 camera=viewPoint(aPos.xyz); float nearZ=uDraw[7].w,farZ=65536.0;\n"
                                                  "    vec2 numerator=camera.xy*uDraw[7].x+(uDraw[7].yz+uDraw[17].xy)*camera.z;\n"
                                                  "    vec2 clip=(numerator-uDraw[0].xy*camera.z)/uDraw[0].zw;\n"
                                                  "    float depth=((farZ+nearZ)*camera.z-2.0*farZ*nearZ)/(farZ-nearZ);\n"
                                                  "    gl_Position=vec4(clip.x*2.0-camera.z,camera.z-clip.y*2.0,depth,camera.z);\n"
                                                  "    vec3 color=uDraw[18].rgb;\n"
                                                  "    if (uDraw[18].w>0.0) {\n"
                                                  "        vec3 light=clamp(floor(vec3(dot(uDraw[8].xyz,aNormal.xyz),dot(uDraw[9].xyz,aNormal.xyz),dot(uDraw[10].xyz,aNormal.xyz))),0.0,32767.0);\n"
                                                  "        for (uint i=0u;i<max(1u,uint(uDraw[19].x));++i) light=clamp(floor(light*light/4096.0),0.0,32767.0);\n"
                                                  "        vec3 intensity=clamp(floor(vec3(dot(uDraw[11].xyz,light)+uDraw[11].w,\n"
                                                  "            dot(uDraw[12].xyz,light)+uDraw[12].w,dot(uDraw[13].xyz,light)+uDraw[13].w)),0.0,32767.0);\n"
                                                  "        color=clamp(floor(uDraw[20u+aTex.w].rgb*intensity/4096.0),0.0,255.0);\n"
                                                  "    }\n"
                                                  ""
                                                  ""
                                                  "    vActorFace=vec4(nearZ,farZ,0.0,1.0);\n"
                                                  "    vColor=vec4(color/255.0,1.0); vUV=vec2(0.0); vDepth=camera.z; vFog=vec2(0.0);\n"
                                                  "    vRaster=numerator; vRasterW=camera.z; vClip=uDraw[16]; vPrimitive=uvec4(0u);\n"
                                                  "}\n";

static const char hd_force_vertex_shader[] = "uniform vec4 uDraw[13]; uniform highp usampler2D uAux0;\n"
                                             "out vec2 vUV; out vec4 vColor; out float vDepth; out vec2 vFog;\n"
                                             "out vec2 vRaster; out float vRasterW; flat out vec4 vClip; flat out uvec4 vPrimitive; flat out uvec3 vSample;\n"
                                             "void main() {\n"
                                             "    vSample=uvec3(0u);\n"
                                             "    uint vertex=uint(gl_VertexID),kind=uint(uDraw[6].w),columns=uint(uDraw[6].z);\n"
                                             "    vec2 corner=vec2(float(vertex&1u),float((vertex&3u)>>1u));\n"
                                             "    bool ball=uDraw[11].x>0.0; float tileSize=ball?32.0:64.0;\n"
                                             "    float sine=sin(uDraw[11].y),cosine=cos(uDraw[11].y);\n"
                                             "    vec3 anchor=ball?vec3(uDraw[5].x/4096.0-sine*6656.0,256.0,uDraw[5].z/4096.0+cosine*6656.0):\n"
                                             "        vec3(uDraw[5].x,0.0,2500.0);\n"
                                             "    vec3 camera=vec3(dot(uDraw[1].xyz,anchor)+uDraw[1].w,\n"
                                             "        dot(uDraw[2].xyz,anchor)+uDraw[2].w,dot(uDraw[3].xyz,anchor)+uDraw[3].w);\n"
                                             "    float factor=camera.z<=uDraw[4].w?2.0:uDraw[4].x/camera.z;\n"
                                             "    float anchorY=uDraw[4].z+camera.y*factor;\n"
                                             "    float scroll=dot(uDraw[1].xyz,uDraw[5].xyz)/uDraw[5].w;\n"
                                             "    if (ball) {\n"
                                             "        vec3 rotated=vec3(dot(uDraw[1].xyz,uDraw[5].xyz),dot(uDraw[2].xyz,uDraw[5].xyz),dot(uDraw[3].xyz,uDraw[5].xyz));\n"
                                             "        scroll=(rotated.x*cosine+rotated.z*sine)/uDraw[5].w+uDraw[11].z;\n"
                                             "    }\n"
                                             "    float offset=mod(scroll,uDraw[6].x*tileSize),original=floor(offset/tileSize);\n"
                                             "    float first=floor((offset+uDraw[0].x-uDraw[9].x)/tileSize);\n"
                                             "    float column=first+float((vertex/4u)%columns),row=float((vertex/4u)/columns);\n"
                                             "    float wrapped=mod(column+(ball?uDraw[11].w:0.0),uDraw[6].x),tangent=uDraw[7].y/uDraw[7].x;\n"
                                             "    vec2 position=vec2(column*64.0-offset,anchorY-uDraw[6].y*64.0+row*64.0+\n"
                                             "        (184.0+mod(offset,192.0))*tangent-192.0*tangent*(floor(column/3.0)-floor(original/3.0)));\n"
                                             "    if (ball) position=vec2(column*32.0-offset,anchorY-uDraw[6].y*32.0+row*32.0);\n"
                                             "    bool visible=true; uint flags=4u;\n"
                                             "    uvec4 tile=texelFetch(uAux0,ivec2(int(wrapped),int(row)),0);\n"
                                             "    vUV=vec2(float((tile.x&3u)<<6u),float((tile.x<<4u)&192u))+corner*64.0;\n"
                                             "    if (ball) vUV=vec2(float((tile.x&7u)<<5u),float((tile.x<<2u)&224u))+corner*32.0;\n"
                                             "    vec2 imageOrigin=vUV-corner*tileSize; vSample=uvec3(uint(imageOrigin.x)|uint(imageOrigin.y)<<8u,uint(tileSize-1.0)|uint(tileSize-1.0)<<8u,1u);\n"
                                             "    vColor=vec4(1.0);\n"
                                             "    if (kind==1u) {\n"
                                             "        position=vec2(0.0,20.0)+corner*vec2(272.0,100.0);\n"
                                             "        if (uDraw[7].w>0.0) position=vec2(uDraw[0].x-uDraw[9].x,20.0)+\n"
                                             "            corner*vec2(uDraw[0].z,max(anchorY-16.0,0.0));\n"
                                             "        flags=0u; vColor=vec4(0.0,0.0,0.0,1.0);\n"
                                             "        if (ball) {\n"
                                             "            position=vec2(uDraw[0].x-uDraw[9].x,uDraw[12].x)+corner*\n"
                                             "                vec2(uDraw[0].z,mod(min(anchorY-uDraw[6].y*32.0,uDraw[12].y),512.0));\n"
                                             "            vColor=vec4(33.0/255.0,58.0/255.0,148.0/255.0,1.0);\n"
                                             "        }\n"
                                             "    } else if (kind==3u) {\n"
                                             "        visible=row==uDraw[6].y-1.0 && wrapped==0.0;\n"
                                             "        position+=vec2(corner.x*64.0,64.0+corner.y*32.0);\n"
                                             "        flags=0u; vColor=vec4(0.0,0.0,0.0,1.0);\n"
                                             "    } else position+=corner*tileSize;\n"
                                             "    position+=uDraw[9].xy; vec2 clip=(position-uDraw[0].xy)/uDraw[0].zw;\n"
                                             "    gl_Position=visible?vec4(clip.x*2.0-1.0,1.0-clip.y*2.0,0.0,1.0):vec4(2.0,2.0,0.0,1.0);\n"
                                             "    vDepth=0.0; vFog=vec2(0.0); vRaster=position; vRasterW=1.0; vClip=uDraw[8];\n"
                                             "    vPrimitive=uvec4((tile.x>>8u)&31u,tile.y,uint(uDraw[9].z),flags|(uint(uDraw[9].w)<<4u));\n"
                                             "}\n";

#define HD_ORDERING_FRAGMENT_SOURCE(DEPTH, RESOLVE) \
    "in vec2 vRaster; in float vRasterW; flat in vec4 vClip; flat in uvec4 vPrimitive; flat in uvec3 vSample;\n" \
    "#define VID_PSX_ADDRESS hdPsxAddress\n" \
    "ivec2 hdPsxAddress(ivec2 pixel,ivec4 region,uint repeatAxes);\n" VID_PSX_SAMPLING_GLSL "ivec2 hdPsxAddress(ivec2 pixel,ivec4 region,uint repeatAxes) {\n" \
    "    uvec2 uv=uvec2(vidPsxAddress(pixel,region,repeatAxes));uint window=vPrimitive.z;\n" \
    "    uvec2 mask=uvec2(window,window>>5u)&31u,offset=uvec2(window>>10u,window>>15u)&mask;\n" \
    "    return clamp(ivec2(((uv&~(mask<<3u))|(offset<<3u))&255u),region.xy,region.xy+region.zw-1);\n" \
    "}\n" \
    "uint vidPsxWord(ivec2 address) {\n" \
    "    uvec4 c = uvec4(round(texelFetch(uTex, address, 0) * vec4(31.0,31.0,31.0,1.0)));\n" \
    "    return c.r | (c.g << 5) | (c.b << 10) | (c.a << 15);\n" \
    "}\n" \
    "void main() {\n" DEPTH "    vec2 raster = vRaster/vRasterW;\n" \
    "    if (any(lessThan(raster, vClip.xy)) || any(greaterThanEqual(raster, vClip.zw))) discard;\n" \
    "    if ((vPrimitive.w & 64u) != 0u) {\n" \
    "        vec2 uv = (raster - vClip.xy) / (vClip.zw - vClip.xy);\n" \
    "        outColor = vec4(texture(uTex, vec2(uv.x, 1.0 - uv.y)).rgb, 1.0);\n" \
    "        return;\n" \
    "    }\n" \
    "    vec4 color = vColor;\n" \
    "    if ((vPrimitive.w & 4u) != 0u) {\n" \
    "        uint window = vPrimitive.z;\n" \
    "        uvec2 mask = uvec2(window, window >> 5) & 31u;\n" \
    "        uvec2 offset = uvec2(window >> 10, window >> 15) & mask;\n" \
    "        uvec2 uv = (uvec2(ivec2(floor(vUV))) & ~(mask << 3)) | (offset << 3);\n" \
    "        uint word = vidPsxDecode(vPrimitive.x, vPrimitive.y, ivec2(uv & 255u));\n" \
    "        vec4 texel = vidPsxColor(word, (vPrimitive.w >> 4) & 3u, false);\n" \
    "        if (texel.a == 0.0) discard;\n" \
    "        if ((vSample.z&1u)!=0u) {\n" \
    "            ivec2 origin=ivec2(vSample.x&255u,vSample.x>>8u),extent=ivec2(vSample.y&255u,vSample.y>>8u)+1;\n" \
    "            texel=vidPsxFilter(vUV-vec2(origin),vPrimitive.x,vPrimitive.y,ivec4(origin,extent),(vSample.z>>1u)&3u,(vPrimitive.w>>4u)&3u,false);\n" \
    "            if(texel.a==0.0) discard;\n" \
    "        }\n" \
    "        color.rgb *= texel.rgb;\n" \
    "    }\n" RESOLVE "    outColor = color;\n" \
    "}\n"

static const char hd_ordering_fragment_shader[] = HD_ORDERING_FRAGMENT_SOURCE("", "");

static const char hd_actor_depth_fragment_shader[] = "flat in vec4 vActorFace;\n" HD_ORDERING_FRAGMENT_SOURCE("    if (vActorFace.w<0.5) discard;\n"
                                                                                                              "    float z=max(vDepth-vActorFace.z*16.0,vActorFace.x);\n"
                                                                                                              "    gl_FragDepth=clamp(vActorFace.y*(z-vActorFace.x)/(z*(vActorFace.y-vActorFace.x)),0.0,1.0);\n",
                                                                                                              "");

static const char hd_character_shadow_fragment_shader[] = HD_ORDERING_FRAGMENT_SOURCE("", "");

static const char hd_shadowed_floor_fragment_shader[] = VID_SHADOW_SAMPLING_GLSL "in vec3 vWorld;uniform vec4 uDraw[15];uniform highp sampler2DArrayShadow uAux1;\n"
                                                                                 "float characterVisibility(){\n"
                                                                                 "    vec3 shadow=vec3(dot(uDraw[11].xyz,vWorld)+uDraw[11].w,dot(uDraw[12].xyz,vWorld)+uDraw[12].w,dot(uDraw[13].xyz,vWorld)+uDraw[13].w);\n"
                                                                                 "    vec2 gradient=vidShadowGradient(dFdx(shadow),dFdy(shadow));\n"
                                                                                 "    float guard=2.0/512.0;\n"
                                                                                 "    if(uDraw[14].w==0.0||any(lessThanEqual(shadow,vec3(guard,guard,0.0)))||any(greaterThanEqual(shadow,vec3(1.0-guard,1.0-guard,1.0))))return 1.0;\n"
                                                                                 "    shadow.z-=1.0/16777215.0;\n"
                                                                                 "    return vidShadowTent3Array(uAux1,shadow,0.0,vec2(1.0/512.0),gradient);\n"
                                                                                 "}\n" HD_ORDERING_FRAGMENT_SOURCE("    float floorVisibility=characterVisibility();\n", "    color.rgb=mix(uDraw[14].rgb,color.rgb,1.0-uDraw[14].w*(1.0-floorVisibility));\n");

#undef HD_ORDERING_FRAGMENT_SOURCE

void hd_free(void)
{
    hd_clear_world_bank(0);
    hd_clear_world_bank(1);
    hd_forget_stage();
    gpu_set_linked_tag_observer(NULL, NULL);
    hd_reset_snapshots();
    for (uint32 actor = 0; actor < HD_ACTORS; ++actor)
        hd_forget_actor(actor);
    while (hd_actor_free_expressions)
    {
        HD_ACTOR_EXPRESSION *expression = hd_actor_free_expressions;

        hd_actor_free_expressions = expression->next;
        free(expression->influences);
        free(expression);
    }
    while (hd_actor_free_poses)
    {
        HD_ACTOR_SOURCE_POSE *pose = hd_actor_free_poses;

        hd_actor_free_poses = pose->next;
        free(pose);
    }
    hd_release_stage_mesh(hd_stage_mesh);
    hd_stage_mesh = NULL;
    for (uint32 layer = 0; layer < 2; ++layer)
        for (uint32 mask = 0; mask < HD_MASK_COUNT; ++mask)
        {
            vid_mat_free(hd_stage_materials[layer][mask]);
            hd_stage_materials[layer][mask] = NULL;
        }
    vid_shader_free(hd_stage_shader);
    hd_stage_shader = NULL;
    gpu_set_vram_barrier(NULL);
    gpu_render_list_free(hd_software_capture);
    hd_software_capture = NULL;
    for (uint32 i = 0; i < hd_software_capacity; ++i)
        gpu_render_list_free(hd_software[i].list);
    free(hd_software);
    hd_software = NULL;
    hd_software_head = 0;
    hd_software_count = 0;
    hd_software_capacity = 0;
    free(hd_recovery_packets);
    hd_recovery_packets = NULL;
    hd_recovery_packet_capacity = 0;
    for (uint32 i = 0; i < 2; ++i)
    {
        free(hd_wide_ordering[i].packets);
        hd_wide_ordering[i] = (HD_WIDE_ORDERING){0};
        hd_actor_clear_faces(&hd_actor_faces[i]);
        free(hd_actor_faces[i].data);
        hd_actor_faces[i] = (HD_ACTOR_FACES){0};
        free(hd_ordering[i].glyphs);
        vid_mesh_free(hd_ordering[i].glyph_mesh);
        vid_index_free(hd_ordering[i].glyph_indices);
        for (uint32 mask = 0; mask < HD_MASK_COUNT; ++mask)
            for (uint32 blend = 0; blend < HD_BLEND_COUNT; ++blend)
                vid_mat_free(hd_ordering[i].glyph_materials[mask][blend]);
        free(hd_ordering[i].data);
        for (uint32 mask = 0; mask < HD_MASK_COUNT; ++mask)
            for (uint32 blend = 0; blend < HD_BLEND_COUNT; ++blend)
            {
                vid_mat_free(hd_ordering[i].actor_materials[mask][blend]);
                for (uint32 actor = 0; actor < HD_ACTORS; ++actor)
                {
                    vid_mat_free(hd_ordering[i].indexed_actor_materials[actor][mask][blend]);
                    vid_mat_free(hd_ordering[i].shadow_materials[actor][mask][blend]);
                }
            }
        for (uint32 actor = 0; actor < HD_ACTORS; ++actor)
            vid_mat_free(hd_ordering[i].caster_materials[actor]);
        vid_tex_free(hd_ordering[i].actor_leaves);
        vid_tex_free(hd_ordering[i].actor_pose_image);
        vid_tex_free(hd_ordering[i].actor_color_image);
        free(hd_ordering[i].actor_colors.pairs);
        free(hd_ordering[i].actor_colors.lookup);
        vid_index_free(hd_ordering[i].actor_indices);
        for (uint32 actor = 0; actor < HD_ACTORS; ++actor)
            vid_tex_free(hd_ordering[i].actor_bindings[actor]);
        for (uint32 layer = 0; layer < 2; ++layer)
            for (uint32 mask = 0; mask < HD_MASK_COUNT; ++mask)
                vid_mat_free(hd_ordering[i].ball_materials[layer][mask]);
        vid_mesh_free(hd_ordering[i].effect_mesh);
        vid_index_free(hd_ordering[i].effect_indices);
        vid_tex_free(hd_ordering[i].effect_pose_image);
        for (uint32 mask = 0; mask < HD_MASK_COUNT; ++mask)
            for (uint32 blend = 0; blend < HD_BLEND_COUNT; ++blend)
                for (uint32 layer = 0; layer < 2; ++layer)
                    vid_mat_free(hd_ordering[i].effect_materials[layer][mask][blend]);
        hd_release_floor_asset(hd_ordering[i].floor_asset);
        hd_ordering[i].floor_asset = NULL;
        free(hd_ordering[i].actor_geometries.pairs);
        free(hd_ordering[i].actor_geometries.lookup);
        for (uint32 mask = 0; mask < HD_MASK_COUNT; ++mask)
            vid_mat_free(hd_ordering[i].force_materials[mask]);
        free(hd_ordering[i].actor_vertices.pairs);
        free(hd_ordering[i].actor_vertices.lookup);
        free(hd_ordering[i].actor_poses.pairs);
        free(hd_ordering[i].actor_poses.lookup);
        free(hd_ordering[i].actor_skeletons.pairs);
        free(hd_ordering[i].actor_skeletons.lookup);
        vid_tex_free(hd_ordering[i].actor_skeleton_image);
        free(hd_ordering[i].shadow_bounds);
        memset(&hd_ordering[i], 0, sizeof(hd_ordering[i]));
    }
    vid_mesh_free(hd_ball_model_mesh);
    vid_index_free(hd_ball_model_indices);
    vid_tex_free(hd_ball_model_points);
    vid_shader_free(hd_glyph_shader);
    hd_glyph_shader = NULL;
    free(hd_glyph_sources);
    hd_glyph_sources = NULL;
    hd_glyph_source_capacity = hd_glyph_source_count = hd_glyph_source_dead = 0;
    vid_shader_free(hd_ball_model_shader);
    hd_ball_model_mesh = NULL;
    hd_ball_model_indices = NULL;
    hd_ball_model_points = NULL;
    hd_ball_model_shader = NULL;
    vid_shader_free(hd_effect_shader);
    hd_effect_shader = NULL;
    vid_shader_free(hd_actor_shader);
    hd_actor_shader = NULL;
    hd_release_force_asset(hd_force_asset);
    hd_force_asset = NULL;
    vid_mesh_free(hd_force_mesh);
    vid_index_free(hd_force_indices);
    hd_force_mesh = NULL;
    hd_force_indices = NULL;
    hd_force_mesh_tiles = 0;
    vid_shader_free(hd_force_shader);
    hd_force_shader = NULL;
    for (uint32 shadow = 0; shadow < 2; ++shadow)
    {
        vid_shader_free(hd_floor_shader[shadow]);
        hd_floor_shader[shadow] = NULL;
    }
    vid_shader_free(hd_character_shadow_shader);
    hd_character_shadow_shader = NULL;
    vid_target_free(hd_character_shadow);
    hd_character_shadow = NULL;
    vid_tex_free(hd_floor_curve);
    hd_floor_curve = NULL;
    hd_floor_curve_ready = 0;
    for (uint32 mask = 0; mask < HD_MASK_COUNT; ++mask)
    {
        for (uint32 shadow = 0; shadow < 2; ++shadow)
        {
            vid_mat_free(hd_floor_materials[shadow][mask]);
            hd_floor_materials[shadow][mask] = NULL;
        }
    }
    vid_shader_free(hd_indexed_actor_shader);
    hd_indexed_actor_shader = NULL;
    for (uint32 actor = 0; actor < HD_ACTORS; ++actor)
    {
        vid_mesh_free(hd_actor_geometry[actor]);
        hd_actor_geometry[actor] = NULL;
        hd_actor_geometry_count[actor] = hd_actor_geometry_capacity[actor] = 0;
        while (hd_actor_free_vertices[actor])
        {
            HD_ACTOR_POINT_BLOCK *block = hd_actor_free_vertices[actor];

            hd_actor_free_vertices[actor] = block->next;
            free(block);
        }
    }
    for (uint32 actor = 0; actor < HD_ACTORS; ++actor)
        for (uint32 bone = 0; bone < 18; ++bone)
        {
            hd_actor_release_program(hd_aux_programs[actor][bone]);
            hd_aux_programs[actor][bone] = NULL;
        }
    vid_tex_free(hd_actor_points_image);
    hd_actor_points_image = NULL;
    hd_actor_points_count = hd_actor_points_capacity = 0;
    while (hd_actor_free_points)
    {
        HD_ACTOR_POINT_BLOCK *block = hd_actor_free_points;

        hd_actor_free_points = block->next;
        free(block);
    }
    free(hd_actor_match_slots);
    free(hd_actor_matched);
    hd_actor_match_slots = NULL;
    hd_actor_matched = NULL;
    hd_actor_match_capacity = 0;
    hd_current_wide = NULL;
    free(hd_packet_sources);
    hd_packet_sources = NULL;
    hd_packet_source_capacity = 0;
    free(hd_ordering_ranges);
    hd_ordering_ranges = NULL;
    hd_ordering_range_capacity = 0;
    vid_mesh_free(hd_ordering_mesh);
    hd_ordering_mesh = NULL;
    hd_ordering_mesh_capacity = 0;
    for (uint32 mask = 0; mask < HD_MASK_COUNT; ++mask)
    {
        for (uint32 blend = 0; blend < HD_BLEND_COUNT; ++blend)
        {
            vid_mat_free(hd_ordering_materials[mask][blend]);
            hd_ordering_materials[mask][blend] = NULL;
        }
    }
    vid_mat_free(hd_retained_ui_material);
    hd_retained_ui_material = NULL;
    vid_target_free(hd_retained_ui_target);
    hd_retained_ui_target = NULL;
    vid_mesh_free(hd_retained_ui_mesh);
    hd_retained_ui_mesh = NULL;
    hd_retained_ui_ready = 0;
    hd_retained_ui_mesh_stale = 0;
    vid_target_free(hd_masked_target);
    hd_masked_target = NULL;
    vid_shader_free(hd_ordering_shader);
    hd_ordering_shader = NULL;
    free(hd_texture_images);
    hd_texture_images = NULL;
    hd_texture_image_count = hd_texture_image_capacity = 0;
    vid_tex_free(hd_vram);
    hd_vram = NULL;
    hd_vram_version = 0;
}

static VID_MATERIAL *hd_create_ordering_material(VID_TEXTURE *texture, uint32 blend, uint32 mask)
{
    VID_MATERIAL *material;
    VID_MATERIAL_DATA *data;

    if (!hd_ordering_shader)
        hd_ordering_shader = vid_shader_create(hd_ordering_vertex_shader, hd_ordering_fragment_shader);
    if (!hd_ordering_shader)
        return NULL;
    material = vid_mat_create();
    if (!material)
        return NULL;
    data = vid_mat_data(material);
    data->shader = hd_ordering_shader;
    data->texture = texture;
    data->blend = blend;
    data->mask = mask;
    vid_mat_commit(material);
    return material;
}

static VID_MATERIAL *hd_ordering_material(uint32 blend, uint32 mask)
{
    VID_MATERIAL **material = &hd_ordering_materials[mask][blend];

    if (!*material)
        *material = hd_create_ordering_material(hd_vram, blend, mask);
    return *material;
}

static void hd_ordering_vertex(VID_VERTEX3D *output, const GpuDrawPrimitive *draw, const GpuDrawVertex *vertex, float texel_offset, float alpha, uint32 stp)
{
    float r = (float)((vertex->rgb >> 16) & 255);
    float g = (float)((vertex->rgb >> 8) & 255);
    float b = (float)(vertex->rgb & 255);

    if (draw->flags & GPU_DRAW_TEXTURE)
    {
        if (draw->flags & GPU_DRAW_RAW)
            r = g = b = 128.0f;
        r /= 128.0f;
        g /= 128.0f;
        b /= 128.0f;
    }
    else
    {
        r /= 255.0f;
        g /= 255.0f;
        b /= 255.0f;
    }
    *output = (VID_VERTEX3D){
        .pos = {(float)vertex->x, (float)vertex->y, 0.0f, 1.0f},
        .uv = {vertex->u + texel_offset, vertex->v + texel_offset},
        .color = {r, g, b, alpha},
        .n = {(float)draw->clip[0], (float)draw->clip[1], (float)draw->clip[2], (float)draw->clip[3]},
        .extra = {(float)draw->page, (float)draw->clut, (float)draw->texture_window, (float)((draw->flags & ((uint32)GPU_DRAW_TEXTURE | HD_DRAW_RETAINED_COLOR)) | (stp << 4))},
    };
}

static uint32 hd_line_steps(const GpuDrawPrimitive *draw)
{
    sint32 dx = abs(draw->vertex[1].x - draw->vertex[0].x);
    sint32 dy = abs(draw->vertex[1].y - draw->vertex[0].y);

    return (uint32)(dx > dy ? dx : dy);
}

static uint32 hd_line_color(uint32 first, uint32 last, uint32 step, uint32 steps)
{
    uint32 result = 0;

    if (!steps)
        return first;
    for (uint32 shift = 0; shift < 24; shift += 8)
    {
        uint32 a = (first >> shift) & 255;
        uint32 b = (last >> shift) & 255;

        result |= ((a * (steps - step) + b * step) / steps) << shift;
    }
    return result;
}

static uint32 hd_ordering_pack(VID_VERTEX3D *output, const HD_ORDERED_DRAW *item, float alpha, uint32 stp, const HD_ORDERING_SNAPSHOT *ordering)
{
    static const uint8 corners[6] = {0, 1, 2, 1, 3, 2};
    const GpuDrawPrimitive *draw = &item->primitive;
    uint32 count = 0;

    if (draw->count == 2)
    {
        GpuDrawVertex point = draw->vertex[0];
        const GpuDrawVertex *last = &draw->vertex[1];
        sint32 dx = abs(last->x - point.x), dy = -abs(last->y - point.y);
        sint32 sx = point.x < last->x ? 1 : -1, sy = point.y < last->y ? 1 : -1;
        sint32 error = dx + dy;
        uint32 steps = hd_line_steps(draw);

        for (uint32 step = 0; step <= steps; ++step)
        {
            if (step || !(draw->flags & GPU_DRAW_JOINED))
            {
                point.rgb = hd_line_color(draw->vertex[0].rgb, last->rgb, step, steps);
                for (uint32 i = 0; i < 6; ++i)
                {
                    GpuDrawVertex corner = point;

                    corner.x += corners[i] & 1;
                    corner.y += corners[i] >> 1;
                    hd_ordering_vertex(&output[count++], draw, &corner, 0.0f, alpha, stp);
                }
            }
            sint32 decision = 2 * error;
            if (decision >= dy)
            {
                error += dy;
                point.x += sx;
            }
            if (decision <= dx)
            {
                error += dx;
                point.y += sy;
            }
        }
    }
    else
    {
        float texel_offset = draw->count == 3 ? 0.5f : 0.0f;

        count = draw->count == 3 ? 3 : 6;
        for (uint32 i = 0; i < count; ++i)
        {
            hd_ordering_vertex(&output[i], draw, &draw->vertex[corners[i]], texel_offset, alpha, stp);
            if (item->native_actor)
            {
                const HD_ACTOR_GPU_PAIR *binding = &ordering->actor_vertices.pairs[item->actor_vertex[i]];

                output[i].pos[0] = (float)binding->first;
                output[i].pos[1] = (float)binding->count;
                output[i].pos[2] = (float)item->native_offset[0];
                output[i].pos[3] = (float)item->native_offset[1];
                if (item->native_lighting && !(draw->flags & GPU_DRAW_RAW))
                {
                    output[i].color[0] = (float)item->actor_color[i];
                    output[i].color[1] = -1.0f;
                }
            }
        }
    }
    return count;
}

static sint32 hd_draw_retained_ui(const float *view)
{
    if (!hd_retained_ui_material)
        hd_retained_ui_material = hd_create_ordering_material(vid_target_texture(hd_retained_ui_target), VID_BLEND_NONE, 0);
    if (!hd_retained_ui_mesh)
        hd_retained_ui_mesh = vid_mesh_create_3d(6);
    if (!hd_retained_ui_material || !hd_retained_ui_mesh)
        return 0;
    if (hd_retained_ui_mesh_stale)
    {
        const PSX_RECT *rect = &hd_retained_ui_rect;
        sint32 x = rect->x, y = rect->y, w = rect->w, h = rect->h;
        const HD_ORDERED_DRAW band = {
            .primitive =
                {
                            .vertex = {{.x = x, .y = y}, {.x = x + w, .y = y}, {.x = x, .y = y + h}, {.x = x + w, .y = y + h}},
                            .clip = {x, y, x + w, y + h},
                            .count = 4,
                            .flags = HD_DRAW_RETAINED_COLOR,
                            },
        };

        hd_ordering_pack(vid_mesh_data_3d(hd_retained_ui_mesh), &band, 1.0f, 0, NULL);
        vid_mesh_commit(hd_retained_ui_mesh);
        hd_retained_ui_mesh_stale = 0;
    }
    vid_uniforms(view, 1);
    return vid_draw(hd_retained_ui_mesh, 0, 6, hd_retained_ui_material);
}

static void hd_ordering_append_range(uint32 *ranges, uint32 first, uint32 count, uint32 blend, uint32 mask, sint32 actor)
{
    if (!count)
        return;
    if (*ranges && !hd_ordering_ranges[*ranges - 1].native_stage && !hd_ordering_ranges[*ranges - 1].native_floor && !hd_ordering_ranges[*ranges - 1].native_force && !hd_ordering_ranges[*ranges - 1].native_effect && !hd_ordering_ranges[*ranges - 1].native_ball && !hd_ordering_ranges[*ranges - 1].native_glyph && hd_ordering_ranges[*ranges - 1].native_actor == actor && hd_ordering_ranges[*ranges - 1].blend == blend && hd_ordering_ranges[*ranges - 1].mask == mask)
        hd_ordering_ranges[*ranges - 1].count += count;
    else
        hd_ordering_ranges[(*ranges)++] = (HD_ORDERING_RANGE){.first = first, .count = count, .blend = blend, .mask = mask, .native_actor = actor};
}

static sint32 hd_ordering_splits_stp(const GpuDrawPrimitive *draw, sint32 mask_test)
{
    return (draw->flags & GPU_DRAW_TEXTURE) && ((draw->flags & GPU_DRAW_BLEND) || (mask_test && !(draw->mask & 1)));
}

static void hd_view_rotation(const MATRIXF *source, QUATF *rotation)
{
    MATRIXF normalized = *source;

    for (uint32 column = 0; column < 3; ++column)
    {
        VECTORF axis = {source->m[0][column], source->m[1][column], source->m[2][column]};

        NormalizeVectorf(&axis, &axis);
        normalized.m[0][column] = axis.vx;
        normalized.m[1][column] = axis.vy;
        normalized.m[2][column] = axis.vz;
    }
    MatrixQuatf(&normalized, rotation);
}

static MATRIXF hd_interpolate_transform(const MATRIXF poses[2], float phase)
{
    MATRIXF view = poses[1];
    QUATF previous, current, rotation;
    MATRIXF a = {0}, b = {0}, inverse = {0}, old_residual = {0}, residual = {0};

    if (phase >= 1.0f)
        return view;
    if (phase <= 0.0f)
        return poses[0];
    hd_view_rotation(&poses[0], &previous);
    hd_view_rotation(&poses[1], &current);
    QuatMatrixf(&previous, &a);
    QuatMatrixf(&current, &b);
    TransposeMatrixf(&a, &inverse);
    MulMatrix0f(&inverse, &poses[0], &old_residual);
    TransposeMatrixf(&b, &inverse);
    MulMatrix0f(&inverse, &poses[1], &residual);
    SlerpQuatf(&previous, &current, phase, &rotation);
    QuatMatrixf(&rotation, &a);
    // retain scale and shear separately from the interpolated rotation
    for (uint32 row = 0; row < 3; ++row)
        for (uint32 column = 0; column < 3; ++column)
            residual.m[row][column] = old_residual.m[row][column] + (residual.m[row][column] - old_residual.m[row][column]) * phase;
    MulMatrix0f(&a, &residual, &view);
    for (uint32 axis = 0; axis < 3; ++axis)
        view.t[axis] = poses[0].t[axis] + (poses[1].t[axis] - poses[0].t[axis]) * phase;
    return view;
}

static HD_VIEW_POSE hd_interpolate_view(const HD_VIEW_POSE poses[2], float phase)
{
    HD_VIEW_POSE view = poses[1];

    if (poses[0].focal <= 0.0f || phase >= 1.0f)
        return view;
    if (phase <= 0.0f)
        return poses[0];
    MATRIXF transforms[2] = {poses[0].transform, poses[1].transform};

    view.transform = hd_interpolate_transform(transforms, phase);
    view.focal = poses[0].focal + (view.focal - poses[0].focal) * phase;
    view.center_x = poses[0].center_x + (view.center_x - poses[0].center_x) * phase;
    view.center_y = poses[0].center_y + (view.center_y - poses[0].center_y) * phase;
    view.near_z = poses[0].near_z + (view.near_z - poses[0].near_z) * phase;
    return view;
}

static sint32 hd_actor_prepare_skeletons(HD_ORDERING_SNAPSHOT *ordering)
{
    ordering->actor_skeletons.count = 0;
    if (ordering->actor_skeletons.lookup)
        memset(ordering->actor_skeletons.lookup, 0, ordering->actor_skeletons.capacity * sizeof(uint32));
    for (uint32 i = 0; i < ordering->actor_poses.count; ++i)
    {
        const HD_ACTOR_SOURCE_POSE *before = ordering->actor_poses.pairs[i].before;
        const HD_ACTOR_SOURCE_POSE *current = ordering->actor_poses.pairs[i].current;

        if (!current->view.native_actor)
            continue;
        const HD_NATIVE_SKELETON_CAPTURE *old = before->view.skeleton ? before->view.skeleton : current->view.skeleton;

        if (!current->view.skeleton || hd_actor_pair(&ordering->actor_skeletons, old, current->view.skeleton) == UINT32_MAX)
            return 0;
    }
    for (uint32 i = 0; i < ordering->actor_colors.count; ++i)
    {
        const HD_ACTOR_LIGHT_SOURCE *before = &ordering->actor_colors.pairs[i].sources[0];
        const HD_ACTOR_LIGHT_SOURCE *current = &ordering->actor_colors.pairs[i].sources[1];

        if (current->skeleton && hd_actor_pair(&ordering->actor_skeletons, before->skeleton ? before->skeleton : current->skeleton, current->skeleton) == UINT32_MAX)
            return 0;
    }
    uint32 count = ordering->actor_skeletons.count;

    if (count > UINT32_MAX / 240 || !hd_actor_data_image(&ordering->actor_skeleton_image, &ordering->actor_skeleton_capacity, count * 240))
        return 0;
    float *data = (float *)vid_tex_data(ordering->actor_skeleton_image);

    for (uint32 i = 0; i < count; ++i)
    {
        const HD_NATIVE_SKELETON_CAPTURE *capture[2] = {ordering->actor_skeletons.pairs[i].before, ordering->actor_skeletons.pairs[i].current};

        for (uint32 endpoint = 0; endpoint < 2; ++endpoint)
            for (uint32 transform = 0; transform < 24; ++transform)
            {
                const HD_NATIVE_SKELETON *source = &capture[endpoint]->source;
                const HD_NATIVE_SKELETON *now = &capture[1]->source;
                uint32 bone = transform >= 2 ? transform - 2 : 0;

                if (transform >= 2 && (!(source->bones & ((uint32)1 << bone)) || source->parent[bone] != now->parent[bone]))
                    source = now;
                const MATRIXF *matrix = transform == 0 ? &source->root : transform == 1 ? &source->camera : &source->local[bone];
                MATRIXF replay_matrix;

                const HD_NATIVE_SKELETON *previous_source = &capture[0]->source;

                if (!endpoint && now->replay_valid && transform != 1 && (transform == 0 || ((previous_source->bones & ((uint32)1 << bone)) && previous_source->parent[bone] == now->parent[bone])))
                {
                    replay_matrix = transform == 0 ? now->replay_root : now->replay_local[bone];
                    if (transform == 0)
                        memcpy(replay_matrix.t, matrix->t, sizeof(replay_matrix.t));
                    matrix = &replay_matrix;
                }
                QUATF rotation;
                MATRIXF basis, inverse, residual;
                float record[5][4] = {
                    {0},
                };

                hd_view_rotation(matrix, &rotation);
                QuatMatrixf(&rotation, &basis);
                TransposeMatrixf(&basis, &inverse);
                MulMatrix0f(&inverse, matrix, &residual);
                memcpy(record[0], &rotation, sizeof(rotation));
                for (uint32 row = 0; row < 3; ++row)
                {
                    for (uint32 column = 0; column < 3; ++column)
                        record[row + 1][column] = residual.m[row][column];
                    record[4][row] = matrix->t[row];
                }
                record[4][3] = transform >= 2 ? (float)now->parent[bone] : -1.0f;
                if (!transform)
                {
                    record[1][3] = now->replay_valid ? 0.5f : 1.0f;
                    record[2][3] = now->replay_valid ? now->replay_bias : 0.0f;
                }
                memcpy(data + (i * 240 + endpoint * 120 + transform * 5) * 4, record, sizeof(record));
            }
    }
    if (count)
        vid_tex_commit_rows(ordering->actor_skeleton_image, 0, (count * 240 + 255) / 256);
    return 1;
}

static void hd_actor_upload_poses(HD_ORDERING_SNAPSHOT *ordering, float phase)
{
    float *data = (float *)vid_tex_data(ordering->actor_pose_image);
    uint32 first = ordering->actor_pose_capacity, end = 0;

    for (uint32 i = 0; i < ordering->actor_poses.count; ++i)
    {
        const HD_ACTOR_GPU_PAIR *pair = &ordering->actor_poses.pairs[i];
        const HD_ACTOR_SOURCE_POSE *before = pair->before, *current = pair->current;
        HD_VIEW_POSE poses[2] = {before->view, current->view};
        HD_VIEW_POSE view = current->view.native_actor || before == current ? current->view : hd_interpolate_view(poses, phase);
        float record[5][4] = {
            {0},
        };

        if (current->view.native_actor)
        {
            const HD_NATIVE_SKELETON_CAPTURE *old = before->view.skeleton ? before->view.skeleton : current->view.skeleton;
            uint32 index = hd_actor_pair(&ordering->actor_skeletons, old, current->view.skeleton);

            if (index == UINT32_MAX || !current->view.skeleton)
                abort();
            record[4][0] = (float)(index + 1);
            record[4][1] = (float)current->view.bone;
        }
        for (uint32 row = 0; row < 3; ++row)
        {
            for (uint32 column = 0; column < 3; ++column)
                record[row][column] = view.transform.m[row][column];
            record[row][3] = view.transform.t[row];
        }
        record[3][0] = view.focal;
        record[3][1] = view.center_x;
        record[3][2] = view.center_y;
        record[3][3] = view.near_z;
        if (memcmp(data + i * 20, record, sizeof(record)))
        {
            memcpy(data + i * 20, record, sizeof(record));
            uint32 row = i * 5 / 256;

            if (row < first)
                first = row;
            uint32 last = (i * 5 + 4) / 256 + 1;

            if (last > end)
                end = last;
        }
    }
    if (first < end)
        vid_tex_commit_rows(ordering->actor_pose_image, first, end - first);
}

static void hd_actor_upload_lights(HD_ORDERING_SNAPSHOT *ordering, float phase)
{
    float *data = (float *)vid_tex_data(ordering->actor_color_image);
    uint32 first = ordering->actor_color_capacity, end = 0;

    for (uint32 i = 0; i < ordering->actor_colors.count; ++i)
    {
        const HD_ACTOR_LIGHT_SOURCE *before = &ordering->actor_colors.pairs[i].sources[0];
        const HD_ACTOR_LIGHT_SOURCE *current = &ordering->actor_colors.pairs[i].sources[1];
        float record[9][4] = {
            {(float)current->normal.vx, (float)current->normal.vy, (float)current->normal.vz, current->identity ? 1.0f : 0.0f},
        };
        MATRIXF light = {0};

        if (current->skeleton)
        {
            uint32 index = hd_actor_pair(&ordering->actor_skeletons, before->skeleton ? before->skeleton : current->skeleton, current->skeleton);

            if (index == UINT32_MAX)
                abort();
            record[8][0] = (float)(index + 1);
            record[8][1] = (float)current->bone;
            for (uint32 row = 0; row < 3; ++row)
                for (uint32 column = 0; column < 3; ++column)
                    light.m[row][column] = before->light_base.m[row][column] + (current->light_base.m[row][column] - before->light_base.m[row][column]) * phase;
        }
        else if (phase > 0.0f && phase < 1.0f && current->identity)
        {
            MATRIXF poses[2] = {0};
            MATRIXF base = {0};

            for (uint32 row = 0; row < 3; ++row)
                for (uint32 column = 0; column < 3; ++column)
                {
                    poses[0].m[row][column] = before->world.m[row][column];
                    poses[1].m[row][column] = current->world.m[row][column];
                    base.m[row][column] = before->light_base.m[row][column] + (current->light_base.m[row][column] - before->light_base.m[row][column]) * phase;
                }
            MATRIXF pose = hd_interpolate_transform(poses, phase);

            MulMatrix0f(&base, &pose, &light);
        }
        else
        {
            const MATRIXF *matrix = phase <= 0.0f ? &before->light : &current->light;

            for (uint32 row = 0; row < 3; ++row)
                for (uint32 column = 0; column < 3; ++column)
                    light.m[row][column] = matrix->m[row][column];
        }
        for (uint32 row = 0; row < 3; ++row)
        {
            float a = (float)((before->base >> (row * 8)) & 255);
            float b = (float)((current->base >> (row * 8)) & 255);

            record[1][row] = a + (b - a) * phase;
            for (uint32 column = 0; column < 3; ++column)
            {
                record[row + 2][column] = light.m[row][column];
                record[row + 5][column] = before->color.m[row][column] + (current->color.m[row][column] - before->color.m[row][column]) * phase;
            }
            record[row + 5][3] = (float)before->light.t[row] + ((float)current->light.t[row] - before->light.t[row]) * phase;
        }
        if (memcmp(data + i * 36, record, sizeof(record)))
        {
            memcpy(data + i * 36, record, sizeof(record));
            uint32 row = i * 9 / 256;

            if (row < first)
                first = row;
            uint32 last = (i * 9 + 8) / 256 + 1;

            if (last > end)
                end = last;
        }
    }
    if (first < end)
        vid_tex_commit_rows(ordering->actor_color_image, first, end - first);
}

static float hd_shadow_scale(const MATRIXF *matrix)
{
    MATRIXF transpose, gram;
    float maximum = 0.0f;

    TransposeMatrixf(matrix, &transpose);
    MulMatrix0f(&transpose, matrix, &gram);
    for (uint32 row = 0; row < 3; ++row)
    {
        float sum = fabsf(gram.m[row][0]) + fabsf(gram.m[row][1]) + fabsf(gram.m[row][2]);

        maximum = fmaxf(maximum, sum);
    }
    return sqrtf(maximum);
}

static sint32 hd_shadow_inverse(const MATRIXF *matrix, MATRIXF *inverse)
{
    VECTORF row[3], cross[3], translation;

    for (uint32 i = 0; i < 3; ++i)
        row[i] = (VECTORF){matrix->m[i][0], matrix->m[i][1], matrix->m[i][2]};
    OuterProductf(&row[1], &row[2], &cross[0]);
    OuterProductf(&row[2], &row[0], &cross[1]);
    OuterProductf(&row[0], &row[1], &cross[2]);
    float determinant = row[0].vx * cross[0].vx + row[0].vy * cross[0].vy + row[0].vz * cross[0].vz;

    if (fabsf(determinant) < 1e-8f)
        return 0;
    for (uint32 i = 0; i < 3; ++i)
        for (uint32 j = 0; j < 3; ++j)
            inverse->m[i][j] = ((float *)&cross[j])[i] / determinant;
    translation = (VECTORF){-matrix->t[0], -matrix->t[1], -matrix->t[2]};
    ApplyMatrixf(inverse, &translation, &translation);
    TransMatrixf(inverse, &translation);
    return 1;
}

static float hd_shadow_matrix_motion(const MATRIXF matrices[2], float phase)
{
    QUATF rotation[2];
    MATRIXF basis, inverse, residual[2];
    float difference = 0.0f;

    if (phase <= 0.0f)
        return 0.0f;
    for (uint32 endpoint = 0; endpoint < 2; ++endpoint)
    {
        hd_view_rotation(&matrices[endpoint], &rotation[endpoint]);
        QuatMatrixf(&rotation[endpoint], &basis);
        TransposeMatrixf(&basis, &inverse);
        MulMatrix0f(&inverse, &matrices[endpoint], &residual[endpoint]);
    }
    float cosine = fabsf(rotation[0].x * rotation[1].x + rotation[0].y * rotation[1].y + rotation[0].z * rotation[1].z + rotation[0].w * rotation[1].w);

    cosine = fminf(1.0f, cosine);
    for (uint32 row = 0; row < 3; ++row)
        for (uint32 column = 0; column < 3; ++column)
        {
            float delta = residual[1].m[row][column] - residual[0].m[row][column];

            difference += delta * delta;
        }
    return 2.0f * sinf(atan2f(sqrtf(fmaxf(0.0f, 1.0f - cosine * cosine)), cosine) * phase) * fmaxf(hd_shadow_scale(&matrices[0]), hd_shadow_scale(&matrices[1])) + phase * sqrtf(difference);
}

static float hd_shadow_translation_motion(const MATRIXF matrices[2], float phase)
{
    float squared = 0.0f;

    for (uint32 axis = 0; axis < 3; ++axis)
    {
        float delta = matrices[1].t[axis] - matrices[0].t[axis];

        squared += delta * delta;
    }
    return sqrtf(squared) * phase;
}

static float hd_shadow_native_bound(const HD_ACTOR_SOURCE_POSE *pose, const HD_NATIVE_SKELETON *old, const HD_NATIVE_SKELETON *now, float phase, VECTORF *center)
{
    float pose_phase = now->replay_valid ? phase * 0.5f + now->replay_bias : phase;
    uint32 endpoint = pose_phase > 0.5f;
    float fraction = endpoint ? 1.0f - pose_phase : pose_phase;
    MATRIXF roots[2] = {old->root, now->root};

    if (now->replay_valid)
        memcpy(roots[0].m, now->replay_root.m, sizeof(roots[0].m));
    MATRIXF base = roots[endpoint];
    float maximum_norm = fmaxf(hd_shadow_scale(&roots[0]), hd_shadow_scale(&roots[1]));
    float matrix_motion = hd_shadow_matrix_motion(roots, fraction);
    float translation_motion = hd_shadow_translation_motion(roots, endpoint ? 1.0f - phase : phase);
    uint32 chain[22], count = 0;
    sint32 bone = pose->view.bone;

    while (bone >= 0)
    {
        XASSERT(count < 22);
        chain[count++] = (uint32)bone;
        bone = now->parent[bone];
    }
    while (count)
    {
        bone = (sint32)chain[--count];
        MATRIXF local[2] = {old->local[bone], now->local[bone]};

        if (!(old->bones & ((uint32)1 << bone)) || old->parent[bone] != now->parent[bone])
            local[0] = local[1];
        else if (now->replay_valid)
            local[0] = now->replay_local[bone];
        const MATRIXF *at_base = &local[endpoint];
        float local_norm = fmaxf(hd_shadow_scale(&local[0]), hd_shadow_scale(&local[1]));
        float length = sqrtf(at_base->t[0] * at_base->t[0] + at_base->t[1] * at_base->t[1] + at_base->t[2] * at_base->t[2]);

        translation_motion += matrix_motion * length + maximum_norm * hd_shadow_translation_motion(local, fraction);
        matrix_motion = matrix_motion * local_norm + hd_shadow_scale(&base) * hd_shadow_matrix_motion(local, fraction);
        maximum_norm *= local_norm;
        CompMatrixf(&base, at_base, &base);
    }
    *center = (VECTORF){base.t[0], base.t[1], base.t[2]};
    return pose->radius * maximum_norm + translation_motion;
}

static void hd_shadow_product(float a, float b, float c, float d, float *low, float *high)
{
    *low = fminf(fminf(a * c, a * d), fminf(b * c, b * d));
    *high = fmaxf(fmaxf(a * c, a * d), fmaxf(b * c, b * d));
}

static sint32 hd_shadow_bounds(HD_ORDERING_SNAPSHOT *ordering, float phase, const MATRIXF *inverse, float minimum[3], float maximum[3])
{
    uint32 count = ordering->actor_poses.count;

    if (count > ordering->shadow_bound_capacity)
    {
        HD_SHADOW_BOUNDS *replacement = realloc(ordering->shadow_bounds, (size_t)count * sizeof(*replacement));

        if (!replacement)
            return 0;
        ordering->shadow_bounds = replacement;
        ordering->shadow_bound_capacity = count;
    }
    for (uint32 i = 0; i < count; ++i)
    {
        HD_ACTOR_GPU_PAIR *pair = &ordering->actor_poses.pairs[i];
        const HD_ACTOR_SOURCE_POSE *before = pair->before, *current = pair->current;
        HD_VIEW_POSE views[2] = {before->view, current->view};
        HD_VIEW_POSE view = current->view.native_actor ? current->view : hd_interpolate_view(views, phase);
        VECTORF center;
        float extent[3];

        if (current->view.skeleton)
        {
            const HD_NATIVE_SKELETON *now = &current->view.skeleton->source;
            const HD_NATIVE_SKELETON *old = before->view.skeleton ? &before->view.skeleton->source : now;
            MATRIXF cameras[2] = {old->camera, now->camera};
            VECTORF world_center;

            view.transform = hd_interpolate_transform(cameras, phase);
            HD_ACTOR_SOURCE_POSE bound_pose = *current;

            bound_pose.radius = fmaxf(before->radius, current->radius);
            float radius = hd_shadow_native_bound(&bound_pose, old, now, phase, &world_center);

            RotTransf(&view.transform, &world_center, &center);
            for (uint32 row = 0; row < 3; ++row)
            {
                const float *axis = view.transform.m[row];

                extent[row] = radius * sqrtf(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
            }
        }
        else
        {
            center = (VECTORF){view.transform.t[0], view.transform.t[1], view.transform.t[2]};
            for (uint32 row = 0; row < 3; ++row)
            {
                const float *axis = view.transform.m[row];

                extent[row] = fmaxf(before->radius, current->radius) * sqrtf(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
            }
        }
        HD_SHADOW_BOUNDS *bounds = &ordering->shadow_bounds[i];
        float zlow = center.vz - extent[2], zhigh = center.vz + extent[2];
        float scale_low = zhigh <= view.near_z ? 2.0f : view.focal / zhigh;
        float scale_high = zlow <= view.near_z ? 2.0f : view.focal / zlow;

        for (uint32 axis = 0; axis < 2; ++axis)
        {
            float origin = axis ? view.center_y : view.center_x;

            hd_shadow_product(((float *)&center)[axis] - extent[axis], ((float *)&center)[axis] + extent[axis], scale_low, scale_high, &bounds->low[axis], &bounds->high[axis]);
            bounds->low[axis] += origin;
            bounds->high[axis] += origin;
        }
        bounds->low[2] = fmaxf(0.0f, zlow);
        bounds->high[2] = fmaxf(0.0f, zhigh);
    }
    MATRIXF light;
    const float *leaves = (const float *)vid_tex_data(ordering->actor_leaves);
    const HD_VIEW_POSE *projection = &ordering->observing_pose[1];

    CompMatrixf(&ordering->shadow_light, inverse, &light);
    for (uint32 i = 0; i < ordering->actor_vertices.count; ++i)
    {
        const HD_ACTOR_GPU_PAIR *vertex = &ordering->actor_vertices.pairs[i];
        HD_SHADOW_BOUNDS projected = {0};

        // preserve the original projected-cache sum before reconstructing observing-view geometry
        for (uint32 leaf = 0; leaf < vertex->count; ++leaf)
        {
            const float *data = leaves + (vertex->first + leaf) * 4;
            const HD_SHADOW_BOUNDS *source = &ordering->shadow_bounds[(uint32)data[1]];

            XASSERT(data[2] >= 0.0f);
            for (uint32 axis = 0; axis < 3; ++axis)
            {
                projected.low[axis] += source->low[axis] * data[2];
                projected.high[axis] += source->high[axis] * data[2];
            }
        }
        HD_SHADOW_BOUNDS camera = projected;
        float scale_low = fmaxf(0.5f, projected.low[2] / projection->focal);
        float scale_high = fmaxf(0.5f, projected.high[2] / projection->focal);

        for (uint32 axis = 0; axis < 2; ++axis)
        {
            float origin = axis ? projection->center_y : projection->center_x;

            hd_shadow_product(projected.low[axis] - origin, projected.high[axis] - origin, scale_low, scale_high, &camera.low[axis], &camera.high[axis]);
        }
        for (uint32 row = 0; row < 3; ++row)
        {
            float low = light.t[row], high = light.t[row];

            for (uint32 axis = 0; axis < 3; ++axis)
            {
                float a = light.m[row][axis] * camera.low[axis], b = light.m[row][axis] * camera.high[axis];

                low += fminf(a, b);
                high += fmaxf(a, b);
            }
            minimum[row] = fminf(minimum[row], low);
            maximum[row] = fmaxf(maximum[row], high);
        }
    }
    return 1;
}

sint32 hd_prepare_character_shadows(sint32 previous, float phase)
{
    HD_ORDERING_SNAPSHOT *ordering = &hd_ordering[hd_current_snapshot ^ (previous != 0)];
    float minimum[3] = {FLT_MAX, FLT_MAX, FLT_MAX}, maximum[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
    MATRIXF camera, inverse;
    uint32 casters = 0;

    ordering->shadow_valid = 0;
    if (!ordering->shadow_source || !ordering->floor_count)
        return 1;
    for (uint32 actor = 0; actor < HD_ACTORS; ++actor)
        casters += ordering->actor_count[actor][0] != 0;
    if (!casters)
        return 1;
    if (!ordering->observing_pose[1].focal)
        return 0;
    HD_VIEW_POSE observing = hd_interpolate_view(ordering->observing_pose, phase);

    camera = observing.transform;
    if (!hd_shadow_inverse(&camera, &inverse) || !hd_shadow_bounds(ordering, phase, &inverse, minimum, maximum))
        return 0;
    float required = fmaxf(maximum[0] - minimum[0], maximum[1] - minimum[1]) * (512.0f / 506.0f);
    float span = 1.0f;

    while (span < required)
        span *= 2.0f;
    hd_shadow_span = fmaxf(hd_shadow_span, span);
    span = hd_shadow_span;
    float texel = span / 512.0f;
    float center[3] = {(minimum[0] + maximum[0]) * 0.5f, (minimum[1] + maximum[1]) * 0.5f, 0.0f};

    center[0] = floorf(center[0] / texel + 0.5f) * texel;
    center[1] = floorf(center[1] / texel + 0.5f) * texel;
    // include every ground receiver along the authored light direction
    for (uint32 corner = 0; corner < 4; ++corner)
    {
        float x = center[0] + ((corner & 1) ? span : -span) * 0.5f;
        float y = center[1] + ((corner & 2) ? span : -span) * 0.5f;
        float z = -(ordering->shadow_light.m[0][1] * x + ordering->shadow_light.m[1][1] * y) / ordering->shadow_light.m[2][1];

        minimum[2] = fminf(minimum[2], z);
        maximum[2] = fmaxf(maximum[2], z);
    }
    float depth_span = 1.0f;

    while (depth_span < maximum[2] - minimum[2] + texel * 2.0f)
        depth_span *= 2.0f;
    hd_shadow_depth_span = fmaxf(hd_shadow_depth_span, depth_span);
    center[2] = (maximum[2] + minimum[2]) * 0.5f;
    for (uint32 row = 0; row < 3; ++row)
    {
        float extent = row == 2 ? hd_shadow_depth_span : span;

        for (uint32 column = 0; column < 3; ++column)
            ordering->shadow_projection.m[row][column] = ordering->shadow_light.m[row][column] / extent;
        ordering->shadow_projection.t[row] = 0.5f - center[row] / extent;
    }
    if (!hd_character_shadow)
        hd_character_shadow = vid_target_create_depth_array(512, 1);
    if (!hd_character_shadow_shader)
        hd_character_shadow_shader = vid_shader_create(hd_character_shadow_vertex_shader, hd_character_shadow_fragment_shader);
    if (!hd_character_shadow || !hd_character_shadow_shader)
        return 0;
    hd_actor_upload_poses(ordering, phase);
    if (!vid_begin(0.0f, 0.0f, 0.0f))
        return 0;
    if (!vid_target_select_depth_layer(hd_character_shadow, 0))
    {
        vid_cancel();
        return 0;
    }
    vid_viewport((VID_RECT){0, 0, 512, 512});
    for (uint32 actor = 0; actor < HD_ACTORS; ++actor)
    {
        if (!ordering->actor_count[actor][0])
            continue;
        VID_MATERIAL *material = ordering->caster_materials[actor];

        if (!material)
            material = ordering->caster_materials[actor] = vid_mat_create();
        VID_MATERIAL_DATA *data = vid_mat_data(material);

        if (!data)
        {
            vid_cancel();
            return 0;
        }
        data->shader = hd_character_shadow_shader;
        data->texture = hd_vram;
        data->aux[0] = hd_actor_points_image;
        data->aux[1] = ordering->actor_leaves;
        data->aux[2] = ordering->actor_pose_image;
        data->aux[3] = ordering->actor_color_image;
        data->aux[4] = ordering->actor_bindings[actor];
        data->aux[5] = ordering->actor_skeleton_image;
        data->cull = 2;
        data->depth_bias_units = 1.0f;
        data->depth_test = data->depth_write = 1;
        data->depth_compare = VID_DEPTH_LEQUAL;
        vid_mat_commit(material);
        float uniforms[12][4] = {
            {0},
        };

        uniforms[0][0] = ordering->observing_pose[1].focal;
        uniforms[0][1] = ordering->observing_pose[1].center_x;
        uniforms[0][2] = ordering->observing_pose[1].center_y;
        uniforms[0][3] = ordering->observing_pose[1].near_z;
        uniforms[4][3] = phase;
        for (uint32 row = 0; row < 3; ++row)
        {
            memcpy(uniforms[5 + row], inverse.m[row], sizeof(float) * 3);
            uniforms[5 + row][3] = inverse.t[row];
            memcpy(uniforms[8 + row], ordering->shadow_projection.m[row], sizeof(float) * 3);
            uniforms[8 + row][3] = ordering->shadow_projection.t[row];
        }
        for (uint32 draw = 0; draw < ordering->count; ++draw)
            if (ordering->data[draw].indexed_actor && ordering->data[draw].actor == actor && !ordering->data[draw].native_shadow)
            {
                uniforms[11][0] = (float)ordering->data[draw].primitive.texture_window;
                break;
            }
        vid_uniforms(&uniforms[0][0], 12);
        vid_pass(material);
        if (!vid_submit(hd_actor_geometry[actor], ordering->actor_indices, ordering->caster_first[actor], ordering->caster_count[actor]))
        {
            vid_cancel();
            return 0;
        }
    }
    if (!vid_end())
        return 0;
    ordering->shadow_valid = 1;
    return 1;
}

static VID_MATERIAL *hd_actor_material(HD_ORDERING_SNAPSHOT *ordering, uint32 blend, uint32 mask, sint32 indexed, uint32 actor)
{
    VID_MATERIAL **slot = indexed == 2 ? &ordering->shadow_materials[actor][mask][blend] : indexed ? &ordering->indexed_actor_materials[actor][mask][blend] : &ordering->actor_materials[mask][blend];
    VID_SHADER **shader = indexed ? &hd_indexed_actor_shader : &hd_actor_shader;
    VID_MATERIAL *material = *slot;

    if (!material)
    {
        if (!*shader)
            *shader = vid_shader_create(indexed ? hd_indexed_actor_vertex_shader : hd_actor_vertex_shader, indexed ? hd_actor_depth_fragment_shader : hd_ordering_fragment_shader);
        if (!*shader || !(material = vid_mat_create()))
            return NULL;
        *slot = material;
    }
    const VID_MATERIAL_DATA *current = vid_mat_read(material);

    if (!current || current->shader != *shader || current->texture != hd_vram || current->aux[0] != hd_actor_points_image || current->aux[1] != ordering->actor_leaves || current->aux[2] != ordering->actor_pose_image || current->aux[3] != ordering->actor_color_image || current->aux[4] != (indexed ? ordering->actor_bindings[actor] : NULL) || current->aux[5] != ordering->actor_skeleton_image)
    {
        VID_MATERIAL_DATA *data = vid_mat_data(material);

        if (!data)
            return NULL;
        data->shader = *shader;
        data->cull = indexed ? 1 : 0;
        data->depth_test = indexed == 1;
        data->depth_write = indexed == 1 && blend == VID_BLEND_NONE;
        data->depth_compare = VID_DEPTH_LEQUAL;
        data->texture = hd_vram;
        data->aux[0] = hd_actor_points_image;
        data->aux[1] = ordering->actor_leaves;
        data->aux[2] = ordering->actor_pose_image;
        data->aux[3] = ordering->actor_color_image;
        data->aux[4] = indexed ? ordering->actor_bindings[actor] : NULL;
        data->aux[5] = ordering->actor_skeleton_image;
        data->blend = blend;
        data->mask = mask;
        vid_mat_commit(material);
    }
    return material;
}

static sint32 hd_submit_native_stage(const HD_ORDERING_SNAPSHOT *ordering, const HD_ORDERING_RANGE *range, const float *logical_view, float phase)
{
    const HD_ORDERED_DRAW *draw = &ordering->data[range->first];
    HD_VIEW_POSE view = hd_interpolate_view(ordering->stage_pose, phase);
    const HD_STAGE_MESH *mesh = ordering->stage_mesh;
    float uniforms[7][4] = {0};
    VID_MATERIAL *material = hd_stage_materials[ordering->stage_backdrop][range->mask];

    if (!mesh || !mesh->indices || view.focal <= 0.0f)
        return 0;
    if (!material)
    {
        if (!hd_stage_shader)
            hd_stage_shader = vid_shader_create(hd_stage_vertex_shader, hd_ordering_fragment_shader);
        if (!hd_stage_shader || !(material = vid_mat_create()))
            return 0;
        VID_MATERIAL_DATA *data = vid_mat_data(material);

        data->texture = hd_vram;
        data->shader = hd_stage_shader;
        data->cull = 1;
        data->depth_test = data->depth_write = !ordering->stage_backdrop;
        data->depth_compare = VID_DEPTH_LEQUAL;
        data->mask = range->mask;
        vid_mat_commit(material);
        hd_stage_materials[ordering->stage_backdrop][range->mask] = material;
    }
    memcpy(uniforms[0], logical_view, sizeof(uniforms[0]));
    for (uint32 row = 0; row < 3; ++row)
    {
        for (uint32 column = 0; column < 3; ++column)
            uniforms[row + 1][column] = view.transform.m[row][column];
        uniforms[row + 1][3] = view.transform.t[row];
    }
    uniforms[4][0] = view.focal;
    uniforms[4][1] = view.center_x + draw->native_offset[0];
    uniforms[4][2] = view.center_y + draw->native_offset[1];
    uniforms[4][3] = view.near_z;
    // stage instances and camera translation use one eighth of actor/floor world units
    uniforms[5][0] = 65536.0f;
    uniforms[5][1] = ordering->stage_backdrop ? 1.0f : 8.0f;
    uniforms[6][0] = (float)draw->primitive.texture_window;
    uniforms[6][1] = (float)range->stp;
    vid_uniforms(&uniforms[0][0], 7);
    vid_pass(material);
    return vid_submit(mesh->vertices, mesh->indices, draw->native_first, range->count);
}

static void hd_append_native_stage(uint32 *ranges, const HD_ORDERING_SNAPSHOT *ordering, uint32 draw_index, uint32 mask, uint32 stp)
{
    const HD_ORDERED_DRAW *draw = &ordering->data[draw_index];

    if (*ranges)
    {
        HD_ORDERING_RANGE *previous = &hd_ordering_ranges[*ranges - 1];
        const HD_ORDERED_DRAW *first = &ordering->data[previous->first];

        if (previous->native_stage && previous->mask == mask && previous->stp == stp && first->native_first + previous->count == draw->native_first && first->primitive.texture_window == draw->primitive.texture_window && first->native_offset[0] == draw->native_offset[0] && first->native_offset[1] == draw->native_offset[1])
        {
            previous->count += draw->native_count;
            return;
        }
    }
    hd_ordering_ranges[(*ranges)++] = (HD_ORDERING_RANGE){.first = draw_index, .count = draw->native_count, .mask = mask, .native_stage = 1, .stp = stp};
}

static void hd_append_indexed_actor(uint32 *ranges, const HD_ORDERING_SNAPSHOT *ordering, uint32 draw_index, uint32 blend, uint32 mask, uint32 stp)
{
    const HD_ORDERED_DRAW *draw = &ordering->data[draw_index];

    if (*ranges)
    {
        HD_ORDERING_RANGE *previous = &hd_ordering_ranges[*ranges - 1];
        const HD_ORDERED_DRAW *first = &ordering->data[previous->first];

        if (previous->native_actor == 2 && previous->blend == blend && previous->mask == mask && previous->stp == stp && first->actor == draw->actor && first->native_shadow == draw->native_shadow && first->native_first + previous->count == draw->native_first && !memcmp(first->primitive.clip, draw->primitive.clip, sizeof(draw->primitive.clip)) && first->anchor == draw->anchor && first->primitive.texture_window == draw->primitive.texture_window && (blend != VID_BLEND_ADD || !((first->primitive.page ^ draw->primitive.page) & 0x60)) && !((first->primitive.flags ^ draw->primitive.flags) & GPU_DRAW_RAW) && !memcmp(first->native_offset, draw->native_offset, sizeof(draw->native_offset)) && !memcmp(first->native_near, draw->native_near, sizeof(draw->native_near)))
        {
            previous->count += draw->native_count;
            return;
        }
    }
    hd_ordering_ranges[(*ranges)++] = (HD_ORDERING_RANGE){.first = draw_index, .count = draw->native_count, .blend = blend, .mask = mask, .stp = stp, .native_actor = 2};
}

static void hd_scene_clip(float output[4], const HD_ORDERING_SNAPSHOT *ordering, const HD_ORDERED_DRAW *draw, const float logical[4])
{
    for (uint32 edge = 0; edge < 4; ++edge)
        output[edge] = (float)draw->primitive.clip[edge];
    if (ordering->match && draw->primitive.clip[0] == render_viewport.x && draw->primitive.clip[2] == render_viewport.x + render_viewport.w && draw->primitive.clip[1] == render_viewport.y && draw->primitive.clip[3] == render_viewport.y + render_viewport.h)
    {
        // legacy scanout margins must not clip the native scene
        output[1] = logical[1];
        output[3] = logical[1] + logical[3];
    }
}

static sint32 hd_submit_indexed_actor(HD_ORDERING_SNAPSHOT *ordering, const HD_ORDERING_RANGE *range, const float *view, float phase, sint32 padding)
{
    static const float alpha[HD_BLEND_COUNT] = {1.0f, 0.5f, 1.0f, 1.0f};
    const HD_ORDERED_DRAW *draw = &ordering->data[range->first];
    VID_MATERIAL *material = hd_actor_material(ordering, range->blend, range->mask, draw->native_shadow ? 2 : 1, draw->actor);
    float uniforms[5][4] = {
        {0},
    };

    if (!material || !hd_actor_geometry[draw->actor] || !ordering->actor_indices)
        return 0;
    memcpy(uniforms[0], view, sizeof(uniforms[0]));
    hd_scene_clip(uniforms[1], ordering, draw, view);
    uniforms[2][0] = (float)draw->native_offset[0];
    uniforms[2][1] = (float)draw->native_offset[1];
    if (padding > 0)
    {
        if (draw->anchor)
        {
            uniforms[2][0] += (float)(draw->anchor * padding);
            uniforms[1][0] += (float)(draw->anchor * padding);
            uniforms[1][2] += (float)(draw->anchor * padding);
        }
        else if (draw->primitive.clip[0] == render_viewport.x && draw->primitive.clip[2] == render_viewport.x + render_viewport.w)
        {
            uniforms[1][0] -= (float)padding;
            uniforms[1][2] += (float)padding;
        }
    }
    uniforms[3][0] = (float)draw->primitive.texture_window;
    uniforms[3][1] = (float)range->stp;
    uniforms[3][2] = range->blend == VID_BLEND_ADD && ((draw->primitive.page >> 5) & 3) == 3 ? 0.25f : alpha[range->blend];
    uniforms[3][3] = (draw->primitive.flags & GPU_DRAW_RAW) ? 1.0f : 0.0f;
    uniforms[4][0] = draw->native_near[0] + (draw->native_near[1] - draw->native_near[0]) * phase;
    uniforms[4][1] = 65536.0f;
    uniforms[4][3] = phase;
    vid_uniforms(&uniforms[0][0], 5);
    vid_pass(material);
    return vid_submit(hd_actor_geometry[draw->actor], ordering->actor_indices, draw->whole_character && !draw->native_shadow ? ordering->actor_first[draw->actor][0] : draw->native_first, range->count);
}

static void hd_append_native_floor(uint32 *ranges, const HD_ORDERING_SNAPSHOT *ordering, uint32 draw_index, uint32 mask, uint32 stp)
{
    const HD_ORDERED_DRAW *draw = &ordering->data[draw_index];

    if (*ranges)
    {
        HD_ORDERING_RANGE *previous = &hd_ordering_ranges[*ranges - 1];
        const HD_ORDERED_DRAW *first = &ordering->data[previous->first];

        if (previous->native_floor && previous->mask == mask && previous->stp == stp && first->native_first + previous->count == draw->native_first && first->primitive.texture_window == draw->primitive.texture_window && !memcmp(first->primitive.clip, draw->primitive.clip, sizeof(draw->primitive.clip)) && !memcmp(first->native_offset, draw->native_offset, sizeof(draw->native_offset)))
        {
            previous->count += draw->native_count;
            return;
        }
    }
    hd_ordering_ranges[(*ranges)++] = (HD_ORDERING_RANGE){.first = draw_index, .count = draw->native_count, .mask = mask, .stp = stp, .native_floor = 1};
}

static sint32 hd_submit_native_floor(const HD_ORDERING_SNAPSHOT *ordering, const HD_ORDERING_RANGE *range, const float *logical, float phase, sint32 padding)
{
    const HD_ORDERED_DRAW *draw = &ordering->data[range->first];
    HD_VIEW_POSE view = hd_interpolate_view(ordering->floor_pose, phase);
    const HD_FLOOR_LIGHTING *a = &ordering->floor_lighting[0], *b = &ordering->floor_lighting[1];
    uint32 shadow = ordering->shadow_valid;
    VID_MATERIAL *material = hd_floor_materials[shadow][range->mask];
    float uniforms[15][4] = {
        {0},
    };

    if (view.focal <= 0.0f || !ordering->floor_mesh || !ordering->floor_indices)
        return 0;
    if (!material)
    {
        if (!hd_floor_shader[shadow])
            hd_floor_shader[shadow] = vid_shader_create(hd_floor_vertex_shader, shadow ? hd_shadowed_floor_fragment_shader : hd_ordering_fragment_shader);
        if (!hd_floor_shader[shadow] || !(material = vid_mat_create()))
            return 0;
        VID_MATERIAL_DATA *data = vid_mat_data(material);

        data->texture = hd_vram;
        data->aux[0] = hd_floor_curve;
        data->shader = hd_floor_shader[shadow];
        data->cull = 1;
        data->aux[1] = shadow ? vid_target_texture(hd_character_shadow) : NULL;
        data->depth_test = data->depth_write = 1;
        data->depth_compare = VID_DEPTH_LEQUAL;
        data->mask = range->mask;
        vid_mat_commit(material);
        hd_floor_materials[shadow][range->mask] = material;
    }
    memcpy(uniforms[0], logical, sizeof(uniforms[0]));
    for (uint32 row = 0; row < 3; ++row)
    {
        for (uint32 column = 0; column < 3; ++column)
            uniforms[row + 1][column] = view.transform.m[row][column];
        uniforms[row + 1][3] = view.transform.t[row];
    }
    uniforms[4][0] = view.focal;
    uniforms[4][1] = view.center_x;
    uniforms[4][2] = view.center_y;
    uniforms[4][3] = view.near_z;
    uniforms[5][0] = (float)(sint32)ordering->floor_origin[0];
    uniforms[5][1] = (float)(sint32)ordering->floor_origin[1];
    // preserve the source gte depth domain while clipping on the gpu
    uniforms[5][2] = 65536.0f;
    hd_scene_clip(uniforms[6], ordering, draw, logical);
    if (padding > 0 && draw->primitive.clip[0] == render_viewport.x && draw->primitive.clip[2] == render_viewport.x + render_viewport.w)
    {
        uniforms[6][0] -= (float)padding;
        uniforms[6][2] += (float)padding;
    }
    uniforms[7][0] = (float)draw->native_offset[0];
    uniforms[7][1] = (float)draw->native_offset[1];
    uniforms[7][2] = (float)draw->primitive.texture_window;
    uniforms[7][3] = (float)range->stp;
    uniforms[8][0] = (float)b->mode;
    uniforms[8][1] = (float)a->distance + ((float)b->distance - a->distance) * phase;
    uniforms[8][2] = (float)a->scale + ((float)b->scale - a->scale) * phase;
    uniforms[8][3] = (float)a->amplitude + ((float)b->amplitude - a->amplitude) * phase;
    for (uint32 emitter = 0; emitter < 3; ++emitter)
        for (uint32 axis = 0; axis < 2; ++axis)
            uniforms[9 + emitter / 2][axis + (emitter % 2) * 2] = (float)a->emitter[emitter][axis] + ((float)b->emitter[emitter][axis] - a->emitter[emitter][axis]) * phase;
    uniforms[10][2] = (float)a->limit + ((float)b->limit - a->limit) * phase;
    uniforms[10][3] = (float)a->fallback + ((float)b->fallback - a->fallback) * phase;
    if (shadow)
    {
        for (uint32 row = 0; row < 3; ++row)
        {
            memcpy(uniforms[11 + row], ordering->shadow_projection.m[row], sizeof(float) * 3);
            uniforms[11 + row][3] = ordering->shadow_projection.t[row];
            uniforms[14][row] = (float)((ordering->shadow_color >> (row * 8)) & 255) / 255.0f;
        }
        uniforms[14][3] = 0.75f;
    }
    vid_uniforms(&uniforms[0][0], 15);
    vid_pass(material);
    return vid_submit(ordering->floor_mesh, ordering->floor_indices, draw->native_first, range->count);
}

static void hd_append_glyph_range(uint32 *ranges, const HD_ORDERING_SNAPSHOT *ordering, uint32 draw_index, uint32 mask, uint32 stp, uint32 blend)
{
    const HD_ORDERED_DRAW *draw = &ordering->data[draw_index];

    if (*ranges)
    {
        HD_ORDERING_RANGE *previous = &hd_ordering_ranges[*ranges - 1];
        const HD_ORDERED_DRAW *first = &ordering->data[previous->first];

        if (previous->native_glyph && previous->native_glyph + previous->count / 6 == draw->native_glyph && previous->mask == mask && previous->stp == stp && previous->blend == blend && (!blend || ((first->primitive.page ^ draw->primitive.page) & 96) == 0) && first->anchor == draw->anchor && !memcmp(ordering->glyphs[first->native_glyph - 1].translation_motion, ordering->glyphs[draw->native_glyph - 1].translation_motion, sizeof(float) * 2) && first->primitive.texture_window == draw->primitive.texture_window && !memcmp(first->primitive.clip, draw->primitive.clip, sizeof(draw->primitive.clip)) && !memcmp(first->native_offset, draw->native_offset, sizeof(draw->native_offset)))
        {
            previous->count += 6;
            return;
        }
    }
    hd_ordering_ranges[(*ranges)++] = (HD_ORDERING_RANGE){.first = draw_index, .count = 6, .native_glyph = draw->native_glyph, .mask = mask, .stp = stp, .blend = blend};
}

static sint32 hd_submit_glyphs(HD_ORDERING_SNAPSHOT *ordering, const HD_ORDERING_RANGE *range, const float *logical, float phase, sint32 padding)
{
    const HD_ORDERED_DRAW *draw = &ordering->data[range->first];
    VID_MATERIAL **owner = &ordering->glyph_materials[range->mask][range->blend];
    float uniforms[5][4] = {
        {0},
    };

    if (!*owner)
    {
        if (!hd_glyph_shader)
            hd_glyph_shader = vid_shader_create(hd_glyph_vertex_shader, hd_ordering_fragment_shader);
        if (!hd_glyph_shader || !(*owner = vid_mat_create()))
            return 0;
        VID_MATERIAL_DATA *data = vid_mat_data(*owner);

        data->shader = hd_glyph_shader;
        data->texture = hd_vram;
        data->mask = range->mask;
        data->blend = range->blend;
        vid_mat_commit(*owner);
    }
    memcpy(uniforms[0], logical, sizeof(uniforms[0]));
    hd_scene_clip(uniforms[1], ordering, draw, logical);
    sint32 offset = draw->anchor && draw->anchor != HD_UI_SPAN_DRAWABLE ? draw->anchor * padding : 0;

    if (offset)
    {
        uniforms[1][0] += (float)offset;
        uniforms[1][2] += (float)offset;
    }
    else if (padding && draw->primitive.clip[0] == render_viewport.x && draw->primitive.clip[2] == render_viewport.x + render_viewport.w)
    {
        uniforms[1][0] -= (float)padding;
        uniforms[1][2] += (float)padding;
    }
    uniforms[2][0] = (float)(draw->native_offset[0] + offset);
    uniforms[2][1] = (float)draw->native_offset[1];
    uniforms[2][2] = (float)range->stp;
    uniforms[2][3] = (float)draw->primitive.texture_window;
    uniforms[3][0] = 1.0f;
    if (draw->anchor == HD_UI_SPAN_DRAWABLE && padding)
    {
        uniforms[3][0] += (float)(padding * 2) / render_viewport.w;
        uniforms[3][1] = -(float)padding + (draw->native_offset[0] - render_viewport.x) * (uniforms[3][0] - 1.0f);
    }
    static const float alpha[4] = {0.5f, 1.0f, 1.0f, 0.25f};

    uniforms[3][2] = range->blend == VID_BLEND_NONE ? 1.0f : alpha[(draw->primitive.page >> 5) & 3];
    uniforms[3][3] = hd_has_history ? phase : 1.0f;
    const HD_UI_PRIMITIVE *source = &ordering->glyphs[range->native_glyph - 1];

    uniforms[4][0] = source->translation_motion[0] * (1.0f - uniforms[3][3]) * uniforms[3][0];
    uniforms[4][1] = source->translation_motion[1] * (1.0f - uniforms[3][3]);
    vid_uniforms(&uniforms[0][0], 5);
    vid_pass(*owner);
    return vid_submit(ordering->glyph_mesh, ordering->glyph_indices, (range->native_glyph - 1) * 6, range->count);
}

static sint32 hd_submit_ball_model(HD_ORDERING_SNAPSHOT *ordering, const HD_ORDERING_RANGE *range, const float *logical, float phase, sint32 padding)
{
    const HD_BALL_MODEL_FRAME *before = &ordering->ball_model[0], *current = &ordering->ball_model[1];
    const HD_ORDERED_DRAW *draw = &ordering->data[range->first];
    HD_VIEW_POSE cameras[2] = {before->camera, current->camera}, models[2] = {before->model, current->model};
    HD_VIEW_POSE bases[2] = {before->light_base, current->light_base};
    HD_VIEW_POSE camera = hd_interpolate_view(cameras, phase), model = hd_interpolate_view(models, phase);
    HD_VIEW_POSE base = hd_interpolate_view(bases, phase);
    MATRIXF light;
    float uniforms[36][4] = {
        {0},
    };
    VID_MATERIAL **owner = &ordering->ball_materials[current->overlay != 0][range->mask];

    if (!*owner)
    {
        if (!hd_ball_model_shader)
            hd_ball_model_shader = vid_shader_create(hd_ball_model_vertex_shader, hd_actor_depth_fragment_shader);
        if (!hd_ball_model_shader || !(*owner = vid_mat_create()))
            return 0;
        VID_MATERIAL_DATA *data = vid_mat_data(*owner);

        data->shader = hd_ball_model_shader;
        data->cull = 1;
        data->aux[0] = hd_ball_model_points;
        data->depth_test = data->depth_write = !current->overlay;
        data->depth_compare = VID_DEPTH_LEQUAL;
        data->mask = range->mask;
        vid_mat_commit(*owner);
    }
    MulMatrix0f(&base.transform, &model.transform, &light);
    memcpy(uniforms[0], logical, sizeof(uniforms[0]));
    for (uint32 row = 0; row < 3; ++row)
    {
        for (uint32 column = 0; column < 3; ++column)
        {
            uniforms[row + 1][column] = camera.transform.m[row][column];
            uniforms[row + 4][column] = model.transform.m[row][column];
            float coefficient = fminf(32767.0f / 4096.0f, fmaxf(-8.0f, light.m[row][column]));
            float value = coefficient * (row == 0 ? 2.0f : 1.0f);

            uniforms[row + 8][column] = value - floorf((value + 8.0f) / 16.0f) * 16.0f;
            uniforms[row + 11][column] = ((float)before->color.m[row][column] + ((float)current->color.m[row][column] - before->color.m[row][column]) * phase) / 4096.0f;
        }
        uniforms[row + 1][3] = camera.transform.t[row];
        uniforms[row + 4][3] = model.transform.t[row];
        uniforms[row + 11][3] = (float)before->background[row] + ((float)current->background[row] - before->background[row]) * phase;
    }
    uniforms[7][0] = camera.focal;
    uniforms[7][1] = camera.center_x;
    uniforms[7][2] = camera.center_y;
    uniforms[7][3] = camera.near_z;
    hd_scene_clip(uniforms[16], ordering, draw, logical);
    if (padding > 0 && draw->primitive.clip[0] == render_viewport.x && draw->primitive.clip[2] == render_viewport.x + render_viewport.w)
    {
        uniforms[16][0] -= (float)padding;
        uniforms[16][2] += (float)padding;
    }
    uniforms[17][0] = (float)draw->native_offset[0];
    uniforms[17][1] = (float)draw->native_offset[1];
    for (uint32 channel = 0; channel < 3; ++channel)
        uniforms[18][channel] = (float)((current->flat_color >> (channel * 8)) & 255);
    uniforms[18][3] = (float)current->lit;
    uniforms[19][0] = (float)current->exponent;
    for (uint32 face = 0; face < 16; ++face)
        for (uint32 channel = 0; channel < 3; ++channel)
            uniforms[20 + face][channel] = (float)((current->colors[face] >> (channel * 8)) & 255);
    vid_uniforms(&uniforms[0][0], 36);
    vid_pass(*owner);
    return vid_submit(hd_ball_model_mesh, hd_ball_model_indices, 0, 240);
}

static void hd_effect_pose_uniforms(const HD_EFFECT_FRAME *before, const HD_EFFECT_FRAME *current, float phase, float uniforms[28][4])
{
    HD_VIEW_POSE cameras[2] = {before->camera, current->camera};
    HD_VIEW_POSE projections[2] = {before->projection, current->projection};
    HD_VIEW_POSE camera = hd_interpolate_view(cameras, phase), projection = hd_interpolate_view(projections, phase);
    for (uint32 row = 0; row < 3; ++row)
        for (uint32 column = 0; column < 3; ++column)
        {
            uniforms[row + 1][column] = camera.transform.m[row][column];
            uniforms[row + 4][column] = projection.transform.m[row][column];
        }
    for (uint32 row = 0; row < 3; ++row)
        uniforms[row + 1][3] = camera.transform.t[row];
    uniforms[7][0] = projection.focal;
    uniforms[7][1] = projection.center_x;
    uniforms[7][2] = projection.center_y;
    uniforms[7][3] = projection.near_z;
    uniforms[8][0] = before->relative.vx + (current->relative.vx - before->relative.vx) * phase;
    uniforms[8][1] = before->relative.vy + (current->relative.vy - before->relative.vy) * phase;
    uniforms[8][2] = before->relative.vz + (current->relative.vz - before->relative.vz) * phase;
    uniforms[8][3] = phase;
    uniforms[11][1] = current->particle == 1 ? 27.5f : (float)current->bias * 2.0f;
    uniforms[12][0] = before->width + (current->width - before->width) * phase;
    uniforms[12][1] = before->height + (current->height - before->height) * phase;
    uniforms[12][2] = current->world ? 3.0f : (float)current->particle;
    uniforms[13][0] = (float)current->line;
    uniforms[13][2] = (float)current->flash;
    uniforms[13][3] = (float)current->fixed_edges;
    if (current->line)
        for (uint32 endpoint = 0; endpoint < 2; ++endpoint)
        {
            const SVECTOR *a = &current->geometry[endpoint], *b = &before->geometry[endpoint];

            uniforms[14 + endpoint][0] = (float)a->vx;
            uniforms[14 + endpoint][1] = (float)a->vy;
            uniforms[14 + endpoint][2] = (float)a->vz;
            uniforms[16 + endpoint][0] = (float)b->vx;
            uniforms[16 + endpoint][1] = (float)b->vy;
            uniforms[16 + endpoint][2] = (float)b->vz;
            for (uint32 channel = 0; channel < 3; ++channel)
                uniforms[18 + endpoint][channel] = (float)((current->vertex_colors[endpoint] >> (channel * 8)) & 255);
        }
    if (current->particle == 4)
        for (uint32 point = 0; point < 4; ++point)
        {
            const SVECTOR *a = &current->ribbon[point], *b = &before->ribbon[point];

            uniforms[20 + point][0] = (float)a->vx;
            uniforms[20 + point][1] = (float)a->vy;
            uniforms[20 + point][2] = (float)a->vz;
            uniforms[24 + point][0] = (float)b->vx;
            uniforms[24 + point][1] = (float)b->vy;
            uniforms[24 + point][2] = (float)b->vz;
        }
}

static sint32 hd_upload_effect_poses(HD_ORDERING_SNAPSHOT *ordering, float phase)
{
    if (!ordering->effect_index_count)
        return 1;
    if (!hd_actor_data_image(&ordering->effect_pose_image, &ordering->effect_pose_capacity, HD_QUAD_SLOTS * 28))
        return 0;
    float *data = (float *)vid_tex_data(ordering->effect_pose_image);
    uint32 first = ordering->effect_pose_capacity, end = 0;
    for (uint32 slot = 0; slot < HD_QUAD_SLOTS; ++slot)
    {
        if (!ordering->effects[1][slot].valid)
            continue;
        float record[28][4] = {
            {0},
        };
        hd_effect_pose_uniforms(&ordering->effects[0][slot], &ordering->effects[1][slot], phase, record);
        if (memcmp(data + slot * 28 * 4, record, sizeof(record)))
        {
            memcpy(data + slot * 28 * 4, record, sizeof(record));
            uint32 start = slot * 28 / 256, stop = (slot * 28 + 27) / 256 + 1;
            if (start < first)
                first = start;
            if (stop > end)
                end = stop;
        }
    }
    if (first < end)
        vid_tex_commit_rows(ordering->effect_pose_image, first, end - first);
    return 1;
}

static void hd_append_effect_range(uint32 *ranges, HD_ORDERING_SNAPSHOT *ordering, uint32 index, uint32 mask, uint32 stp, uint32 blend)
{
    const HD_ORDERED_DRAW *draw = &ordering->data[index];
    if (*ranges)
    {
        HD_ORDERING_RANGE *range = &hd_ordering_ranges[*ranges - 1];
        const HD_ORDERED_DRAW *first = &ordering->data[range->first];
        if (range->native_effect && range->mask == mask && range->stp == stp && range->blend == blend && first->native_first + range->count == draw->native_first && !memcmp(first->primitive.clip, draw->primitive.clip, sizeof(draw->primitive.clip)) && !memcmp(first->native_offset, draw->native_offset, sizeof(draw->native_offset)) && first->primitive.texture_window == draw->primitive.texture_window && ((first->primitive.page >> 5) & 3) == ((draw->primitive.page >> 5) & 3))
        {
            const HD_EFFECT_FRAME *a = &ordering->effects[1][first->native_effect - 1];
            const HD_EFFECT_FRAME *b = &ordering->effects[1][draw->native_effect - 1];
            if ((a->particle == 2 || a->overlay) == (b->particle == 2 || b->overlay))
            {
                range->count += 6;
                return;
            }
        }
    }
    hd_ordering_ranges[(*ranges)++] = (HD_ORDERING_RANGE){.first = index, .count = 6, .native_effect = draw->native_effect, .mask = mask, .stp = stp, .blend = blend};
}

static sint32 hd_submit_effect(HD_ORDERING_SNAPSHOT *ordering, const HD_ORDERING_RANGE *range, const float *logical, float phase, sint32 padding)
{
    uint32 slot = range->native_effect - 1;
    const HD_EFFECT_FRAME *current = &ordering->effects[1][slot];
    const HD_ORDERED_DRAW *draw = &ordering->data[range->first];
    VID_MATERIAL **owner = &ordering->effect_materials[current->particle == 2 || current->overlay][range->mask][range->blend];
    float uniforms[4][4] = {
        {0},
    };

    if (!*owner)
    {
        if (!hd_effect_shader)
            hd_effect_shader = vid_shader_create(hd_effect_vertex_shader, hd_actor_depth_fragment_shader);
        if (!hd_effect_shader || !(*owner = vid_mat_create()))
            return 0;
        VID_MATERIAL_DATA *data = vid_mat_data(*owner);

        data->shader = hd_effect_shader;
        data->texture = hd_vram;
        data->aux[0] = ordering->effect_pose_image;
        data->blend = range->blend;
        data->mask = range->mask;
        data->depth_test = current->particle != 2 && !current->overlay;
        data->depth_write = 0;
        data->depth_compare = VID_DEPTH_LEQUAL;
        vid_mat_commit(*owner);
    }
    memcpy(uniforms[0], logical, sizeof(uniforms[0]));
    hd_scene_clip(uniforms[1], ordering, draw, logical);
    if (padding > 0 && draw->primitive.clip[0] == render_viewport.x && draw->primitive.clip[2] == render_viewport.x + render_viewport.w)
    {
        uniforms[1][0] -= (float)padding;
        uniforms[1][2] += (float)padding;
    }
    uniforms[2][0] = (float)draw->native_offset[0];
    uniforms[2][1] = (float)draw->native_offset[1];
    uniforms[2][2] = (float)draw->primitive.texture_window;
    uniforms[2][3] = (float)range->stp;
    static const float blend_alpha[4] = {0.5f, 1.0f, 1.0f, 0.25f};

    uniforms[3][0] = range->blend == VID_BLEND_NONE ? 1.0f : blend_alpha[(draw->primitive.page >> 5) & 3];
    vid_uniforms(&uniforms[0][0], 4);
    vid_pass(*owner);
    return vid_submit(ordering->effect_mesh, ordering->effect_indices, draw->native_first, range->count);
}

static sint32 hd_submit_force_foreground(HD_ORDERING_SNAPSHOT *ordering, const HD_ORDERING_RANGE *range, const float *logical, float phase, sint32 padding, sint32 logical_width)
{
    const HD_ORDERED_DRAW *draw = &ordering->data[range->first];
    const HD_FORCE_FRAME *before = &ordering->force[0], *current = &ordering->force[1];
    const HD_FORCE_ASSET *asset = current->asset;
    HD_VIEW_POSE cameras[2] = {before->camera, current->camera};
    HD_VIEW_POSE camera = hd_interpolate_view(cameras, phase);
    uint32 tile_size = asset && asset->ball ? 32 : 64;
    uint64 columns = ((uint64)(uint32)logical_width + tile_size - 1) / tile_size + 1;
    uint64 tiles = columns * (asset ? asset->rows : 0);
    float uniforms[13][4] = {
        {0},
    };

    if (logical_width <= 0 || !asset || !tiles || tiles > UINT32_MAX / 6 || columns > (1u << 24))
        return 0;
    if (tiles > hd_force_mesh_tiles)
    {
        uint32 capacity = hd_force_mesh_tiles ? hd_force_mesh_tiles : 64;

        while (capacity < tiles && capacity <= UINT32_MAX / 12)
            capacity *= 2;
        if (capacity < tiles)
            capacity = (uint32)tiles;
        VID_GEOMETRY *mesh = vid_mesh_create_16(capacity * 4);
        VID_INDEX *indices = vid_index_create(capacity * 6);

        if (!mesh || !indices)
        {
            vid_mesh_free(mesh);
            vid_index_free(indices);
            return 0;
        }
        memset(vid_mesh_data_16(mesh), 0, (size_t)capacity * 4 * sizeof(VID_VERTEX16));
        uint32 *data = vid_index_data(indices);
        static const uint32 corners[6] = {0, 1, 2, 1, 3, 2};

        for (uint32 i = 0; i < capacity; ++i)
            for (uint32 corner = 0; corner < 6; ++corner)
                data[i * 6 + corner] = i * 4 + corners[corner];
        vid_mesh_commit(mesh);
        vid_mesh_static(mesh);
        vid_index_commit(indices, capacity * 6);
        vid_index_static(indices);
        vid_mesh_free(hd_force_mesh);
        vid_index_free(hd_force_indices);
        hd_force_mesh = mesh;
        hd_force_indices = indices;
        hd_force_mesh_tiles = capacity;
    }
    VID_MATERIAL *material = ordering->force_materials[range->mask];

    if (!material)
    {
        if (!hd_force_shader)
            hd_force_shader = vid_shader_create(hd_force_vertex_shader, hd_ordering_fragment_shader);
        if (!hd_force_shader || !(material = vid_mat_create()))
            return 0;
        ordering->force_materials[range->mask] = material;
    }
    const VID_MATERIAL_DATA *existing = vid_mat_read(material);

    if (!existing || existing->shader != hd_force_shader || existing->texture != hd_vram || existing->aux[0] != asset->map)
    {
        VID_MATERIAL_DATA *data = vid_mat_data(material);

        if (!data)
            return 0;
        data->texture = hd_vram;
        data->aux[0] = asset->map;
        data->shader = hd_force_shader;
        data->mask = range->mask;
        vid_mat_commit(material);
    }
    memcpy(uniforms[0], logical, sizeof(uniforms[0]));
    for (uint32 row = 0; row < 3; ++row)
    {
        for (uint32 column = 0; column < 3; ++column)
            uniforms[row + 1][column] = camera.transform.m[row][column];
        uniforms[row + 1][3] = camera.transform.t[row];
    }
    uniforms[4][0] = camera.focal;
    uniforms[4][1] = camera.center_x;
    uniforms[4][2] = camera.center_y;
    uniforms[4][3] = camera.near_z;
    uniforms[5][0] = (float)before->position.vx + ((float)current->position.vx - before->position.vx) * phase;
    uniforms[5][1] = (float)before->position.vy + ((float)current->position.vy - before->position.vy) * phase;
    uniforms[5][2] = (float)before->position.vz + ((float)current->position.vz - before->position.vz) * phase;
    uniforms[5][3] = (float)asset->divisor;
    uniforms[6][0] = (float)asset->columns;
    uniforms[6][1] = (float)asset->rows;
    uniforms[6][2] = (float)columns;
    uniforms[6][3] = (float)range->native_force;
    uniforms[7][0] = asset->cosine;
    uniforms[7][1] = asset->sine;
    uniforms[7][2] = (float)asset->stage;
    uniforms[7][3] = (float)asset->boss;
    hd_scene_clip(uniforms[8], ordering, draw, logical);
    if (padding > 0 && draw->primitive.clip[0] == render_viewport.x && draw->primitive.clip[2] == render_viewport.x + render_viewport.w)
    {
        uniforms[8][0] -= (float)padding;
        uniforms[8][2] += (float)padding;
    }
    uniforms[9][0] = (float)draw->native_offset[0];
    uniforms[9][1] = (float)draw->native_offset[1];
    uniforms[9][2] = (float)draw->primitive.texture_window;
    uniforms[9][3] = (float)range->stp;
    uniforms[11][0] = (float)asset->ball;
    sint32 yaw_delta = ((sint32)current->yaw - (sint32)before->yaw + 2048) & 4095;
    float yaw = before->yaw + (float)(yaw_delta - 2048) * phase;

    uniforms[11][1] = yaw * RAD12;
    uniforms[11][2] = (current->origin_yaw - yaw) * 0.5f;
    uniforms[11][3] = (float)current->column_shift;
    uniforms[12][0] = (float)render_viewport.y;
    uniforms[12][1] = (float)render_viewport.h;
    vid_uniforms(&uniforms[0][0], 13);
    vid_pass(material);
    return vid_submit(hd_force_mesh, hd_force_indices, 0, range->native_force == 1 ? 6 : (uint32)tiles * 6);
}

sint32 hd_ordering_submit(sint32 previous, VID_RECT logical_view, float phase, sint32 padding)
{
    static const uint8 blend_mode[4] = {VID_BLEND_ALPHA, VID_BLEND_ADD, VID_BLEND_SUBTRACT, VID_BLEND_ADD};
    static const float blend_alpha[4] = {0.5f, 1.0f, 1.0f, 0.25f};
    HD_ORDERING_SNAPSHOT *ordering = &hd_ordering[hd_current_snapshot ^ (previous != 0)];
    const float view[4] = {(float)logical_view.x, (float)logical_view.y, (float)logical_view.w, (float)logical_view.h};
    size_t required = 0;
    uint32 used = 0, ranges = 0;
    uint8 body_submitted[HD_ACTORS] = {0};
    VID_VERTEX3D *vertices;

    if (!hd_capturing || ordering->failed || logical_view.w <= 0 || logical_view.h <= 0)
        return 0;
    for (uint32 i = 0; i < ordering->count; ++i)
    {
        const GpuDrawPrimitive *draw = &ordering->data[i].primitive;
        uint32 count;

        if (ordering->data[i].native_stage || ordering->data[i].indexed_actor || ordering->data[i].native_floor || ordering->data[i].native_force || ordering->data[i].native_effect || ordering->data[i].native_ball || ordering->data[i].native_glyph)
            continue;
        if (draw->count < 2 || draw->count > 4)
            return 0;
        count = draw->count == 2 ? (hd_line_steps(draw) + 1 - ((draw->flags & GPU_DRAW_JOINED) != 0)) * 6 : draw->count == 3 ? 3 : 6;
        if (hd_ordering_splits_stp(draw, ordering->mask_test))
            count *= 2;
        if (required > UINT32_MAX - count)
            return 0;
        required += count;
    }
    if (!required && !ordering->count)
        return !ordering->retained_ui || hd_draw_retained_ui(view);
    if (!hd_vram || ordering->texture_version != hd_vram_version)
        return 0;
    if (!hd_upload_effect_poses(ordering, phase))
        return 0;
    if (ordering->actor_vertices.count)
    {
        hd_actor_upload_poses(ordering, phase);
        hd_actor_upload_lights(ordering, phase);
    }
    if (required > hd_ordering_mesh_capacity)
    {
        VID_GEOMETRY *replacement = vid_mesh_create_3d((uint32)required);

        if (!replacement)
            return 0;
        vid_mesh_free(hd_ordering_mesh);
        hd_ordering_mesh = replacement;
        hd_ordering_mesh_capacity = (uint32)required;
    }
    if (ordering->count > hd_ordering_range_capacity / 2)
    {
        size_t capacity = (size_t)ordering->count * 2;
        HD_ORDERING_RANGE *replacement;

        if (capacity > UINT32_MAX || capacity > SIZE_MAX / sizeof(*replacement) || !(replacement = realloc(hd_ordering_ranges, capacity * sizeof(*replacement))))
            return 0;
        hd_ordering_ranges = replacement;
        hd_ordering_range_capacity = (uint32)capacity;
    }
    vertices = required ? vid_mesh_data_3d(hd_ordering_mesh) : NULL;
    if (required && !vertices)
        return 0;
    for (uint32 i = 0; i < ordering->count; ++i)
    {
        const HD_ORDERED_DRAW *item = &ordering->data[i];
        const GpuDrawPrimitive *draw = &item->primitive;
        HD_ORDERED_DRAW layout;
        uint32 count;
        uint32 blend = VID_BLEND_NONE, stp = 0, mask = 0;
        float alpha = 1.0f;
        float scene_clip[4];

        hd_scene_clip(scene_clip, ordering, item, view);

        if (padding > 0 && (item->anchor || (draw->clip[0] == render_viewport.x && draw->clip[2] == render_viewport.x + render_viewport.w)))
        {
            layout = *item;
            if (item->anchor == HD_UI_SPAN_DRAWABLE)
            {
                for (uint32 j = 0; j < draw->count; ++j)
                {
                    sint32 x = draw->vertex[j].x - render_viewport.x;

                    layout.primitive.vertex[j].x += (sint32)((sint64)x * (2 * padding) / render_viewport.w) - padding;
                }
                layout.primitive.clip[0] -= padding;
                layout.primitive.clip[2] += padding;
            }
            else if (item->anchor)
            {
                sint32 offset = item->anchor * padding;

                for (uint32 j = 0; j < draw->count; ++j)
                    layout.primitive.vertex[j].x += offset;
                layout.primitive.clip[0] += offset;
                layout.primitive.clip[2] += offset;
                layout.native_offset[0] += offset;
            }
            else
            {
                layout.primitive.clip[0] -= padding;
                layout.primitive.clip[2] += padding;
            }
            item = &layout;
            draw = &item->primitive;
        }

        if (scene_clip[1] != draw->clip[1] || scene_clip[3] != draw->clip[3])
        {
            layout = *item;
            layout.primitive.clip[1] = (sint32)scene_clip[1];
            layout.primitive.clip[3] = (sint32)scene_clip[3];
            item = &layout;
            draw = &item->primitive;
        }
        if (ordering->mask_test)
        {
            mask = (draw->mask & 2) ? VID_MASK_TEST_CLEAR : 0;
            mask |= (draw->mask & 1) ? VID_MASK_WRITE_SET : VID_MASK_WRITE_CLEAR;
        }

        if (item->native_stage)
        {
            if (hd_ordering_splits_stp(draw, ordering->mask_test))
            {
                hd_append_native_stage(&ranges, ordering, i, mask, 1);
                mask = (mask & VID_MASK_TEST_CLEAR) | VID_MASK_WRITE_SET;
                stp = 2;
            }
            hd_append_native_stage(&ranges, ordering, i, mask, stp);
            continue;
        }
        if (item->native_floor)
        {
            if (hd_ordering_splits_stp(draw, ordering->mask_test))
            {
                hd_append_native_floor(&ranges, ordering, i, mask, 1);
                mask = (mask & VID_MASK_TEST_CLEAR) | VID_MASK_WRITE_SET;
                stp = 2;
            }
            hd_append_native_floor(&ranges, ordering, i, mask, stp);
            continue;
        }
        if (item->native_force)
        {
            if (hd_ordering_splits_stp(draw, ordering->mask_test))
            {
                hd_ordering_ranges[ranges++] = (HD_ORDERING_RANGE){.first = i, .mask = mask, .native_force = item->native_force, .stp = 1};
                mask = (mask & VID_MASK_TEST_CLEAR) | VID_MASK_WRITE_SET;
                stp = 2;
            }
            hd_ordering_ranges[ranges++] = (HD_ORDERING_RANGE){.first = i, .mask = mask, .native_force = item->native_force, .stp = stp};
            continue;
        }

        if (draw->flags & GPU_DRAW_BLEND)
        {
            uint32 mode = (draw->page >> 5) & 3;

            blend = blend_mode[mode];
            alpha = blend_alpha[mode];
        }
        if (item->native_glyph)
        {
            if (hd_ordering_splits_stp(draw, ordering->mask_test))
            {
                hd_append_glyph_range(&ranges, ordering, i, mask, 1, VID_BLEND_NONE);
                if (ordering->mask_test)
                    mask = (mask & VID_MASK_TEST_CLEAR) | VID_MASK_WRITE_SET;
                stp = 2;
            }
            hd_append_glyph_range(&ranges, ordering, i, mask, stp, (draw->flags & GPU_DRAW_BLEND) ? blend_mode[(draw->page >> 5) & 3] : VID_BLEND_NONE);
            continue;
        }
        if (item->native_ball)
        {
            hd_ordering_ranges[ranges++] = (HD_ORDERING_RANGE){.first = i, .native_ball = 1, .mask = mask};
            continue;
        }
        if (item->native_effect)
        {
            if (hd_ordering_splits_stp(draw, ordering->mask_test))
            {
                hd_append_effect_range(&ranges, ordering, i, mask, 1, VID_BLEND_NONE);
                if (ordering->mask_test)
                    mask = (mask & VID_MASK_TEST_CLEAR) | VID_MASK_WRITE_SET;
                stp = 2;
            }
            hd_append_effect_range(&ranges, ordering, i, mask, stp, blend);
            continue;
        }
        if (item->indexed_actor)
        {
            if (item->whole_character && !item->native_shadow)
            {
                if (!body_submitted[item->actor])
                {
                    hd_ordering_ranges[ranges++] = (HD_ORDERING_RANGE){.first = i, .count = ordering->actor_count[item->actor][0], .mask = mask, .native_actor = 2};
                    body_submitted[item->actor] = 1;
                }
                continue;
            }
            if (hd_ordering_splits_stp(draw, ordering->mask_test))
            {
                hd_append_indexed_actor(&ranges, ordering, i, VID_BLEND_NONE, mask, 1);
                if (ordering->mask_test)
                    mask = (mask & VID_MASK_TEST_CLEAR) | VID_MASK_WRITE_SET;
                stp = 2;
            }
            hd_append_indexed_actor(&ranges, ordering, i, blend, mask, stp);
            continue;
        }
        if (hd_ordering_splits_stp(draw, ordering->mask_test))
        {
            count = hd_ordering_pack(vertices + used, item, 1.0f, 1, ordering);
            hd_ordering_append_range(&ranges, used, count, VID_BLEND_NONE, mask, item->native_actor);
            used += count;
            stp = 2;
            if (ordering->mask_test)
                mask = (mask & VID_MASK_TEST_CLEAR) | VID_MASK_WRITE_SET;
        }
        count = hd_ordering_pack(vertices + used, item, alpha, stp, ordering);
        hd_ordering_append_range(&ranges, used, count, blend, mask, item->native_actor);
        used += count;
    }
    if (used)
        vid_mesh_commit_range(hd_ordering_mesh, 0, used);
    if (ordering->retained_ui && !hd_draw_retained_ui(view))
        return 0;
    for (uint32 i = 0; i < ranges; ++i)
    {
        const HD_ORDERING_RANGE *range = &hd_ordering_ranges[i];
        if (range->native_glyph)
        {
            if (!hd_submit_glyphs(ordering, range, view, phase, padding))
                return 0;
            continue;
        }
        if (range->native_ball)
        {
            if (!hd_submit_ball_model(ordering, range, view, phase, padding))
                return 0;
            continue;
        }
        if (range->native_effect)
        {
            if (!hd_submit_effect(ordering, range, view, phase, padding))
                return 0;
            continue;
        }
        if (range->native_force)
        {
            if (!hd_submit_force_foreground(ordering, range, view, phase, padding, logical_view.w))
                return 0;
            continue;
        }
        if (range->native_floor)
        {
            if (!hd_submit_native_floor(ordering, range, view, phase, padding))
                return 0;
            continue;
        }
        if (range->native_stage)
        {
            if (!hd_submit_native_stage(ordering, range, view, phase))
                return 0;
            continue;
        }
        if (range->native_actor == 2)
        {
            if (!hd_submit_indexed_actor(ordering, range, view, phase, padding))
                return 0;
            continue;
        }
        VID_MATERIAL *material = range->native_actor ? hd_actor_material(ordering, range->blend, range->mask, 0, 0) : hd_ordering_material(range->blend, range->mask);

        if (!material)
            return 0;
        if (range->native_actor)
        {
            float uniforms[5][4] = {
                {0},
            };

            memcpy(uniforms[0], view, sizeof(uniforms[0]));
            uniforms[4][3] = phase;
            vid_uniforms(&uniforms[0][0], 5);
        }
        else
            vid_uniforms(view, 1);
        vid_pass(material);
        if (!vid_submit(hd_ordering_mesh, NULL, range->first, range->count))
            return 0;
    }
    return 1;
}

sint32 hd_present_ordering(float phase)
{
    const HD_ORDERING_SNAPSHOT *ordering = &hd_ordering[hd_current_snapshot ^ 1];
    PSX_RECT scanout;
    sint32 width, height;

    if (xport_is_headless())
        return 0;
    if (hd_has_ordering && !ordering->failed && !hd_prepare_character_shadows(1, hd_history_reseed ? 1.0f : phase))
        return 0;
    vid_resize(&width, &height);
    if (!vid_begin(0.0f, 0.0f, 0.0f))
        return 0;
    if (hd_has_ordering && (ordering->count || ordering->retained_ui) && !ordering->failed && gpu_get_scanout_rect(&scanout))
    {
        if (ordering->mask_test)
        {
            if (!hd_masked_target)
                hd_masked_target = vid_target_create_masked();
            if (!vid_target_select(hd_masked_target))
            {
                vid_cancel();
                return 0;
            }
        }
        sint32 padding = ordering->match ? hd_padding_for_size(width, height, scanout.w) : 0;
        VID_RECT logical = {scanout.x - padding, scanout.y, scanout.w + 2 * padding, scanout.h};

        vid_viewport(padding ? (VID_RECT){0, 0, width, height} : vid_best_fit(width, height));
        if (!hd_ordering_submit(1, logical, hd_history_reseed ? 1.0f : phase, padding))
        {
            vid_cancel();
            return 0;
        }
    }
    return vid_end();
}

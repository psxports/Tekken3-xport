#ifndef STAGE_SCENE_H
#define STAGE_SCENE_H

#include "xport.h"
#include "psx.h"
#include "actor.h"
#include "geometry.h"

enum
{
    STAGE_GRID_PROJECT_WORDS = 126,
    STAGE_GRID_OUTPUT_WORDS = 123,
    STAGE_GRID_QUAD_WORDS = 100
};

enum
{
    STAGE_POLYGON_PACKET_BANK_BYTES = 8400,
    STAGE_POLYGON_PACKET_LIMIT = 200
};

typedef union STAGE_GRID_VERTEX
{
    uint32 packed;

    struct
    {
        sint16 z, x;
    };
} STAGE_GRID_VERTEX;

typedef struct STAGE_GRID_GEOMETRY
{
    STAGE_GRID_VERTEX vertices[STAGE_GRID_OUTPUT_WORDS];
    uint32 quads[STAGE_GRID_QUAD_WORDS];
    uint32 vertex_count;
    uint32 decoded_vertex_words;
    uint32 carry_offset;
} STAGE_GRID_GEOMETRY;

enum
{
    STAGE_UV_COUNT = 4
};

typedef union STAGE_UV_QUAD
{
    UV vertex[4];
    uint32 words[2];
} STAGE_UV_QUAD;

typedef uint32 (*STAGE_SCENE_RENDER)(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);

typedef struct STAGE_ACTOR_SAMPLE
{
    uint32 x;
    uint32 z;
} STAGE_ACTOR_SAMPLE;

enum
{
    STAGE_INSTANCE_CAPACITY = 36
};

typedef union STAGE_SCREEN_POINT
{
    uint32 bits;
    uint16 half[2];
    sint16 signed_half[2];
} STAGE_SCREEN_POINT;

typedef struct STAGE_POLYGON_CONTROL
{
    uint32 count_or_bytes;
    uint32 remaining;
} STAGE_POLYGON_CONTROL;

typedef struct STAGE_POLYGON_STREAM
{
    const uint8 *data;
    uint32 size;
} STAGE_POLYGON_STREAM;

typedef struct STAGE_POLYGON
{
    uint32 color;
    uint16 uv[4];
    uint16 clut;
    uint16 tpage;
    uint8 vertex[4];
    uint8 vertex_count;
    uint8 textured;
} STAGE_POLYGON;

uint32 stage_scene_decode_polygon(const uint8 *data, uint32 size, STAGE_POLYGON *polygon);

typedef struct STAGE_INSTANCE
{
    uint32 cell;
    uint32 polygon_count;
    STAGE_POLYGON_STREAM polygons;
    const GEOMETRY_VERTEX *vertices;
    uint32 vertex_count;
    sint16 rotation[3];
    sint16 pos[3];
} STAGE_INSTANCE;

typedef struct STAGE_FLOOR_TILE
{
    uint32 attributes;
    uint32 pal;
} STAGE_FLOOR_TILE;

typedef struct STAGE_FLOOR_DESCRIPTOR
{
    STAGE_FLOOR_TILE tiles[10][10];
    uint16 lighting_kind;
    sint16 shade_amplitude;
} STAGE_FLOOR_DESCRIPTOR;

typedef struct STAGE_INTRO_GRID_STATE
{
    uint8 cell_layer[10][10];
    STAGE_UV_QUAD uv[STAGE_UV_COUNT];
} STAGE_INTRO_GRID_STATE;

enum
{
    STAGE_INTRO_SPLIT_LIMIT = 11,
    STAGE_INTRO_SPLIT_PACKETS = STAGE_INTRO_SPLIT_LIMIT * 4
};

typedef struct STAGE_FLOOR_PACKET_BANKS
{
    POLY_GT4 match[2][STAGE_GRID_QUAD_WORDS];
    POLY_FT4 intro[2][STAGE_GRID_QUAD_WORDS];
    POLY_FT4 intro_split[2][STAGE_INTRO_SPLIT_PACKETS];
} STAGE_FLOOR_PACKET_BANKS;

typedef struct STAGE_CONFIGURATION_STORAGE
{
    union
    {
        GEOMETRY_VERTEX alignment;
        uint8 bytes[23100];
    } data;

    uint32 size;
} STAGE_CONFIGURATION_STORAGE;

typedef struct STAGE_SCENE_STATE
{
    STAGE_SCENE_RENDER render;
    uint32 floor_visible;
    uint32 overlay_frames;
    uint32 lighting_limit;
    STAGE_FLOOR_DESCRIPTOR floor;
    STAGE_FLOOR_PACKET_BANKS floor_packets;
    uint32 attenuation_distance;
    uint16 layer_count;
    uint8 cell_layer[10][10];
    uint32 spacing;
    uint32 columns;
    uint32 rows;
    STAGE_GRID_GEOMETRY grid;
    uint16 lighting_mode;
    STAGE_UV_QUAD uv[STAGE_UV_COUNT];
    uint32 instance_stage;
    uint32 instance_spacing;
    uint32 cell_origin_x;
    uint32 cell_origin_z;
    uint32 ray_step;
    uint32 instance_count;
    uint32 view_yaw;
    uint32 history_tick;
    STAGE_ACTOR_SAMPLE actor_history[2][4];
    STAGE_INSTANCE instances[STAGE_INSTANCE_CAPACITY];
    STAGE_CONFIGURATION_STORAGE cfg;
    uint32 prev_camera_yaw;
    uint32 sampled_camera_yaw;
    uint32 camera_forward[2];
    uint32 prev_camera_forward[2];
    STAGE_INTRO_GRID_STATE intro_grid;

    struct
    {
        TILE background[2];
        TILE overlay[2];
    } tiles;

    uint32 object_ordering[2][2];
    uint32 polygon_packets[2][STAGE_POLYGON_PACKET_BANK_BYTES / sizeof(uint32)];
} STAGE_SCENE_STATE;

extern STAGE_SCENE_STATE stage_scene;

uint32 stage_scene_draw_floor(const ACTOR_IDENTITY *first_actor, const ACTOR_IDENTITY *second_actor);
uint32 intro_floor_prepare(void);
uint32 intro_floor_draw(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
uint32 stage_scene_draw_lit_floor(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
uint32 stage_scene_select_renderer(uint32 mode);
uint32 stage_scene_draw_frame(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
uint32 stage_scene_init_background(uint32 mode);
uint32 stage_scene_draw_background(uint32 idx);
uint32 stage_scene_request_overlay(void);
void stage_scene_project_vertices(const uint8 *carry, uint32 *scr, uint16 *depths);
void stage_scene_load_grid(uint32 force);
uint32 stage_scene_storage_size(void);
uint32 stage_scene_init_instances(uint32 mode, uint32 intro);
uint32 stage_scene_reset_view_yaw(void);
uint32 stage_scene_draw_objects(void);

uint32 stage_scene_load_resources(uint32 archive);
uint32 stage_scene_load_cached_resources(void);
uint32 stage_cfg_storage_size(void);
uint32 stage_archive_storage_size(void);

uint32 stage_render_reserved_storage_size(void);

void stage_scene_recovery_cells(uint32 field_of_view, sint32 yaw, sint32 x, sint32 z, uint32 spacing, uint32 selection[36]);

typedef void (*STAGE_INTRO_EMIT)(void *context, uint32 layer, const POLY_FT4 *packet);
void stage_intro_floor_packets(const STAGE_GRID_GEOMETRY *geometry, const STAGE_FLOOR_TILE *tiles, const STAGE_UV_QUAD *uv_table, const uint8 *layers, uint32 tile_x, uint32 tile_z, const uint32 *screen, const uint16 *depths, uint32 pitch, uint32 threshold, POLY_FT4 *packets, POLY_FT4 *split, STAGE_INTRO_EMIT emit, void *context);

#endif

#ifndef RENDER_SCRATCH_H
#define RENDER_SCRATCH_H

#include <stddef.h>

#include "actor_pose.h"
#include "geometry.h"
#include "command_text.h"
#include "stage_scene.h"

typedef struct ACTOR_BLEND_SCRATCH
{
    ACTOR_POSE_CHANNELS src;
    uint8 reserved[16];
    ACTOR_POSE_CHANNELS target;
} ACTOR_BLEND_SCRATCH;

typedef struct ACTOR_ATTACHMENT_SCRATCH
{
    MATRIX rest;
    MATRIX composed;
    ACTOR_POSE_VECTOR_VIEW point;
    uint32 reserved_4c;
    uint32 parent_point[3];
    uint32 reserved_5c;
    uint32 relative[3];
    uint32 reserved_6c;
    uint32 normalized[3];
    uint32 reserved_7c;
    SVECTOR bias;
    uint32 reserved_88[2];
    MATRIX inverse;
} ACTOR_ATTACHMENT_SCRATCH;

typedef struct ACTOR_NORMALIZE_SCRATCH
{
    uint32 first_axis[3];
    uint32 reserved_first;
    uint32 second_axis[3];
    uint32 reserved_second;
    uint32 tmp[3];
} ACTOR_NORMALIZE_SCRATCH;

typedef struct ACTOR_POSE_TARGET_SLOT
{
    uint32 point[3];
    uint32 reserved;
} ACTOR_POSE_TARGET_SLOT;

typedef struct ACTOR_POSE_BUILD_SCRATCH
{
    ACTOR_POSE_MATRIX root;
    uint8 reserved[32];
    ACTOR_POSE_TARGET_SLOT target[4];
    ACTOR_POSE_MATRIX link[4];
} ACTOR_POSE_BUILD_SCRATCH;

typedef union ACTOR_FORCE_VERTEX_SCRATCH
{
    GEOMETRY_VERTEX vertices[8];
    MATRIX matrix;
    struct
    {
        uint8 reserved[20];
        uint32 pos[3];
    } translation;
} ACTOR_FORCE_VERTEX_SCRATCH;

typedef struct ACTOR_FORCE_DRAW_SCRATCH
{
    uint32 rotation_src[3];
    uint32 reserved_0c;
    ACTOR_FORCE_VERTEX_SCRATCH geometry;
    uint8 reserved_50[32];
    uint32 scr[8];
    uint16 depths[8];
} ACTOR_FORCE_DRAW_SCRATCH;

typedef char ACTOR_BLEND_SCRATCH_LAYOUT[(sizeof(ACTOR_BLEND_SCRATCH) == 212 &&
    offsetof(ACTOR_BLEND_SCRATCH, target) == 0x72) ? 1 : -1];
typedef char ACTOR_ATTACHMENT_SCRATCH_LAYOUT[(sizeof(ACTOR_ATTACHMENT_SCRATCH) == 176 &&
    offsetof(ACTOR_ATTACHMENT_SCRATCH, composed) == 0x20 &&
    offsetof(ACTOR_ATTACHMENT_SCRATCH, point) == 0x40 &&
    offsetof(ACTOR_ATTACHMENT_SCRATCH, parent_point) == 0x50 &&
    offsetof(ACTOR_ATTACHMENT_SCRATCH, relative) == 0x60 &&
    offsetof(ACTOR_ATTACHMENT_SCRATCH, normalized) == 0x70 &&
    offsetof(ACTOR_ATTACHMENT_SCRATCH, bias) == 0x80 &&
    offsetof(ACTOR_ATTACHMENT_SCRATCH, inverse) == 0x90) ? 1 : -1];
typedef char ACTOR_NORMALIZE_SCRATCH_LAYOUT[(sizeof(ACTOR_NORMALIZE_SCRATCH) == 44 &&
    offsetof(ACTOR_NORMALIZE_SCRATCH, second_axis) == 16 &&
    offsetof(ACTOR_NORMALIZE_SCRATCH, tmp) == 32) ? 1 : -1];
typedef char ACTOR_POSE_BUILD_SCRATCH_LAYOUT[(sizeof(ACTOR_POSE_BUILD_SCRATCH) == 256 &&
    sizeof(ACTOR_POSE_TARGET_SLOT) == 16 &&
    offsetof(ACTOR_POSE_BUILD_SCRATCH, target) == 0x40 &&
    offsetof(ACTOR_POSE_BUILD_SCRATCH, link) == 0x80) ? 1 : -1];
typedef char ACTOR_FORCE_DRAW_SCRATCH_LAYOUT[(sizeof(ACTOR_FORCE_DRAW_SCRATCH) == 160 &&
    offsetof(ACTOR_FORCE_DRAW_SCRATCH, geometry) == 0x10 &&
    offsetof(ACTOR_FORCE_VERTEX_SCRATCH, translation.pos) == 20 &&
    offsetof(ACTOR_FORCE_DRAW_SCRATCH, scr) == 0x70 &&
    offsetof(ACTOR_FORCE_DRAW_SCRATCH, depths) == 0x90) ? 1 : -1];

typedef union STAGE_INSTANCE_SCRATCH
{
    struct
    {
        MATRIX camera;
        MATRIX rotation;
        VECTOR origin;
        SVECTOR input;
        uint32 reserved_58[2];
        STAGE_SCREEN_POINT camera_pos[3];
        uint8 reserved_6c[20];
        STAGE_SCREEN_POINT relative_origin[3];
        uint32 reserved_8c;
        STAGE_SCREEN_POINT avg[2][4];
    } frame;
    struct
    {
        uint8 reserved[20];
        VECTOR output;
    } translation;
    struct
    {
        uint8 reserved[0x320];
        STAGE_POLYGON_CONTROL polygons;
    } draw;
    uint32 scr[256];
    STAGE_SCREEN_POINT point[256];
} STAGE_INSTANCE_SCRATCH;

typedef char STAGE_INSTANCE_SCRATCH_LAYOUT[(sizeof(STAGE_INSTANCE_SCRATCH) == 1024 &&
    sizeof(STAGE_SCREEN_POINT) == 4 && sizeof(STAGE_POLYGON_CONTROL) == 8 &&
    offsetof(STAGE_INSTANCE_SCRATCH, frame.rotation) == 0x20 &&
    offsetof(STAGE_INSTANCE_SCRATCH, frame.origin) == 0x40 &&
    offsetof(STAGE_INSTANCE_SCRATCH, frame.input) == 0x50 &&
    offsetof(STAGE_INSTANCE_SCRATCH, frame.camera_pos) == 0x60 &&
    offsetof(STAGE_INSTANCE_SCRATCH, frame.relative_origin) == 0x80 &&
    offsetof(STAGE_INSTANCE_SCRATCH, frame.avg) == 0x90 &&
    offsetof(STAGE_INSTANCE_SCRATCH, translation.output) == 0x14 &&
    offsetof(STAGE_INSTANCE_SCRATCH, draw.polygons) == 0x320) ? 1 : -1];

typedef struct ACTOR_POSE_RENDER_SCRATCH
{
    ACTOR_POSE_MATRIX camera[2];
    ACTOR_POSE_MATRIX world;
} ACTOR_POSE_RENDER_SCRATCH;

typedef char ACTOR_POSE_RENDER_SCRATCH_LAYOUT[(sizeof(ACTOR_POSE_RENDER_SCRATCH) == 96 &&
    offsetof(ACTOR_POSE_RENDER_SCRATCH, camera) == 0 && offsetof(ACTOR_POSE_RENDER_SCRATCH, world) == 64) ? 1 : -1];

typedef union BALL_VERTEX_SCRATCH
{
    GEOMETRY_VERTEX vertices[4];
    uint16 depths[42];
    SVECTOR origin;
} BALL_VERTEX_SCRATCH;

typedef union BALL_COLOR_SCRATCH
{
    uint32 word;
    CVECTOR vector;
    uint8 channel[4];
} BALL_COLOR_SCRATCH;

typedef char BALL_RENDER_SCRATCH_LAYOUT[(sizeof(BALL_VERTEX_SCRATCH) == 84 && sizeof(BALL_COLOR_SCRATCH) == 4) ? 1 : -1];

typedef struct SPRITE_RECT_SCRATCH
{
    uint32 command;
    uint32 clut;
    uint16 x;
    uint16 y;
    uint16 u;
    uint16 v;
    uint16 chunk_width;
    uint16 chunk_height;
    uint16 remaining_width;
    uint16 remaining_height;
    uint16 draw_mode;
    uint16 format;
    uint16 tex_shift;
    uint16 column_span;
    uint16 row_span;
    uint16 column_mask;
    uint16 row_mask;
} SPRITE_RECT_SCRATCH;

typedef char SPRITE_RECT_SCRATCH_LAYOUT[(sizeof(SPRITE_RECT_SCRATCH) == 40 &&
    offsetof(SPRITE_RECT_SCRATCH, x) == 8 && offsetof(SPRITE_RECT_SCRATCH, row_mask) == 36) ? 1 : -1];

typedef struct ACTOR_FACING_SCRATCH
{
    ACTOR_POSE_MATRIX frame;
    uint32 input[3];
    uint32 reserved;
    uint32 output[3];
} ACTOR_FACING_SCRATCH;

typedef char ACTOR_FACING_SCRATCH_LAYOUT[(sizeof(ACTOR_FACING_SCRATCH) == 60 &&
    offsetof(ACTOR_FACING_SCRATCH, input) == 32 && offsetof(ACTOR_FACING_SCRATCH, output) == 48) ? 1 : -1];

typedef union STAGE_GRID_SHADE_CACHE
{
    uint32 words[31];
    uint8 values[124];
} STAGE_GRID_SHADE_CACHE;

typedef char STAGE_GRID_SHADE_CACHE_LAYOUT[(sizeof(STAGE_GRID_SHADE_CACHE) == 124) ? 1 : -1];

typedef struct STAGE_NORMAL_GRID_SCRATCH
{
    uint32 scr[123];
    STAGE_UV_QUAD uv[4];
    STAGE_GRID_SHADE_CACHE cache;
    uint16 depths[123];
} STAGE_NORMAL_GRID_SCRATCH;

typedef struct STAGE_FORCE_GRID_SCRATCH
{
    uint32 scr[46];
    STAGE_UV_QUAD uv[4];
    union
    {
        STAGE_GRID_SHADE_CACHE cache;
        struct
        {
            uint8 reserved[46];
            uint16 depths[123];
        } proj;
    } lighting;
} STAGE_FORCE_GRID_SCRATCH;

typedef union STAGE_EMPTY_GRID_SCRATCH
{
    struct
    {
        uint8 reserved[8];
        STAGE_UV_QUAD uv[4];
    } texs;
    struct
    {
        uint8 reserved[40];
        STAGE_GRID_SHADE_CACHE cache;
    } lighting;
    struct
    {
        uint8 reserved[42];
        uint16 depths[123];
    } proj;
} STAGE_EMPTY_GRID_SCRATCH;

typedef union STAGE_GRID_SCRATCH
{
    uint32 scr[256];
    STAGE_NORMAL_GRID_SCRATCH normal;
    STAGE_FORCE_GRID_SCRATCH force;
    STAGE_EMPTY_GRID_SCRATCH empty;
} STAGE_GRID_SCRATCH;

typedef char STAGE_GRID_SCRATCH_LAYOUT[(sizeof(STAGE_GRID_SCRATCH) == 1024 &&
    offsetof(STAGE_NORMAL_GRID_SCRATCH, uv) == 492 &&
    offsetof(STAGE_NORMAL_GRID_SCRATCH, cache) == 524 &&
    offsetof(STAGE_NORMAL_GRID_SCRATCH, depths) == 648 &&
    offsetof(STAGE_FORCE_GRID_SCRATCH, uv) == 184 &&
    offsetof(STAGE_FORCE_GRID_SCRATCH, lighting.cache) == 216 &&
    offsetof(STAGE_FORCE_GRID_SCRATCH, lighting.proj.depths) == 262 &&
    offsetof(STAGE_EMPTY_GRID_SCRATCH, texs.uv) == 8 &&
    offsetof(STAGE_EMPTY_GRID_SCRATCH, lighting.cache) == 40 &&
    offsetof(STAGE_EMPTY_GRID_SCRATCH, proj.depths) == 42) ? 1 : -1];

typedef union ACTOR_DRAW_DEPTH
{
    sint16 val;
    uint16 bits;
} ACTOR_DRAW_DEPTH;

typedef struct ACTOR_DRAW_SCRATCH
{
    uint32 scr[110];
    ACTOR_DRAW_DEPTH depth[110];
    uint32 color[91];
} ACTOR_DRAW_SCRATCH;

typedef char ACTOR_DRAW_SCRATCH_LAYOUT[(sizeof(ACTOR_DRAW_DEPTH) == 2 && sizeof(ACTOR_DRAW_SCRATCH) == 1024 &&
    offsetof(ACTOR_DRAW_SCRATCH, scr) == 0 && offsetof(ACTOR_DRAW_SCRATCH, depth) == 0x1B8 &&
    offsetof(ACTOR_DRAW_SCRATCH, color) == 0x294) ? 1 : -1];

typedef struct TEXT_RENDER_SCRATCH
{
    uint32 glyphs; /* encoded resource coordinate */
    COMMAND_TEXT_PAIR cursor;
    COMMAND_TEXT_PAIR size;
    uint32 clut;
    uint16 tex_page;
    uint8 color;
    uint8 font_offset;
    uint16 advance[2];
    uint16 origin[2];
} TEXT_RENDER_SCRATCH;

/* views share the existing mapped object and retain every unwritten byte */
typedef union RENDER_SCRATCH
{
    TEXT_RENDER_SCRATCH text;
    COMMAND_TEXT_SCRATCH command;
    ACTOR_POSE_MATRIX pose;
} RENDER_SCRATCH;

typedef char TEXT_RENDER_SCRATCH_LAYOUT[(sizeof(TEXT_RENDER_SCRATCH) == 28 &&
    offsetof(TEXT_RENDER_SCRATCH, cursor) == 4 && offsetof(TEXT_RENDER_SCRATCH, size) == 8 &&
    offsetof(TEXT_RENDER_SCRATCH, clut) == 12 && offsetof(TEXT_RENDER_SCRATCH, tex_page) == 16 &&
    offsetof(TEXT_RENDER_SCRATCH, color) == 18 && offsetof(TEXT_RENDER_SCRATCH, font_offset) == 19 &&
    offsetof(TEXT_RENDER_SCRATCH, advance) == 20 && offsetof(TEXT_RENDER_SCRATCH, origin) == 24) ? 1 : -1];
typedef char RENDER_SCRATCH_LAYOUT[(sizeof(RENDER_SCRATCH) == 32 &&
    offsetof(RENDER_SCRATCH, text) == 0 && offsetof(RENDER_SCRATCH, command) == 0 &&
    offsetof(RENDER_SCRATCH, pose) == 0) ? 1 : -1];

typedef union RENDER_WORKSPACE
{
    uint8 text_buffer[1024];
    uint32 words[256];
    ACTOR_POSE_MATRIX pose;
    ACTOR_BLEND_SCRATCH blend;
    ACTOR_ATTACHMENT_SCRATCH attachment;
    ACTOR_DRAW_SCRATCH actor_draw;
    ACTOR_FORCE_DRAW_SCRATCH force_draw;
    ACTOR_FACING_SCRATCH facing;
    STAGE_INSTANCE_SCRATCH instances;
    STAGE_GRID_SCRATCH grid;
    struct
    {
        uint8 reserved[0x20];
        ACTOR_POSE_MATRIX pose;
    } offset20;
    struct
    {
        uint8 reserved[0x40];
        ACTOR_NORMALIZE_SCRATCH val;
    } normalization;
    struct
    {
        uint8 reserved[0x100];
        ACTOR_POSE_RENDER_SCRATCH val;
    } actor_matrices;
    struct
    {
        uint8 reserved[0x100];
        BALL_VERTEX_SCRATCH val;
    } ball_vertices;
    struct
    {
        uint8 reserved[0x200];
        BALL_COLOR_SCRATCH val;
    } ball_color;
    struct
    {
        uint8 reserved[0x200];
        uint32 points[87];
    } auxiliary;
    struct
    {
        uint8 reserved[0x300];
        ACTOR_POSE_BUILD_SCRATCH val;
    } pose_build;
    struct
    {
        uint8 reserved[0x300];
        SPRITE_RECT_SCRATCH val;
    } sprs;
    struct
    {
        uint8 reserved[0x380];
        RENDER_SCRATCH val;
    } presentation;
} RENDER_WORKSPACE;

typedef char RENDER_WORKSPACE_LAYOUT[(sizeof(RENDER_WORKSPACE) == 1024 &&
    offsetof(RENDER_WORKSPACE, offset20.pose) == 0x20 &&
    offsetof(RENDER_WORKSPACE, normalization.val) == 0x40 &&
    offsetof(RENDER_WORKSPACE, actor_matrices.val) == 0x100 &&
    offsetof(RENDER_WORKSPACE, ball_vertices.val) == 0x100 &&
    offsetof(RENDER_WORKSPACE, ball_color.val) == 0x200 &&
    offsetof(RENDER_WORKSPACE, auxiliary.points) == 0x200 &&
    offsetof(RENDER_WORKSPACE, pose_build.val) == 0x300 &&
    offsetof(RENDER_WORKSPACE, sprs.val) == 0x300 &&
    offsetof(RENDER_WORKSPACE, presentation.val) == 0x380) ? 1 : -1];

extern RENDER_WORKSPACE render_workspace;

#endif

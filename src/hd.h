#ifndef HD_H
#define HD_H

#include "psx.h"
#include "vid.h"
#include "actor_resource.h"
#include "geometry.h"

struct STAGE_INSTANCE;
struct STAGE_POLYGON;
struct STAGE_SCENE_STATE;
struct STAGE_FLOOR_TILE;
struct WORK_ORDERING_TABLE;
struct ACTOR_MODEL_RECORD;
struct PARTICLE;

typedef struct HD_VIEW_POSE
{
    MATRIXF transform;
    float focal, center_x, center_y, near_z;
    struct HD_NATIVE_SKELETON_CAPTURE *skeleton;
    uint8 native_actor, actor, bone;
} HD_VIEW_POSE;

enum
{
    HD_ACTORS = 3,
    HD_ACTOR_PARTS = 23
};

enum
{
    HD_SPECIAL_RIBBONS = HD_ACTORS * 10,
    HD_SPECIAL_FLOORS = HD_ACTORS * 4,
    HD_SPECIAL_PICKUPS = 4
};

typedef struct HD_ACTOR_SOURCE
{
    uint8 actor, part, model;
} HD_ACTOR_SOURCE;

typedef struct HD_ACTOR_PROJECTION
{
    VECTORF local[110];
    VECTORF shared[128];
} HD_ACTOR_PROJECTION;

typedef struct HD_ACTOR_PROGRAM HD_ACTOR_PROGRAM;
typedef struct HD_ACTOR_EXPRESSION HD_ACTOR_EXPRESSION;

typedef struct HD_ACTOR_SOURCE_STATE
{
    HD_ACTOR_EXPRESSION *local[110];
    HD_ACTOR_EXPRESSION *shared[128];
} HD_ACTOR_SOURCE_STATE;

enum
{
    HD_ACTOR_INVALID,
    HD_ACTOR_EMPTY,
    HD_ACTOR_DRAWABLE
};

typedef struct HD_FLOOR_LIGHTING
{
    sint32 mode, distance, scale, amplitude, limit, fallback;
    sint32 emitter[3][2];
} HD_FLOOR_LIGHTING;

typedef struct HD_FORCE_FOREGROUND_SOURCE
{
    const uint16 *tiles, *pals;
    uint32 columns, rows, stage, boss, bucket, scroll_divisor;
    float cosine, sine;
} HD_FORCE_FOREGROUND_SOURCE;

typedef struct HD_FORCE_FOREGROUND_PACKETS
{
    const void *data[4];
    uint32 bytes[4];
} HD_FORCE_FOREGROUND_PACKETS;

typedef struct HD_BALL_MODEL_SOURCE
{
    const GEOMETRY_VERTEX *vertices;
    const SVECTOR *normals;
    const uint8 (*triangles)[4], (*quads)[4];
    const uint32 *colors;
    MATRIXF camera, model, light_base;
    MATRIX color;
    sint32 background[3];
    uint32 flat_color, lit, exponent, overlay;
} HD_BALL_MODEL_SOURCE;

typedef struct HD_BALL_FLASH_EDGE
{
    sint16 first_x, second_x, y;
} HD_BALL_FLASH_EDGE;

void hd_capture_ball_flash(const MATRIX *camera, const VECTOR *position, const HD_BALL_FLASH_EDGE edges[4], const POLY_G3 *packets, uint32 bank, uint32 fixed_edges, uint32 *ordering);

void hd_capture_ball_court(const GEOMETRY_VERTEX vertices[2][18], const MATRIX *camera, const MATRIXF *model, const POLY_G4 *quads, const LINE_G2 (*lines)[2], uint32 bank);

void hd_capture_ball_shadow(uint32 quad, const GEOMETRY_VERTEX *vertices, const MATRIX *camera, const MATRIXF *model, const POLY_F4 *material, uint32 bank);

void hd_capture_ball_model(const HD_BALL_MODEL_SOURCE *source, uint32 *ordering, const void *triangles, const void *quads, uint32 bank);

void hd_prepare_ball_background(const uint16 *tiles, const uint16 *pals, uint32 world_scale);
void hd_capture_ball_background(const MATRIX *camera, const VECTOR *position, sint32 yaw, sint32 origin_yaw, uint32 column_shift, uint32 bank, const HD_FORCE_FOREGROUND_PACKETS *packets);
void hd_prepare_force_foreground(const HD_FORCE_FOREGROUND_SOURCE *source);
void hd_capture_force_foreground(const MATRIX *camera, const VECTOR *position, uint32 bank, const HD_FORCE_FOREGROUND_PACKETS *packets);

enum
{
    HD_EFFECT_SLOTS = 80,
    HD_PARTICLE_SLOTS = 21
};

void hd_restart_particle(uint32 slot);
void hd_capture_particle(uint32 slot, const struct PARTICLE *particle, const MATRIX *camera, const POLY_FT4 *packet, uint32 bank, uint32 flags);
void hd_restart_effect(uint32 slot);
void hd_capture_effect(uint32 slot, const SVECTOR *geometry, const MATRIXF *camera, const MATRIXF *projection, const VECTORF *relative, const POLY_FT4 *material, uint32 bank, uint32 flags);

void hd_texture_image(const PSX_RECT *words, uint32 mode);

typedef struct HD_UI_ANCHOR
{
    float x, y;
} HD_UI_ANCHOR;

void hd_ui_anchor_project(HD_UI_ANCHOR *anchor, const MATRIX *camera, const VECTOR *position);

typedef struct HD_UI_PRIMITIVE
{
    const void *packet;
    float xy[4][2], uv[4][2], corner_motion[4][2], translation_motion[2];
    uint32 colors[4], bytes;
    uint16 page, clut, sample_rect[2];
    uint8 count, flags, page_explicit, sample_flags;
    sint8 anchor;
} HD_UI_PRIMITIVE;

void hd_ui_backdrop_region(uint16 uv, uint16 width, uint16 height, uint32 repeat_axes);
void hd_ui_backdrop_end(void);
void hd_ui_translate(float x, float y, float motion_x, float motion_y);
void hd_ui_vertices_motion(const void *packet, const float before[4][2], const float current[4][2]);
// the packet owner registers its complete marker array before linking
void hd_capture_ui_marker(const HD_UI_PRIMITIVE *source, uint32 *ordering);
void hd_ui_text_offset(float x, float y, float motion_y);
void hd_capture_ui_primitive(const HD_UI_PRIMITIVE *source);
void hd_capture_ui_rectangle(const void *packet, uint32 bytes, uint32 color, uint32 xy, uint32 size, uint32 uv, uint16 page, uint32 textured);
void hd_capture_ui_polygon(const void *packet, uint32 bytes, uint32 count, const uint32 *colors, const uint32 *xy, const uint32 *uv, uint16 page, uint16 clut);
void hd_ui_packet_write(const void *packet, size_t bytes);
void hd_capture_ui_glyph(const void *packet, sint16 x, sint16 y, uint16 width, uint16 height, uint16 uv, uint16 page, uint16 clut);

void hd_capture_aux_vertices(uint32 actor, uint32 bone, uint32 first, uint32 count, ACTOR_RESOURCE_INPUT input, const MATRIX *pose, const void *owner);
void hd_capture_aux_face(uint32 actor, uint32 face, uint32 quad, const void *packet, const uint8 indices[4], uint32 color);
void hd_capture_aux_end(uint32 actor);

typedef struct HD_SPECIAL_QUAD
{
    MATRIXF camera, model;
    VECTORF relative;
    SVECTOR geometry[4], ribbon[4];
    uint32 colors[4];
    uint16 uv[4], page, clut;
    uint8 command, mode, bias;
    const void *packet;
    uint32 overlay;
} HD_SPECIAL_QUAD;

void hd_restart_special_quad(uint32 slot);
const uint32 *hd_special_quad_marker(uint32 slot, uint32 bank, uint32 original_link);
void hd_capture_special_quad(uint32 slot, const HD_SPECIAL_QUAD *source, uint32 *ordering, uint32 bank);

void hd_step_begin(sint32 capture);
void hd_capture_ordering_begin(void);
void hd_capture_ordering_end(void);
void hd_submit_ordering(uint32 *tail, sint32 capture, uint32 rebuild_scene, uint32 draw_bank, sint32 retained_ui_y);
void hd_restore_software(void);
void hd_reset_snapshots(void);
void hd_reseed_snapshots(void);
sint32 hd_world_padding(void);
sint32 hd_skip_software_world(void);
void hd_capture_stage_recovery(sint32 x, sint32 z, sint32 yaw, uint32 spacing, uint32 field_of_view);
void hd_anchor_ui(uint32 first, uint32 end, uint32 side);
void hd_span_drawable(const void *packet);
void hd_begin_ordering(uint32 *tail, uint32 bank);
sint32 hd_mark_wide_polygon(const void *packet);
uint32 *hd_wide_stage_packet(void);
void hd_forget_stage(void);
void hd_begin_actor(uint32 actor);
void hd_capture_actor_root(uint32 actor, const uint16 angles[3], const MATRIX *root);
void hd_capture_actor_bone(uint32 actor, uint32 bone, sint32 parent, const MATRIX *local);
void hd_capture_actor_pose(uint32 actor, const MATRIXF local[22]);
void hd_capture_actor_rotation(uint32 actor, uint32 bone, const MATRIXF *rotation);
void hd_capture_actor_part_pose(uint32 actor, uint32 part, uint32 bone);
void hd_forget_actor(uint32 actor);
void hd_capture_stage(const MATRIX *rotation, const MATRIX *translation);
void hd_capture_stage_native(sint32 yaw, const VECTORF *relative);
void hd_camera_transform(MATRIXF *out, sint32 kind);
void hd_actor_world_transform(uint32 actor, uint32 bone, MATRIXF *out);
void hd_set_shadow_light(uint32 yaw, uint32 pitch, uint32 color);
sint32 hd_prepare_character_shadows(sint32 previous, float phase);
void hd_prepare_stage(const struct STAGE_INSTANCE *instances, uint32 count);
void hd_capture_stage_group(const uint32 *marker, const uint32 *end, const uint32 *cells, uint32 backdrop);
sint32 hd_capture_floor(const MATRIX *camera, uint32 origin_x, uint32 origin_z);
void hd_capture_floor_scene(const struct STAGE_SCENE_STATE *scene, uint32 cell_x, uint32 cell_z, uint32 bank, const HD_FLOOR_LIGHTING *lighting, const uint8 *attenuation);
void hd_capture_intro_floor(const struct STAGE_SCENE_STATE *scene, const struct STAGE_FLOOR_TILE *tiles, uint32 cell_x, uint32 cell_z, uint32 bank, uint32 pitch, uint32 threshold);
void hd_capture_actor_part(uint32 actor, uint32 part, const MATRIX *camera, struct ACTOR_MODEL_RECORD *const models[2]);
void hd_capture_actor_light_pose(uint32 actor, uint32 part, const MATRIX *light, const MATRIX *world);
void hd_capture_actor_light_native(uint32 actor, uint32 part, const MATRIXF *light);
sint32 hd_capture_actor_model(HD_ACTOR_SOURCE source, ACTOR_RESOURCE_INPUT vertices);
void hd_prepare_actor_mesh(HD_ACTOR_SOURCE source, ACTOR_RESOURCE_INPUT polygons, ACTOR_RESOURCE_INPUT textures, uint32 first_uv, uint32 second_uv, uint32 uv_adjust);
void hd_capture_actor_mesh_face(HD_ACTOR_SOURCE source, uint32 face, const void *packet);
void hd_prepare_actor_lighting(HD_ACTOR_SOURCE source, ACTOR_RESOURCE_INPUT input, uint32 color);
void hd_capture_actor_lighting(HD_ACTOR_SOURCE source, uint32 color);
void hd_capture_actor_face_lighting(HD_ACTOR_SOURCE source, uint32 face, uint32 bank, uint32 update);
void hd_capture_actor_scene(HD_ACTOR_SOURCE source, uint32 bank, uint32 update, const struct WORK_ORDERING_TABLE *ordering, ACTOR_PACKET_CURSOR packets);
void hd_capture_actor_face(HD_ACTOR_SOURCE source, uint32 quad, const void *packet, const uint8 indices[4]);
sint32 hd_actor_project_vertices(HD_ACTOR_PROJECTION *projection, ACTOR_RESOURCE_INPUT input, const HD_VIEW_POSE *pose);
HD_ACTOR_PROGRAM *hd_actor_compile_vertices(ACTOR_RESOURCE_INPUT input);
void hd_actor_release_program(HD_ACTOR_PROGRAM *program);
void hd_actor_clear_source(HD_ACTOR_SOURCE_STATE *state);
// a non-null projection maintains the retained cpu oracle; runtime uses only source expressions
sint32 hd_actor_execute_vertices(HD_ACTOR_SOURCE_STATE *state, HD_ACTOR_PROGRAM *program, const HD_VIEW_POSE *pose, HD_ACTOR_PROJECTION *projection);
void hd_actor_evaluate_source(const HD_ACTOR_SOURCE_STATE *state, HD_ACTOR_PROJECTION *projection);
sint32 hd_ordering_submit(sint32 previous, VID_RECT logical_view, float phase, sint32 padding);
sint32 hd_present_ordering(float phase);
void hd_free(void);

#endif

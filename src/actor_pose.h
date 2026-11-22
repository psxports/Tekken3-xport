#ifndef ACTOR_POSE_H
#define ACTOR_POSE_H

#include <stddef.h>

#include "xport.h"
#include "actor.h"
#include "animation_resource.h"
#include "resource_queue.h"
#include "replay.h"
#include "psx.h"

typedef struct POSE_COMPRESSED_WORD
{
    uint8 low;
    uint8 high;
} POSE_COMPRESSED_WORD;

typedef char POSE_COMPRESSED_WORD_LAYOUT[(sizeof(POSE_COMPRESSED_WORD) == 2) ? 1 : -1];

static inline uint16 pose_compressed_word(const POSE_COMPRESSED_WORD *word)
{
    return (uint16)((uint16)word->low | ((uint16)word->high << 8));
}

typedef union
{
    SVECTOR packed;
    uint32 word[3];
    uint16 half[6];
} ACTOR_POSE_VECTOR_VIEW;

typedef char ACTOR_POSE_VECTOR_VIEW_ALIAS[(sizeof(ACTOR_POSE_VECTOR_VIEW) == 12 && sizeof(SVECTOR) == 8 && offsetof(ACTOR_POSE_VECTOR_VIEW, packed) == 0 && offsetof(ACTOR_POSE_VECTOR_VIEW, word) == 0 && offsetof(ACTOR_POSE_VECTOR_VIEW, half) == 0) ? 1 : -1];

typedef union
{
    MATRIX sdk;
    uint32 word[8];
    uint16 half[16];
} ACTOR_POSE_MATRIX;

typedef char ACTOR_POSE_MATRIX_ALIAS[(sizeof(ACTOR_POSE_MATRIX) == 32 && sizeof(MATRIX) == 32 && offsetof(MATRIX, t) == 20 && offsetof(ACTOR_POSE_MATRIX, sdk) == 0 && offsetof(ACTOR_POSE_MATRIX, word) == 0 && offsetof(ACTOR_POSE_MATRIX, half) == 0) ? 1 : -1];

typedef struct ACTOR_POSE_NODE
{
    ACTOR_POSE_MATRIX world, camera;
    struct ACTOR_POSE_NODE *parent;
} ACTOR_POSE_NODE;

typedef struct
{
    ACTOR_POSE_NODE root;
    ACTOR_POSE_NODE node[24];
} ACTOR_POSE_HIERARCHY;

extern ACTOR_POSE_HIERARCHY actor_pose_hierarchy[3];

void actor_pose_set_parent(ACTOR_POSE_NODE *parent, ACTOR_POSE_NODE *object);

typedef union
{
    MATRIX sdk[22];
    ACTOR_POSE_MATRIX matrix[22];
} ACTOR_POSE_LOCAL_MATRICES;

typedef char ACTOR_POSE_LOCAL_ALIAS[(sizeof(ACTOR_POSE_LOCAL_MATRICES) == 22 * sizeof(ACTOR_POSE_MATRIX) && offsetof(ACTOR_POSE_LOCAL_MATRICES, sdk) == 0 && offsetof(ACTOR_POSE_LOCAL_MATRICES, matrix) == 0) ? 1 : -1];

typedef struct
{
    ACTOR_POSE_LOCAL_MATRICES cur;
    ACTOR_POSE_MATRIX prev[18];
    ACTOR_POSE_MATRIX delta[18];
} ACTOR_POSE_FRAME_CACHE;

extern ACTOR_POSE_FRAME_CACHE actor_pose_frame_cache[3];
extern ACTOR_POSE_MATRIX actor_pose_root[3];

enum
{
    ACTOR_POSE_CHANNEL_COUNT = 49,
    ACTOR_POSE_TARGET_COUNT = 4,
    ACTOR_POSE_ROTATION_COUNT = 10
};

typedef struct
{
    uint16 root_translation[3];
    uint16 target[ACTOR_POSE_TARGET_COUNT][3];
    uint16 solver_parameter[ACTOR_POSE_TARGET_COUNT];
    uint16 rotation[ACTOR_POSE_ROTATION_COUNT][3];
} ACTOR_POSE_CHANNEL_PARTS;

typedef union
{
    ACTOR_POSE_CHANNEL_PARTS parts;
    uint16 channel[ACTOR_POSE_CHANNEL_COUNT];
} ACTOR_POSE_CHANNELS;

typedef char ACTOR_POSE_CHANNEL_ALIAS[(sizeof(ACTOR_POSE_CHANNELS) == 98 && offsetof(ACTOR_POSE_CHANNEL_PARTS, root_translation) == 0 && offsetof(ACTOR_POSE_CHANNEL_PARTS, target) == 6 && offsetof(ACTOR_POSE_CHANNEL_PARTS, solver_parameter) == 30 && offsetof(ACTOR_POSE_CHANNEL_PARTS, rotation) == 38 && offsetof(ACTOR_POSE_CHANNELS, channel) == 0 && offsetof(ACTOR_POSE_CHANNELS, parts) == 0) ? 1 : -1];

typedef struct
{
    uint16 root_translation[3];
    ACTOR_POSE_CHANNELS pose;
    uint32 skip_blend_once;
} ACTOR_POSE_DECODE_WORKSPACE;

typedef char ACTOR_POSE_DECODE_LAYOUT[(sizeof(ACTOR_POSE_DECODE_WORKSPACE) == 108 && offsetof(ACTOR_POSE_DECODE_WORKSPACE, pose) == 6 && offsetof(ACTOR_POSE_DECODE_WORKSPACE, skip_blend_once) == 104) ? 1 : -1];

extern ACTOR_POSE_DECODE_WORKSPACE actor_pose_decode_workspace;

typedef union
{
    uint16 half[4];
    uint32 word[2];
} ACTOR_POSE_LOOK_ANGLES;

typedef struct
{
    ACTOR_POSE_LOOK_ANGLES cur, target;
    uint8 enabled, restart, ticks, reserved;
} ACTOR_POSE_LOOK_RECORD;

typedef struct
{
    MATRIX basis;
    ACTOR_POSE_LOOK_RECORD side[2];
    uint8 basis_ready;
} ACTOR_POSE_LOOK_STATE;

typedef char ACTOR_POSE_LOOK_ALIAS[(sizeof(ACTOR_POSE_LOOK_ANGLES) == 8 && sizeof(ACTOR_POSE_LOOK_RECORD) == 20 && offsetof(ACTOR_POSE_LOOK_RECORD, target) == 8 && offsetof(ACTOR_POSE_LOOK_RECORD, enabled) == 16) ? 1 : -1];

extern ACTOR_POSE_LOOK_STATE actor_pose_look;

MATRIX *actor_pose_build_scene_rotation(const SVECTOR *angles, MATRIX *output);
uint32 actor_pose_reset_look(void);

typedef struct POSE_CHANNEL_INPUT
{
    const POSE_COMPRESSED_WORD *words;
    size_t count;
} POSE_CHANNEL_INPUT;

POSE_CHANNEL_INPUT pose_stream_channel(RESOURCE_ARCHIVE_SECTION src, uint32 word);
uint32 actor_pose_track_len(POSE_CHANNEL_INPUT rec);
uint32 actor_pose_decode_track(POSE_CHANNEL_INPUT data, uint16 *output, uint32 sample);
RESOURCE_ARCHIVE_SECTION actor_pose_stream_src(ACTOR_RESOURCE_INPUT input);
uint32 actor_pose_decode_root(RESOURCE_ARCHIVE_SECTION src, uint16 *output, sint32 frame);
uint32 actor_pose_decode_channels(RESOURCE_ARCHIVE_SECTION src, ACTOR_POSE_CHANNELS *output, sint32 frame);

enum
{
    ACTOR_POSE_LINK_COUNT = 4,
    ACTOR_POSE_BASIS_WORD_COUNT = 5
};

const ACTOR_POSE_MATRIX *actor_pose_set_transposed_gte_rotation(const ACTOR_POSE_MATRIX *matrix);

uint32 actor_pose_build_matrices(const ACTOR_POSE_CHANNELS *pose, MATRIX *matrices, uint32 *written_mask);
uint32 actor_pose_build_matrices_float(const ACTOR_POSE_CHANNELS *pose, const MATRIXF rest[22], MATRIXF matrices[22]);
void actor_pose_render_matrices_float(const ACTOR_IDENTITY *actor, const ACTOR_POSE_CHANNELS *pose, MATRIXF matrices[22]);
void actor_pose_reset_render(void);
void actor_pose_clone_render(uint32 destination, uint32 source);
void actor_pose_bind_render(uint32 actor, uint32 bone, sint32 x, sint32 y, sint32 z);
void actor_pose_update_look(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);

typedef struct ACTOR_POSE_BLEND
{
    uint16 root_cache[3];
    uint16 root_delta[3];
    uint16 fraction;
    uint32 mode;
    uint32 prev_animation_identity;
    uint32 duration;
    uint32 progress;
    ACTOR_ANIMATION_REFERENCE src_animation;
    ACTOR_ANIMATION_REFERENCE target_animation;
    uint8 src_frame;
    uint8 target_frame;
} ACTOR_POSE_BLEND;

extern ACTOR_POSE_BLEND actor_pose_blend[3];

typedef struct ACTOR_POSE_WORKSPACE
{
    uint32 slow_phase;
    uint32 fast_phase;
    uint32 amplitude;
    SVECTOR angles;
    uint32 blend_hold_updates;
} ACTOR_POSE_WORKSPACE;

extern ACTOR_POSE_WORKSPACE actor_pose_workspace;

ACTOR_POSE_MATRIX *actor_pose_update_sway(const ACTOR_IDENTITY *actor, uint32 bone, uint32 angle, REPLAY_ACTOR_TRACK track);
void actor_pose_reset_blend(const ACTOR_IDENTITY *object);
uint32 actor_pose_update_blend(const ACTOR_IDENTITY *actor);

uint32 actor_pose_clear_blend_progress(void);
uint32 actor_pose_update_root_transform(const ACTOR_IDENTITY *actor, REPLAY_ACTOR_TRACK track);

typedef struct ACTOR_ATTACHMENT_PROFILE
{
    uint16 angle_row, metadata;
    sint16 pos_weight, rotation_weight, forward_offset, rotation_bias;
    uint16 mode;
    sint16 target_bone;
    sint16 target_offset[3];
    sint16 target_row;
} ACTOR_ATTACHMENT_PROFILE;

typedef struct
{
    uint16 rest_rotation[3];
    uint16 initialized;
    const ACTOR_ATTACHMENT_PROFILE *profile;
} ACTOR_POSE_ATTACHMENT;

typedef struct
{
    ACTOR_POSE_ATTACHMENT part[4];
    uint32 target_yaw, target_pitch;
} ACTOR_POSE_SECONDARY;

extern ACTOR_POSE_SECONDARY actor_pose_secondary[3];

uint32 actor_pose_init_attachment(uint32 idx, const ACTOR_IDENTITY *object, uint16 rotation_x, uint16 rotation_y, uint16 rotation_z);
void actor_pose_update_attachment(const ACTOR_IDENTITY *actor, uint32 bone);

ACTOR_POSE_MATRIX *actor_pose_compose_short(const ACTOR_POSE_MATRIX *left, const ACTOR_POSE_MATRIX *right, ACTOR_POSE_MATRIX *output);
ACTOR_POSE_MATRIX *actor_pose_compose_long(const ACTOR_POSE_MATRIX *left, const ACTOR_POSE_MATRIX *right, ACTOR_POSE_MATRIX *output);
void actor_pose_set_gte_matrix(const ACTOR_POSE_MATRIX *matrix);
uint32 actor_pose_blend_rotation(const ACTOR_POSE_MATRIX *delta, const ACTOR_POSE_MATRIX *base, uint32 scale, ACTOR_POSE_MATRIX *output);
uint32 actor_pose_orthonormalize(const ACTOR_POSE_MATRIX *input, ACTOR_POSE_MATRIX *output);

#endif

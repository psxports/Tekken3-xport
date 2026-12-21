#include <math.h>
#include <string.h>

#include "actor_pose.h"
#include "game_functions.h"
#include "hd.h"
#include "render_scratch.h"

static const uint32 *actor_pose_transform_target(const uint16 *point, const uint32 *origin, const uint32 *translation, uint32 *output);
static ACTOR_POSE_MATRIX *actor_pose_compose_joint(const ACTOR_POSE_MATRIX *left, const MATRIX *right, ACTOR_POSE_MATRIX *output, const uint32 *translation_point);
static uint32 actor_pose_solve_limb(const uint32 *point, uint32 angle, MATRIX *output, uint32 mode);
static MATRIX *actor_pose_build_rotation(sint32 x, sint32 y, sint32 z, MATRIX *output);
static void actor_pose_rotation_float(sint32 x, sint32 y, sint32 z, MATRIXF *output);
static uint32 actor_pose_rotate_limb_plane(MATRIX *matrix, uint32 sine, uint32 cosine);
static uint32 actor_pose_normalize_vector(const uint32 *input, uint32 *output);
static uint32 actor_pose_normalize_components(uint32 x, uint32 y, uint32 z, uint32 *normalized);
static void actor_pose_cross_vectors(const uint32 *left, const uint32 *right, uint32 *output);
static MATRIX *actor_pose_build_packed_rotation(const SVECTOR *angles, MATRIX *output);
static uint32 actor_pose_transform_look_target(const uint32 *basis, uint32 *first_output, const SVECTOR *vector, uint32 *output);
static MATRIX *actor_pose_build_root_rotation(const uint16 *angles, MATRIX *output);

typedef struct ACTOR_RENDER_POSE
{
    MATRIXF current[22], previous[22], delta[18];
} ACTOR_RENDER_POSE;

static ACTOR_RENDER_POSE actor_render_pose[3];
static void actor_pose_render_blend(const ACTOR_IDENTITY *actor, const ACTOR_POSE_CHANNELS *source, const ACTOR_POSE_CHANNELS *target);

void actor_pose_reset_render(void)
{
    memset(actor_render_pose, 0, sizeof(actor_render_pose));
}

void actor_pose_clone_render(uint32 destination, uint32 source)
{
    actor_render_pose[destination] = actor_render_pose[source];
}

void actor_pose_bind_render(uint32 actor, uint32 bone, sint32 x, sint32 y, sint32 z)
{
    actor_render_pose[actor].current[bone].t[0] = (float)x;
    actor_render_pose[actor].current[bone].t[1] = (float)y;
    actor_render_pose[actor].current[bone].t[2] = (float)z;
}

static void actor_pose_render_rotation(uint32 actor, uint32 bone, uint32 storage, const MATRIXF *rotation)
{
    memcpy(actor_render_pose[actor].current[storage].m, rotation->m, sizeof(rotation->m));
    hd_capture_actor_rotation(actor, bone, rotation);
}

ACTOR_POSE_WORKSPACE actor_pose_workspace;
ACTOR_POSE_BLEND actor_pose_blend[3];

ACTOR_POSE_SECONDARY actor_pose_secondary[3];
ACTOR_POSE_HIERARCHY actor_pose_hierarchy[3];
ACTOR_POSE_FRAME_CACHE actor_pose_frame_cache[3];
ACTOR_POSE_MATRIX actor_pose_root[3];
ACTOR_POSE_DECODE_WORKSPACE actor_pose_decode_workspace;

ACTOR_POSE_LOOK_STATE actor_pose_look;

static const uint32 pose_look_basis[6] = {0x00001000, 0x00000000, 0x10000000, 0x00000000, 0x00000000, 0x00001000};

static const SVECTOR pose_look_vectors[3] = {
    {16384, 0, 16384, 0},
    {4096,  0, 0,     0},
    {0,     0, 4096,  0},
};

static const uint16 pose_normalization_lookup[384] = {0x3308, 0x8003, 0x33A4, 0x8003, 0x329C, 0x8003, 0x334C, 0x8003, 0x0000, 0x0000, 0x3428, 0x8003, 0x3520, 0x8003, 0x33F4, 0x8003, 0x3498, 0x8003, 0x3520, 0x8003, 0x3428, 0x8003, 0x34D4, 0x8003, 0x0100, 0x0001, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0100, 0x0000, 0x0000, 0x0000, 0x0100, 0x0503, 0x0706, 0x0908, 0x0B0A, 0x0D0C, 0x0F0E, 0x1110, 0x1312, 0x1615, 0x1817, 0x1A19, 0x0100, 0x0C0B, 0x0E0D, 0x100F, 0x0311, 0x0504, 0x0706, 0x0908, 0x020A, 0x1312, 0x1514, 0x1716, 0xFFFF, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0000, 0x0001, 0x0001, 0x0001, 0x0000, 0x0001, 0x0001, 0x0001, 0x0001, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x1000, 0x0000, 0x0000, 0x0000, 0x0000, 0x1000, 0x0000, 0x0000, 0x0000, 0x0000, 0x1000, 0x0000,
                                                      0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x4000, 0x0000, 0x4000, 0x0000, 0x1000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x1000, 0x0000, 0x00FF, 0x0000, 0xFF00, 0x0000, 0xFCB8, 0x00F0, 0xF8B0, 0x00E0, 0xF4A8, 0x00D0, 0xF0A0, 0x00C0, 0xEC98, 0x00B0, 0xE890, 0x00A0, 0xE488, 0x0090, 0xE080, 0x0080, 0xDC78, 0x0070, 0xD870, 0x0060, 0xD468, 0x0050, 0xD060, 0x0040, 0xCC58, 0x0030, 0xC850, 0x0020, 0xC448, 0x0010, 0xC040, 0x0000, 0xC040, 0x0000, 0xC448, 0x0010, 0xC850, 0x0020, 0xCC58, 0x0030, 0xD060, 0x0040, 0xD468, 0x0050, 0xD870, 0x0060, 0xDC78, 0x0070, 0xE080, 0x0080, 0xE488, 0x0090, 0xE890, 0x00A0, 0xEC98, 0x00B0, 0xF0A0, 0x00C0, 0xF4A8, 0x00D0, 0xF8B0, 0x00E0, 0xFCB8, 0x00F0,
                                                      0x1000, 0x0FE0, 0x0FC1, 0x0FA3, 0x0F85, 0x0F68, 0x0F4C, 0x0F30, 0x0F15, 0x0EFB, 0x0EE1, 0x0EC7, 0x0EAE, 0x0E96, 0x0E7E, 0x0E66, 0x0E4F, 0x0E38, 0x0E22, 0x0E0C, 0x0DF7, 0x0DE2, 0x0DCD, 0x0DB9, 0x0DA5, 0x0D91, 0x0D7E, 0x0D6B, 0x0D58, 0x0D45, 0x0D33, 0x0D21, 0x0D10, 0x0CFF, 0x0CEE, 0x0CDD, 0x0CCC, 0x0CBC, 0x0CAC, 0x0C9C, 0x0C8D, 0x0C7D, 0x0C6E, 0x0C5F, 0x0C51, 0x0C42, 0x0C34, 0x0C26, 0x0C18, 0x0C0A, 0x0BFD, 0x0BEF, 0x0BE2, 0x0BD5, 0x0BC8, 0x0BBB, 0x0BAF, 0x0BA2, 0x0B96, 0x0B8A, 0x0B7E, 0x0B72, 0x0B67, 0x0B5B, 0x0B50, 0x0B45, 0x0B39, 0x0B2E, 0x0B24, 0x0B19, 0x0B0E, 0x0B04, 0x0AF9, 0x0AEF, 0x0AE5, 0x0ADB, 0x0AD1, 0x0AC7, 0x0ABD, 0x0AB4, 0x0AAA, 0x0AA1, 0x0A97, 0x0A8E, 0x0A85, 0x0A7C, 0x0A73, 0x0A6A, 0x0A61, 0x0A59, 0x0A50, 0x0A47, 0x0A3F, 0x0A37, 0x0A2E, 0x0A26,
                                                      0x0A1E, 0x0A16, 0x0A0E, 0x0A06, 0x09FE, 0x09F6, 0x09EF, 0x09E7, 0x09E0, 0x09D8, 0x09D1, 0x09C9, 0x09C2, 0x09BB, 0x09B4, 0x09AD, 0x09A5, 0x099E, 0x0998, 0x0991, 0x098A, 0x0983, 0x097C, 0x0976, 0x096F, 0x0969, 0x0962, 0x095C, 0x0955, 0x094F, 0x0949, 0x0943, 0x093C, 0x0936, 0x0930, 0x092A, 0x0924, 0x091E, 0x0918, 0x0912, 0x090D, 0x0907, 0x0901, 0x08FB, 0x08F6, 0x08F0, 0x08EB, 0x08E5, 0x08E0, 0x08DA, 0x08D5, 0x08CF, 0x08CA, 0x08C5, 0x08BF, 0x08BA, 0x08B5, 0x08B0, 0x08AB, 0x08A6, 0x08A1, 0x089C, 0x0897, 0x0892, 0x088D, 0x0888, 0x0883, 0x087E, 0x087A, 0x0875, 0x0870, 0x086B, 0x0867, 0x0862, 0x085E, 0x0859, 0x0855, 0x0850, 0x084C, 0x0847, 0x0843, 0x083E, 0x083A, 0x0836, 0x0831, 0x082D, 0x0829, 0x0824, 0x0820, 0x081C, 0x0818, 0x0814, 0x0810, 0x080C, 0x0808, 0x0804};

static const uint8 pose_rotation_bones[ACTOR_POSE_ROTATION_COUNT] = {0, 1, 11, 2, 3, 7, 6, 10, 14, 17};

static const uint32 pose_solver_basis[ACTOR_POSE_BASIS_WORD_COUNT] = {0x00000000, 0x0000F000, 0x00001000, 0x00001000, 0x00000000};

static const uint32 pose_solver_link_offsets[ACTOR_POSE_LINK_COUNT][3] = {
    {0x00000000, 0x00000000, 0x00000000},
    {0x0000015E, 0x00000000, 0xFFFFFF9C},
    {0x0000015E, 0x00000000, 0x00000064},
    {0x00000000, 0x00000000, 0x00000000},
};

static const uint32 pose_solver_target_offsets[ACTOR_POSE_TARGET_COUNT][3] = {
    {0xFFFFFF74, 0x00000000, 0x00000000},
    {0xFFFFFF74, 0x00000000, 0x00000000},
    {0xFFFFFF60, 0x00000000, 0x00000064},
    {0xFFFFFF60, 0x00000000, 0xFFFFFF9C},
};

typedef struct
{
    uint32 yaw_z, yaw_x, pitch_y, pitch_len, yaw_scale, pitch_scale;
} ACTOR_ATTACHMENT_AXES;

static const ACTOR_ATTACHMENT_PROFILE attachment_profiles[39] = {
    {0, 0, 1,   2,   192, 32,  256, 128, 0,     0,      1,     1     },
    {1, 2, 192, 32,  256, 128, 0,   0,   1,     1,      128,   64    },
    {1, 1, 128, 64,  128, 192, 0,   0,   1,     1,      128,   64    },
    {1, 1, 128, 64,  128, 192, 0,   0,   1,     2,      128,   64    },
    {1, 2, 128, 64,  144, 128, 0,   0,   1,     2,      128,   64    },
    {1, 2, 128, 64,  144, 128, 0,   0,   1,     2,      128,   64    },
    {1, 2, 128, 64,  144, 128, 0,   0,   5,     1,      160,   64    },
    {5, 1, 160, 64,  128, 192, 0,   0,   1,     1,      128,   24    },
    {5, 2, 160, 48,  128, 192, 0,   0,   5,     2,      112,   128   },
    {5, 2, 112, 128, 256, 96,  0,   0,   5,     1,      128,   16    },
    {5, 1, 128, 16,  128, 192, 0,   0,   5,     1,      160,   64    },
    {5, 1, 160, 64,  64,  192, 0,   0,   1,     2,      208,   32    },
    {1, 2, 208, 32,  128, 192, 0,   0,   5,     1,      160,   32    },
    {5, 2, 128, 64,  128, 192, 0,   0,   5,     2,      128,   64    },
    {5, 2, 128, 64,  128, 192, 0,   0,   5,     2,      144,   48    },
    {5, 2, 144, 48,  96,  192, 1,   12,  320,   -48,    0,     9     },
    {5, 2, 144, 48,  96,  192, 1,   15,  352,   -96,    0,     0     },
    {5, 1, 144, 32,  128, 192, 0,   12,  400,   128,    0,     1     },
    {5, 2, 160, 48,  128, 192, 0,   0,   5,     2,      144,   48    },
    {5, 2, 144, 48,  128, 192, 0,   0,   5,     2,      144,   48    },
    {5, 2, 144, 48,  128, 192, 0,   0,   5,     1,      128,   96    },
    {5, 1, 128, 96,  112, 192, 0,   0,   5,     1,      128,   96    },
    {5, 1, 128, 96,  112, 192, 0,   0,   5,     1,      128,   32    },
    {5, 1, 128, 32,  384, 192, 0,   0,   5,     1,      128,   32    },
    {5, 1, 128, 32,  384, 192, 0,   0,   5,     2,      96,    40    },
    {5, 2, 96,  40,  256, 192, 1,   12,  400,   -150,   0,     9     },
    {5, 2, 96,  40,  256, 192, 1,   15,  400,   -150,   0,     0     },
    {5, 2, 160, 40,  256, 192, 0,   0,   5,     2,      160,   40    },
    {5, 2, 160, 40,  224, 160, 0,   0,   5,     2,      160,   40    },
    {5, 2, 160, 40,  320, 160, 0,   0,   5,     1,      160,   128   },
    {5, 1, 160, 128, 256, 192, 0,   0,   5,     1,      64,    192   },
    {5, 1, 64,  192, 256, 192, 0,   0,   5,     1,      96,    0     },
    {5, 1, 96,  0,   128, 192, 0,   0,   5,     2,      64,    96    },
    {5, 2, 64,  96,  128, 128, 0,   0,   5,     2,      96,    96    },
    {5, 2, 96,  96,  160, 128, 0,   0,   5,     2,      96,    32    },
    {5, 2, 96,  32,  160, 192, 0,   0,   5,     1,      128,   48    },
    {5, 1, 128, 48,  256, 192, 0,   0,   5,     1,      96,    48    },
    {5, 1, 96,  48,  256, 192, 0,   0,   0,     0,      0,     0     },
    {0, 0, 0,   0,   0,   0,   0,   0,   24392, -32759, 24392, -32759},
};

static const ACTOR_ATTACHMENT_PROFILE *const attachment_profile_map[52][4] = {
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[1],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[2],  &attachment_profiles[3],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[2],  &attachment_profiles[3],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[4],  &attachment_profiles[5],  &attachment_profiles[6],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[7],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[7],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[8],  &attachment_profiles[9],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[10], &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[11], &attachment_profiles[12], &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[13], &attachment_profiles[14], &attachment_profiles[11], &attachment_profiles[0] },
    {&attachment_profiles[18], &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[18], &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[19], &attachment_profiles[20], &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[21], &attachment_profiles[22], &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[23], &attachment_profiles[24], &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[25], &attachment_profiles[26], &attachment_profiles[27], &attachment_profiles[0] },
    {&attachment_profiles[28], &attachment_profiles[29], &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[28], &attachment_profiles[29], &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[38], &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[38], &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[30], &attachment_profiles[31], &attachment_profiles[32], &attachment_profiles[0] },
    {&attachment_profiles[30], &attachment_profiles[31], &attachment_profiles[32], &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[33], &attachment_profiles[34], &attachment_profiles[35], &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[17], &attachment_profiles[16], &attachment_profiles[15], &attachment_profiles[11]},
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[33], &attachment_profiles[34], &attachment_profiles[35], &attachment_profiles[0] },
    {&attachment_profiles[36], &attachment_profiles[37], &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[36], &attachment_profiles[37], &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
    {&attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0],  &attachment_profiles[0] },
};

static const ACTOR_ATTACHMENT_AXES attachment_axes[10] = {
    {0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001},
    {0x00000001, 0x00000001, 0x00000001, 0x00000001, 0xFFFFFFFF, 0x00000001},
    {0x00000001, 0x00000001, 0x00000001, 0x00000001, 0xFFFFFFFF, 0xFFFFFFFF},
    {0x00000001, 0xFFFFFFFF, 0x00000001, 0xFFFFFFFF, 0x00000001, 0xFFFFFFFF},
    {0x00000001, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0x00000001, 0x00000001},
    {0xFFFFFFFF, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001},
    {0xFFFFFFFF, 0x00000001, 0x00000001, 0x00000001, 0xFFFFFFFF, 0xFFFFFFFF},
    {0xFFFFFFFF, 0x00000001, 0xFFFFFFFF, 0x00000001, 0x00000001, 0x00000001},
    {0xFFFFFFFF, 0xFFFFFFFF, 0x00000001, 0xFFFFFFFF, 0x00000001, 0x00000001},
    {0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0xFFFFFFFF},
};

static const sint16 attachment_limits[2][2] = {
    {4096, -4096},
    {8192, -8192},
};

static uint32 actor_pose_bias_attachment(const ACTOR_IDENTITY *actor, MATRIX *matrix, uint32 *point)
{
    uint32 delta[3], local[3], first, second, sq, len, row, numerator;
    VECTOR pos, t;
    FUNCTION_MARKER(0x8003866C, "SLUS_004.02");
    first = actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[16].world.word[5];
    second = actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[13].world.word[5];
    delta[0] = first - second;
    first = actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[16].world.word[6];
    second = actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[13].world.word[6];
    delta[1] = first - second;
    second = actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[13].world.word[7];
    first = actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[16].world.word[7];
    delta[2] = first - second;
    sq = delta[0] * delta[0] + delta[1] * delta[1] + delta[2] * delta[2];
    if ((sint32)sq < 0x4000)
        return 1;
    len = geometry_gte_sq_root(sq);
    if (!len)
        len = 1;
    for (row = 3; row-- > 0;)
    {
        numerator = delta[row] << 7;
        first = ((sint64)(sint32)numerator / (sint32)len);
        second = actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[13].world.word[5 + row];
        local[row] = first + second;
    }
    local[2] += 64;
    for (row = 3; row-- > 0;)
    {
        first = actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[18].world.word[5 + row];
        local[row] -= first;
    }
    pos.vx = local[0];
    pos.vy = local[1];
    pos.vz = local[2];
    ApplyMatrixLV(matrix, &pos, &t);
    point[0] = t.vx;
    point[1] = t.vy;
    point[2] = t.vz;
    return actor_pose_normalize_vector(point, point);
}

static uint32 actor_pose_target_attachment(const ACTOR_IDENTITY *actor, uint32 bone, MATRIX *matrix, const uint32 *point, uint32 target, uint32 *changed)
{
    uint32 row, val, first, second, angle, len;
    ACTOR_POSE_MATRIX *src;
    VECTOR pos;
    const ACTOR_ATTACHMENT_PROFILE *shape;
    const ACTOR_ATTACHMENT_AXES *axes;
    ACTOR_POSE_SECONDARY *secondary_actor = &actor_pose_secondary[(uint32)(actor - actor_identity)];
    FUNCTION_MARKER(0x80038430, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    shape = secondary_actor->part[bone - 18].profile;
    pos.vz = shape->target_offset[2];
    pos.vy = shape->target_offset[1];
    pos.vx = shape->target_offset[0];
    src = &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[(uint32)(sint32)(sint16)target].world;
    ApplyMatrixLV(&src->sdk, &pos, &pos);
    val = src->word[7];
    pos.vz = ((uint32)pos.vz + val);
    val = src->word[6];
    pos.vy = ((uint32)pos.vy + val);
    val = src->word[5];
    pos.vx = ((uint32)pos.vx + val);
    val = point[2];
    pos.vz = ((uint32)pos.vz - val);
    val = point[1];
    pos.vy = ((uint32)pos.vy - val);
    val = point[0];
    pos.vx = ((uint32)pos.vx - val);
    ApplyMatrixLV(matrix, &pos, &pos);
    val = (sint16)identity_actor->model;
    row = shape->angle_row;
    if (val == 38)
    {
        *changed = 0;
        if (pos.vx < 0)
        {
            row = 8;
            *changed = 1;
        }
    }
    axes = &attachment_axes[(sint16)row];
    first = axes->yaw_z * (uint32)pos.vz;
    second = axes->yaw_x * (uint32)pos.vx;
    angle = ratan2((sint32)first, (sint32)second);
    secondary_actor->target_yaw = angle;
    first = pos.vx;
    second = pos.vz;
    len = geometry_gte_sq_root(first * first + second * second);
    first = axes->pitch_y * (uint32)pos.vy;
    second = axes->pitch_len * len;
    angle = ratan2((sint32)first, (sint32)second);
    secondary_actor->target_pitch = angle;
    val = axes->pitch_scale;
    secondary_actor->target_pitch = angle * val;
    first = secondary_actor->target_yaw;
    val = axes->yaw_scale;
    secondary_actor->target_yaw = first * val;
    return val;
}

static uint32 actor_pose_blend_finished(const ACTOR_IDENTITY *object);
static uint32 actor_pose_transition_finished(const ACTOR_IDENTITY *object);
static uint32 actor_pose_cycle_finished(const ACTOR_IDENTITY *object);
static uint32 actor_pose_blend_root_y(const ACTOR_IDENTITY *object, uint32 offset);

ACTOR_POSE_MATRIX *actor_pose_update_sway(const ACTOR_IDENTITY *actor, uint32 bone, uint32 angle, REPLAY_ACTOR_TRACK track)
{
    ACTOR_RENDER_ACTOR *render_actor = &actor_render_state.actor[(uint32)(actor - actor_identity)];
    sint32 phase = -1;
    uint32 sel = bone, val, progress, amplitude, offset;
    ACTOR_POSE_MATRIX *output;
    uint32 first_scale, other_scale, row, first, second, third;
    FUNCTION_MARKER(0x80033A00, "SLUS_004.02");
    if (bone == 6)
    {
        phase = 1;
        sel = 5;
    }
    else if (bone == 18)
    {
        phase = 2;
        sel = 19;
    }
    else if (bone == 19)
    {
        phase = 3;
        sel = 6;
    }
    else if (bone == 5)
    {
        if (!round_state.pause.owner && !round_state.simulation_hold)
        {
            val = render_actor->sway_ticks;
            render_actor->sway_ticks = ((uint16)(val + 1));
        }
        actor_pose_workspace.angles.vx = 0;
        val = (sint16)render_actor->sway_ticks;
        actor_pose_workspace.slow_phase = (val << 5) & 0xFFF;
        val = (sint16)render_actor->sway_ticks;
        actor_pose_workspace.fast_phase = (val << 6) & 0xFFF;
        val = 0 - actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[6].world.word[6];
        val = ((sint32)val / 2);
        actor_pose_workspace.amplitude = val;
        if ((sint32)val >= 257)
            actor_pose_workspace.amplitude = 256;
        if (((sint32)actor_pose_workspace.amplitude) < 0)
            actor_pose_workspace.amplitude = 0;
        phase = 0;
        sel = 18;
    }
    output = &actor_pose_frame_cache[(uint32)(actor - actor_identity)].cur.matrix[sel];
    if (round_state.pause.owner || round_state.simulation_hold || phase < 0)
        return output;
    val = (sint16)render_actor->tex[2].cur;
    progress = replay_update_amplitude(track, val);
    val = actor_pose_workspace.amplitude * (256 - progress);
    amplitude = ((sint32)val / 256);
    offset = (uint32)phase << 10;
    val = actor_pose_workspace.slow_phase;
    val = rsin(((val + offset) & 0xFFF));
    val *= amplitude;
    val = ((sint32)val / 512);
    first = actor_pose_workspace.fast_phase;
    actor_pose_workspace.angles.vy = ((uint16)val);
    val = rsin(((first + offset) & 0xFFF));
    val *= amplitude;
    val = (uint32)((sint32)val / 256) + angle;
    actor_pose_workspace.angles.vz = ((uint16)val);
    actor_pose_build_packed_rotation(&actor_pose_workspace.angles, &output->sdk);
    first_scale = (uint32)((sint32)progress / 4) + 256;
    other_scale = (uint32)((sint32)progress / 8) + 256;
    if (bone == 19)
        first_scale = 512 - first_scale;
    for (row = 0; row < 3; ++row)
    {
        first = (uint32)(sint16)output->half[row * 3] * first_scale;
        second = (uint32)(sint16)output->half[row * 3 + 1] * other_scale;
        output->half[row * 3] = (uint16)((sint32)first / 256);
        third = (uint32)(sint16)output->half[row * 3 + 2] * other_scale;
        output->half[row * 3 + 1] = (uint16)((sint32)second / 256);
        output->half[row * 3 + 2] = (uint16)((sint32)third / 256);
    }
    {
        MATRIXF precise;
        VECTORF scale = {(float)first_scale / 256.0f, (float)other_scale / 256.0f, (float)other_scale / 256.0f};

        actor_pose_rotation_float(actor_pose_workspace.angles.vx, actor_pose_workspace.angles.vy, actor_pose_workspace.angles.vz, &precise);
        ScaleMatrixf(&precise, &scale);
        actor_pose_render_rotation((uint32)(actor - actor_identity), bone, sel, &precise);
    }
    return output;
}

void actor_pose_reset_blend(const ACTOR_IDENTITY *object)
{
    FUNCTION_MARKER(0x8003C258, "SLUS_004.02");
    ACTOR_POSE_BLEND *blend_object = &actor_pose_blend[(uint32)(object - actor_identity)];
    blend_object->mode = (0);
    actor_pose_workspace.blend_hold_updates = (20);
}

uint32 actor_pose_update_blend(const ACTOR_IDENTITY *actor)
{
    ACTOR_ANIMATION_REFERENCE lookup_reference;
    uint32 duration = 0, val, mode, frame, data, idx, bone;
    ACTOR_ANIMATION_REFERENCE animation;
    uint32 cur, limit, heading;
    uint32 prev;
    uint16 left, right;
    uint32 target_written, first_written, second_written;
    MATRIX target[18] = {0};
    MATRIX first[18] = {0};
    MATRIX second[18] = {0};

    ACTOR_BLEND_SCRATCH *scratch = &render_workspace.blend;
    ACTOR_POSE_CHANNELS *src_channels = &scratch->src;
    ACTOR_POSE_CHANNELS *target_channels = &scratch->target;
    FUNCTION_MARKER(0x8003C270, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    ACTOR_POSE_BLEND *blend_actor = &actor_pose_blend[(uint32)(identity_actor - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(identity_actor - actor_identity)];
    ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(identity_actor - actor_identity)];
    const ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(identity_actor - actor_identity)];
    if (round_state.simulation_hold || round_state.pause.sim_owner)
        goto finish;
    val = actor_pose_workspace.blend_hold_updates;
    if (val)
    {
        actor_pose_workspace.blend_hold_updates = (val - 1);
        blend_actor->mode = (0);
        goto age_if_unchanged;
    }
    if (!round_state.replay_state)
    {
        combat_actor->pose_blending = (uint8)0;
        if (actor_motion_should_blend_pose(actor))
        {
            if (blend_actor->mode != 1)
                goto select_other_type;
            blend_actor->mode = (0);
        }
        else
        {
            if (actor_pose_blend_finished(actor))
                blend_actor->mode = (0);
            duration = actor_motion_blend_window(actor);
            if (duration)
            {
                combat_actor->pose_blending = (uint8)1;
                blend_actor->mode = (1);
            }
        }
        if (blend_actor->mode == 1)
            goto dispatch;
    select_other_type:
        if (actor_motion_should_hold_pose(actor))
        {
            if (blend_actor->mode - 2 < 2)
                blend_actor->mode = (0);
        }
        else
        {
            if (actor_pose_transition_finished(actor))
                blend_actor->mode = (0);
            if (actor_pose_cycle_finished(actor))
                blend_actor->mode = (0);
            if (!blend_actor->mode)
            {
                duration = actor_motion_frames_until_transition(actor);
                val = 2;
                if (!duration)
                {
                    duration = actor_motion_frames_until_end(actor);
                    val = 3;
                }
                if (duration)
                {
                    blend_actor->mode = (val);
                    combat_actor->pose_blending = (uint8)1;
                }
            }
        }
    }
dispatch:
    if (!combat_actor->pose_blending)
        goto age;
    mode = blend_actor->mode;
    if (mode == 1)
    {
        if (round_state.replay_state)
        {
            blend_actor->progress = (blend_actor->duration - 1);
        }
        else
        {
            prev = blend_actor->prev_animation_identity;
            blend_actor->progress = (duration - 1);
            frame = (uint8)motion_playback_actor->prev_frame;
            animation = motion_playback_actor->animation;
            blend_actor->duration = (duration);
            blend_actor->src_animation = (ACTOR_ANIMATION_REFERENCE){{prev}};
            val = (uint8)motion_playback_actor->frame;
            blend_actor->src_frame = (uint8)(frame - 1);
            blend_actor->target_animation = animation;
            blend_actor->target_frame = (uint8)(val - 1);
        }
    }
    else if (mode == 2)
    {
        if (!round_state.replay_state)
        {
            val = (sint16)transition_actor->animation_id;
            animation = motion_playback_actor->animation;
            frame = (uint8)transition_actor->start_frame;
            blend_actor->src_animation = animation;
            blend_actor->src_frame = (uint8)frame;
            lookup_reference = actor_get_animation(identity_actor, val);
            data = actor_motion_animation_identity(&lookup_reference);
            blend_actor->target_animation = lookup_reference;
            val = actor_motion_get_blend_span(actor);
            blend_actor->target_frame = (uint8)val;
            blend_actor->duration = (duration);
        }
        blend_actor->progress = (0);
    }
    else if (mode == 3)
    {
        if (!round_state.replay_state)
        {
            animation = motion_playback_actor->animation;
            val = (sint16)motion_playback_actor->frame_step;
            frame = animation_record_field(actor_motion_animation_view(&animation), pose_frames);
            blend_actor->src_animation = animation;
            blend_actor->src_frame = (uint8)((sint32)val <= 0 ? 0 : frame);
            animation = motion_playback_actor->animation;
            val = ((sint32)(animation_record_field(actor_motion_animation_view(&animation), action_id) ^ 0x8000u) - 0x8000);
            lookup_reference = actor_get_animation(identity_actor, val);
            data = actor_motion_animation_identity(&lookup_reference);
            blend_actor->target_animation = lookup_reference;
            blend_actor->target_frame = (uint8)0;
            blend_actor->duration = (duration);
        }
        blend_actor->progress = (0);
    }
    mode = blend_actor->mode;
    if (mode == 1)
    {
        animation = blend_actor->target_animation;
        frame = blend_actor->target_frame;
        data = animation_record_field(actor_motion_animation_view(&animation), pose);
        actor_pose_decode_root(actor_pose_stream_src(animation_resource_payload_input(&animation, data)), target_channels->channel, frame);
        actor_motion_scale_vector(&target_channels->channel[0], &target_channels->channel[1], &target_channels->channel[2], actor);
        for (idx = 0; idx < 3; ++idx)
        {
            right = target_channels->channel[idx];
            left = blend_actor->root_cache[idx];
            blend_actor->root_delta[idx] = (uint16)(left - right);
        }
        animation = blend_actor->target_animation;
        frame = blend_actor->target_frame;
        data = animation_record_field(actor_motion_animation_view(&animation), pose);
        actor_pose_decode_channels(actor_pose_stream_src(animation_resource_payload_input(&animation, data)), target_channels, frame);
        actor_pose_build_matrices(target_channels, target, &target_written);
        actor_pose_render_blend(actor, NULL, target_channels);
        for (bone = 1; bone < 18; ++bone)
        {
            for (idx = 0; idx < 9; ++idx)
            {
                left = actor_pose_frame_cache[(uint32)(identity_actor - actor_identity)].prev[bone].half[idx];
                right = (target_written & ((uint32)1 << bone)) != 0 ? (uint16)target[bone].m[idx / 3][idx % 3] : left;
                actor_pose_frame_cache[(uint32)(identity_actor - actor_identity)].delta[bone].half[idx] = (uint16)(left - right);
            }
        }
    }
    else if ((sint32)mode > 0 && (sint32)mode < 4)
    {
        animation = blend_actor->src_animation;
        frame = blend_actor->src_frame;
        data = animation_record_field(actor_motion_animation_view(&animation), pose);
        actor_pose_decode_root(actor_pose_stream_src(animation_resource_payload_input(&animation, data)), src_channels->channel, frame);
        actor_motion_scale_vector(&src_channels->channel[0], &src_channels->channel[1], &src_channels->channel[2], actor);
        animation = blend_actor->target_animation;
        frame = blend_actor->target_frame;
        data = animation_record_field(actor_motion_animation_view(&animation), pose);
        actor_pose_decode_root(actor_pose_stream_src(animation_resource_payload_input(&animation, data)), target_channels->channel, frame);
        actor_motion_scale_vector(&target_channels->channel[0], &target_channels->channel[1], &target_channels->channel[2], actor);
        for (idx = 0; idx < 3; ++idx)
        {
            left = src_channels->channel[idx];
            right = target_channels->channel[idx];
            blend_actor->root_delta[idx] = (uint16)(right - left);
        }
        animation = blend_actor->src_animation;
        frame = blend_actor->src_frame;
        data = animation_record_field(actor_motion_animation_view(&animation), pose);
        actor_pose_decode_channels(actor_pose_stream_src(animation_resource_payload_input(&animation, data)), src_channels, frame);
        animation = blend_actor->target_animation;
        frame = blend_actor->target_frame;
        data = animation_record_field(actor_motion_animation_view(&animation), pose);
        actor_pose_decode_channels(actor_pose_stream_src(animation_resource_payload_input(&animation, data)), target_channels, frame);
        actor_pose_build_matrices(src_channels, first, &first_written);
        actor_pose_build_matrices(target_channels, second, &second_written);
        actor_pose_render_blend(actor, src_channels, target_channels);
        for (bone = 1; bone < 18; ++bone)
        {
            for (idx = 0; idx < 9; ++idx)
            {
                if ((first_written & second_written & ((uint32)1 << bone)) != 0)
                {
                    left = second[bone].m[idx / 3][idx % 3];
                    right = first[bone].m[idx / 3][idx % 3];
                }
                else
                {
                    left = 0;
                    right = 0;
                }
                actor_pose_frame_cache[(uint32)(identity_actor - actor_identity)].delta[bone].half[idx] = (uint16)(left - right);
            }
        }
    }
age_if_unchanged:
    if (combat_actor->pose_blending)
        goto finish;
age:
    mode = blend_actor->mode;
    if (mode == 1)
    {
        cur = blend_actor->progress;
        if ((sint32)cur > 0)
            blend_actor->progress = (cur - 1);
        else if ((sint32)cur < 0)
            blend_actor->progress = (0);
    }
    else if ((sint32)mode >= 2 && (sint32)mode < 4)
    {
        cur = blend_actor->progress;
        limit = blend_actor->duration;
        if ((sint32)cur < (sint32)limit)
            blend_actor->progress = (cur + 1);
        else if ((sint32)limit < (sint32)cur)
            blend_actor->progress = (limit);
    }
    else if (!mode)
    {
        blend_actor->progress = (0);
        blend_actor->duration = (0);
    }
finish:
    animation = motion_playback_actor->animation;
    blend_actor->prev_animation_identity = actor_motion_animation_identity(&animation);
    heading = actor_pose_decode_workspace.root_translation[1];
    blend_actor->root_cache[1] = (uint16)heading;
    return 0;
}

static uint32 actor_pose_blend_finished(const ACTOR_IDENTITY *object)
{
    FUNCTION_MARKER(0x8003C8CC, "SLUS_004.02");
    const ACTOR_POSE_BLEND *blend_object = &actor_pose_blend[(uint32)(object - actor_identity)];
    if (blend_object->mode == 1)
        return blend_object->progress == 0;
    return 0;
}

static uint32 actor_pose_transition_finished(const ACTOR_IDENTITY *object)
{
    FUNCTION_MARKER(0x8003CA30, "SLUS_004.02");
    const ACTOR_POSE_BLEND *blend_object = &actor_pose_blend[(uint32)(object - actor_identity)];
    if (blend_object->mode == 2)
    {
        uint32 first = blend_object->progress;
        uint32 second = blend_object->duration;
        return first == second;
    }
    return 0;
}

static uint32 actor_pose_cycle_finished(const ACTOR_IDENTITY *object)
{
    FUNCTION_MARKER(0x8003CA5C, "SLUS_004.02");
    const ACTOR_POSE_BLEND *blend_object = &actor_pose_blend[(uint32)(object - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_object = &actor_combat[(uint32)(object - actor_identity)];
    if (blend_object->mode == 3)
    {
        uint32 first = blend_object->progress;
        uint32 second = blend_object->duration;
        if (first == second || combat_object->animation_committed)
            return 1;
    }
    return 0;
}

uint32 actor_pose_clear_blend_progress(void)
{
    uint32 count;
    uint32 idx;
    FUNCTION_MARKER(0x8002BFE8, "SLUS_004.02");
    count = match_control.session.mode == 8 ? 3 : 2;
    for (idx = 0; idx < count; ++idx)
    {
        actor_pose_blend[idx].duration = (0);
        actor_pose_blend[idx].progress = (0);
        actor_pose_blend[idx].fraction = (uint16)0;
        actor_pose_blend[idx].root_delta[0] = (uint16)0;
        actor_pose_blend[idx].root_delta[1] = (uint16)0;
        actor_pose_blend[idx].root_delta[2] = (uint16)0;
    }
    return 0;
}

static uint32 actor_pose_blend_root_y(const ACTOR_IDENTITY *object, uint32 offset)
{
    uint32 first;
    uint32 second;
    uint32 product;
    FUNCTION_MARKER(0x80075F9C, "SLUS_004.02");
    const ACTOR_POSE_BLEND *blend_object = &actor_pose_blend[(uint32)(object - actor_identity)];
    first = (sint16)blend_object->fraction;
    second = (sint16)blend_object->root_delta[1];
    product = second * (first << 1);
    return (uint32)((sint32)product / 8192) + offset;
}

uint32 actor_pose_update_root_transform(const ACTOR_IDENTITY *actor, REPLAY_ACTOR_TRACK track)
{
    uint16 angles[3];
    uint32 val, vertical, lateral, longitudinal, enabled, divisor, numerator;
    ACTOR_POSE_MATRIX *matrix = &actor_pose_root[(uint32)(actor - actor_identity)];
    uint32 heading, mode, offset, c, s, product, origin;
    FUNCTION_MARKER(0x8003AAF4, "SLUS_004.02");
    ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(actor - actor_identity)];
    ACTOR_POSE_BLEND *blend_actor = &actor_pose_blend[(uint32)(actor - actor_identity)];
    const ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    val = transform_actor->angle[0];
    angles[0] = (0 - val);
    val = transform_actor->facing[0].heading;
    angles[1] = (val - 0x8000);
    val = transform_actor->angle[2];
    angles[2] = (0 - val);
    replay_update_angles(track, angles);
    if (round_state.replay_state)
        transform_actor->facing[0].heading = ((uint16)(angles[1] - 0x8000));
    actor_pose_build_root_rotation(angles, &matrix->sdk);
    vertical = transform_actor->root_offset[1];
    lateral = transform_actor->root_offset[0];
    enabled = blend_actor->mode;
    longitudinal = transform_actor->root_offset[2];
    if (enabled && (divisor = blend_actor->duration) != 0)
    {
        numerator = blend_actor->progress << 12;
        val = ((sint64)(sint32)numerator / (sint32)divisor);
        blend_actor->fraction = ((uint16)val);
        vertical = actor_pose_blend_root_y(actor, ((sint32)(sint16)vertical));
        blend_actor->root_cache[1] = ((uint16)vertical);
    }
    else
    {
        blend_actor->fraction = (uint16)4096;
        blend_actor->root_cache[1] = ((uint16)vertical);
    }
    origin = transform_actor->pos[0];
    heading = (sint16)transform_actor->angle[1];
    matrix->word[5] = (origin);
    val = transform_actor->pos[1];
    matrix->word[6] = (val);
    val = transform_actor->pos[2];
    matrix->word[7] = (val);
    heading = ((sint32)(0x8000 - heading) >> 4);
    mode = motion_control_actor->pos_change_kind;
    if (!mode)
    {
        offset = (heading & 0xFFF) * 2;
        c = rcos((offset) >> 1);
        s = rsin((offset) >> 1);
        lateral = (sint32)(sint16)lateral;
        longitudinal = (sint32)(sint16)longitudinal;
        product = lateral * c - longitudinal * s;
        origin = matrix->word[5];
        val = ((sint32)product / 4096);
        matrix->word[5] = (origin + val);
        origin = matrix->word[6];
        matrix->word[6] = (origin + (uint32)(sint32)(sint16)vertical);
        s = rsin((offset) >> 1);
        product = lateral * s;
        c = rcos((offset) >> 1);
        product += longitudinal * c;
        origin = matrix->word[7];
        val = ((sint32)product / 4096);
        matrix->word[7] = (origin + val);
    }
    else if (mode == 2)
    {
        origin = matrix->word[6];
        matrix->word[6] = (origin + (uint32)(sint32)(sint16)vertical);
    }
    val = replay_update_pos(actor, track);
    hd_capture_actor_root((uint32)(actor - actor_identity), angles, &matrix->sdk);
    return val;
}

uint32 actor_pose_init_attachment(uint32 idx, const ACTOR_IDENTITY *object, uint16 rotation_x, uint16 rotation_y, uint16 rotation_z)
{
    uint32 grp;
    uint32 result;
    ACTOR_POSE_SECONDARY *secondary_object = &actor_pose_secondary[(uint32)(object - actor_identity)];
    FUNCTION_MARKER(0x80037C58, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_object = object;
    idx -= 18;
    grp = (sint16)identity_object->model;
    secondary_object->part[idx].profile = attachment_profile_map[grp][idx];
    secondary_object->part[idx].rest_rotation[0] = rotation_x;
    secondary_object->part[idx].rest_rotation[1] = rotation_y;
    result = rotation_z;
    secondary_object->part[idx].rest_rotation[2] = (uint16)result;
    secondary_object->part[idx].initialized = 0;
    return result;
}

void actor_pose_update_attachment(const ACTOR_IDENTITY *actor, uint32 bone)
{
    uint32 part = bone - 18, angles0, angles1, val, result;
    uint32 row, axis, first, second, product, sum;
    ACTOR_POSE_MATRIX *matrix, *parent;
    MATRIX *output;
    uint32 negative = 1, changed = 0, mode;
    const ACTOR_ATTACHMENT_PROFILE *shape, *configured;
    const ACTOR_ATTACHMENT_AXES *axes;
    const sint16 *limits = NULL;
    uint32 yaw, pitch, prev_yaw, prev_pitch, coefficient_yaw, coefficient_pitch;
    sint32 character, identity, bound;
    VECTOR t;
    ACTOR_POSE_SECONDARY *secondary_actor = &actor_pose_secondary[(uint32)(actor - actor_identity)];
    ACTOR_ATTACHMENT_SCRATCH *scratch = &render_workspace.attachment;
    MATRIX *rest = &scratch->rest;
    MATRIX *composed = &scratch->composed;
    ACTOR_POSE_VECTOR_VIEW *point = &scratch->point;
    uint32 *parent_point = scratch->parent_point;
    uint32 *relative = scratch->relative;
    uint32 *n = scratch->normalized;
    SVECTOR *bias = &scratch->bias;
    MATRIX *inverse = &scratch->inverse;
    VECTOR rotation_input, rotation_output;
    FUNCTION_MARKER(0x80037CBC, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    character = (sint16)identity_actor->model;
    angles0 = (uint32)secondary_actor->part[part].rest_rotation[0] | ((uint32)secondary_actor->part[part].rest_rotation[1] << 16);
    angles1 = secondary_actor->part[part].rest_rotation[2];
    result = round_state.pause.sim_owner;
    shape = secondary_actor->part[part].profile;
    if (result)
        return;
    result = round_state.simulation_hold;
    if (result)
        return;
    identity = (sint16)identity_actor->model;
    configured = attachment_profile_map[identity][part];
    result = (uint32)character - 32;
    if (configured == &attachment_profiles[0])
        return;
    val = result < 2;
    result = (sint32)part < 2;
    if (val && result)
        return;
    result = (sint16)secondary_actor->part[part].initialized;
    if (!result)
    {
        secondary_actor->part[part].initialized = 1;
        actor_pose_build_rotation((sint16)angles0, (sint16)(angles0 >> 16), (sint16)angles1, &actor_pose_frame_cache[(uint32)(actor - actor_identity)].cur.sdk[bone]);
        {
            MATRIXF rotation;

            actor_pose_rotation_float((sint16)angles0, (sint16)(angles0 >> 16), (sint16)angles1, &rotation);
            actor_pose_render_rotation((uint32)(actor - actor_identity), bone, bone, &rotation);
        }
        return;
    }
    actor_pose_build_rotation((sint16)angles0, (sint16)(angles0 >> 16), (sint16)angles1, rest);
    parent = &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[bone].parent->world;
    MulMatrix0(&parent->sdk, rest, composed);
    TransposeMatrix(composed, inverse);
    matrix = &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[bone].world;
    point->word[2] = 0;
    point->word[1] = 0;
    val = shape->forward_offset;
    point->word[0] = val;
    ApplyMatrix(&matrix->sdk, &point->packed, &t);
    relative[0] = (t.vx);
    relative[1] = (t.vy);
    relative[2] = (t.vz);
    for (row = 3; row-- > 0;)
    {
        first = matrix->word[5 + row];
        second = relative[row];
        relative[row] = (second + first);
    }
    val = actor_pose_frame_cache[(uint32)(actor - actor_identity)].cur.matrix[bone].half[10];
    point->half[0] = ((uint16)val);
    val = actor_pose_frame_cache[(uint32)(actor - actor_identity)].cur.matrix[bone].half[12];
    point->half[1] = ((uint16)val);
    val = actor_pose_frame_cache[(uint32)(actor - actor_identity)].cur.matrix[bone].half[14];
    point->half[2] = ((uint16)val);
    parent = &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[bone].parent->world;
    ApplyMatrix(&parent->sdk, &point->packed, &t);
    parent_point[0] = (t.vx);
    parent_point[1] = (t.vy);
    parent_point[2] = (t.vz);
    parent = &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[bone].parent->world;
    for (row = 3; row-- > 0;)
    {
        first = parent->word[5 + row];
        second = parent_point[row];
        parent_point[row] = (second + first);
    }
    if ((sint32)relative[1] >= 0)
    {
        negative = 0;
        relative[1] = 0;
    }
    for (row = 3; row-- > 0;)
    {
        first = parent_point[row];
        second = relative[row];
        relative[row] = (second - first);
    }
    SetRotMatrix(inverse);
    rotation_input.vx = relative[0];
    rotation_input.vy = relative[1];
    rotation_input.vz = relative[2];
    ApplyRotMatrixLV(&rotation_input, &rotation_output);
    relative[0] = rotation_output.vx;
    relative[1] = rotation_output.vy;
    relative[2] = rotation_output.vz;
    actor_pose_normalize_vector(relative, n);
    relative[2] = 0;
    relative[1] = 0;
    relative[0] = 0;
    if (negative)
    {
        val = shape->rotation_bias;
        bias->vy = ((uint16)((256 - val) << 4));
        bias->vx = ((uint16)((sint32)val >> 4));
        bias->vz = ((uint16)((sint32)val >> 4));
        ApplyRotMatrix(bias, &t);
        for (axis = 0; axis < 3; ++axis)
            relative[axis] = xport_gte_read_data(9 + axis);
    }
    for (row = 3; row-- > 0;)
    {
        first = shape->pos_weight;
        second = n[row];
        product = first * second;
        point->word[row] = product;
        first = shape->rotation_weight;
        second = relative[row];
        sum = product + first * second;
        point->word[row] = sum;
        if ((sint32)sum < 0)
            sum += 255;
        point->word[row] = (((sint32)sum >> 8));
    }
    first = shape->pos_weight;
    second = shape->rotation_weight;
    val = point->word[0];
    point->word[0] = (val + ((256 - first - second) << 4));
    mode = shape->mode;
    if (mode == 1)
    {
        val = shape->target_bone;
        actor_pose_target_attachment(actor, bone, inverse, parent_point, val, &changed);
    }
    else if ((character == 36 || character == 41) && !part)
    {
        actor_pose_bias_attachment(actor, inverse, point->word);
    }
    val = shape->angle_row;
    if (character == 38 && changed)
        val = 2;
    axes = &attachment_axes[(sint16)val];
    first = axes->yaw_z;
    second = point->word[2];
    first *= second;
    second = point->word[0];
    val = axes->yaw_x;
    yaw = ratan2((sint32)first, (sint32)(second * val));
    first = point->word[0];
    second = point->word[2];
    result = geometry_sdk_sq_root(first * first + second * second);
    first = axes->pitch_y;
    second = point->word[1];
    val = axes->pitch_len;
    pitch = ratan2((sint32)(first * second), (sint32)(val * result));
    yaw *= axes->yaw_scale;
    pitch *= axes->pitch_scale;
    if (mode == 1)
    {
        identity = shape->target_row;
        axes = &attachment_axes[(sint16)identity];
        coefficient_yaw = (sint16)axes->pitch_scale;
        coefficient_pitch = (sint16)axes->yaw_scale;
        prev_yaw = secondary_actor->target_yaw;
        prev_pitch = secondary_actor->target_pitch;
        if ((sint32)(coefficient_yaw * prev_yaw + coefficient_pitch * prev_pitch) < (sint32)(coefficient_yaw * yaw + coefficient_pitch * pitch))
        {
            yaw = prev_yaw;
            pitch = prev_pitch;
        }
    }
    yaw <<= 4;
    pitch <<= 4;
    if ((character == 14 && !part) || (character == 15 && part - 1 < 2) || (character == 27 && part == 2))
        yaw = 0;
    if (character == 38)
    {
        if (!part && (sint32)pitch < 2048)
            pitch = 2048;
        else if (part == 3)
            yaw = 0;
    }
    if (character == 26)
        limits = attachment_limits[0];
    else if ((character == 36 || character == 41) && (sint32)part < 4)
        limits = attachment_limits[1];
    if (limits)
    {
        bound = limits[0];
        if (bound < (sint16)yaw)
            yaw = bound;
        else
        {
            bound = limits[1];
            if ((sint16)yaw < bound)
                yaw = bound;
        }
        bound = limits[0];
        if (bound < (sint16)pitch)
            pitch = bound;
        else
        {
            bound = limits[1];
            if ((sint16)pitch < bound)
                pitch = bound;
        }
    }
    actor_pose_build_rotation(0, (sint16)yaw, (sint16)pitch, composed);
    output = &actor_pose_frame_cache[(uint32)(actor - actor_identity)].cur.sdk[bone];
    MulMatrix0(rest, composed, output);
    {
        MATRIXF precise_rest, precise_rotation;

        actor_pose_rotation_float((sint16)angles0, (sint16)(angles0 >> 16), (sint16)angles1, &precise_rest);
        actor_pose_rotation_float(0, (sint16)yaw, (sint16)pitch, &precise_rotation);
        MulMatrix0f(&precise_rest, &precise_rotation, &precise_rotation);
        actor_pose_render_rotation((uint32)(actor - actor_identity), bone, bone, &precise_rotation);
    }
    return;
}

void actor_pose_set_gte_matrix(const ACTOR_POSE_MATRIX *matrix)
{
    ACTOR_POSE_MATRIX snapshot;
    uint32 idx;
    FUNCTION_MARKER(0x8003B96C, "SLUS_004.02");
    for (idx = 0; idx < 8; ++idx)
        snapshot.word[idx] = matrix->word[idx];
    SetRotMatrix(&snapshot.sdk);
    SetTransMatrix(&snapshot.sdk);
}

ACTOR_POSE_MATRIX *actor_pose_compose_short(const ACTOR_POSE_MATRIX *left, const ACTOR_POSE_MATRIX *right, ACTOR_POSE_MATRIX *output)
{
    uint32 rotation[5];
    uint32 vector_xy;
    uint32 vector_z;
    uint32 packed;
    uint32 first_column[3];
    uint32 second_column[3];
    uint32 third_x;
    uint32 third_y;
    uint32 translation[3];
    uint32 origin[3];
    uint32 idx;
    sint64 sum;
    FUNCTION_MARKER(0x8003B5C0, "SLUS_004.02");
    for (idx = 0; idx < 5; ++idx)
        rotation[idx] = left->word[idx];
    for (idx = 0; idx < 5; ++idx)
        xport_gte_write_control(idx, rotation[idx]);
    vector_xy = right->half[0];
    packed = right->word[1];
    vector_z = right->word[3];
    vector_xy |= packed & 0xFFFF0000;
    xport_gte_write_data(0, vector_xy);
    xport_gte_write_data(1, vector_z);
    xport_gte_execute(0x4A486012);
    vector_xy = right->half[1];
    packed = right->word[2];
    vector_z = (sint16)right->half[7];
    vector_xy |= packed << 16;
    first_column[0] = xport_gte_read_data(9);
    first_column[1] = xport_gte_read_data(10);
    first_column[2] = xport_gte_read_data(11);
    xport_gte_write_data(0, vector_xy);
    xport_gte_write_data(1, vector_z);
    xport_gte_execute(0x4A486012);
    vector_xy = right->half[2];
    packed = right->word[2];
    vector_z = right->word[4];
    vector_xy |= packed & 0xFFFF0000;
    second_column[0] = xport_gte_read_data(9);
    second_column[1] = xport_gte_read_data(10);
    second_column[2] = xport_gte_read_data(11);
    xport_gte_write_data(0, vector_xy);
    xport_gte_write_data(1, vector_z);
    xport_gte_execute(0x4A486012);
    output->word[0] = (second_column[0] << 16) | (first_column[0] & 0xFFFF);
    output->word[3] = (second_column[2] << 16) | (first_column[2] & 0xFFFF);
    third_x = xport_gte_read_data(9);
    third_y = xport_gte_read_data(10);
    output->word[4] = xport_gte_read_data(11);
    vector_xy = right->half[10];
    packed = right->word[6];
    vector_z = right->word[7];
    vector_xy |= packed << 16;
    xport_gte_write_data(0, vector_xy);
    xport_gte_write_data(1, vector_z);
    xport_gte_execute(0x4A486012);
    output->word[1] = (first_column[1] << 16) | (third_x & 0xFFFF);
    output->word[2] = (third_y << 16) | (second_column[1] & 0xFFFF);
    translation[0] = xport_gte_read_data(25);
    translation[1] = xport_gte_read_data(26);
    translation[2] = xport_gte_read_data(27);
    origin[0] = left->word[5];
    origin[1] = left->word[6];
    origin[2] = left->word[7];
    for (idx = 0; idx < 3; ++idx)
    {
        sum = (sint64)(sint32)translation[idx] + (sint32)origin[idx];
        if (sum > 0x7FFFFFFF || sum < -2147483648LL)
        {
            xport_mips_overflow_exception(0x8003B6FC + idx * 4);
            return output;
        }
        translation[idx] = sum;
    }
    output->word[5] = translation[0];
    output->word[6] = translation[1];
    output->word[7] = translation[2];
    return output;
}

uint32 actor_pose_blend_rotation(const ACTOR_POSE_MATRIX *delta, const ACTOR_POSE_MATRIX *base, uint32 scale, ACTOR_POSE_MATRIX *output)
{
    uint32 first_xy;
    uint32 first_z;
    uint32 second_x;
    uint32 second_yz;
    uint32 third_xy;
    uint32 third_z;
    uint32 reference[3];
    uint32 result[9];
    uint32 row;
    uint32 val;
    sint64 sum;
    FUNCTION_MARKER(0x8003A72C, "SLUS_004.02");
    first_xy = delta->word[0];
    first_z = (sint16)delta->half[2];
    xport_gte_write_data(8, scale);
    xport_gte_write_data(9, first_xy);
    xport_gte_write_data(10, first_xy >> 16);
    xport_gte_write_data(11, first_z);
    second_x = (sint16)delta->half[3];
    xport_gte_execute(0x4B98003D);
    second_yz = delta->word[2];
    val = base->word[0];
    reference[0] = val;
    reference[2] = (sint16)base->half[2];
    reference[1] = val >> 16;
    result[0] = xport_gte_read_data(9);
    result[1] = xport_gte_read_data(10);
    result[2] = xport_gte_read_data(11);
    for (row = 0; row < 3; ++row)
    {
        sum = (sint64)(sint32)result[row] + (sint32)reference[row];
        if (sum > 0x7FFFFFFF || sum < -2147483648LL)
        {
            xport_mips_overflow_exception(0x8003A770 + row * 4);
            return val;
        }
        result[row] = sum;
    }
    xport_gte_write_data(9, second_x);
    xport_gte_write_data(10, second_yz);
    xport_gte_write_data(11, second_yz >> 16);
    third_xy = delta->word[3];
    xport_gte_execute(0x4B98003D);
    third_z = (sint16)delta->half[8];
    val = (sint16)base->half[3];
    reference[0] = val;
    reference[1] = base->word[2];
    reference[2] = reference[1] >> 16;
    result[3] = xport_gte_read_data(9);
    result[4] = xport_gte_read_data(10);
    result[5] = xport_gte_read_data(11);
    xport_gte_write_data(9, third_xy);
    xport_gte_write_data(10, third_xy >> 16);
    xport_gte_write_data(11, third_z);
    sum = (sint64)(sint32)result[3] + (sint32)reference[0];
    if (sum > 0x7FFFFFFF || sum < -2147483648LL)
    {
        xport_mips_overflow_exception(0x8003A7BC);
        return val;
    }
    result[3] = sum;
    xport_gte_execute(0x4B98003D);
    for (row = 1; row < 3; ++row)
    {
        sum = (sint64)(sint32)result[3 + row] + (sint32)reference[row];
        if (sum > 0x7FFFFFFF || sum < -2147483648LL)
        {
            xport_mips_overflow_exception(0x8003A7C0 + row * 4);
            return val;
        }
        result[3 + row] = sum;
    }
    val = base->word[3];
    reference[0] = val;
    reference[2] = (sint16)base->half[8];
    reference[1] = val >> 16;
    result[6] = xport_gte_read_data(9);
    result[7] = xport_gte_read_data(10);
    result[8] = xport_gte_read_data(11);
    for (row = 0; row < 3; ++row)
    {
        sum = (sint64)(sint32)result[6 + row] + (sint32)reference[row];
        if (sum > 0x7FFFFFFF || sum < -2147483648LL)
        {
            xport_mips_overflow_exception(0x8003A7E4 + row * 4);
            return val;
        }
        result[6 + row] = sum;
    }
    for (row = 0; row < 9; ++row)
        output->half[row] = (uint16)result[row];
    return val;
}

ACTOR_POSE_MATRIX *actor_pose_compose_long(const ACTOR_POSE_MATRIX *left, const ACTOR_POSE_MATRIX *right, ACTOR_POSE_MATRIX *output)
{
    uint32 rotation[5];
    uint32 vector_xy;
    uint32 vector_z;
    uint32 packed;
    uint32 first_column[3];
    uint32 second_column[3];
    uint32 third_x;
    uint32 third_y;
    uint32 translation[3];
    uint32 high[3];
    uint32 low[3];
    uint32 origin[3];
    uint32 idx;
    uint32 mag;
    FUNCTION_MARKER(0x8003B71C, "SLUS_004.02");
    for (idx = 0; idx < 5; ++idx)
        rotation[idx] = left->word[idx];
    for (idx = 0; idx < 5; ++idx)
        xport_gte_write_control(idx, rotation[idx]);
    vector_xy = right->half[0];
    packed = right->word[1];
    vector_z = right->word[3];
    vector_xy |= packed & 0xFFFF0000;
    xport_gte_write_data(0, vector_xy);
    xport_gte_write_data(1, vector_z);
    xport_gte_execute(0x4A486012);
    vector_xy = right->half[1];
    packed = right->word[2];
    vector_z = (sint16)right->half[7];
    vector_xy |= packed << 16;
    first_column[0] = xport_gte_read_data(9);
    first_column[1] = xport_gte_read_data(10);
    first_column[2] = xport_gte_read_data(11);
    xport_gte_write_data(0, vector_xy);
    xport_gte_write_data(1, vector_z);
    xport_gte_execute(0x4A486012);
    vector_xy = right->half[2];
    packed = right->word[2];
    vector_z = right->word[4];
    vector_xy |= packed & 0xFFFF0000;
    second_column[0] = xport_gte_read_data(9);
    second_column[1] = xport_gte_read_data(10);
    second_column[2] = xport_gte_read_data(11);
    xport_gte_write_data(0, vector_xy);
    xport_gte_write_data(1, vector_z);
    xport_gte_execute(0x4A486012);
    output->word[0] = (second_column[0] << 16) | (first_column[0] & 0xFFFF);
    output->word[3] = (second_column[2] << 16) | (first_column[2] & 0xFFFF);
    third_x = xport_gte_read_data(9);
    third_y = xport_gte_read_data(10);
    output->word[4] = xport_gte_read_data(11);
    output->word[1] = (first_column[1] << 16) | (third_x & 0xFFFF);
    output->word[2] = (third_y << 16) | (second_column[1] & 0xFFFF);
    translation[0] = right->word[5];
    translation[1] = right->word[6];
    translation[2] = right->word[7];
    for (idx = 0; idx < 3; ++idx)
    {
        if ((sint32)translation[idx] < 0)
        {
            mag = 0 - translation[idx];
            high[idx] = 0 - (uint32)((sint32)mag >> 15);
            low[idx] = 0 - (mag & 0x7FFF);
        }
        else
        {
            high[idx] = ((sint32)translation[idx] >> 15);
            low[idx] = translation[idx] & 0x7FFF;
        }
    }
    xport_gte_write_data(9, high[0]);
    xport_gte_write_data(10, high[1]);
    xport_gte_write_data(11, high[2]);
    xport_gte_execute(0x4A41E012);
    high[0] = xport_gte_read_data(25);
    high[1] = xport_gte_read_data(26);
    high[2] = xport_gte_read_data(27);
    xport_gte_write_data(9, low[0]);
    xport_gte_write_data(10, low[1]);
    xport_gte_write_data(11, low[2]);
    xport_gte_execute(0x4A49E012);
    high[0] <<= 3;
    high[1] <<= 3;
    high[2] <<= 3;
    translation[0] = xport_gte_read_data(25);
    translation[1] = xport_gte_read_data(26);
    translation[2] = xport_gte_read_data(27);
    translation[0] += high[0];
    translation[1] += high[1];
    translation[2] += high[2];
    origin[0] = left->word[5];
    origin[1] = left->word[6];
    origin[2] = left->word[7];
    output->word[5] = translation[0] + origin[0];
    output->word[6] = translation[1] + origin[1];
    output->word[7] = translation[2] + origin[2];
    return output;
}

uint32 actor_pose_orthonormalize(const ACTOR_POSE_MATRIX *input, ACTOR_POSE_MATRIX *output)
{
    uint32 val, first_y, second_y, third_y;
    uint32 axis_x, axis_y, axis_z, dot, proj_x, proj_y, proj_z;
    ACTOR_NORMALIZE_SCRATCH *scratch = &render_workspace.normalization.val;
    uint32 *first_axis = scratch->first_axis;
    uint32 *second_axis = scratch->second_axis;
    uint32 *tmp = scratch->tmp;
    FUNCTION_MARKER(0x80075FC8, "SLUS_004.02");
    val = (sint16)input->half[0];
    tmp[0] = val;
    val = (sint16)input->half[3];
    tmp[1] = val;
    val = (sint16)input->half[6];
    tmp[2] = val;
    actor_pose_normalize_vector(tmp, first_axis);
    val = (uint16)first_axis[0];
    output->half[0] = (uint16)val;
    val = (uint16)first_axis[1];
    output->half[3] = (uint16)val;
    val = (uint16)first_axis[2];
    output->half[6] = (uint16)val;
    first_y = (sint16)input->half[1];
    axis_x = first_axis[0];
    dot = first_y * axis_x;
    second_y = (sint16)input->half[4];
    axis_y = first_axis[1];
    dot += second_y * axis_y;
    axis_z = first_axis[2];
    third_y = (sint16)input->half[7];
    dot += third_y * axis_z;
    dot = ((sint32)dot >> 12);
    proj_x = dot * axis_x;
    proj_y = dot * axis_y;
    proj_z = dot * axis_z;
    val = first_y - (uint32)((sint32)proj_x >> 12);
    tmp[0] = val;
    val = (sint16)input->half[4];
    val -= (uint32)((sint32)proj_y >> 12);
    tmp[1] = val;
    val = (sint16)input->half[7];
    val -= (uint32)((sint32)proj_z >> 12);
    tmp[2] = val;
    actor_pose_normalize_vector(tmp, second_axis);
    val = (uint16)second_axis[0];
    output->half[1] = (uint16)val;
    val = (uint16)second_axis[1];
    output->half[4] = (uint16)val;
    val = (uint16)second_axis[2];
    output->half[7] = (uint16)val;
    actor_pose_cross_vectors(first_axis, second_axis, tmp);
    val = (uint16)tmp[0];
    output->half[2] = (uint16)val;
    val = (uint16)tmp[1];
    output->half[5] = (uint16)val;
    val = (uint16)tmp[2];
    output->half[8] = (uint16)val;
    return val;
}

void actor_pose_set_parent(ACTOR_POSE_NODE *parent, ACTOR_POSE_NODE *object)
{
    FUNCTION_MARKER(0x8003C250, "SLUS_004.02");
    object->parent = parent;
}

static void actor_pose_rotation_float(sint32 x, sint32 y, sint32 z, MATRIXF *output)
{
    MATRIXF rotation;

    IdentityMatrixf(&rotation);
    RotMatrixXf(RAD12 * ((float)x / 16.0f), &rotation);
    RotMatrixYf(RAD12 * ((float)y / 16.0f), &rotation);
    RotMatrixZf(RAD12 * ((float)z / 16.0f), &rotation);
    memcpy(output->m, rotation.m, sizeof(rotation.m));
}

static sint32 actor_pose_solve_limb_float(const VECTORF *point, uint16 angle, MATRIXF output[2], uint32 mode)
{
    float length = sqrtf(point->vx * point->vx + point->vy * point->vy + point->vz * point->vz);
    VECTORF direction;
    MATRIXF basis, twist, bend;

    if (length == 0.0f)
        return -1;
    NormalizeVectorf(point, &direction);
    IdentityMatrixf(&basis);
    basis.m[0][0] = direction.vx;
    basis.m[1][0] = direction.vy;
    basis.m[2][0] = direction.vz;
    float pole = 1.0f + direction.vx;

    if (pole <= 0.0f)
    {
        basis.m[0][1] = basis.m[0][2] = basis.m[1][2] = basis.m[2][1] = 0.0f;
        basis.m[1][1] = -1.0f;
        basis.m[2][2] = 1.0f;
    }
    else
    {
        basis.m[0][1] = -direction.vy;
        basis.m[0][2] = -direction.vz;
        basis.m[1][1] = 1.0f - direction.vy * direction.vy / pole;
        basis.m[2][1] = basis.m[1][2] = -direction.vy * direction.vz / pole;
        basis.m[2][2] = 1.0f - direction.vz * direction.vz / pole;
    }
    IdentityMatrixf(&twist);
    RotMatrixXf(RAD12 * ((float)(sint16)angle / 16.0f), &twist);
    MulMatrix0f(&basis, &twist, &output[0]);
    if (length >= (mode ? 534.0f : 892.0f))
    {
        IdentityMatrixf(&basis);
        memcpy(output[1].m, basis.m, sizeof(basis.m));
        return 0;
    }
    if (length < (mode ? 71.0f : 3.0f))
        return 1;
    float correction = (mode ? 37380.0f : 1784.0f) / length;
    float first = (length + correction) * (mode ? 217.0f : 146.0f) / 131072.0f;
    float second = (length - correction) * (mode ? 282.0f : 147.0f) / 131072.0f;

    first = fmaxf(-1.0f, fminf(1.0f, first));
    second = fmaxf(-1.0f, fminf(1.0f, second));
    float sine = sqrtf(fmaxf(0.0f, 1.0f - first * first)) * (mode ? 1.0f : -1.0f);
    float other = -sine * (mode ? 5332.0f : 4114.0f) / ONE;

    IdentityMatrixf(&bend);
    bend.m[0][0] = bend.m[1][1] = first;
    bend.m[0][1] = -sine;
    bend.m[1][0] = sine;
    MulMatrix0f(&output[0], &bend, &output[0]);
    IdentityMatrixf(&bend);
    bend.m[0][0] = bend.m[1][1] = first * second + sine * other;
    bend.m[1][0] = -sine * second + first * other;
    bend.m[0][1] = -bend.m[1][0];
    memcpy(output[1].m, bend.m, sizeof(bend.m));
    return 0;
}

uint32 actor_pose_build_matrices_float(const ACTOR_POSE_CHANNELS *pose, const MATRIXF rest[22], MATRIXF matrices[22])
{
    MATRIXF root, basis, link[4];
    const uint8 parents[4] = {0, 1, 1, 0};
    const uint8 bones[4] = {1, 3, 7, 11};
    const uint8 solved[4] = {4, 8, 12, 15};

    uint32 written = 0;

    if (rest != matrices)
        memcpy(matrices, rest, sizeof(MATRIXF) * 22);
    for (uint32 row = 0; row < ACTOR_POSE_ROTATION_COUNT; ++row)
    {
        MATRIXF rotation;
        float x = RAD12 * ((float)(sint16)pose->parts.rotation[row][0] / 16.0f);
        float y = RAD12 * ((float)(sint16)pose->parts.rotation[row][1] / 16.0f);
        float z = RAD12 * ((float)(sint16)pose->parts.rotation[row][2] / 16.0f);

        IdentityMatrixf(&rotation);
        RotMatrixXf(x, &rotation);
        RotMatrixYf(y, &rotation);
        RotMatrixZf(z, &rotation);
        memcpy(matrices[pose_rotation_bones[row]].m, rotation.m, sizeof(rotation.m));
        written |= (uint32)1 << pose_rotation_bones[row];
    }
    IdentityMatrixf(&basis);
    const sint16 *encoded = (const sint16 *)pose_solver_basis;

    for (uint32 row = 0; row < 3; ++row)
        for (uint32 column = 0; column < 3; ++column)
            basis.m[row][column] = (float)encoded[row * 3 + column] / ONE;
    MulMatrix0f(&matrices[2], &basis, &matrices[2]);
    MulMatrix0f(&matrices[3], &basis, &matrices[3]);
    MulMatrix0f(&matrices[7], &basis, &matrices[7]);
    root = matrices[0];
    for (uint32 axis = 0; axis < 3; ++axis)
        root.t[axis] = (float)(sint16)pose->parts.root_translation[axis];
    for (uint32 index = 0; index < 4; ++index)
    {
        const MATRIXF *parent = parents[index] ? &link[parents[index] - 1] : &root;
        MATRIXF local = matrices[bones[index]];
        VECTORF offset = {(float)(sint32)pose_solver_link_offsets[index][0], (float)(sint32)pose_solver_link_offsets[index][1], (float)(sint32)pose_solver_link_offsets[index][2]};

        TransMatrixf(&local, &offset);
        CompMatrixf(parent, &local, &link[index]);
    }
    for (uint32 index = 0; index < 4; ++index)
    {
        const MATRIXF *frame = &link[index < 2 ? index + 1 : 3];
        MATRIXF inverse;
        VECTORF delta, target;

        for (uint32 axis = 0; axis < 3; ++axis)
            ((float *)&delta)[axis] = (float)(sint16)pose->parts.target[index][axis] - frame->t[axis];
        TransposeMatrixf(frame, &inverse);
        ApplyMatrixf(&inverse, &delta, &target);
        for (uint32 axis = 0; axis < 3; ++axis)
            ((float *)&target)[axis] += (float)(sint32)pose_solver_target_offsets[index][axis];
        sint32 result = actor_pose_solve_limb_float(&target, pose->parts.solver_parameter[index], &matrices[solved[index]], index < 2);

        if (result >= 0)
            written |= (uint32)1 << solved[index];
        if (!result)
            written |= (uint32)1 << (solved[index] + 1);
    }
    return written;
}

static void actor_pose_render_blend(const ACTOR_IDENTITY *actor, const ACTOR_POSE_CHANNELS *source, const ACTOR_POSE_CHANNELS *target)
{
    ACTOR_RENDER_POSE *state = &actor_render_pose[(uint32)(actor - actor_identity)];
    MATRIXF first[22], second[22];
    uint32 first_written = source ? actor_pose_build_matrices_float(source, state->current, first) : UINT32_MAX;
    uint32 second_written = actor_pose_build_matrices_float(target, state->current, second);

    if (!source)
        memcpy(first, state->previous, sizeof(first));
    for (uint32 bone = 1; bone < 18; ++bone)
        for (uint32 row = 0; row < 3; ++row)
            for (uint32 column = 0; column < 3; ++column)
            {
                float difference = (first_written & second_written & ((uint32)1 << bone)) ? second[bone].m[row][column] - first[bone].m[row][column] : 0.0f;

                state->delta[bone].m[row][column] = source ? difference : -difference;
            }
}

void actor_pose_render_matrices_float(const ACTOR_IDENTITY *actor, const ACTOR_POSE_CHANNELS *pose, MATRIXF matrices[22])
{
    uint32 index = (uint32)(actor - actor_identity);
    const ACTOR_POSE_BLEND *blend = &actor_pose_blend[index];

    ACTOR_RENDER_POSE *state = &actor_render_pose[index];

    if (round_state.pause.owner || round_state.simulation_hold)
    {
        memcpy(matrices, state->current, sizeof(state->current));
        return;
    }
    actor_pose_build_matrices_float(pose, state->current, matrices);
    if (blend->mode)
        for (uint32 bone = 1; bone < 18; ++bone)
        {
            const MATRIXF *delta = &state->delta[bone];
            float phase = (float)(sint16)blend->fraction / ONE;
            VECTORF first, second, third;

            for (uint32 row = 0; row < 3; ++row)
                for (uint32 column = 0; column < 3; ++column)
                    matrices[bone].m[row][column] += delta->m[row][column] * phase;
            first = (VECTORF){matrices[bone].m[0][0], matrices[bone].m[1][0], matrices[bone].m[2][0]};
            second = (VECTORF){matrices[bone].m[0][1], matrices[bone].m[1][1], matrices[bone].m[2][1]};
            NormalizeVectorf(&first, &first);
            float dot = first.vx * second.vx + first.vy * second.vy + first.vz * second.vz;

            second.vx -= first.vx * dot;
            second.vy -= first.vy * dot;
            second.vz -= first.vz * dot;
            NormalizeVectorf(&second, &second);
            OuterProductf(&first, &second, &third);
            for (uint32 row = 0; row < 3; ++row)
            {
                matrices[bone].m[row][0] = ((float *)&first)[row];
                matrices[bone].m[row][1] = ((float *)&second)[row];
                matrices[bone].m[row][2] = ((float *)&third)[row];
            }
        }
    memcpy(state->previous, matrices, sizeof(state->previous));
    const ACTOR_POSE_LOOK_RECORD *look = &actor_pose_look.side[actor->side];

    if (!actor_combat[index].force_ai_active && look->enabled)
    {
        MATRIXF basis, rotation;

        actor_pose_rotation_float(pose_look_vectors[0].vx, pose_look_vectors[0].vy, pose_look_vectors[0].vz, &basis);
        actor_pose_rotation_float((sint16)look->cur.half[0], (sint16)look->cur.half[1], (sint16)look->cur.half[2], &rotation);
        MulMatrix0f(&basis, &rotation, &matrices[2]);
    }
    memcpy(state->current, matrices, sizeof(state->current));
}

uint32 actor_pose_build_matrices(const ACTOR_POSE_CHANNELS *pose, MATRIX *matrices, uint32 *written_mask)
{
    uint32 row, idx, bone;
    uint32 written = 0, result;
    uint32 words[5];
    uint32 first, val;
    sint32 x, y, z;
    ACTOR_POSE_BUILD_SCRATCH *scratch = &render_workspace.pose_build.val;
    ACTOR_POSE_MATRIX *root_frame = &scratch->root;
    ACTOR_POSE_MATRIX *link_frame[ACTOR_POSE_LINK_COUNT] = {&scratch->link[0], &scratch->link[1], &scratch->link[2], &scratch->link[3]};
    uint32 *target[ACTOR_POSE_TARGET_COUNT] = {scratch->target[0].point, scratch->target[1].point, scratch->target[2].point, scratch->target[3].point};
    FUNCTION_MARKER(0x8003AD10, "SLUS_004.02");
    for (row = 0; row < ACTOR_POSE_ROTATION_COUNT; ++row)
    {
        x = (sint16)pose->parts.rotation[row][0];
        y = (sint16)pose->parts.rotation[row][1];
        z = (sint16)pose->parts.rotation[row][2];
        bone = pose_rotation_bones[row];
        actor_pose_build_rotation(x, y, z, matrices + bone);
        written |= (uint32)1 << bone;
    }
    for (idx = 0; idx < 5; ++idx)
        words[idx] = pose_solver_basis[idx];
    for (idx = 0; idx < 5; ++idx)
        root_frame->word[idx] = words[idx];
    MulMatrix0(matrices + 2, &root_frame->sdk, matrices + 2);
    MulMatrix0(matrices + 3, &root_frame->sdk, matrices + 3);
    MulMatrix0(matrices + 7, &root_frame->sdk, matrices + 7);
    memcpy(&val, (const uint8 *)matrices + 4, sizeof(val));
    memcpy(&first, matrices, sizeof(first));
    root_frame->word[1] = val;
    memcpy(&val, (const uint8 *)matrices + 8, sizeof(val));
    root_frame->word[2] = val;
    memcpy(&val, (const uint8 *)matrices + 12, sizeof(val));
    root_frame->word[3] = val;
    memcpy(&val, (const uint8 *)matrices + 16, sizeof(val));
    root_frame->word[0] = first;
    root_frame->word[4] = val;
    val = (sint16)pose->parts.root_translation[0];
    root_frame->word[5] = val;
    val = (sint16)pose->parts.root_translation[1];
    root_frame->word[6] = val;
    val = (sint16)pose->parts.root_translation[2];
    root_frame->word[7] = val;
    actor_pose_compose_joint(root_frame, matrices + 1, link_frame[0], pose_solver_link_offsets[0]);
    actor_pose_compose_joint(link_frame[0], matrices + 3, link_frame[1], pose_solver_link_offsets[1]);
    actor_pose_compose_joint(link_frame[0], matrices + 7, link_frame[2], pose_solver_link_offsets[2]);
    actor_pose_compose_joint(root_frame, matrices + 11, link_frame[3], pose_solver_link_offsets[3]);
    actor_pose_set_transposed_gte_rotation(link_frame[1]);
    actor_pose_transform_target(pose->parts.target[0], &link_frame[1]->word[5], pose_solver_target_offsets[0], target[0]);
    actor_pose_set_transposed_gte_rotation(link_frame[2]);
    actor_pose_transform_target(pose->parts.target[1], &link_frame[2]->word[5], pose_solver_target_offsets[1], target[1]);
    actor_pose_set_transposed_gte_rotation(link_frame[3]);
    actor_pose_transform_target(pose->parts.target[2], &link_frame[3]->word[5], pose_solver_target_offsets[2], target[2]);
    actor_pose_set_transposed_gte_rotation(link_frame[3]);
    actor_pose_transform_target(pose->parts.target[3], &link_frame[3]->word[5], pose_solver_target_offsets[3], target[3]);
    val = (sint16)pose->parts.solver_parameter[0];
    result = actor_pose_solve_limb(target[0], val, matrices + 4, 1);
    if (result != 0xFFFFFFFF)
        written |= (uint32)1 << 4;
    if (result == 0)
        written |= (uint32)1 << 5;
    val = (sint16)pose->parts.solver_parameter[1];
    result = actor_pose_solve_limb(target[1], val, matrices + 8, 1);
    if (result != 0xFFFFFFFF)
        written |= (uint32)1 << 8;
    if (result == 0)
        written |= (uint32)1 << 9;
    val = (sint16)pose->parts.solver_parameter[2];
    result = actor_pose_solve_limb(target[2], val, matrices + 12, 0);
    if (result != 0xFFFFFFFF)
        written |= (uint32)1 << 12;
    if (result == 0)
        written |= (uint32)1 << 13;
    val = (sint16)pose->parts.solver_parameter[3];
    result = actor_pose_solve_limb(target[3], val, matrices + 15, 0);
    if (result != 0xFFFFFFFF)
        written |= (uint32)1 << 15;
    if (result == 0)
        written |= (uint32)1 << 16;
    if (written_mask)
        *written_mask = written;
    return result;
}

void actor_pose_update_look(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    ACTOR_POSE_LOOK_RECORD *rec;
    ACTOR_ANIMATION_REFERENCE animation;
    uint32 prev, enabled = 0, changed, offset, idx;
    uint32 first[3], t[3], middle, difference, counter;
    sint32 threshold, angle, limit, step, s, c, negative;
    uint32 product;
    SVECTOR dir, cur_angles;
    VECTOR first_axis, second_axis;
    MATRIX rotation = {0};
    sint16 pitch, yaw, initial_yaw, initial_roll, initial_pitch;
    FUNCTION_MARKER(0x80039074, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    rec = &actor_pose_look.side[(uint32)identity_actor->side];
    animation = motion_playback_actor->animation;
    if ((((animation_record_field(actor_motion_animation_view(&animation), flags)) >> 30) & 1) && round_is_active_presentation())
    {
        animation = motion_playback_actor->animation;
        if (!(animation_record_field(actor_motion_animation_view(&animation), attack_first_frame)))
        {
            enabled = 1;
        }
        else
        {
            threshold = (sint32)(animation_record_field(actor_motion_animation_view(&animation), pose_frames))-17;
            if ((sint32)(animation_record_field(actor_motion_animation_view(&animation), attack_last_frame)) >= threshold)
                threshold = (animation_record_field(actor_motion_animation_view(&animation), attack_last_frame));
            enabled = (sint16)motion_playback_actor->frame >= threshold;
        }
    }
    prev = rec->enabled;
    changed = enabled != prev && enabled != 0;
    rec->enabled = (uint8)enabled;
    if (!enabled)
        return;
    if (!actor_pose_look.basis_ready)
    {
        actor_pose_build_packed_rotation(&pose_look_vectors[0], &actor_pose_look.basis);
        actor_pose_look.basis_ready = 1;
    }
    for (idx = 0; idx < 3; ++idx)
    {
        offset = idx * 4;
        middle = actor_pose_hierarchy[(uint32)(opponent - actor_identity)].node[1].world.word[5 + offset / 4];
        difference = actor_pose_hierarchy[(uint32)(opponent - actor_identity)].node[2].world.word[5 + offset / 4] - middle;
        first[idx] = middle + (uint32)((sint32)difference >> 1);
    }
    dir.vx = (sint16)(first[0] - actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[2].world.half[10]);
    dir.vy = (sint16)(first[1] - actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[2].world.half[12]);
    dir.vz = (sint16)(first[2] - actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[2].world.half[14]);
    SetRotMatrix(&actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[1].world.sdk);
    actor_pose_transform_look_target(pose_look_basis, first, &dir, t);
    product = t[1] * t[1] + t[2] * t[2];
    angle = (sint16)(0 - geometry_dir_angle16((sint16)geometry_gte_sq_root(product), (sint16)t[0]));
    if (angle >= 4552)
        angle = 4551;
    if (angle < -10922)
        angle = -10922;
    pitch = angle;
    yaw = (sint16)geometry_dir_angle16((sint16)t[1], (sint16)t[2]);
    if ((sint16)identity_actor->character == 17)
        yaw = 0;
    else
        yaw = (sint16)geometry_dir_angle16((sint16)t[1], (sint16)t[2]);
    product = first[0] * first[0] + first[2] * first[2];
    angle = (sint16)geometry_dir_angle16((sint16)geometry_gte_sq_root(product), (sint16)first[1]);
    if (angle + 0x4000 < 2731)
        limit = 14563;
    else if (angle + 0x4000 < 14563)
        limit = 14563 - 9102 * (angle + 13654) / 11833;
    else
        limit = 5461;
    if (yaw > limit)
        yaw = limit;
    if (yaw < -limit)
        yaw = -limit;
    if (changed || ((sint32)t[1] < 0 ? (sint32)(0 - t[1]) >= 400 : (sint32)t[1] >= 400) || ((sint32)t[2] < 0 ? (sint32)(0 - t[2]) >= 300 : (sint32)t[2] >= 300))
    {
        rec->ticks = (uint8)0;
        rec->target.word[0] = ((uint32)(uint16)pitch << 16);
        rec->target.half[2] = (yaw);
    }
    else
    {
        counter = (uint8)(rec->ticks + 1);
        rec->ticks = (uint8)counter;
        if (counter >= 60)
        {
            rec->ticks = (uint8)0;
            rec->target.word[0] = ((uint32)(uint16)pitch << 16);
            rec->target.half[2] = (yaw);
        }
    }
    if (rec->restart)
    {
        rec->target.word[0] = ((uint32)(uint16)pitch << 16);
        rec->target.half[2] = (yaw);
        rec->cur.word[0] = (rec->target.word[0]);
        rec->cur.half[2] = (rec->target.half[2]);
        rec->restart = (uint8)0;
    }
    else if (changed)
    {
        SetRotMatrix(&actor_pose_frame_cache[(uint32)(actor - actor_identity)].cur.sdk[2]);
        ApplyRotMatrix((SVECTOR *)&pose_look_vectors[1], &first_axis);
        ApplyRotMatrix((SVECTOR *)&pose_look_vectors[2], &second_axis);
        initial_yaw = (sint16)geometry_dir_angle16((sint16)first_axis.vy, (sint16)first_axis.vz);
        negative = -initial_yaw;
        if (negative < 0)
            negative += 15;
        offset = (negative >> 3) & 0x1FFE;
        s = rsin(offset >> 1);
        c = rcos(offset >> 1);
        product = (uint32)first_axis.vy * c - (uint32)first_axis.vz * s;
        middle = (uint32)first_axis.vy * s + (uint32)first_axis.vz * c;
        first_axis.vy = (sint32)product / 4096;
        first_axis.vz = (sint32)middle / 4096;
        product = (uint32)second_axis.vy * c - (uint32)second_axis.vz * s;
        middle = (uint32)second_axis.vy * s + (uint32)second_axis.vz * c;
        second_axis.vy = (sint32)product / 4096;
        second_axis.vz = (sint32)middle / 4096;
        initial_roll = (sint16)(geometry_dir_angle16((sint16)first_axis.vx, (sint16)first_axis.vy) - 0x4000);
        negative = -initial_roll;
        if (negative < 0)
            negative += 15;
        offset = (negative >> 3) & 0x1FFE;
        s = rsin(offset >> 1);
        c = rcos(offset >> 1);
        product = (uint32)second_axis.vx * c - (uint32)second_axis.vy * s;
        middle = (uint32)second_axis.vx * s + (uint32)second_axis.vy * c;
        second_axis.vx = (sint32)product / 4096;
        second_axis.vy = (sint32)middle / 4096;
        initial_pitch = (sint16)(geometry_dir_angle16((sint16)second_axis.vz, (sint16)second_axis.vx) - 0x4000);
        rec->cur.half[0] = (initial_pitch);
        rec->cur.half[1] = (initial_roll);
        rec->cur.half[2] = (initial_yaw);
    }
    else
    {
        difference = (uint32)(sint16)rec->target.half[1] - (uint32)(sint16)rec->cur.half[1];
        step = (sint32)difference - (sint32)difference / 2;
        if (step > 1820)
            step = 1820;
        if (step < -1820)
            step = -1820;
        rec->cur.half[1] = (uint16)(rec->cur.half[1] + step);
        difference = (uint32)(sint16)rec->target.half[2] - (uint32)(sint16)rec->cur.half[2];
        step = (sint32)difference - (sint32)difference / 2;
        if (step > 1820)
            step = 1820;
        if (step < -1820)
            step = -1820;
        rec->cur.half[2] = (uint16)(rec->cur.half[2] + step);
        rec->cur.half[0] = (rec->target.half[0]);
    }
    cur_angles.vx = rec->cur.half[0];
    cur_angles.vy = rec->cur.half[1];
    cur_angles.vz = rec->cur.half[2];
    actor_pose_build_packed_rotation(&cur_angles, &rotation);
    MulMatrix0(&actor_pose_look.basis, &rotation, &actor_pose_frame_cache[(uint32)(actor - actor_identity)].cur.sdk[2]);
    return;
}

static const uint32 *actor_pose_transform_target(const uint16 *point, const uint32 *origin, const uint32 *translation, uint32 *output)
{
    uint32 delta[3];
    uint32 ox;
    uint32 oy;
    uint32 oz;
    uint32 high[3];
    uint32 low[3];
    uint32 translation_x;
    uint32 translation_y;
    uint32 translation_z;
    uint32 idx;
    uint32 mag;
    uint32 result_x;
    uint32 result_y;
    uint32 result_z;
    FUNCTION_MARKER(0x8003BA28, "SLUS_004.02");
    delta[0] = (sint16)point[0];
    delta[1] = (sint16)point[1];
    delta[2] = (sint16)point[2];
    ox = origin[0];
    oy = origin[1];
    oz = origin[2];
    delta[0] -= ox;
    delta[1] -= oy;
    delta[2] -= oz;
    for (idx = 0; idx < 3; ++idx)
    {
        if ((sint32)delta[idx] < 0)
        {
            mag = 0 - delta[idx];
            high[idx] = 0 - (uint32)((sint32)mag >> 15);
            low[idx] = 0 - (mag & 0x7FFF);
        }
        else
        {
            high[idx] = ((sint32)delta[idx] >> 15);
            low[idx] = delta[idx] & 0x7FFF;
        }
    }
    xport_gte_write_data(9, high[0]);
    xport_gte_write_data(10, high[1]);
    xport_gte_write_data(11, high[2]);
    translation_x = translation[0];
    xport_gte_execute(0x4A41E012);
    translation_y = translation[1];
    translation_z = translation[2];
    high[0] = xport_gte_read_data(25);
    high[1] = xport_gte_read_data(26);
    high[2] = xport_gte_read_data(27);
    xport_gte_write_data(9, low[0]);
    xport_gte_write_data(10, low[1]);
    xport_gte_write_data(11, low[2]);
    xport_gte_execute(0x4A49E012);
    high[0] <<= 3;
    high[1] <<= 3;
    high[2] <<= 3;
    result_x = xport_gte_read_data(25);
    result_y = xport_gte_read_data(26);
    result_z = xport_gte_read_data(27);
    result_x += high[0] + translation_x;
    result_y += high[1] + translation_y;
    result_z += high[2] + translation_z;
    output[0] = result_x;
    output[1] = result_y;
    output[2] = result_z;
    return origin;
}

static ACTOR_POSE_MATRIX *actor_pose_compose_joint(const ACTOR_POSE_MATRIX *left, const MATRIX *right, ACTOR_POSE_MATRIX *output, const uint32 *translation_point)
{
    uint32 rotation[5];
    uint32 vector_xy;
    uint32 vector_z;
    uint32 packed;
    uint32 first_column[3];
    uint32 second_column[3];
    uint32 third_x;
    uint32 third_y;
    uint32 translation[3];
    uint32 origin[3];
    uint32 idx;
    sint64 sum;
    FUNCTION_MARKER(0x8003B5B8, "SLUS_004.02");
    for (idx = 0; idx < 5; ++idx)
        rotation[idx] = left->word[idx];
    for (idx = 0; idx < 5; ++idx)
        xport_gte_write_control(idx, rotation[idx]);
    vector_xy = (uint16)right->m[0][0];
    packed = (uint16)right->m[0][2] | ((uint32)(uint16)right->m[1][0] << 16);
    vector_z = (uint16)right->m[2][0] | ((uint32)(uint16)right->m[2][1] << 16);
    vector_xy |= packed & 0xFFFF0000;
    xport_gte_write_data(0, vector_xy);
    xport_gte_write_data(1, vector_z);
    xport_gte_execute(0x4A486012);
    vector_xy = (uint16)right->m[0][1];
    packed = (uint16)right->m[1][1] | ((uint32)(uint16)right->m[1][2] << 16);
    vector_z = (sint32)right->m[2][1];
    vector_xy |= packed << 16;
    first_column[0] = xport_gte_read_data(9);
    first_column[1] = xport_gte_read_data(10);
    first_column[2] = xport_gte_read_data(11);
    xport_gte_write_data(0, vector_xy);
    xport_gte_write_data(1, vector_z);
    xport_gte_execute(0x4A486012);
    vector_xy = (uint16)right->m[0][2];
    packed = (uint16)right->m[1][1] | ((uint32)(uint16)right->m[1][2] << 16);
    vector_z = (sint32)right->m[2][2];
    vector_xy |= packed & 0xFFFF0000;
    second_column[0] = xport_gte_read_data(9);
    second_column[1] = xport_gte_read_data(10);
    second_column[2] = xport_gte_read_data(11);
    xport_gte_write_data(0, vector_xy);
    xport_gte_write_data(1, vector_z);
    xport_gte_execute(0x4A486012);
    output->word[0] = (second_column[0] << 16) | (first_column[0] & 0xFFFF);
    output->word[3] = (second_column[2] << 16) | (first_column[2] & 0xFFFF);
    third_x = xport_gte_read_data(9);
    third_y = xport_gte_read_data(10);
    output->word[4] = xport_gte_read_data(11);
    vector_xy = (uint16)translation_point[0];
    packed = translation_point[1];
    vector_z = translation_point[2];
    vector_xy |= packed << 16;
    xport_gte_write_data(0, vector_xy);
    xport_gte_write_data(1, vector_z);
    xport_gte_execute(0x4A486012);
    output->word[1] = (first_column[1] << 16) | (third_x & 0xFFFF);
    output->word[2] = (third_y << 16) | (second_column[1] & 0xFFFF);
    translation[0] = xport_gte_read_data(25);
    translation[1] = xport_gte_read_data(26);
    translation[2] = xport_gte_read_data(27);
    origin[0] = left->word[5];
    origin[1] = left->word[6];
    origin[2] = left->word[7];
    for (idx = 0; idx < 3; ++idx)
    {
        sum = (sint64)(sint32)translation[idx] + (sint32)origin[idx];
        if (sum > 0x7FFFFFFF || sum < -2147483648LL)
        {
            xport_mips_overflow_exception(0x8003B6FC + idx * 4);
            return output;
        }
        translation[idx] = sum;
    }
    output->word[5] = translation[0];
    output->word[6] = translation[1];
    output->word[7] = translation[2];
    return output;
}

const ACTOR_POSE_MATRIX *actor_pose_set_transposed_gte_rotation(const ACTOR_POSE_MATRIX *matrix)
{
    uint32 first;
    uint32 second;
    uint32 third;
    uint32 fourth;
    uint32 fifth;
    FUNCTION_MARKER(0x8003B9B4, "SLUS_004.02");
    first = matrix->word[0];
    second = matrix->word[1];
    third = matrix->word[2];
    fourth = matrix->word[3];
    fifth = matrix->word[4];
    xport_gte_write_control(0, (first & 0xFFFF) | (second & 0xFFFF0000));
    xport_gte_write_control(1, (fourth & 0xFFFF) | (first & 0xFFFF0000));
    xport_gte_write_control(2, (third & 0xFFFF) | (fourth & 0xFFFF0000));
    xport_gte_write_control(3, (second & 0xFFFF) | (third & 0xFFFF0000));
    xport_gte_write_control(4, fifth);
    return matrix;
}

static uint32 actor_pose_solve_limb(const uint32 *point, uint32 angle, MATRIX *output, uint32 mode)
{
    uint32 x, y, z, sq, len, scale;
    uint32 n_x, n_y, n_z, product_y;
    uint32 pole, factor, tangent, bias, extended;
    uint32 basis_y, basis_z, first_y, first_z, second_y, second_z, third_y, third_z;
    uint32 table_offset, c, s, negative_s;
    uint32 correction, span, bend_first, bend_second, bend_s, bend_other;
    uint32 val;
    MATRIX *auxiliary;
    FUNCTION_MARKER(0x8003BCA8, "SLUS_004.02");
    x = point[0];
    sq = x * x;
    y = point[1];
    sq += y * y;
    z = point[2];
    sq += z * z;
    if (!sq)
        return 0xFFFFFFFF;
    auxiliary = output + 1;
    len = geometry_sdk_sq_root(sq);
    scale = len ? (uint32)(0x400000 / (sint32)len) : 0xFFFFFFFF;
    n_x = ((sint32)(x * scale) >> 10);
    product_y = y * scale;
    n_y = ((sint32)product_y >> 10);
    n_z = ((sint32)(z * scale) >> 10);
    pole = n_x + 4096;
    if (!pole)
    {
        factor = -2048;
        tangent = ((sint32)product_y >> 11);
        bias = -4096;
    }
    else
    {
        if ((sint32)pole < 8192)
        {
            factor = (-16777216 / (sint32)pole);
            tangent = ((sint32)(factor * n_y) >> 12);
        }
        else
        {
            factor = -2048;
            tangent = ((sint32)(0 - n_y) >> 1);
        }
        bias = 4096;
    }
    basis_y = (uint32)((sint32)(tangent * n_y) >> 12) + bias;
    extended = bias + n_x;
    first_y = tangent * extended;
    factor = ((sint32)(factor * n_z) >> 12);
    first_z = factor * extended;
    second_z = factor * n_y;
    third_y = tangent * n_z;
    third_z = factor * n_z;
    table_offset = (angle >> 3) & 0x1FFE;
    output->m[0][0] = (sint16)n_x;
    output->m[1][0] = (sint16)n_y;
    output->m[2][0] = (sint16)n_z;
    c = rcos((table_offset) >> 1);
    first_y = ((sint32)first_y >> 12);
    s = rsin((table_offset) >> 1);
    first_z = ((sint32)first_z >> 12);
    second_z = ((sint32)second_z >> 12);
    third_y = ((sint32)third_y >> 12);
    basis_z = (uint32)((sint32)third_z >> 12) + 4096;
    negative_s = 0 - s;
    second_y = c * basis_y + s * second_z;
    val = c * first_y + s * first_z;
    output->m[0][1] = (sint16)((sint32)val >> 12);
    output->m[1][1] = (sint16)((sint32)second_y >> 12);
    val = c * third_y + s * basis_z;
    output->m[2][1] = (sint16)((sint32)val >> 12);
    val = negative_s * first_y + c * first_z;
    output->m[0][2] = (sint16)((sint32)val >> 12);
    val = negative_s * basis_y + c * second_z;
    output->m[1][2] = (sint16)((sint32)val >> 12);
    val = negative_s * third_y + c * basis_z;
    output->m[2][2] = (sint16)((sint32)val >> 12);
    if ((sint32)len >= (mode ? 534 : 892))
    {
        auxiliary->m[2][2] = 4096;
        auxiliary->m[1][1] = 4096;
        auxiliary->m[0][0] = 4096;
        auxiliary->m[1][2] = 0;
        auxiliary->m[2][1] = 0;
        auxiliary->m[2][0] = 0;
        auxiliary->m[0][2] = 0;
        auxiliary->m[0][1] = 0;
        auxiliary->m[1][0] = 0;
        return 0;
    }
    if ((sint32)len < (mode ? 71 : 3))
        return 1;
    span = len << 11;
    correction = ((sint32)(scale * (mode ? 37380 : 1784)) >> 11);
    bend_first = ((sint32)((span + correction) * (mode ? 217 : 146)) >> 16);
    bend_second = ((sint32)((span - correction) * (mode ? 282 : 147)) >> 16);
    bend_s = 0;
    if ((sint32)bend_first > 4096)
        bend_first = 4096;
    else if ((sint32)bend_first < -4096)
        bend_first = -4096;
    else
    {
        bend_s = SquareRoot0WithNegativeTable(0x1000000 - bend_first * bend_first, NULL);
        if (!mode)
            bend_s = 0 - bend_s;
    }
    actor_pose_rotate_limb_plane(output, ((sint32)(sint16)bend_s), bend_first);
    bend_other = 0;
    if ((sint32)bend_second > 4096)
        bend_second = 4096;
    else if ((sint32)bend_second < -4096)
        bend_second = -4096;
    else
        bend_other = ((sint32)((0 - bend_s) * (mode ? 5332 : 4114)) >> 12);
    val = bend_first * bend_second + bend_s * bend_other;
    val = ((sint32)val / 4096);
    auxiliary->m[1][1] = (sint16)val;
    auxiliary->m[0][0] = (sint16)val;
    val = (0 - bend_s) * bend_second + bend_first * bend_other;
    val = ((sint32)val / 4096);
    auxiliary->m[0][1] = (sint16)(0 - val);
    auxiliary->m[1][0] = (sint16)val;
    auxiliary->m[1][2] = 0;
    auxiliary->m[2][1] = 0;
    auxiliary->m[2][0] = 0;
    auxiliary->m[0][2] = 0;
    auxiliary->m[2][2] = 4096;
    return 0;
}

static MATRIX *actor_pose_build_rotation(sint32 x, sint32 y, sint32 z, MATRIX *output)
{
    uint32 x_idx = ((uint32)x >> 3) & 0x1FFE;
    uint32 y_idx = ((uint32)y >> 3) & 0x1FFE;
    uint32 z_idx = ((uint32)z >> 3) & 0x1FFE;
    uint32 cos_x, cos_y, cos_z, sin_x, sin_y, sin_z;
    uint32 product_xz, product_xs, mixed;
    uint32 first[3], second[3], third[3];
    uint32 row_first, row_second, row_third;
    FUNCTION_MARKER(0x8003A338, "SLUS_004.02");
    cos_z = rcos((z_idx) >> 1);
    cos_x = rcos((x_idx) >> 1);
    product_xz = cos_x * cos_z;
    cos_y = rcos((y_idx) >> 1);
    sin_x = rsin((x_idx) >> 1);
    sin_z = rsin((z_idx) >> 1);
    xport_gte_write_data(8, sin_x);
    xport_gte_write_data(9, cos_z);
    xport_gte_write_data(10, sin_z);
    xport_gte_write_data(11, cos_y);
    product_xs = cos_x * sin_z;
    product_xz = ((sint32)product_xz >> 12);
    xport_gte_execute(0x4B98003D);
    sin_y = rsin((y_idx) >> 1);
    first[0] = xport_gte_read_data(9);
    first[1] = xport_gte_read_data(10);
    first[2] = xport_gte_read_data(11);
    xport_gte_write_data(8, sin_y);
    xport_gte_write_data(9, first[0]);
    xport_gte_write_data(10, first[1]);
    xport_gte_write_data(11, product_xz);
    product_xs = ((sint32)product_xs >> 12);
    xport_gte_execute(0x4B98003D);
    mixed = product_xs * sin_y;
    output->m[2][1] = (sint16)first[2];
    output->m[2][0] = (sint16)(0 - sin_y);
    second[0] = xport_gte_read_data(9);
    second[1] = xport_gte_read_data(10);
    second[2] = xport_gte_read_data(11);
    xport_gte_write_data(8, cos_y);
    xport_gte_write_data(9, cos_z);
    xport_gte_write_data(10, sin_z);
    xport_gte_write_data(11, cos_x);
    row_first = second[0] - product_xs;
    row_second = product_xz + second[1];
    xport_gte_execute(0x4B98003D);
    row_third = first[1] + second[2];
    output->m[0][1] = (sint16)row_first;
    output->m[1][1] = (sint16)row_second;
    output->m[0][2] = (sint16)row_third;
    mixed = (uint32)((sint32)mixed >> 12) - first[0];
    third[0] = xport_gte_read_data(9);
    third[1] = xport_gte_read_data(10);
    third[2] = xport_gte_read_data(11);
    output->m[1][2] = (sint16)mixed;
    output->m[0][0] = (sint16)third[0];
    output->m[1][0] = (sint16)third[1];
    output->m[2][2] = (sint16)third[2];
    return output;
}

static uint32 actor_pose_rotate_limb_plane(MATRIX *matrix, uint32 s, uint32 c)
{
    uint32 first[3];
    uint32 second[3];
    uint32 rotated_first[3];
    uint32 rotated_second[3];
    uint32 row;
    uint32 product;
    FUNCTION_MARKER(0x8003BB88, "SLUS_004.02");
    s = (sint32)(sint16)s;
    c = (sint32)(sint16)c;
    for (row = 0; row < 3; ++row)
    {
        first[row] = (sint32)matrix->m[row][0];
        second[row] = (sint32)matrix->m[row][1];
        product = first[row] * c + second[row] * s;
        rotated_first[row] = ((sint32)product >> 12);
        product = (0 - first[row]) * s + second[row] * c;
        rotated_second[row] = ((sint32)product >> 12);
    }
    matrix->m[0][0] = (sint16)rotated_first[0];
    matrix->m[1][0] = (sint16)rotated_first[1];
    matrix->m[0][1] = (sint16)rotated_second[0];
    matrix->m[1][1] = (sint16)rotated_second[1];
    matrix->m[2][0] = (sint16)rotated_first[2];
    matrix->m[2][1] = (sint16)rotated_second[2];
    return rotated_second[2];
}

static uint32 actor_pose_normalize_vector(const uint32 *input, uint32 *output)
{
    uint32 x, y, z, result;
    uint32 n[3];
    FUNCTION_MARKER(0x8003A5BC, "SLUS_004.02");
    x = input[0];
    y = input[1];
    z = input[2];
    result = actor_pose_normalize_components(x, y, z, n);
    output[0] = n[0];
    output[1] = n[1];
    output[2] = n[2];
    return result;
}

static uint32 actor_pose_normalize_components(uint32 x, uint32 y, uint32 z, uint32 *n)
{
    uint32 squares[3], products[3];
    uint32 sq, leading = 0, shift, idx, factor;
    FUNCTION_MARKER(0x8003A618, "SLUS_004.02");
    xport_gte_write_data(9, x);
    xport_gte_write_data(10, y);
    xport_gte_write_data(11, z);
    xport_gte_execute(0x4AA00428);
    squares[0] = xport_gte_read_data(25);
    squares[1] = xport_gte_read_data(26);
    squares[2] = xport_gte_read_data(27);
    sq = squares[0] + squares[1] + squares[2];
    xport_gte_write_data(30, sq);
    if ((sint32)sq >= 0)
        leading = xport_gte_read_data(31) & 30;
    shift = ((sint32)(31 - leading) >> 1);
    if ((sint32)(leading - 24) < 0)
        idx = ((sint32)sq >> ((24 - leading) & 31));
    else
        idx = sq << ((leading - 24) & 31);
    factor = (sint16)pose_normalization_lookup[idx + 128];
    xport_gte_write_data(8, factor);
    xport_gte_write_data(9, x);
    xport_gte_write_data(10, y);
    xport_gte_write_data(11, z);
    xport_gte_execute(0x4B90003D);
    products[0] = xport_gte_read_data(25);
    products[1] = xport_gte_read_data(26);
    products[2] = xport_gte_read_data(27);
    n[0] = ((sint32)products[0] >> (shift & 31));
    n[1] = ((sint32)products[1] >> (shift & 31));
    n[2] = ((sint32)products[2] >> (shift & 31));
    return sq;
}

static void actor_pose_cross_vectors(const uint32 *left, const uint32 *right, uint32 *output)
{
    VECTOR first;
    VECTOR second;
    VECTOR result;
    FUNCTION_MARKER(0x8003A6D8, "SLUS_004.02");
    first.vx = left[0];
    first.vy = left[1];
    first.vz = left[2];
    first.pad = 0;
    second.vz = right[2];
    second.vx = right[0];
    second.vy = right[1];
    second.pad = 0;
    OuterProduct12(&first, &second, &result);
    output[0] = result.vx;
    output[1] = result.vy;
    output[2] = result.vz;
}

static MATRIX *actor_pose_build_packed_rotation(const SVECTOR *angles, MATRIX *output)
{
    uint32 packed, x_idx, y_idx, z_idx;
    sint32 z;
    uint32 cos_x, cos_y, cos_z, sin_x, sin_y, sin_z;
    uint32 product_xz, product_xs, mixed;
    uint32 first[3], second[3], third[3];
    uint32 row_first, row_second, row_third;
    FUNCTION_MARKER(0x8003A34C, "SLUS_004.02");
    z = angles->vz;
    packed = (uint16)angles->vx;
    packed |= (uint32)(uint16)angles->vy << 16;
    x_idx = (packed >> 3) & 0x1FFE;
    y_idx = (uint32)((sint32)packed >> 19) & 0x1FFE;
    z_idx = ((uint32)z >> 3) & 0x1FFE;
    cos_z = rcos((z_idx) >> 1);
    cos_x = rcos((x_idx) >> 1);
    product_xz = cos_x * cos_z;
    cos_y = rcos((y_idx) >> 1);
    sin_x = rsin((x_idx) >> 1);
    sin_z = rsin((z_idx) >> 1);
    xport_gte_write_data(8, sin_x);
    xport_gte_write_data(9, cos_z);
    xport_gte_write_data(10, sin_z);
    xport_gte_write_data(11, cos_y);
    product_xs = cos_x * sin_z;
    product_xz = ((sint32)product_xz >> 12);
    xport_gte_execute(0x4B98003D);
    sin_y = rsin((y_idx) >> 1);
    first[0] = xport_gte_read_data(9);
    first[1] = xport_gte_read_data(10);
    first[2] = xport_gte_read_data(11);
    xport_gte_write_data(8, sin_y);
    xport_gte_write_data(9, first[0]);
    xport_gte_write_data(10, first[1]);
    xport_gte_write_data(11, product_xz);
    product_xs = ((sint32)product_xs >> 12);
    xport_gte_execute(0x4B98003D);
    mixed = product_xs * sin_y;
    output->m[2][1] = (sint16)first[2];
    output->m[2][0] = (sint16)(0 - sin_y);
    second[0] = xport_gte_read_data(9);
    second[1] = xport_gte_read_data(10);
    second[2] = xport_gte_read_data(11);
    xport_gte_write_data(8, cos_y);
    xport_gte_write_data(9, cos_z);
    xport_gte_write_data(10, sin_z);
    xport_gte_write_data(11, cos_x);
    row_first = second[0] - product_xs;
    row_second = product_xz + second[1];
    xport_gte_execute(0x4B98003D);
    row_third = first[1] + second[2];
    output->m[0][1] = (sint16)row_first;
    output->m[1][1] = (sint16)row_second;
    output->m[0][2] = (sint16)row_third;
    mixed = (uint32)((sint32)mixed >> 12) - first[0];
    third[0] = xport_gte_read_data(9);
    third[1] = xport_gte_read_data(10);
    third[2] = xport_gte_read_data(11);
    output->m[1][2] = (sint16)mixed;
    output->m[0][0] = (sint16)third[0];
    output->m[1][0] = (sint16)third[1];
    output->m[2][2] = (sint16)third[2];
    return output;
}

static uint32 actor_pose_transform_look_target(const uint32 *basis, uint32 *first_output, const SVECTOR *vector, uint32 *output)
{
    uint32 xy, z, first[3], second[3], third[3], result;
    FUNCTION_MARKER(0x8004B218, "SLUS_004.02");
    xport_gte_write_data(0, basis[0]);
    xport_gte_write_data(1, basis[1]);
    xport_gte_execute(0x4A486012);
    xy = basis[2];
    z = basis[3];
    first[0] = xport_gte_read_data(9);
    first[1] = xport_gte_read_data(10);
    first[2] = xport_gte_read_data(11);
    xport_gte_write_data(0, xy);
    xport_gte_write_data(1, z);
    xport_gte_execute(0x4A486012);
    xy = basis[4];
    z = basis[5];
    second[0] = xport_gte_read_data(9);
    second[1] = xport_gte_read_data(10);
    second[2] = xport_gte_read_data(11);
    xport_gte_write_data(0, xy);
    xport_gte_write_data(1, z);
    xport_gte_execute(0x4A486012);
    third[0] = xport_gte_read_data(9);
    third[1] = xport_gte_read_data(10);
    third[2] = xport_gte_read_data(11);
    first_output[0] = first[0];
    first_output[1] = first[1];
    first_output[2] = first[2];
    xport_gte_write_control(0, (first[1] << 16) | (first[0] & 0xFFFF));
    xport_gte_write_control(1, (second[0] << 16) | (first[2] & 0xFFFF));
    xport_gte_write_control(2, (second[2] << 16) | (second[1] & 0xFFFF));
    result = (third[1] << 16) | (third[0] & 0xFFFF);
    xport_gte_write_control(3, result);
    xport_gte_write_control(4, third[2]);
    xy = (uint16)vector->vx | ((uint32)(uint16)vector->vy << 16);
    z = (uint16)vector->vz;
    xport_gte_write_data(0, xy);
    xport_gte_write_data(1, z);
    xport_gte_execute(0x4A486012);
    output[0] = xport_gte_read_data(9);
    output[1] = xport_gte_read_data(10);
    output[2] = xport_gte_read_data(11);
    return result;
}

uint32 actor_pose_reset_look(void)
{
    uint32 idx;
    FUNCTION_MARKER(0x80039034, "SLUS_004.02");
    for (idx = 0; idx < 2; ++idx)
    {
        ACTOR_POSE_LOOK_RECORD *rec = &actor_pose_look.side[idx];
        rec->cur.half[0] = (uint16)0;
        rec->cur.half[1] = (uint16)910;
        rec->cur.half[2] = (uint16)0;
        rec->enabled = (uint8)0;
        rec->restart = (uint8)1;
    }
    return 0;
}

MATRIX *actor_pose_build_scene_rotation(const SVECTOR *angles, MATRIX *output)
{
    uint32 x_idx, y_idx, z_idx;
    sint32 z;
    uint32 cos_x, cos_y, cos_z, sin_x, sin_y, sin_z;
    uint32 product_xz, product_xs, mixed;
    uint32 first[3], second[3], third[3];
    uint32 row_first, row_second, row_third;
    FUNCTION_MARKER(0x8003A490, "SLUS_004.02");
    z = angles->vz;
    x_idx = ((uint32)(uint16)angles->vx << 1) & 0x1FFE;
    y_idx = ((uint32)(uint16)angles->vy << 1) & 0x1FFE;
    z_idx = ((uint32)z << 1) & 0x1FFE;
    cos_z = rcos((z_idx) >> 1);
    cos_x = rcos((x_idx) >> 1);
    product_xz = cos_x * cos_z;
    cos_y = rcos((y_idx) >> 1);
    sin_x = rsin((x_idx) >> 1);
    sin_z = rsin((z_idx) >> 1);
    xport_gte_write_data(8, sin_x);
    xport_gte_write_data(9, cos_z);
    xport_gte_write_data(10, sin_z);
    xport_gte_write_data(11, cos_y);
    product_xs = cos_x * sin_z;
    product_xz = ((sint32)product_xz >> 12);
    xport_gte_execute(0x4B98003D);
    sin_y = rsin((y_idx) >> 1);
    first[0] = xport_gte_read_data(9);
    first[1] = xport_gte_read_data(10);
    first[2] = xport_gte_read_data(11);
    xport_gte_write_data(8, sin_y);
    xport_gte_write_data(9, first[0]);
    xport_gte_write_data(10, first[1]);
    xport_gte_write_data(11, product_xz);
    product_xs = ((sint32)product_xs >> 12);
    xport_gte_execute(0x4B98003D);
    mixed = product_xs * sin_y;
    output->m[1][2] = (sint16)(0 - first[2]);
    output->m[0][2] = (sint16)sin_y;
    second[0] = xport_gte_read_data(9);
    second[1] = xport_gte_read_data(10);
    second[2] = xport_gte_read_data(11);
    xport_gte_write_data(8, cos_y);
    xport_gte_write_data(9, cos_z);
    xport_gte_write_data(10, 0 - sin_z);
    xport_gte_write_data(11, cos_x);
    row_first = second[0] + product_xs;
    row_second = product_xz - second[1];
    xport_gte_execute(0x4B98003D);
    row_third = first[1] - second[2];
    output->m[1][0] = (sint16)row_first;
    output->m[1][1] = (sint16)row_second;
    output->m[2][0] = (sint16)row_third;
    mixed = (uint32)((sint32)mixed >> 12) + first[0];
    third[0] = xport_gte_read_data(9);
    third[1] = xport_gte_read_data(10);
    third[2] = xport_gte_read_data(11);
    output->m[2][1] = (sint16)mixed;
    output->m[0][0] = (sint16)third[0];
    output->m[0][1] = (sint16)third[1];
    output->m[2][2] = (sint16)third[2];
    return output;
}

static MATRIX *actor_pose_build_root_rotation(const uint16 *angles, MATRIX *output)
{
    uint32 x_idx, y_idx, z_idx;
    sint32 z;
    uint32 cos_x, cos_y, cos_z, sin_x, sin_y, sin_z;
    uint32 product_xz, product_xs, mixed;
    uint32 first[3], second[3], third[3];
    uint32 row_first, row_second, row_third;
    FUNCTION_MARKER(0x8003A460, "SLUS_004.02");
    z = (sint16)angles[2];
    x_idx = ((uint32)angles[0] >> 3) & 0x1FFE;
    y_idx = ((uint32)angles[1] >> 3) & 0x1FFE;
    z_idx = ((uint32)z >> 3) & 0x1FFE;
    cos_z = rcos((z_idx) >> 1);
    cos_x = rcos((x_idx) >> 1);
    product_xz = cos_x * cos_z;
    cos_y = rcos((y_idx) >> 1);
    sin_x = rsin((x_idx) >> 1);
    sin_z = rsin((z_idx) >> 1);
    xport_gte_write_data(8, sin_x);
    xport_gte_write_data(9, cos_z);
    xport_gte_write_data(10, sin_z);
    xport_gte_write_data(11, cos_y);
    product_xs = cos_x * sin_z;
    product_xz = ((sint32)product_xz >> 12);
    xport_gte_execute(0x4B98003D);
    sin_y = rsin((y_idx) >> 1);
    first[0] = xport_gte_read_data(9);
    first[1] = xport_gte_read_data(10);
    first[2] = xport_gte_read_data(11);
    xport_gte_write_data(8, sin_y);
    xport_gte_write_data(9, first[0]);
    xport_gte_write_data(10, first[1]);
    xport_gte_write_data(11, product_xz);
    product_xs = ((sint32)product_xs >> 12);
    xport_gte_execute(0x4B98003D);
    mixed = product_xs * sin_y;
    output->m[1][2] = (sint16)(0 - first[2]);
    output->m[0][2] = (sint16)sin_y;
    second[0] = xport_gte_read_data(9);
    second[1] = xport_gte_read_data(10);
    second[2] = xport_gte_read_data(11);
    xport_gte_write_data(8, cos_y);
    xport_gte_write_data(9, cos_z);
    xport_gte_write_data(10, 0 - sin_z);
    xport_gte_write_data(11, cos_x);
    row_first = second[0] + product_xs;
    row_second = product_xz - second[1];
    xport_gte_execute(0x4B98003D);
    row_third = first[1] - second[2];
    output->m[1][0] = (sint16)row_first;
    output->m[1][1] = (sint16)row_second;
    output->m[2][0] = (sint16)row_third;
    mixed = (uint32)((sint32)mixed >> 12) + first[0];
    third[0] = xport_gte_read_data(9);
    third[1] = xport_gte_read_data(10);
    third[2] = xport_gte_read_data(11);
    output->m[2][1] = (sint16)mixed;
    output->m[0][0] = (sint16)third[0];
    output->m[0][1] = (sint16)third[1];
    output->m[2][2] = (sint16)third[2];
    return output;
}

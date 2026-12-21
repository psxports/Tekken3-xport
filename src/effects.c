#include <string.h>

#include "render_scratch.h"
#include "effects.h"
#include "hd.h"
#include "game_functions.h"

static uint32 effects_update_actor_masks(void);
static uint32 effects_spawn_type6(const ACTOR_IDENTITY *identity_actor);
static uint32 effects_spawn_type8(const ACTOR_IDENTITY *identity_actor);
static uint32 effects_spawn_type10(const ACTOR_IDENTITY *identity_actor, uint32 mode);
static uint32 effects_spawn_type19(const ACTOR_IDENTITY *identity_actor);

static uint32 effect_compute_velocity(EFFECT_SLOT *object);
static uint32 effect_compute_horizontal_velocity(EFFECT_SLOT *object);
static uint32 effect_update_type0(EFFECT_SLOT *object);
static uint32 effect_update_type1(EFFECT_SLOT *object);
static uint32 effect_update_type2(EFFECT_SLOT *object);
static uint32 effect_update_type3(EFFECT_SLOT *object);
static uint32 effect_update_type4(EFFECT_SLOT *object);
static uint32 effect_update_type5(EFFECT_SLOT *object);
static uint32 effect_update_type6(EFFECT_SLOT *event);
static uint32 effect_update_type7(EFFECT_SLOT *event);
static uint32 effect_update_type8(EFFECT_SLOT *event);
static uint32 effect_update_type9(EFFECT_SLOT *object);
static uint32 effect_update_type10(EFFECT_SLOT *event);
static uint32 effect_update_type11(EFFECT_SLOT *event, uint32 light_pulse_phase);
static uint32 effect_update_type12(EFFECT_SLOT *object);
static uint32 effect_update_type13(EFFECT_SLOT *object);
static uint32 effect_update_type15(EFFECT_SLOT *object);
static uint32 effect_update_type16(EFFECT_SLOT *object);
static uint32 effect_update_type17(EFFECT_SLOT *object);
static uint32 effect_update_type18(EFFECT_SLOT *object);
static uint32 effect_update_type19(EFFECT_SLOT *object);
static uint32 effect_update_type20(EFFECT_SLOT *event);
static uint32 effect_init_type1(EFFECT_SLOT *event);
static uint32 effect_step_type1(EFFECT_SLOT *object);
static uint32 effect_init_type2(EFFECT_SLOT *event);
static uint32 effect_step_type2(EFFECT_SLOT *object);
static uint32 effect_init_type3(EFFECT_SLOT *event);
static uint32 effect_step_type3(EFFECT_SLOT *object);
static uint32 effect_init_type4(EFFECT_SLOT *object);
static uint32 effect_step_type4(EFFECT_SLOT *object);
static uint32 effect_init_type5(EFFECT_SLOT *object);
static uint32 effect_step_type5(EFFECT_SLOT *object);
static uint32 effect_init_type12(EFFECT_SLOT *object);
static uint32 effect_step_type12(EFFECT_SLOT *event);
static uint32 effect_init_type13(EFFECT_SLOT *object);
static uint32 effect_step_type13(EFFECT_SLOT *object);
static uint32 effect_reset_slot(EFFECT_SLOT *object);
static uint32 effect_recycle(EFFECT_SLOT *object);
static uint32 effect_init_type0(EFFECT_SLOT *object);
static uint32 effect_step_type0(EFFECT_SLOT *object);
static uint32 effect_step_type17(EFFECT_SLOT *object);
static uint32 effect_spawn_attached(uint32 value);

uint32 effects_init_tex_state(void)
{
    uint32 idx;
    uint32 first;
    uint32 second;
    FUNCTION_MARKER(0x8006E560, "SLUS_004.02");
    effect_control.texs.tex_page[0] = (63);
    effect_control.texs.tex_page[1] = (31);
    for (idx = 0; idx < 16; ++idx)
    {
        uint32 val = (16 + idx) & 63;
        effect_control.texs.pal_ramp[0][idx] = (val | 0x7F40);
        effect_control.texs.pal_ramp[1][idx] = (val | 0x7F80);
    }
    effect_control.texs.pal[0] = (0x7DC6);
    effect_control.texs.pal[1] = (0x7DC7);
    effect_control.texs.pal[2] = (0x7DC8);
    effect_control.texs.pal[3] = (0x7DC9);
    first = effect_control.texs.pal_ramp[0][15];
    second = effect_control.texs.pal_ramp[1][15];
    effect_control.texs.pal[4] = (0x7DCA);
    effect_control.texs.pal_ramp[0][16] = (first);
    effect_control.texs.pal_ramp[1][16] = (second);
    return 0x7DCA;
}

typedef struct EFFECT_UV
{
    uint8 u;
    uint8 v;
} EFFECT_UV;

typedef char EFFECT_UV_LAYOUT[(sizeof(EFFECT_UV) == 2 && offsetof(EFFECT_UV, u) == 0 && offsetof(EFFECT_UV, v) == 1) ? 1 : -1];

static const EFFECT_UV effect_uv_open[8] = {
    {0,  160},
    {0,  160},
    {32, 160},
    {32, 160},
    {64, 160},
    {64, 160},
    {96, 160},
    {96, 160},
};

static const EFFECT_UV effect_uv_spin[8] = {
    {128, 160},
    {128, 160},
    {160, 160},
    {160, 160},
    {192, 160},
    {192, 160},
    {224, 160},
    {224, 160},
};

static const EFFECT_UV effect_uv_projectile_fade[8] = {
    {0,  192},
    {0,  192},
    {32, 192},
    {32, 192},
    {64, 192},
    {64, 192},
    {96, 192},
    {96, 192},
};

static const EFFECT_UV effect_uv_spark_cycle[8] = {
    {144, 128},
    {160, 128},
    {176, 128},
    {192, 128},
    {208, 128},
    {224, 128},
    {240, 128},
    {144, 144},
};

static const EFFECT_UV effect_uv_spark_fade[12] = {
    {160, 144},
    {160, 144},
    {176, 144},
    {176, 144},
    {192, 144},
    {192, 144},
    {208, 144},
    {208, 144},
    {224, 144},
    {224, 144},
    {240, 144},
    {240, 144},
};

static const EFFECT_UV effect_uv_bound_open[4] = {
    {0,  160},
    {32, 160},
    {64, 160},
    {96, 160},
};

static const EFFECT_UV effect_uv_bound_cycle[4] = {
    {128, 160},
    {160, 160},
    {192, 160},
    {160, 160},
};

static const EFFECT_UV effect_uv_bound_fade[5] = {
    {224, 160},
    {0,   192},
    {32,  192},
    {64,  192},
    {96,  192},
};

static const EFFECT_UV effect_uv_ground_fade[16] = {
    {208, 128},
    {224, 128},
    {240, 128},
    {144, 144},
    {160, 144},
    {160, 144},
    {176, 144},
    {176, 144},
    {192, 144},
    {192, 144},
    {208, 144},
    {208, 144},
    {224, 144},
    {224, 144},
    {240, 144},
    {240, 144},
};

static const EFFECT_UV effect_uv_flame[21] = {
    {32,  32 },
    {96,  32 },
    {160, 32 },
    {224, 32 },
    {32,  64 },
    {64,  64 },
    {96,  64 },
    {128, 64 },
    {160, 64 },
    {224, 64 },
    {32,  96 },
    {64,  96 },
    {96,  96 },
    {128, 96 },
    {160, 96 },
    {192, 96 },
    {224, 96 },
    {0,   128},
    {32,  128},
    {64,  128},
    {96,  128},
};

static const EFFECT_UV effect_uv_ball_surface[12] = {
    {8, 0  },
    {0, 32 },
    {8, 32 },
    {0, 64 },
    {8, 64 },
    {0, 96 },
    {8, 96 },
    {0, 128},
    {8, 128},
    {0, 160},
    {8, 160},
    {0, 192},
};

static const EFFECT_UV effect_uv_child_trail[27] = {
    {32,  32 },
    {64,  32 },
    {96,  32 },
    {128, 32 },
    {160, 32 },
    {192, 32 },
    {224, 32 },
    {0,   64 },
    {32,  64 },
    {64,  64 },
    {96,  64 },
    {128, 64 },
    {160, 64 },
    {192, 64 },
    {224, 64 },
    {0,   96 },
    {32,  96 },
    {64,  96 },
    {96,  96 },
    {128, 96 },
    {160, 96 },
    {192, 96 },
    {224, 96 },
    {0,   128},
    {32,  128},
    {64,  128},
    {96,  128},
};

static const uint8 effect_projectile_contact[8] = {
    1,
    1,
    1,
    1,
    0,
    0,
    0,
    0,
};

static const uint8 effect_bound_contact[9] = {
    1,
    1,
    1,
    0,
    0,
    0,
    0,
    0,
    0,
};

static const uint8 effect_flame_contact[21] = {
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
};

static const uint8 effect_child_contact[27] = {
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0,
};

static const sint16 effect_emission_ticks[10] = {
    4,
    6,
    8,
    10,
    10,
    10,
    10,
    10,
    300,
    -1,
};

static const uint16 effect_emission_magnitudes[9] = {
    0,
    200,
    300,
    350,
    500,
    500,
    650,
    600,
    0,
};

static const sint16 effect_emission_heights[9] = {
    600,
    500,
    700,
    350,
    800,
    400,
    750,
    600,
    600,
};

static const uint32 effect_tracked_bones[10] = {
    0x00000001,
    0x00000002,
    0x00000004,
    0x00000008,
    0x00000005,
    0x00000009,
    0x0000000C,
    0x0000000D,
    0x0000000F,
    0x00000010,
};

static const uint32 effect_animation_code_bits[256] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000006, 0x00000006, 0x00000006, 0x00000000, 0x0000000A, 0x0000000A, 0x0000000A, 0x00000000, 0x0000000E, 0x0000000E, 0x0000000E, 0x00000011, 0x00000011, 0x00000011, 0x0000000A, 0x0000000A, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x8006F998, 0x8006F9B8, 0x8006F9D8, 0x8006F9F8, 0x8006FA18, 0x8006FA38, 0x8006FA58, 0x8006FAD0, 0x8006FA88, 0x8006FAA8, 0x8006FAC8, 0x00009080, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000050, 0x00000050, 0x00000064, 0x00000064, 0x0000003C, 0x0000003C, 0x0000005A, 0x0000005A, 0x0000005A, 0x0000005A, 0x0000005A, 0x0000005A, 0x00000050, 0x00000050, 0x0000005A, 0x0000005A, 0x0000005A, 0x0000005A,
    0x00000050, 0x00000050, 0x00000050, 0x00000050, 0x00000118, 0x00000118, 0x00000050, 0x00000050, 0x00000050, 0x00000050, 0x00000046, 0x00000046, 0x0000005A, 0x0000005A, 0x00000050, 0x00000050, 0x0000003A, 0x0000003A, 0x0000005A, 0x0000005A, 0x00000050, 0x00000050, 0x0000012C, 0x000000B4, 0xFFB0FFB0, 0xFFB00050, 0x0050FFB0, 0x00500050, 0xFFE2FFE2, 0xFFE2001E, 0x001EFFE2, 0x001E001E, 0xFE50FEA7, 0xFE500159, 0x01B0FEA7, 0x01B00159, 0xFE500159, 0xFE50FEA7, 0x01B00159, 0x01B0FEA7, 0xA000A000, 0xA040A040, 0xA080A080, 0xA0C0A0C0, 0xC000C000, 0xC040C040, 0x01010101, 0x80A08090, 0x80E080D0, 0x90A090A0, 0x90C090C0, 0x90E090E0, 0xFFD0FFD0, 0xFFD00030, 0x0030FFD0, 0x00300030, 0xFE50FE50, 0xFE5001B0, 0x01B0FE50, 0x01B001B0, 0xFE5001B0, 0xFE50FE50, 0x01B001B0, 0x01B0FE50,
    0xA020A000, 0xA0A0A080, 0xC000A0E0, 0x0000C060, 0x00000000, 0x80072008, 0x80072028, 0x80E080D0, 0x90A090A0, 0x90C090C0, 0x90E090E0, 0xFF00FF00, 0xFF000100, 0x0100FF00, 0x01000100, 0xFEECFF40, 0xFEEC00C0, 0x006CFF40, 0x006C00C0, 0x20602020, 0x40404020, 0x40E040A0, 0x60806060, 0x800060E0, 0x00008060, 0x01010101, 0x01010101, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x40002008, 0x80006008, 0xC000A008, 0x00060258, 0x012C0008, 0x015E015E, 0x000A0320, 0x028A000A, 0x02580258, 0xFFFF0258, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x20802060, 0x400020E0,
    0x40804060, 0x600040E0, 0x60806060, 0x800060E0, 0x00008060, 0x01010101, 0x01010101, 0x00010101, 0x00010000, 0x00050004, 0x00090008, 0x000D000C, 0x00110010, 0x00150014, 0x00190018, 0x001D001C, 0x00210020, 0x00000024, 0x00000007, 0x0003DBD0, 0x002E0032, 0xFFFFFFFF, 0x0000FF40, 0xFFFFFFFF, 0x0000FF40, 0xFFFFFFFF, 0x0000FF40, 0xFFFFFFFF, 0x0000FF40, 0xFFFFFFFF, 0x0000FF00, 0xFFFFFFFF, 0x0000FF00, 0xFFFFFFFF, 0x0000FF00, 0xFFFFFFFF, 0x0000FF00, 0xFFFFFFFF, 0x0000FF00, 0xFFFFFFFF, 0x0000FF00, 0xFFFFFFFF, 0x0000FF00, 0xFFFFFFFF, 0x0000FF00, 0xFFFFFFFF, 0x0000FF00, 0xFFFFFFFF, 0x0000FF00, 0xFFFFFFFF, 0x0000FF00, 0xFFFFFFFF, 0x0000FF00, 0xFFFFFFFF, 0x0000FF00, 0xFFFFFFFF, 0x0000FF00, 0xFFFFFFFF, 0x0000FF00, 0xFFFFFFFF, 0x0000FF00, 0xFFFFFFFF, 0x0000FF00, 0xFFFFFFFF,
};

typedef char EFFECT_QUAD_VERTEX_LAYOUT[(sizeof(SVECTOR) == 8 && offsetof(SVECTOR, vx) == 0 && offsetof(SVECTOR, vy) == 2 && offsetof(SVECTOR, vz) == 4 && offsetof(SVECTOR, pad) == 6) ? 1 : -1];

typedef char EFFECT_FT4_LAYOUT[(sizeof(POLY_FT4) == 40 && sizeof(POINT_T) == 8 && offsetof(POLY_FT4, rgbc) == 4 && offsetof(POLY_FT4, p) == 8 && offsetof(RGBC, r) == 0 && offsetof(RGBC, g) == 1 && offsetof(RGBC, b) == 2 && offsetof(POINT_T, uv) == 4 && offsetof(POINT_T, attr) == 6 && offsetof(UV, u) == 0 && offsetof(UV, v) == 1 && sizeof(((RGBC *)0)->r) == 1 && sizeof(((UV *)0)->u) == 1 && sizeof(((POINT_T *)0)->attr) == 2) ? 1 : -1];

static const SVECTOR effect_bone_emission_offsets[64][2] = {
    {{80, 0, 0, 0},                    {80, 0, 0, 0}                   },
    {{100, 0, 0, 0},                   {100, 0, 0, 0}                  },
    {{60, 0, 0, 0},                    {60, 0, 0, 0}                   },
    {{90, 0, 0, 0},                    {90, 0, 0, 0}                   },
    {{90, 0, 0, 0},                    {90, 0, 0, 0}                   },
    {{90, 0, 0, 0},                    {90, 0, 0, 0}                   },
    {{80, 0, 0, 0},                    {80, 0, 0, 0}                   },
    {{90, 0, 0, 0},                    {90, 0, 0, 0}                   },
    {{90, 0, 0, 0},                    {90, 0, 0, 0}                   },
    {{80, 0, 0, 0},                    {80, 0, 0, 0}                   },
    {{80, 0, 0, 0},                    {80, 0, 0, 0}                   },
    {{280, 0, 0, 0},                   {280, 0, 0, 0}                  },
    {{80, 0, 0, 0},                    {80, 0, 0, 0}                   },
    {{80, 0, 0, 0},                    {80, 0, 0, 0}                   },
    {{70, 0, 0, 0},                    {70, 0, 0, 0}                   },
    {{90, 0, 0, 0},                    {90, 0, 0, 0}                   },
    {{80, 0, 0, 0},                    {80, 0, 0, 0}                   },
    {{58, 0, 0, 0},                    {58, 0, 0, 0}                   },
    {{90, 0, 0, 0},                    {90, 0, 0, 0}                   },
    {{80, 0, 0, 0},                    {80, 0, 0, 0}                   },
    {{300, 0, -300, 0},                {180, 0, 300, 0}                },
    {{-80, -80, 0, 0},                 {80, -80, 0, 0}                 },
    {{-80, 80, 0, 0},                  {80, 80, 0, 0}                  },
    {{-30, -30, 0, 0},                 {30, -30, 0, 0}                 },
    {{-30, 30, 0, 0},                  {30, 30, 0, 0}                  },
    {{-345, -432, 0, 0},               {345, -432, 0, 0}               },
    {{-345, 432, 0, 0},                {345, 432, 0, 0}                },
    {{345, -432, 0, 0},                {-345, -432, 0, 0}              },
    {{345, 432, 0, 0},                 {-345, 432, 0, 0}               },
    {{-24576, -24576, -24544, -24544}, {-24512, -24512, -24480, -24480}},
    {{-24448, -24448, -24416, -24416}, {-24384, -24384, -24352, -24352}},
    {{-16384, -16384, -16352, -16352}, {-16320, -16320, -16288, -16288}},
    {{257, 257, 0, 0},                 {-32624, -32608, -32592, -32576}},
    {{-32560, -32544, -32528, -28528}, {-28512, -28512, -28496, -28496}},
    {{-28480, -28480, -28464, -28464}, {-28448, -28448, -28432, -28432}},
    {{-48, -48, 0, 0},                 {48, -48, 0, 0}                 },
    {{-48, 48, 0, 0},                  {48, 48, 0, 0}                  },
    {{-432, -432, 0, 0},               {432, -432, 0, 0}               },
    {{-432, 432, 0, 0},                {432, 432, 0, 0}                },
    {{432, -432, 0, 0},                {-432, -432, 0, 0}              },
    {{432, 432, 0, 0},                 {-432, 432, 0, 0}               },
    {{-24576, -24544, -24512, -24480}, {-24448, -24416, -24384, -24416}},
    {{-24352, -16384, -16352, -16320}, {-16288, 0, 257, 1}             },
    {{0, 0, 8192, -32761},             {8200, -32761, 8216, -32761}    },
    {{8232, -32761, 8240, -32761},     {-32560, -32544, -32528, -28528}},
    {{-28512, -28512, -28496, -28496}, {-28480, -28480, -28464, -28464}},
    {{-28448, -28448, -28432, -28432}, {-256, -256, 0, 0}              },
    {{256, -256, 0, 0},                {-256, 256, 0, 0}               },
    {{256, 256, 0, 0},                 {-192, -276, 0, 0}              },
    {{192, -276, 0, 0},                {-192, 108, 0, 0}               },
    {{192, 108, 0, 0},                 {8224, 8288, 8352, 8416}        },
    {{16416, 16448, 16480, 16512},     {16544, 16608, 24608, 24640}    },
    {{24672, 24704, 24736, 24768},     {24800, -32768, -32736, -32704} },
    {{-32672, 0, 257, 257},            {257, 257, 257, 257}            },
    {{257, 257, 0, 0},                 {0, 0, -345, -345}              },
    {{0, 0, 345, -345},                {0, 0, -345, 345}               },
    {{0, 0, 345, 345},                 {0, 0, -448, -448}              },
    {{0, 0, 448, -448},                {0, 0, -448, 448}               },
    {{0, 0, 448, 448},                 {0, 0, -35, -35}                },
    {{0, 0, 35, -35},                  {0, 0, -35, 35}                 },
    {{0, 0, 35, 35},                   {0, 0, -576, -576}              },
    {{0, 0, 576, -576},                {0, 0, -576, 576}               },
    {{0, 0, 576, 576},                 {0, 0, 8, 8192}                 },
    {{8200, 16384, 16392, 24576},      {24584, -32768, -32760, -24576} },
};

static const SVECTOR effect_type6_spawn_offsets[2][2] = {
    {{600, 0, 50, 0},  {800, 0, 50, 0} },
    {{600, 0, -50, 0}, {800, 0, -50, 0}},
};

static const SVECTOR effect_type8_spawn_offsets[2] = {
    {300, 0, 50, 0},
    {800, 0, 50, 0},
};

static const SVECTOR effect_type10_spawn_offsets[2] = {
    {100, 0, 70, 0},
    {400, 0, 70, 0},
};

static const SVECTOR effect_type19_spawn_offsets[2] = {
    {0, 200, 0, 0},
    {0, 600, 0, 0},
};

static const SVECTOR effect_quad_type1[4] = {
    {-55, -55, 0, 0},
    {55,  -55, 0, 0},
    {-55, 55,  0, 0},
    {55,  55,  0, 0},
};

static const SVECTOR effect_quad_type3[4] = {
    {-140, -140, 0, 0},
    {140,  -140, 0, 0},
    {-140, 140,  0, 0},
    {140,  140,  0, 0},
};

static const SVECTOR effect_quad_type4[4] = {
    {-80, -80, 0, 0},
    {80,  -80, 0, 0},
    {-80, 80,  0, 0},
    {80,  80,  0, 0},
};

static const SVECTOR effect_quad_type5[4] = {
    {-30, -30, 0, 0},
    {30,  -30, 0, 0},
    {-30, 30,  0, 0},
    {30,  30,  0, 0},
};

static const SVECTOR effect_quad_type6_a[4] = {
    {-345, -432, 0, 0},
    {345,  -432, 0, 0},
    {-345, 432,  0, 0},
    {345,  432,  0, 0},
};

static const SVECTOR effect_quad_type6_b[4] = {
    {345,  -432, 0, 0},
    {-345, -432, 0, 0},
    {345,  432,  0, 0},
    {-345, 432,  0, 0},
};

static const SVECTOR effect_quad_type7[4] = {
    {-48, -48, 0, 0},
    {48,  -48, 0, 0},
    {-48, 48,  0, 0},
    {48,  48,  0, 0},
};

static const SVECTOR effect_quad_type8_a[4] = {
    {-432, -432, 0, 0},
    {432,  -432, 0, 0},
    {-432, 432,  0, 0},
    {432,  432,  0, 0},
};

static const SVECTOR effect_quad_type8_b[4] = {
    {432,  -432, 0, 0},
    {-432, -432, 0, 0},
    {432,  432,  0, 0},
    {-432, 432,  0, 0},
};

static const SVECTOR effect_quad_type9[4] = {
    {-256, -256, 0, 0},
    {256,  -256, 0, 0},
    {-256, 256,  0, 0},
    {256,  256,  0, 0},
};

static const SVECTOR effect_quad_type10[4] = {
    {-192, -276, 0, 0},
    {192,  -276, 0, 0},
    {-192, 108,  0, 0},
    {192,  108,  0, 0},
};

static const SVECTOR effect_quad_type11_a[4] = {
    {-345, -345, 0, 0},
    {345,  -345, 0, 0},
    {-345, 345,  0, 0},
    {345,  345,  0, 0},
};

static const SVECTOR effect_quad_type11_b[4] = {
    {-448, -448, 0, 0},
    {448,  -448, 0, 0},
    {-448, 448,  0, 0},
    {448,  448,  0, 0},
};

static const SVECTOR effect_quad_type12[4] = {
    {-35, -35, 0, 0},
    {35,  -35, 0, 0},
    {-35, 35,  0, 0},
    {35,  35,  0, 0},
};

static const SVECTOR effect_quad_type15[4] = {
    {-576, -576, 0, 0},
    {576,  -576, 0, 0},
    {-576, 576,  0, 0},
    {576,  576,  0, 0},
};

static const SVECTOR effect_quad_type20_a[4] = {
    {-250, -250, 0, 0},
    {250,  -250, 0, 0},
    {-250, 250,  0, 0},
    {250,  250,  0, 0},
};

static const SVECTOR effect_quad_type20_b[4] = {
    {250,  -250, 0, 0},
    {-250, -250, 0, 0},
    {250,  250,  0, 0},
    {-250, 250,  0, 0},
};

enum
{
    EFFECT_BACK_COLOR_COUNT = 32
};

static const CVECTOR effect_back_colors[EFFECT_BACK_COLOR_COUNT] = {
    {184, 252, 240, 0},
    {176, 248, 224, 0},
    {168, 244, 208, 0},
    {160, 240, 192, 0},
    {152, 236, 176, 0},
    {144, 232, 160, 0},
    {136, 228, 144, 0},
    {128, 224, 128, 0},
    {120, 220, 112, 0},
    {112, 216, 96,  0},
    {104, 212, 80,  0},
    {96,  208, 64,  0},
    {88,  204, 48,  0},
    {80,  200, 32,  0},
    {72,  196, 16,  0},
    {64,  192, 0,   0},
    {64,  192, 0,   0},
    {72,  196, 16,  0},
    {80,  200, 32,  0},
    {88,  204, 48,  0},
    {96,  208, 64,  0},
    {104, 212, 80,  0},
    {112, 216, 96,  0},
    {120, 220, 112, 0},
    {128, 224, 128, 0},
    {136, 228, 144, 0},
    {144, 232, 160, 0},
    {152, 236, 176, 0},
    {160, 240, 192, 0},
    {168, 244, 208, 0},
    {176, 248, 224, 0},
    {184, 252, 240, 0},
};

enum
{
    EFFECT_FREE_LIST_HANDLE = 0x800A0980,
    EFFECT_ACTIVE_LIST_HANDLE = 0x800A0988
};

EFFECT_CONTROL_STATE effect_control;

typedef enum EFFECT_UV_ORIGIN
{
    EFFECT_UV_PRIMARY,
    EFFECT_UV_SECONDARY,
    EFFECT_UV_ORIGIN_COUNT
} EFFECT_UV_ORIGIN;

static const EFFECT_UV effect_uv_origins[EFFECT_UV_ORIGIN_COUNT] = {
    {0x80, 0x80},
    {0x80, 0x90},
};

EFFECT_SLOT *effect_allocate(uint8 kind)
{
    EFFECT_SLOT *object;
    EFFECT_SLOT *next;
    EFFECT_SLOT *prev;
    FUNCTION_MARKER(0x8006F4F4, "SLUS_004.02");
    object = effect_control.free_list.next;
    if (object == &effect_control.free_list)
        return NULL;
    next = object->next;
    effect_control.free_list.next = next;
    next->prev = &effect_control.free_list;
    object->next = &effect_control.active_list;
    prev = effect_control.active_list.prev;
    object->prev = prev;
    effect_control.active_list.prev = object;
    prev = object->prev;
    prev->next = object;
    object->flags = (uint8)128;
    object->phase = (uint8)0;
    object->kind = kind;
    hd_restart_effect((uint32)(object - effect_control.slots));
    return object;
}

static uint32 effect_reset_slot(EFFECT_SLOT *object)
{
    FUNCTION_MARKER(0x8006F5AC, "SLUS_004.02");
    object->kind = (uint8)0;
    object->phase = (uint8)0;
    object->flags = (uint8)128;
    return 128;
}

static void effect_project_vertices(const SVECTOR *vertices, uint32 *screens, uint16 *depths, uint16 *interpolation, uint16 *flags, uint32 count)
{
    uint32 packed[2];
    uint32 depth;
    uint32 factor;
    uint32 flag;

    do
    {
        memcpy(packed, vertices, sizeof(packed));
        xport_gte_write_data(0, packed[0]);
        xport_gte_write_data(1, packed[1]);
        xport_gte_execute(0x4A180001);
        ++vertices;
        if (count == 0x80000000)
        {
            xport_mips_overflow_exception(0x80082818);
            return;
        }
        --count;
        *screens = xport_gte_read_data(14);
        depth = xport_gte_read_data(19);
        factor = xport_gte_read_data(8);
        flag = xport_gte_read_flag();
        *depths++ = (uint16)depth;
        *interpolation++ = (uint16)factor;
        *flags++ = (uint16)(flag >> 12);
        ++screens;
    } while ((sint32)count > 0);
}

static void effect_draw_quad(const uint32 *scr_xy, const uint16 *depths, POLY_FT4 *poly, const WORK_ORDERING_TABLE *ordering, EFFECT_SLOT *event)
{
    uint32 screens[4], idx, depth, flags, tag;
    uint32 *ordering_entry;
    FUNCTION_MARKER(0x8006E44C, "SLUS_004.02");
    for (idx = 0; idx < 4; ++idx)
        screens[idx] = scr_xy[idx];
    if ((sint16)screens[0] > 368 || (sint16)screens[1] < 0 || ((sint32)screens[0] >> 16) > 468 || ((sint32)screens[2] >> 16) < 20)
        return;
    depth = depths[0] | ((uint32)depths[1] << 16);
    flags = (uint32)event->flags << 8;
    depth = (depth >> 21) & 0x3FF;
    if (flags & 0x2000)
    {
        depth -= 5;
        if ((sint32)depth < 0)
            return;
    }
    ordering_entry = graphics_game_ordering_entry(ordering, depth);
    tag = (*ordering_entry & 0xFFFFFF) | 0x09000000;
    poly->p[0].xy.xy = screens[0];
    poly->p[1].xy.xy = screens[1];
    poly->p[2].xy.xy = screens[2];
    poly->p[3].xy.xy = screens[3];
    poly->tag = tag;
    *ordering_entry = gpu_packet_link((uintptr_t)poly);
}

uint32 effects_update_and_draw(uint32 update)
{
    WORK_ORDERING_TABLE *owner_header;
    static const uint32 initial_bones[8] = {6, 10, 14, 17, 0x8006, 0x800A, 0x800E, 0x8011};
    MATRIX camera, proj;
    const POLY_FT4 *src_poly;
    POLY_FT4 *dst_poly;
    SVECTOR angles, relative;
    VECTOR translation;
    uint16 depths[4], interpolation[4], proj_flags[4];
    uint32 *scr_xy;
    uint32 prev_bank, count = 0, val, second;
    const WORK_ORDERING_TABLE *ordering;
    uint32 idx, kind, flags, slot, bank;
    EFFECT_SLOT *event, *next;
    FUNCTION_MARKER(0x8006F5C0, "SLUS_004.02");
    effect_control.seg_count[EFFECT_SIDE_SECONDARY] = 0;
    effect_control.seg_count[EFFECT_SIDE_PRIMARY] = 0;
    prev_bank = frame_clock.draw_bank;
    owner_header = work_memory.ordering_table;
    prev_bank = (prev_bank + 1) & 1;
    ordering = owner_header;
    if (update)
    {
        val = effect_control.update_counter;
        actor_routing[2].back_color_override = (uint8)0;
        actor_routing[1].back_color_override = (uint8)0;
        actor_routing[0].back_color_override = (uint8)0;
        effect_control.update_counter = val + 1;
        effects_update_actor_masks();
    }
    if (!effect_control.replay_reset_done && round_state.replay_state)
    {
        effects_reset_pool();
        for (idx = 0; idx < 8; ++idx)
        {
            event = effect_allocate(3);
            if (event)
            {
                event->parameters.attached.bone = (initial_bones[idx]);
            }
        }
        val = effect_control.replay_reset_done;
        effect_control.replay_side_mask = 0;
        effect_control.replay_reset_done = (uint8)(val + 1);
    }
    if (!effect_control.finish_reset_done && round_state.presentation_phase - 3 < 5)
    {
        effects_reset_pool();
        val = effect_control.finish_reset_done;
        effect_control.finish_reset_done = (uint8)(val + 1);
    }
    angles.vx = (sint16)((uint16)camera_state.transform.data.pitch & 0xFFF);
    val = (uint16)camera_state.transform.data.yaw;
    second = (uint16)camera_state.transform.data.roll;
    angles.vy = (sint16)(val & 0xFFF);
    angles.vz = (sint16)((0 - second) & 0xFFF);
    actor_pose_build_scene_rotation(&angles, &camera);
    relative.vx = 0;
    relative.vy = 0;
    relative.vz = 0;
    actor_pose_build_scene_rotation(&relative, &proj);
    /* GTE ignores the high half of rotation control word four */
    ((uint8 *)&camera)[18] = 0;
    ((uint8 *)&camera)[19] = 0;
    ((uint8 *)&proj)[18] = 0;
    ((uint8 *)&proj)[19] = 0;
    next = effect_control.active_list.next;
    for (idx = 0; idx < 3; ++idx)
        camera.m[1][idx] = (sint16)((sint32)camera.m[1][idx] * 20 / 12);
    for (idx = 0; idx < 3; ++idx)
        proj.m[1][idx] = (sint16)((sint32)proj.m[1][idx] * 20 / 12);
    while (next != &effect_control.active_list)
    {
        event = next;
        next = event->next;
        if (update)
        {
            kind = event->kind;
            switch (kind)
            {
                case 0:
                    effect_update_type0(event);
                    break;
                case 1:
                    effect_update_type1(event);
                    break;
                case 2:
                    effect_update_type2(event);
                    break;
                case 3:
                    effect_update_type3(event);
                    break;
                case 4:
                    effect_update_type4(event);
                    break;
                case 5:
                    effect_update_type5(event);
                    break;
                case 6:
                    effect_update_type6(event);
                    break;
                case 7:
                    effect_update_type7(event);
                    break;
                case 8:
                    effect_update_type8(event);
                    break;
                case 9:
                    effect_update_type9(event);
                    break;
                case 10:
                    effect_update_type10(event);
                    break;
                case 11:
                    effect_update_type11(event, effect_control.light_pulse_phase);
                    break;
                case 12:
                    effect_update_type12(event);
                    break;
                case 13:
                    effect_update_type13(event);
                    break;
                case 15:
                    effect_update_type15(event);
                    break;
                case 16:
                    effect_update_type16(event);
                    break;
                case 17:
                    effect_update_type17(event);
                    break;
                case 18:
                    effect_update_type18(event);
                    break;
                case 19:
                    effect_update_type19(event);
                    break;
                case 20:
                    effect_update_type20(event);
                    break;
            }
            flags = event->flags;
            ++count;
            if (flags & 2)
            {
                ACTOR_CONTACT_SEGMENT *seg;
                if (flags & 16)
                {
                    slot = effect_control.seg_count[EFFECT_SIDE_PRIMARY];
                    seg = &effect_control.seg[EFFECT_SIDE_PRIMARY][slot];
                    val = effect_control.seg_count[EFFECT_SIDE_PRIMARY];
                    effect_control.seg_count[EFFECT_SIDE_PRIMARY] = val + 1;
                }
                else
                {
                    slot = effect_control.seg_count[EFFECT_SIDE_SECONDARY];
                    seg = &effect_control.seg[EFFECT_SIDE_SECONDARY][slot];
                    val = effect_control.seg_count[EFFECT_SIDE_SECONDARY];
                    effect_control.seg_count[EFFECT_SIDE_SECONDARY] = val + 1;
                }
                for (idx = 0; idx < 3; ++idx)
                {
                    val = event->prev_pos[idx];
                    seg->p[0].v[idx] = val;
                }
                for (idx = 0; idx < 3; ++idx)
                {
                    val = event->pos[idx];
                    seg->p[1].v[idx] = val;
                }
            }
        }
        if (!(event->flags & 0x40) || frame_clock.catch_up_frame)
            continue;
        if (!update)
        {
            src_poly = &event->packets[prev_bank];
            bank = frame_clock.draw_bank;
            dst_poly = &event->packets[bank];
            val = src_poly->p[1].attr;
            dst_poly->p[1].attr = (uint16)val;
            val = src_poly->p[0].attr;
            dst_poly->p[0].attr = (uint16)val;
            for (idx = 0; idx < 4; ++idx)
            {
                val = src_poly->p[idx].uv.u;
                dst_poly->p[idx].uv.u = (uint8)val;
                val = src_poly->p[idx].uv.v;
                dst_poly->p[idx].uv.v = (uint8)val;
            }
        }
        val = ((uint16)event->pos[0]);
        second = (uint16)camera_state.transform.data.pos.x;
        relative.vx = (sint16)(val - second);
        val = ((uint16)event->pos[1]);
        second = (uint16)camera_state.transform.data.pos.y;
        relative.vy = (sint16)(val - second);
        val = ((uint16)event->pos[2]);
        second = (uint16)camera_state.transform.data.pos.z;
        relative.vz = (sint16)(val - second);
        bank = frame_clock.draw_bank;
        MATRIXF native_camera, native_projection;
        VECTORF native_relative = {(float)(sint32)event->pos[0] - (float)camera_state.transform.data.pos.x, (float)(sint32)event->pos[1] - (float)camera_state.transform.data.pos.y, (float)(sint32)event->pos[2] - (float)camera_state.transform.data.pos.z};

        hd_camera_transform(&native_camera, 2);
        IdentityMatrixf(&native_projection);
        native_projection.m[1][1] = 20.0f / 12.0f;
        hd_capture_effect((uint32)(event - effect_control.slots), event->geometry, &native_camera, &native_projection, &native_relative, &event->packets[bank], bank, event->flags);
        ApplyMatrix(&camera, &relative, &translation);
        camera.t[0] = translation.vx;
        camera.t[1] = translation.vy;
        camera.t[2] = translation.vz;
        SetRotMatrix(&proj);
        SetTransMatrix(&camera);
        scr_xy = render_workspace.words;
        effect_project_vertices(event->geometry, scr_xy, depths, interpolation, proj_flags, 4);
        bank = frame_clock.draw_bank;
        effect_draw_quad(scr_xy, depths, &event->packets[bank], ordering, event);
    }
    effect_control.updated_count = (uint16)count;
    return 0x800B0000;
}

static uint32 effect_init_type6(EFFECT_SLOT *object)
{
    uint32 state, flags, idx, val, x, y, z, random, angle_x, angle_y;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x80071540, "SLUS_004.02");
    state = object->phase;
    flags = object->flags;
    object->phase = (uint8)(state + 1);
    object->flags = (uint8)(flags | 0x40);
    for (idx = 0; idx < 2; ++idx)
    {
        poly = &object->packets[idx];
        SetPolyFT4(poly);
        setRGB0(poly, 128, 128, 128);
        val = (uint16)effect_control.texs.tex_page[0];
        poly->p[1].attr = val;
        val = (uint16)effect_control.texs.pal[2];
        poly->p[0].attr = val;
        SetSemiTrans(poly, 1);
    }
    x = object->pos[0];
    y = object->pos[1];
    z = object->pos[2];
    object->prev_pos[0] = (x);
    object->prev_pos[1] = (y);
    object->prev_pos[2] = (z);
    random = randPSX();
    object->geometry = random & 1 ? effect_quad_type6_a : effect_quad_type6_b;
    object->parameters.projectile.duration = ((((sint32)random >> 2) & 3) + 5);
    object->parameters.projectile.frame = (0xFFFFFFFF);
    object->parameters.projectile.attached = (1);
    object->mag = (uint16)2560;
    angle_x = object->angles[0];
    angle_y = object->angles[1];
    object->parameters.projectile.age = (0);
    angle_x = angle_x - 63 + (((sint32)random >> 4) & 0x7F);
    angle_y = angle_y - 31 + (((sint32)random >> 6) & 0x3F);
    object->angles[0] = (uint16)angle_x;
    object->angles[1] = (uint16)angle_y;
    return effect_compute_velocity(object);
}

static uint32 effect_step_type6_phase1(EFFECT_SLOT *object)
{
    uint32 buffer, age, val;
    const EFFECT_UV *table;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x800716C0, "SLUS_004.02");
    buffer = frame_clock.draw_bank;
    age = object->parameters.projectile.frame + 1;
    poly = &object->packets[buffer];
    object->parameters.projectile.frame = (age);
    table = &effect_uv_open[age];
    poly->p[0].uv.u = table->u;
    poly->p[0].uv.v = table->v;
    poly->p[1].uv.u = table->u + 31;
    poly->p[1].uv.v = table->v;
    poly->p[2].uv.u = table->u;
    poly->p[2].uv.v = table->v + 31;
    poly->p[3].uv.u = table->u + 31;
    poly->p[3].uv.v = table->v + 31;
    if (((sint32)object->parameters.projectile.frame) < 7)
        return 1;
    val = object->phase;
    object->phase = (uint8)(val + 1);
    val = randPSX();
    object->parameters.projectile.frame = (val);
    object->mag = (uint16)4096;
    return effect_compute_velocity(object);
}

static uint32 effect_step_type6_phase2(EFFECT_SLOT *object)
{
    uint32 buffer, age, elapsed, duration, val, variant;
    const EFFECT_UV *table;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x800717C4, "SLUS_004.02");
    buffer = frame_clock.draw_bank;
    age = object->parameters.projectile.frame + 1;
    poly = &object->packets[buffer];
    object->parameters.projectile.frame = (age);
    table = &effect_uv_spin[age & 7];
    poly->p[0].uv.u = table->u;
    poly->p[0].uv.v = table->v;
    poly->p[1].uv.u = table->u + 31;
    poly->p[1].uv.v = table->v;
    poly->p[2].uv.u = table->u;
    poly->p[2].uv.v = table->v + 31;
    poly->p[3].uv.u = table->u + 31;
    poly->p[3].uv.v = table->v + 31;
    elapsed = object->parameters.projectile.age;
    duration = object->parameters.projectile.duration;
    ++elapsed;
    object->parameters.projectile.age = (elapsed);
    if ((sint32)elapsed < (sint32)duration)
        return 1;
    val = object->phase;
    object->parameters.projectile.frame = (0xFFFFFFFF);
    object->phase = (uint8)(val + 1);
    variant = (uint32)randPSX() & 1;
    val = variant ? 0x800254C4 : 0x800254E4;
    object->geometry = variant ? effect_quad_type6_a : effect_quad_type6_b;
    return val;
}

static uint32 effect_step_type6_phase3(EFFECT_SLOT *object)
{
    uint32 buffer, age, result;
    const EFFECT_UV *table;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x800718E0, "SLUS_004.02");
    buffer = frame_clock.draw_bank;
    poly = &object->packets[buffer];
    poly->p[0].attr = (uint16)effect_control.texs.pal[3];
    age = object->parameters.projectile.frame + 1;
    object->parameters.projectile.frame = (age);
    if ((sint32)age >= 8)
        return effect_reset_slot(object);
    table = &effect_uv_projectile_fade[age];
    poly->p[0].uv.u = table->u;
    poly->p[0].uv.v = table->v;
    poly->p[1].uv.u = table->u + 31;
    poly->p[1].uv.v = table->v;
    poly->p[2].uv.u = table->u;
    poly->p[2].uv.v = table->v + 31;
    poly->p[3].uv.u = table->u + 31;
    poly->p[3].uv.v = table->v + 31;
    age = object->parameters.projectile.frame;
    object->geometry = age & 1 ? effect_quad_type6_a : effect_quad_type6_b;
    result = object->parameters.projectile.attached;
    if (result)
    {
        age = object->parameters.projectile.frame;
        result = effect_projectile_contact[age];
        if (!result)
            object->parameters.projectile.attached = (0);
    }
    return result;
}

static uint32 effect_init_type7(EFFECT_SLOT *object)
{
    uint32 state, flags, idx, val, first, second, random, x, y, z, angle_x, angle_y, size;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x80071AFC, "SLUS_004.02");
    state = object->phase;
    flags = object->flags;
    object->phase = (uint8)(state + 1);
    object->flags = (uint8)(flags | 0x40);
    for (idx = 0; idx < 2; ++idx)
    {
        poly = &object->packets[idx];
        SetPolyFT4(poly);
        setRGB0(poly, 128, 128, 128);
        val = (uint16)effect_control.texs.tex_page[0];
        poly->p[1].attr = val;
        val = (uint16)effect_control.texs.pal[1];
        poly->p[0].attr = val;
        SetSemiTrans(poly, 1);
    }
    object->geometry = effect_quad_type7;
    first = randPSX();
    second = randPSX();
    random = first | (second << 16);
    size = (((sint32)random >> 12) & 0x3FF) * 5;
    x = object->pos[0];
    y = object->pos[1];
    object->parameters.delayed.duration = (((sint32)random >> 10) & 31);
    object->parameters.delayed.age = (0);
    object->pos[0] = (x - 127 + (random & 0xFF));
    z = object->pos[2];
    object->pos[1] = (y - 127 + (((sint32)random >> 2) & 0xFF));
    angle_x = object->angles[0];
    object->pos[2] = (z - 127 + (((sint32)random >> 4) & 0xFF));
    angle_y = object->angles[1];
    object->angles[0] = (uint16)(angle_x - 63 + (((sint32)random >> 6) & 0x7F));
    object->angles[1] = (uint16)(angle_y - 63 + (((sint32)random >> 8) & 0x7F));
    object->mag = (uint16)(size / 4 + 512);
    return effect_compute_velocity(object);
}

static uint32 effect_step_type7_phase1(EFFECT_SLOT *object)
{
    uint32 buffer, age, duration, val;
    const EFFECT_UV *table;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x80071CA8, "SLUS_004.02");
    buffer = frame_clock.draw_bank;
    age = object->parameters.delayed.age + 1;
    poly = &object->packets[buffer];
    object->parameters.delayed.age = (age);
    table = &effect_uv_spark_cycle[(age & 14) >> 1];
    poly->p[0].uv.u = table->u;
    poly->p[0].uv.v = table->v;
    poly->p[1].uv.u = table->u + 15;
    poly->p[1].uv.v = table->v;
    poly->p[2].uv.u = table->u;
    poly->p[2].uv.v = table->v + 15;
    poly->p[3].uv.u = table->u + 15;
    poly->p[3].uv.v = table->v + 15;
    age = object->parameters.delayed.age;
    duration = object->parameters.delayed.duration;
    if ((sint32)age < (sint32)duration)
        return 1;
    val = object->phase;
    object->parameters.delayed.age = (0xFFFFFFFF);
    ++val;
    object->phase = (uint8)val;
    return val;
}

static uint32 effect_step_type7_phase2(EFFECT_SLOT *object)
{
    uint32 age, val;
    const EFFECT_UV *table;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x80071D80, "SLUS_004.02");
    age = object->parameters.delayed.age + 1;
    object->parameters.delayed.age = (age);
    if ((sint32)age >= 12)
        return effect_reset_slot(object);
    poly = &object->packets[frame_clock.draw_bank];
    table = &effect_uv_spark_fade[age];
    poly->p[0].uv.u = table->u;
    poly->p[0].uv.v = table->v;
    poly->p[1].uv.u = table->u + 15;
    poly->p[1].uv.v = table->v;
    poly->p[2].uv.u = table->u;
    poly->p[2].uv.v = table->v + 15;
    poly->p[3].uv.u = table->u + 15;
    val = table->v + 15;
    poly->p[3].uv.v = val;
    return val;
}

static uint32 effect_init_type8(EFFECT_SLOT *object)
{
    uint32 state, flags, idx, val, random;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x80072194, "SLUS_004.02");
    state = object->phase;
    flags = object->flags;
    object->phase = (uint8)(state + 1);
    object->flags = (uint8)(flags | 0x40);
    for (idx = 0; idx != 2; ++idx)
    {
        poly = &object->packets[idx];
        SetPolyFT4(poly);
        setRGB0(poly, 128, 128, 128);
        val = (uint16)effect_control.texs.tex_page[0];
        poly->p[1].attr = val;
        val = (uint16)effect_control.texs.pal[2];
        poly->p[0].attr = val;
        SetSemiTrans(poly, 1);
    }
    flags = object->flags;
    object->flags = (uint8)(flags | 2);
    random = randPSX();
    object->geometry = random & 1 ? effect_quad_type8_a : effect_quad_type8_b;
    object->parameters.delayed.duration = ((((sint32)random >> 2) & 3) + 5);
    object->parameters.delayed.frame = (0xFFFFFFFF);
    object->parameters.delayed.age = (0);
    object->mag = (uint16)2048;
    return effect_compute_velocity(object);
}

static uint32 effect_step_type8_phase1(EFFECT_SLOT *object)
{
    uint32 buffer, age, val;
    const EFFECT_UV *table;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x800722D4, "SLUS_004.02");
    buffer = frame_clock.draw_bank;
    age = object->parameters.delayed.frame + 1;
    poly = &object->packets[buffer];
    object->parameters.delayed.frame = (age);
    table = &effect_uv_bound_open[(age & 0xFFFFFFFE) >> 1];
    poly->p[0].uv.u = table->u;
    poly->p[0].uv.v = table->v;
    poly->p[1].uv.u = table->u + 31;
    poly->p[1].uv.v = table->v;
    poly->p[2].uv.u = table->u;
    poly->p[2].uv.v = table->v + 31;
    poly->p[3].uv.u = table->u + 31;
    poly->p[3].uv.v = table->v + 31;
    if (((sint32)object->parameters.delayed.frame) < 7)
        return 1;
    val = object->phase;
    object->phase = (uint8)(val + 1);
    val = randPSX();
    object->parameters.delayed.frame = (val);
    return val;
}

static uint32 effect_step_type8_phase2(EFFECT_SLOT *object)
{
    uint32 buffer, age, elapsed, duration;
    const EFFECT_UV *table;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x800723CC, "SLUS_004.02");
    buffer = frame_clock.draw_bank;
    age = object->parameters.delayed.frame + 1;
    poly = &object->packets[buffer];
    object->parameters.delayed.frame = (age);
    table = &effect_uv_bound_cycle[(age & 6) >> 1];
    poly->p[0].uv.u = table->u;
    poly->p[0].uv.v = table->v;
    poly->p[1].uv.u = table->u + 31;
    poly->p[1].uv.v = table->v;
    poly->p[2].uv.u = table->u;
    poly->p[2].uv.v = table->v + 31;
    poly->p[3].uv.u = table->u + 31;
    poly->p[3].uv.v = table->v + 31;
    elapsed = object->parameters.delayed.age;
    duration = object->parameters.delayed.duration;
    ++elapsed;
    object->parameters.delayed.age = (elapsed);
    if ((sint32)elapsed < (sint32)duration)
        return 4;
    object->phase = (uint8)4;
    object->parameters.delayed.frame = (0xFFFFFFFF);
    return 0xFFFFFFFF;
}

static uint32 effect_advance_type8_phase(EFFECT_SLOT *object)
{
    FUNCTION_MARKER(0x800724A4, "SLUS_004.02");
    object->phase = (uint8)4;
    object->velocity[2] = (0);
    object->velocity[1] = (0);
    object->velocity[0] = (0);
    object->parameters.delayed.frame = (0xFFFFFFFF);
    return 0xFFFFFFFF;
}

static uint32 effect_step_type8_phase4(EFFECT_SLOT *object)
{
    uint32 buffer, age, flags, result;
    const EFFECT_UV *table;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x800724C4, "SLUS_004.02");
    buffer = frame_clock.draw_bank;
    poly = &object->packets[buffer];
    poly->p[0].attr = (uint16)effect_control.texs.pal[3];
    age = object->parameters.delayed.frame + 1;
    object->parameters.delayed.frame = (age);
    if ((sint32)age >= 9)
        return effect_reset_slot(object);
    table = &effect_uv_bound_fade[(age & 0xFFFFFFFE) >> 1];
    poly->p[0].uv.u = table->u;
    poly->p[0].uv.v = table->v;
    poly->p[1].uv.u = table->u + 31;
    poly->p[1].uv.v = table->v;
    poly->p[2].uv.u = table->u;
    poly->p[2].uv.v = table->v + 31;
    poly->p[3].uv.u = table->u + 31;
    poly->p[3].uv.v = table->v + 31;
    flags = object->flags;
    result = flags & 2;
    if (result)
    {
        age = object->parameters.delayed.frame;
        result = effect_bound_contact[age];
        if (!result)
        {
            result = flags & 0xFD;
            object->flags = (uint8)result;
        }
    }
    return result;
}

static uint32 effect_init_type9(EFFECT_SLOT *object)
{
    uint32 state, flags, idx, val, random, combined, result;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x8007270C, "SLUS_004.02");
    state = object->phase;
    flags = object->flags;
    object->phase = (uint8)(state + 1);
    object->flags = (uint8)(flags | 0x40);
    for (idx = 0; idx != 2; ++idx)
    {
        poly = &object->packets[idx];
        SetPolyFT4(poly);
        setRGB0(poly, 128, 128, 128);
        val = (uint16)effect_control.texs.tex_page[0];
        poly->p[1].attr = val;
        val = (uint16)effect_control.texs.pal[1];
        poly->p[0].attr = val;
        SetSemiTrans(poly, 1);
    }
    object->geometry = effect_quad_type9;
    random = randPSX();
    combined = random | ((uint32)randPSX() << 16);
    result = (sint32)combined >> 2;
    object->pos[1] = (0xFFFFFF00);
    object->velocity[1] = (0);
    object->parameters.delayed.age = (result);
    object->parameters.delayed.duration = ((combined & 31) + 60);
    return result;
}

static uint32 effect_step_type9_phase1(EFFECT_SLOT *object)
{
    uint32 buffer, age, result;
    const EFFECT_UV *table;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x80072828, "SLUS_004.02");
    buffer = frame_clock.draw_bank;
    age = object->parameters.delayed.age + 1;
    poly = &object->packets[buffer];
    object->parameters.delayed.age = (age);
    table = &effect_uv_spark_cycle[(age & 14) >> 1];
    poly->p[0].uv.u = table->u;
    poly->p[0].uv.v = table->v;
    poly->p[1].uv.u = table->u + 15;
    poly->p[1].uv.v = table->v;
    poly->p[2].uv.u = table->u;
    poly->p[2].uv.v = table->v + 15;
    poly->p[3].uv.u = table->u + 15;
    poly->p[3].uv.v = table->v + 15;
    result = object->parameters.delayed.duration - 1;
    object->parameters.delayed.duration = (result);
    if ((sint32)result < 0)
    {
        result = object->phase;
        object->parameters.delayed.age = (0xFFFFFFFF);
        ++result;
        object->phase = (uint8)result;
    }
    return result;
}

static uint32 effect_step_type9_phase2(EFFECT_SLOT *object)
{
    uint32 age, velocity, height;
    const EFFECT_UV *table;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x80072900, "SLUS_004.02");
    age = object->parameters.delayed.age + 1;
    object->parameters.delayed.age = (age);
    if ((sint32)age >= 16)
        return effect_reset_slot(object);
    poly = &object->packets[frame_clock.draw_bank];
    table = &effect_uv_ground_fade[age];
    poly->p[0].uv.u = table->u;
    poly->p[0].uv.v = table->v;
    poly->p[1].uv.u = table->u + 15;
    poly->p[1].uv.v = table->v;
    poly->p[2].uv.u = table->u;
    poly->p[2].uv.v = table->v + 15;
    poly->p[3].uv.u = table->u + 15;
    poly->p[3].uv.v = table->v + 15;
    velocity = object->velocity[1];
    height = object->pos[1];
    velocity -= 147456;
    object->velocity[1] = (velocity);
    height += (uint32)((sint32)velocity >> 16);
    object->pos[1] = (height);
    return height;
}

static uint32 effect_init_type10(EFFECT_SLOT *object)
{
    uint32 state, alternate, flags, idx, val, first, second, random, x, y;
    POLY_FT4 *poly;
    const uint32 *pal;
    FUNCTION_MARKER(0x80072B88, "SLUS_004.02");
    state = object->phase;
    alternate = object->parameters.spr.alternate;
    object->phase = (uint8)(state + 1);
    pal = alternate ? &effect_control.texs.pal[0] : &effect_control.texs.pal[4];
    object->flags = (uint8)(object->flags | 0x40);
    for (idx = 0; idx < 2; ++idx)
    {
        poly = &object->packets[idx];
        SetPolyFT4(poly);
        setRGB0(poly, 128, 128, 128);
        val = (uint16)effect_control.texs.tex_page[1];
        poly->p[1].attr = val;
        val = (uint16)*pal;
        poly->p[0].attr = val;
        SetSemiTrans(poly, 1);
    }
    flags = object->flags;
    object->geometry = effect_quad_type10;
    object->flags = (uint8)(flags | 2);
    first = randPSX();
    second = randPSX();
    object->parameters.spr.frame = (0xFFFFFFFF);
    random = first | (second << 16);
    object->mag = (uint16)768;
    x = object->angles[0];
    y = object->angles[1];
    object->angles[0] = (uint16)(x - 127 + (random & 0xFF));
    object->angles[1] = (uint16)(y - 127 + (((sint32)random >> 2) & 0xFF));
    return effect_compute_velocity(object);
}

static uint32 effect_step_type10(EFFECT_SLOT *object)
{
    uint32 age, flags, result;
    const EFFECT_UV *table;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x80072D5C, "SLUS_004.02");
    age = object->parameters.spr.frame + 1;
    object->parameters.spr.frame = (age);
    if ((sint32)age >= 21)
        return effect_reset_slot(object);
    poly = &object->packets[frame_clock.draw_bank];
    table = &effect_uv_flame[age];
    poly->p[0].uv.u = table->u;
    poly->p[0].uv.v = table->v;
    poly->p[1].uv.u = table->u + 31;
    poly->p[1].uv.v = table->v;
    poly->p[2].uv.u = table->u;
    poly->p[2].uv.v = table->v + 31;
    poly->p[3].uv.u = table->u + 31;
    poly->p[3].uv.v = table->v + 31;
    flags = object->flags;
    result = flags & 2;
    if (result)
    {
        age = object->parameters.spr.frame;
        result = effect_flame_contact[age];
        if (!result)
        {
            result = flags & 0xFD;
            object->flags = (uint8)result;
        }
    }
    return result;
}

static uint32 effect_init_type11(EFFECT_SLOT *object)
{
    uint32 state, flags, idx, val, random, result;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x80072F38, "SLUS_004.02");
    state = object->phase;
    flags = object->flags;
    object->phase = (uint8)(state + 1);
    object->flags = (uint8)(flags | 0x40);
    for (idx = 0; idx != 2; ++idx)
    {
        poly = &object->packets[idx];
        SetPolyFT4(poly);
        setRGB0(poly, 128, 128, 128);
        val = (uint16)effect_control.texs.tex_page[0];
        poly->p[1].attr = val;
        val = (uint16)effect_control.texs.pal[2];
        poly->p[0].attr = val;
        SetSemiTrans(poly, 1);
    }
    flags = object->flags;
    object->geometry = flags & 0x20 ? effect_quad_type11_b : effect_quad_type11_a;
    random = randPSX();
    result = (sint32)random >> 4;
    object->parameters.tracked.remaining = ((random & 15) + 60);
    object->parameters.tracked.age = (result);
    return result;
}

static uint32 effect_step_type11_phase1(EFFECT_SLOT *object)
{
    uint32 actor, age, flags, val, buffer, threshold, z, state;
    const EFFECT_UV *table;
    EFFECT_SLOT *child;
    POLY_FT4 *poly;
    const ACTOR_POSE_MATRIX *rec;
    FUNCTION_MARKER(0x80073054, "SLUS_004.02");
    age = object->parameters.tracked.age;
    flags = object->flags;
    object->parameters.tracked.age = (age + 1);
    if (flags & 0x1C)
    {
        if (flags & 0x10)
            actor = 0;
        else if (flags & 8)
            actor = 1;
        else
            actor = 2;
        rec = &actor_pose_hierarchy[actor].node[object->parameters.tracked.bone].world;
        object->pos[0] = (rec->word[5]);
        val = rec->word[6];
        buffer = frame_clock.draw_bank;
        object->pos[1] = (val);
        val = rec->word[7];
        age = object->parameters.tracked.age;
        object->pos[2] = (val);
    }
    else
    {
        buffer = frame_clock.draw_bank;
        age = object->parameters.tracked.age;
    }
    table = &effect_uv_bound_cycle[(age & 6) >> 1];
    poly = &object->packets[buffer];
    poly->p[0].uv.u = table->u;
    poly->p[0].uv.v = table->v;
    poly->p[1].uv.u = table->u + 31;
    poly->p[1].uv.v = table->v;
    poly->p[2].uv.u = table->u;
    poly->p[2].uv.v = table->v + 31;
    poly->p[3].uv.u = table->u + 31;
    poly->p[3].uv.v = table->v + 31;
    val = 80 - (uint32)(sint16)effect_control.updated_count;
    val = (val * 15) << 14;
    threshold = (uint32)((sint32)val / 80000) << 2;
    if (randPSX() < (sint32)threshold)
    {
        child = effect_allocate(7);
        if (child)
        {
            child->pos[0] = (object->pos[0]);
            child->pos[1] = (object->pos[1]);
            z = object->pos[2];
            child->angles[0] = (uint16)1024;
            child->angles[1] = (uint16)0;
            child->pos[2] = (z);
        }
    }
    val = object->parameters.tracked.remaining - 1;
    object->parameters.tracked.remaining = (val);
    if ((sint32)val < 0)
    {
        state = object->phase;
        object->parameters.tracked.remaining = (0);
        object->velocity[1] = (0);
        object->phase = (uint8)(state + 1);
    }
    flags = object->flags;
    if (flags & 0x10)
        actor_routing[0].back_color_override = (uint8)1;
    else if (flags & 8)
        actor_routing[1].back_color_override = (uint8)1;
    else if (flags & 4)
        actor_routing[2].back_color_override = (uint8)1;
    else
        return 0;
    return 1;
}

static uint32 effect_step_type11_phase2(EFFECT_SLOT *object)
{
    uint32 buffer, age, velocity, height, result;
    const EFFECT_UV *table;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x800732A4, "SLUS_004.02");
    buffer = frame_clock.draw_bank;
    age = object->parameters.tracked.remaining;
    poly = &object->packets[buffer];
    table = &effect_uv_bound_cycle[(age & 0xFFFFFFFE) >> 1];
    poly->p[0].uv.u = table->u;
    poly->p[0].uv.v = table->v;
    poly->p[1].uv.u = table->u + 31;
    poly->p[1].uv.v = table->v;
    poly->p[2].uv.u = table->u;
    poly->p[2].uv.v = table->v + 31;
    poly->p[3].uv.u = table->u + 31;
    poly->p[3].uv.v = table->v + 31;
    velocity = object->velocity[1];
    height = object->pos[1];
    age = object->parameters.tracked.remaining;
    velocity -= 98304;
    object->velocity[1] = (velocity);
    result = height + (uint32)((sint32)velocity >> 16);
    ++age;
    object->parameters.tracked.remaining = (age);
    object->pos[1] = (result);
    if ((sint32)age >= 7)
    {
        result = object->phase;
        object->parameters.tracked.remaining = (0xFFFFFFFF);
        ++result;
        object->phase = (uint8)result;
    }
    return result;
}

static uint32 effect_step_type11_phase3(EFFECT_SLOT *object)
{
    uint32 age, buffer, pal, velocity, height;
    const EFFECT_UV *table;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x80073394, "SLUS_004.02");
    age = object->parameters.tracked.remaining + 1;
    object->parameters.tracked.remaining = (age);
    if ((sint32)age >= 5)
        return effect_reset_slot(object);
    buffer = frame_clock.draw_bank;
    poly = &object->packets[buffer];
    table = &effect_uv_bound_fade[(age & 0xFFFFFFFE) >> 1];
    poly->p[0].uv.u = table->u;
    poly->p[0].uv.v = table->v;
    poly->p[1].uv.u = table->u + 31;
    poly->p[1].uv.v = table->v;
    poly->p[2].uv.u = table->u;
    poly->p[2].uv.v = table->v + 31;
    poly->p[3].uv.u = table->u + 31;
    poly->p[3].uv.v = table->v + 31;
    buffer = frame_clock.draw_bank;
    pal = (uint16)effect_control.texs.pal[3];
    poly = &object->packets[buffer];
    poly->p[0].attr = pal;
    velocity = object->velocity[1];
    height = object->pos[1];
    velocity -= 98304;
    object->velocity[1] = (velocity);
    height += (uint32)((sint32)velocity >> 16);
    object->pos[1] = (height);
    return height;
}

static uint32 effect_init_type15(EFFECT_SLOT *object)
{
    uint32 state, flags, mode, val, clut, page, idx, first, second, random, x, y;
    POLY_FT4 *poly0, *poly1, *poly;
    FUNCTION_MARKER(0x80073EF8, "SLUS_004.02");
    state = object->phase;
    flags = object->flags;
    object->phase = (uint8)(state + 1);
    object->flags = (uint8)(flags | 0x40);
    poly0 = &object->packets[0];
    SetPolyFT4(poly0);
    poly1 = &object->packets[1];
    SetPolyFT4(poly1);
    setRGB0(poly0, 128, 128, 128);
    setRGB0(poly1, 128, 128, 128);
    SetSemiTrans(poly0, 1);
    SetSemiTrans(poly1, 1);
    mode = object->parameters.ball.mode;
    object->geometry = effect_quad_type15;
    object->mag = (uint16)0;
    if (mode == 0)
    {
        val = object->parameters.ball.variant;
        object->parameters.ball.frame = (0xFFFFFFFF);
        clut = object->parameters.ball.variant;
        object->parameters.ball.v = (uint16)0;
        val = (val << 7) + 368;
        clut = (clut & 63) | 0x7DC0;
        object->parameters.ball.u = (uint16)val;
        page = ((val & 0x3FF) >> 6) | 0x20;
        poly1->p[0].attr = clut;
        poly0->p[0].attr = clut;
        poly1->p[1].attr = page;
        poly0->p[1].attr = page;
    }
    else if (mode == 1)
    {
        object->flags = (uint8)(object->flags | 0x40);
        for (idx = 0; idx < 2; ++idx)
        {
            poly = &object->packets[idx];
            SetPolyFT4(poly);
            setRGB0(poly, 128, 128, 128);
            val = (uint16)effect_control.texs.tex_page[0];
            poly->p[1].attr = val;
            val = (uint16)effect_control.texs.pal[2];
            poly->p[0].attr = val;
            SetSemiTrans(poly, 1);
        }
        flags = object->flags;
        object->parameters.ball.frame = (0xFFFFFFFF);
        object->flags = (uint8)(flags | 2);
    }
    first = randPSX();
    second = randPSX();
    random = first | (second << 16);
    x = object->angles[0];
    y = object->angles[1];
    object->mag = (uint16)0;
    object->angles[0] = (uint16)(x - 63 + (((sint32)random >> 4) & 127));
    object->angles[1] = (uint16)(y - 31 + (((sint32)random >> 6) & 63));
    return effect_compute_velocity(object);
}

static void effect_step_type15_variant0(EFFECT_SLOT *object)
{
    uint32 age, x, table_y, y, u, v, page, packet_bank;
    const EFFECT_UV *table;
    sint32 signed_x, signed_y;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x80074104, "SLUS_004.02");
    age = object->parameters.ball.frame + 1;
    object->parameters.ball.frame = (age);
    if ((sint32)age >= 12)
        object->parameters.ball.frame = (0);
    age = object->parameters.ball.frame;
    x = object->parameters.ball.u;
    table = &effect_uv_ball_surface[age];
    age = table->u;
    table_y = table->v;
    x += age;
    signed_x = (sint16)x;
    y = object->parameters.ball.v;
    y += table_y;
    packet_bank = frame_clock.draw_bank;
    poly = &object->packets[packet_bank];
    y += 128;
    page = ((y & 0x100) >> 4) | ((x & 0x3FF) >> 6) | 0x20 | ((y & 0x200) << 2);
    poly->p[1].attr = page;
    u = ((uint32)(signed_x % 64) << 16) >> 14;
    signed_y = (sint16)y;
    v = (signed_y % 256);
    poly->p[0].uv.u = u;
    packet_bank = frame_clock.draw_bank;
    poly = &object->packets[packet_bank];
    poly->p[0].uv.v = v;
    packet_bank = frame_clock.draw_bank;
    poly = &object->packets[packet_bank];
    poly->p[1].uv.u = u + 31;
    packet_bank = frame_clock.draw_bank;
    poly = &object->packets[packet_bank];
    poly->p[1].uv.v = v;
    packet_bank = frame_clock.draw_bank;
    poly = &object->packets[packet_bank];
    poly->p[2].uv.u = u;
    packet_bank = frame_clock.draw_bank;
    poly = &object->packets[packet_bank];
    v += 31;
    poly->p[2].uv.v = v;
    packet_bank = frame_clock.draw_bank;
    poly = &object->packets[packet_bank];
    poly->p[3].uv.u = u + 31;
    packet_bank = frame_clock.draw_bank;
    poly = &object->packets[packet_bank];
    poly->p[3].uv.v = v;
    return;
}

static uint32 effect_step_type15_variant1_phase1(EFFECT_SLOT *object)
{
    uint32 buffer, age, val;
    const EFFECT_UV *table;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x800742AC, "SLUS_004.02");
    buffer = frame_clock.draw_bank;
    age = object->parameters.ball.frame + 1;
    poly = &object->packets[buffer];
    object->parameters.ball.frame = (age);
    table = &effect_uv_open[age];
    poly->p[0].uv.u = table->u;
    poly->p[0].uv.v = table->v;
    poly->p[1].uv.u = table->u + 31;
    poly->p[1].uv.v = table->v;
    poly->p[2].uv.u = table->u;
    poly->p[2].uv.v = table->v + 31;
    poly->p[3].uv.u = table->u + 31;
    poly->p[3].uv.v = table->v + 31;
    if (((sint32)object->parameters.ball.frame) < 7)
        return 1;
    val = object->phase;
    object->phase = (uint8)(val + 1);
    val = randPSX();
    object->parameters.ball.frame = (val);
    return val;
}

static uint32 effect_step_type15_variant1_phase2(EFFECT_SLOT *object)
{
    uint32 buffer, frame, val;
    const EFFECT_UV *table;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x800743A0, "SLUS_004.02");
    buffer = frame_clock.draw_bank;
    frame = object->parameters.ball.frame + 1;
    poly = &object->packets[buffer];
    object->parameters.ball.frame = (frame);
    table = &effect_uv_spin[frame & 7];
    val = table->u;
    poly->p[0].uv.u = val;
    val = table->v;
    poly->p[0].uv.v = val;
    val = table->u;
    poly->p[1].uv.u = val + 31;
    val = table->v;
    poly->p[1].uv.v = val;
    val = table->u;
    poly->p[2].uv.u = val;
    val = table->v;
    poly->p[2].uv.v = val + 31;
    val = table->u;
    poly->p[3].uv.u = val + 31;
    val = table->v + 31;
    poly->p[3].uv.v = val;
    return val;
}

static uint32 effect_step_type16(EFFECT_SLOT *object)
{
    uint32 result;
    FUNCTION_MARKER(0x80074494, "SLUS_004.02");
    result = SpuGetKeyStatus(2);
    if (result == 1)
        return result;
    sound_play_effect(0, 0x86DA, 0);
    return effect_reset_slot(object);
}

static uint32 effect_init_type17(EFFECT_SLOT *object)
{
    uint32 state;
    FUNCTION_MARKER(0x8007457C, "SLUS_004.02");
    state = object->phase;
    object->parameters.sound.timer = (15);
    object->phase = (uint8)(state + 1);
    return state + 1;
}

static uint32 effect_step_type17_phase1(EFFECT_SLOT *object)
{
    uint32 result, selection, packed, channel;
    FUNCTION_MARKER(0x80074594, "SLUS_004.02");
    result = object->parameters.sound.timer;
    if ((sint32)result >= 0)
        return result;
    selection = object->parameters.sound.channel;
    packed = object->parameters.sound.packed;
    channel = object->parameters.sound.channel;
    packed = (packed & 0xFFFFC3FF) | ((selection << 10) + 0x3000);
    object->parameters.sound.packed = (packed);
    sound_play_effect(channel, packed, 1);
    result = object->phase;
    object->parameters.sound.timer = (15);
    result += 1;
    object->phase = (uint8)result;
    return result;
}

static uint32 effect_step_type17_phase2(EFFECT_SLOT *object)
{
    uint32 result, channel, sound;
    FUNCTION_MARKER(0x80074604, "SLUS_004.02");
    result = object->parameters.sound.timer;
    if ((sint32)result >= 0)
        return result;
    channel = object->parameters.sound.channel;
    sound = object->parameters.sound.packed;
    sound = (sound & 0xFFFFC3FF) | ((channel << 10) + 0x3800);
    object->parameters.sound.packed = (sound);
    sound_play_effect(channel, sound, 2);
    return effect_reset_slot(object);
}

static uint32 effect_init_type18(EFFECT_SLOT *object)
{
    uint32 channel, sound, state;
    FUNCTION_MARKER(0x800746EC, "SLUS_004.02");
    channel = object->parameters.sound.channel;
    sound = object->parameters.sound.packed;
    sound = sound_remap_character15(channel, sound);
    object->parameters.sound.packed = (sound);
    if (!(sound & 0x3C00))
        return effect_reset_slot(object);
    state = object->phase;
    object->parameters.sound.timer = (15);
    object->phase = (uint8)(state + 1);
    return state + 1;
}

static uint32 effect_init_type19(EFFECT_SLOT *object)
{
    uint32 state;
    FUNCTION_MARKER(0x800748B8, "SLUS_004.02");
    state = object->phase;
    object->parameters.emitter.elapsed = (0xFFFFFFFF);
    object->parameters.emitter.idx = (0);
    object->phase = (uint8)(state + 1);
    return 0xFFFFFFFF;
}

static uint32 effect_step_type19(EFFECT_SLOT *object)
{
    uint32 elapsed, idx, val;
    EFFECT_SLOT *child;
    sint32 threshold;
    FUNCTION_MARKER(0x800748D4, "SLUS_004.02");
    elapsed = object->parameters.emitter.elapsed;
    idx = object->parameters.emitter.idx;
    elapsed += 1;
    object->parameters.emitter.elapsed = (elapsed);
    threshold = effect_emission_ticks[idx / 3];
    if ((sint32)elapsed < threshold)
        return threshold;
    child = effect_allocate(20);
    if (child)
    {
        if (object->flags & 0x10)
            child->flags = (uint8)(child->flags | 0x10);
        if (object->flags & 8)
            child->flags = (uint8)(child->flags | 8);
        child->pos[0] = (object->pos[0]);
        idx = object->parameters.emitter.idx;
        val = effect_emission_heights[idx / 3];
        child->pos[1] = (0 - val);
        child->pos[2] = (object->pos[2]);
        idx = object->parameters.emitter.idx;
        val = effect_emission_magnitudes[idx / 3];
        child->angles[0] = (uint16)0;
        child->mag = (uint16)(val << 4);
        child->angles[1] = (object->angles[1]);
    }
    idx = object->parameters.emitter.idx + 3;
    object->parameters.emitter.idx = (idx);
    if (effect_emission_ticks[idx / 3] == -1)
        return effect_reset_slot(object);
    return 0xFFFFFFFF;
}

static uint32 effect_init_type20(EFFECT_SLOT *object)
{
    uint32 state, flags, idx, val, vx, vy, vz, x, y, z, result;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x80074B24, "SLUS_004.02");
    state = object->phase;
    flags = object->flags;
    object->phase = (uint8)(state + 1);
    object->flags = (uint8)(flags | 0x40);
    for (idx = 0; idx != 2; ++idx)
    {
        poly = &object->packets[idx];
        SetPolyFT4(poly);
        setRGB0(poly, 128, 128, 128);
        val = (uint16)effect_control.texs.tex_page[1];
        poly->p[1].attr = val;
        val = (uint16)effect_control.texs.pal[0];
        poly->p[0].attr = val;
        SetSemiTrans(poly, 1);
    }
    flags = object->flags;
    object->flags = (uint8)(flags | 2);
    object->geometry = ((uint32)randPSX() & 1) ? effect_quad_type20_a : effect_quad_type20_b;
    object->parameters.child.frame = (0xFFFFFFFF);
    effect_compute_velocity(object);
    vx = ((sint16)(object->velocity[0] >> 16));
    x = object->pos[0];
    vy = ((sint16)(object->velocity[1] >> 16));
    vz = ((sint16)(object->velocity[2] >> 16));
    object->pos[0] = (x + vx);
    y = object->pos[1];
    z = object->pos[2];
    result = y + vy;
    object->pos[1] = (result);
    object->pos[2] = (z + vz);
    object->velocity[1] = (0);
    return result;
}

static uint32 effect_step_type20(EFFECT_SLOT *object)
{
    uint32 age, velocity, height, flags, result;
    const EFFECT_UV *table;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x80074C74, "SLUS_004.02");
    age = object->parameters.child.frame + 1;
    object->parameters.child.frame = (age);
    if ((sint32)age >= 54)
        return effect_reset_slot(object);
    poly = &object->packets[frame_clock.draw_bank];
    table = &effect_uv_child_trail[(age & 0x7FFE) >> 1];
    poly->p[0].uv.u = table->u;
    poly->p[0].uv.v = table->v;
    poly->p[1].uv.u = table->u + 31;
    poly->p[1].uv.v = table->v;
    poly->p[2].uv.u = table->u;
    poly->p[2].uv.v = table->v + 31;
    poly->p[3].uv.u = table->u + 31;
    poly->p[3].uv.v = table->v + 31;
    velocity = object->velocity[1];
    height = object->pos[1];
    flags = object->flags;
    velocity -= 14745;
    object->velocity[1] = (velocity);
    object->pos[1] = (height + (uint32)((sint32)velocity >> 16));
    result = flags & 2;
    if (result)
    {
        age = object->parameters.child.frame;
        result = effect_child_contact[(uint32)((sint32)age >> 1)];
        if (!result)
        {
            result = flags & 0xFD;
            object->flags = (uint8)result;
        }
    }
    return result;
}

static uint32 effect_update_type0(EFFECT_SLOT *object)
{
    uint32 state;
    FUNCTION_MARKER(0x8006FD64, "SLUS_004.02");
    state = object->phase;
    if (!state)
        effect_init_type0(object);
    else if (state != 1)
        return 1;
    return effect_step_type0(object);
}

static uint32 effect_update_type1(EFFECT_SLOT *object)
{
    uint32 state;
    FUNCTION_MARKER(0x8006FE04, "SLUS_004.02");
    state = object->phase;
    if (!state)
        effect_init_type1(object);
    else if (state != 1)
        return 1;
    return effect_step_type1(object);
}

static uint32 effect_init_type1(EFFECT_SLOT *event)
{
    uint32 row, count, flags, val, random_val;
    POLY_FT4 *packet;
    sint32 delta_x, delta_y;
    FUNCTION_MARKER(0x8006FE58, "SLUS_004.02");
    count = event->phase;
    flags = event->flags;
    event->phase = ((uint8)(count + 1));
    event->flags = ((uint8)(flags | 64));
    for (row = 0; row < 2; ++row)
    {
        packet = &event->packets[row];
        SetPolyFT4(packet);
        packet->rgbc.r = 128;
        packet->rgbc.g = 128;
        packet->rgbc.b = 128;
        val = (uint16)effect_control.texs.tex_page[0];
        packet->p[1].attr = (uint16)val;
        val = (uint16)effect_control.texs.pal[0];
        packet->p[0].attr = (uint16)val;
        SetSemiTrans(packet, 1);
    }
    for (row = 0; row < 2; ++row)
    {
        packet = &event->packets[row];
        val = effect_uv_origins[EFFECT_UV_SECONDARY].u;
        packet->p[0].uv.u = (uint8)val;
        val = effect_uv_origins[EFFECT_UV_SECONDARY].v;
        packet->p[0].uv.v = (uint8)val;
        val = effect_uv_origins[EFFECT_UV_SECONDARY].u;
        packet->p[1].uv.u = (uint8)(val + 15);
        val = effect_uv_origins[EFFECT_UV_SECONDARY].v;
        packet->p[1].uv.v = (uint8)val;
        val = effect_uv_origins[EFFECT_UV_SECONDARY].u;
        packet->p[2].uv.u = (uint8)val;
        val = effect_uv_origins[EFFECT_UV_SECONDARY].v;
        packet->p[2].uv.v = (uint8)(val + 15);
        val = effect_uv_origins[EFFECT_UV_SECONDARY].u;
        packet->p[3].uv.u = (uint8)(val + 15);
        val = effect_uv_origins[EFFECT_UV_SECONDARY].v;
        packet->p[3].uv.v = (uint8)(val + 15);
    }
    event->geometry = effect_quad_type1;
    random_val = randPSX();
    random_val |= (uint32)randPSX() << 16;
    delta_x = ((sint32)(random_val & 0x7FF) - 1023) * 2;
    event->parameters.burst.duration = (((random_val >> 4) & 31) + 10);
    delta_y = ((sint32)((random_val >> 2) & 0x7FF) - 1023) * 2;
    event->parameters.burst.start_scale = ((random_val >> 6) & 0x1FF);
    val = event->angles[0];
    event->parameters.burst.age = (0);
    event->parameters.burst.end_scale = (((random_val >> 8) & 0x1FF) + 1664);
    event->angles[0] = ((uint16)(val + (uint32)(delta_x / 3)));
    val = event->angles[1] + (uint32)(delta_y / 3);
    event->angles[1] = ((uint16)val);
    return val;
}

static uint32 effect_step_type1(EFFECT_SLOT *event)
{
    POLY_FT4 *prim;
    uint32 counter, limit, numerator, quotient, bank, color, factor, start, end;
    uint32 x, y, z, dx, dy, dz;
    FUNCTION_MARKER(0x800700BC, "SLUS_004.02");
    counter = event->parameters.burst.age + 1;
    limit = event->parameters.burst.duration;
    event->parameters.burst.age = (counter);
    if ((sint32)counter >= (sint32)limit)
        return effect_reset_slot(event);
    numerator = counter << 4;
    quotient = limit ? (uint32)((sint64)(sint32)numerator / (sint32)limit) : ((sint32)numerator < 0 ? 1 : 0xFFFFFFFF);
    bank = frame_clock.draw_bank;
    color = (uint16)effect_control.texs.pal_ramp[1][quotient];
    prim = &event->packets[bank];
    prim->p[0].attr = (uint16)color;
    counter = event->parameters.burst.age;
    limit = event->parameters.burst.duration;
    numerator = (counter << 10) - counter;
    quotient = limit ? (uint32)((sint64)(sint32)numerator / (sint32)limit) : ((sint32)numerator < 0 ? 1 : 0xFFFFFFFF);
    factor = rcos((quotient & 0x3FF));
    end = event->parameters.burst.end_scale;
    start = event->parameters.burst.start_scale;
    factor = (factor << 2) + 0x2000;
    factor = (end - start) * factor;
    start = ((uint16)event->parameters.burst.start_scale);
    event->mag = ((uint16)(start + (uint32)((sint32)factor >> 15)));
    effect_compute_velocity(event);
    dx = (sint32)((sint16)(event->velocity[0] >> 16));
    x = event->pos[0];
    dy = (sint32)((sint16)(event->velocity[1] >> 16));
    dz = (sint32)((sint16)(event->velocity[2] >> 16));
    event->pos[0] = (x + dx);
    y = event->pos[1];
    z = event->pos[2];
    event->pos[1] = (y + dy);
    event->pos[2] = (z + dz);
    y = event->pos[1];
    if ((sint32)y >= 0)
        return effect_reset_slot(event);
    return y;
}

static uint32 effect_update_type2(EFFECT_SLOT *object)
{
    uint32 state;
    FUNCTION_MARKER(0x800701F0, "SLUS_004.02");
    state = object->phase;
    if (!state)
        effect_init_type2(object);
    else if (state != 1)
        return 1;
    return effect_step_type2(object);
}

static uint32 effect_init_type2(EFFECT_SLOT *event)
{
    uint32 row, count, flags, val, random_val;
    POLY_FT4 *packet;
    uint32 x, y, z, angle_x, angle_y, velocity;
    FUNCTION_MARKER(0x80070244, "SLUS_004.02");
    count = event->phase;
    flags = event->flags;
    event->phase = ((uint8)(count + 1));
    event->flags = ((uint8)(flags | 64));
    for (row = 0; row < 2; ++row)
    {
        packet = &event->packets[row];
        SetPolyFT4(packet);
        packet->rgbc.r = 128;
        packet->rgbc.g = 128;
        packet->rgbc.b = 128;
        val = (uint16)effect_control.texs.tex_page[0];
        packet->p[1].attr = (uint16)val;
        val = (uint16)effect_control.texs.pal[0];
        packet->p[0].attr = (uint16)val;
        SetSemiTrans(packet, 1);
    }
    event->geometry = effect_quad_type1;
    for (row = 0; row < 2; ++row)
    {
        packet = &event->packets[row];
        val = effect_uv_origins[EFFECT_UV_SECONDARY].u;
        packet->p[0].uv.u = (uint8)val;
        val = effect_uv_origins[EFFECT_UV_SECONDARY].v;
        packet->p[0].uv.v = (uint8)val;
        val = effect_uv_origins[EFFECT_UV_SECONDARY].u;
        packet->p[1].uv.u = (uint8)(val + 15);
        val = effect_uv_origins[EFFECT_UV_SECONDARY].v;
        packet->p[1].uv.v = (uint8)val;
        val = effect_uv_origins[EFFECT_UV_SECONDARY].u;
        packet->p[2].uv.u = (uint8)val;
        val = effect_uv_origins[EFFECT_UV_SECONDARY].v;
        packet->p[2].uv.v = (uint8)(val + 15);
        val = effect_uv_origins[EFFECT_UV_SECONDARY].u;
        packet->p[3].uv.u = (uint8)(val + 15);
        val = effect_uv_origins[EFFECT_UV_SECONDARY].v;
        packet->p[3].uv.v = (uint8)(val + 15);
    }
    random_val = randPSX();
    random_val |= (uint32)randPSX() << 16;
    x = event->pos[0];
    y = event->pos[1];
    event->parameters.burst.duration = (((random_val >> 10) & 31) + 20);
    event->parameters.burst.age = (0);
    event->pos[0] = (x - 127 + (random_val & 0xFF));
    z = event->pos[2];
    event->pos[1] = (y - 127 + ((random_val >> 2) & 0xFF));
    angle_x = event->angles[0] - 63 + ((random_val >> 6) & 127);
    event->pos[2] = (z - 127 + ((random_val >> 4) & 0xFF));
    angle_y = event->angles[1];
    event->angles[0] = ((uint16)angle_x);
    event->angles[1] = ((uint16)(angle_y - 63 + ((random_val >> 8) & 127)));
    event->mag = ((uint16)((5 * ((random_val >> 12) & 0x7FF)) / 4));
    effect_compute_velocity(event);
    velocity = event->velocity[0];
    x = event->pos[0];
    x += (uint32)((sint32)velocity >> 13);
    velocity = event->velocity[1];
    event->pos[0] = (x);
    y = event->pos[1];
    y += (uint32)((sint32)velocity >> 13);
    velocity = event->velocity[2];
    event->pos[1] = (y);
    z = event->pos[2];
    val = ((sint32)velocity >> 13);
    event->pos[2] = (z + val);
    return val;
}

static uint32 effect_step_type2(EFFECT_SLOT *event)
{
    POLY_FT4 *prim;
    uint32 counter, limit, quotient, bank, color, x, y, z, dx, dy, dz;
    FUNCTION_MARKER(0x80070508, "SLUS_004.02");
    counter = event->parameters.burst.age;
    limit = event->parameters.burst.duration;
    ++counter;
    event->parameters.burst.age = (counter);
    if ((sint32)counter >= (sint32)limit)
        return effect_reset_slot(event);
    counter <<= 4;
    if (!limit)
        quotient = (sint32)counter < 0 ? 1 : 0xFFFFFFFF;
    else
        quotient = ((sint64)(sint32)counter / (sint32)limit);
    bank = frame_clock.draw_bank;
    color = (uint16)effect_control.texs.pal_ramp[1][quotient];
    prim = &event->packets[bank];
    prim->p[0].attr = (uint16)color;
    dx = (sint32)((sint16)(event->velocity[0] >> 16));
    x = event->pos[0];
    dy = (sint32)((sint16)(event->velocity[1] >> 16));
    dz = (sint32)((sint16)(event->velocity[2] >> 16));
    event->pos[0] = (x + dx);
    y = event->pos[1];
    z = event->pos[2];
    event->pos[1] = (y + dy);
    event->pos[2] = (z + dz);
    y = event->pos[1];
    if ((sint32)y >= 0)
        return effect_reset_slot(event);
    return y;
}

static uint32 effect_update_type3(EFFECT_SLOT *object)
{
    uint32 state;
    FUNCTION_MARKER(0x800705C8, "SLUS_004.02");
    state = object->phase;
    if (!state)
        effect_init_type3(object);
    else if (state != 1)
        return 1;
    return effect_step_type3(object);
}

static uint32 effect_init_type3(EFFECT_SLOT *event)
{
    uint32 count;
    uint32 flags;
    uint32 row;
    POLY_FT4 *packet;
    uint32 val;
    FUNCTION_MARKER(0x8007061C, "SLUS_004.02");
    count = event->phase;
    flags = event->flags;
    event->phase = ((uint8)(count + 1));
    event->flags = ((uint8)(flags | 0x60));
    for (row = 0; row < 2; ++row)
    {
        packet = &event->packets[row];
        SetPolyFT4(packet);
        packet->rgbc.r = 128;
        packet->rgbc.g = 128;
        packet->rgbc.b = 128;
        val = (uint16)effect_control.texs.tex_page[0];
        packet->p[1].attr = (uint16)val;
        val = (uint16)effect_control.texs.pal[1];
        packet->p[0].attr = (uint16)val;
        SetSemiTrans(packet, 1);
    }
    for (row = 0; row < 2; ++row)
    {
        packet = &event->packets[row];
        val = effect_uv_origins[EFFECT_UV_PRIMARY].u;
        packet->p[0].uv.u = (uint8)val;
        val = effect_uv_origins[EFFECT_UV_PRIMARY].v;
        packet->p[0].uv.v = (uint8)val;
        val = effect_uv_origins[EFFECT_UV_PRIMARY].u;
        packet->p[1].uv.u = (uint8)(val + 15);
        val = effect_uv_origins[EFFECT_UV_PRIMARY].v;
        packet->p[1].uv.v = (uint8)val;
        val = effect_uv_origins[EFFECT_UV_PRIMARY].u;
        packet->p[2].uv.u = (uint8)val;
        val = effect_uv_origins[EFFECT_UV_PRIMARY].v;
        packet->p[2].uv.v = (uint8)(val + 15);
        val = effect_uv_origins[EFFECT_UV_PRIMARY].u;
        packet->p[3].uv.u = (uint8)(val + 15);
        val = effect_uv_origins[EFFECT_UV_PRIMARY].v;
        packet->p[3].uv.v = (uint8)(val + 15);
    }
    event->geometry = effect_quad_type3;
    event->parameters.attached.frame = (0xFFFFFFFF);
    return 0xFFFFFFFF;
}

static uint32 effect_step_type3(EFFECT_SLOT *event)
{
    POLY_FT4 *prim;
    VECTOR rotated;
    uint32 selection, flags, val, bone, slot;
    ACTOR_POSE_MATRIX *matrix;
    const uint32 *origin;
    uint32 idx, counter, bank, random_val, threshold;
    EFFECT_SLOT *packet;
    FUNCTION_MARKER(0x800707F4, "SLUS_004.02");
    selection = event->parameters.attached.bone;
    flags = effect_control.actor_emission_mask[(selection & 0x8000) ? EFFECT_SIDE_SECONDARY : EFFECT_SIDE_PRIMARY];
    selection = event->parameters.attached.bone;
    if (!((flags >> (selection & 31)) & 1))
    {
        val = event->flags & 0xBF;
        event->flags = ((uint8)val);
        return val;
    }
    selection = event->parameters.attached.bone;
    val = event->flags;
    bone = selection & 0x7FFF;
    event->flags = ((uint8)(val | 0x40));
    slot = ((selection & 0x8000) >> 15);
    if (bone == 6 || bone == 10)
    {
        if (bone == 6)
            matrix = &actor_pose_hierarchy[slot].node[(sint16)actor_identity[slot].character == 20 ? 19 : 6].world;
        else
            matrix = &actor_pose_hierarchy[slot].node[10].world;
        SetRotMatrix(&matrix->sdk);
        val = (sint16)actor_identity[slot].character;
        uint32 joint = bone == 10;
        XASSERT(val < sizeof(effect_bone_emission_offsets) / sizeof(effect_bone_emission_offsets[0]));
        SVECTOR offset = effect_bone_emission_offsets[val][joint];
        ApplyRotMatrix(&offset, &rotated);
        /* Original SDK stores saturated IR values */
        rotated.vx = xport_gte_read_data(9);
        rotated.vy = xport_gte_read_data(10);
        rotated.vz = xport_gte_read_data(11);
        origin = &matrix->word[5];
        val = origin[0];
        event->pos[0] = ((uint32)rotated.vx + val);
        val = origin[1];
        event->pos[1] = ((uint32)rotated.vy + val);
        val = (uint32)rotated.vz + origin[2];
    }
    else
    {
        origin = &actor_pose_hierarchy[slot].node[bone].world.word[5];
        val = origin[0];
        event->pos[0] = (val);
        val = origin[1];
        event->pos[1] = (val);
        val = origin[2];
    }
    event->pos[2] = (val);
    counter = event->parameters.attached.frame;
    bank = frame_clock.draw_bank;
    ++counter;
    event->parameters.attached.frame = (counter);
    val = (uint16)effect_control.texs.pal_ramp[0][((counter << 1) & 28) >> 2];
    prim = &event->packets[bank];
    prim->p[0].attr = (uint16)val;
    if ((sint32)flags < 0)
    {
        packet = effect_allocate(4);
        if (packet)
        {
            for (idx = 0; idx < 3; ++idx)
            {
                val = event->pos[idx];
                packet->pos[idx] = (val);
            }
        }
    }
    val = (sint16)effect_control.updated_count;
    threshold = (80 - val) * 50;
    threshold <<= 14;
    threshold = (uint32)((sint32)threshold / 80000) << 2;
    random_val = randPSX();
    if ((sint32)random_val < (sint32)threshold)
    {
        packet = effect_allocate(5);
        if (packet)
        {
            for (idx = 0; idx < 3; ++idx)
            {
                val = event->pos[idx];
                packet->pos[idx] = (val);
            }
        }
    }
    val = random_val & 0x80;
    if (val)
        return actor_render_start_light_pulse(event->pos, actor_light_pulse_b);
    return val;
}

static uint32 effect_update_type4(EFFECT_SLOT *object)
{
    uint32 state;
    FUNCTION_MARKER(0x80070B74, "SLUS_004.02");
    state = object->phase;
    if (!state)
        effect_init_type4(object);
    else if (state != 1)
        return 1;
    return effect_step_type4(object);
}

static uint32 effect_init_type4(EFFECT_SLOT *object)
{
    uint32 state, flags, idx, val, first, second, random, x, y, z, result;
    POLY_FT4 *packet;
    FUNCTION_MARKER(0x80070BC8, "SLUS_004.02");
    state = object->phase;
    flags = object->flags;
    object->phase = (uint8)(state + 1);
    object->flags = (uint8)(flags | 0x40);
    for (idx = 0; idx < 2; ++idx)
    {
        packet = &object->packets[idx];
        SetPolyFT4(packet);
        packet->rgbc.r = 128;
        packet->rgbc.g = 128;
        packet->rgbc.b = 128;
        val = (uint16)effect_control.texs.tex_page[0];
        packet->p[1].attr = val;
        val = (uint16)effect_control.texs.pal[1];
        packet->p[0].attr = val;
        SetSemiTrans(packet, 1);
    }
    object->flags = (uint8)(object->flags | 0x20);
    for (idx = 0; idx < 2; ++idx)
    {
        packet = &object->packets[idx];
        packet->p[0].uv.u = effect_uv_origins[EFFECT_UV_PRIMARY].u;
        packet->p[0].uv.v = effect_uv_origins[EFFECT_UV_PRIMARY].v;
        packet->p[1].uv.u = effect_uv_origins[EFFECT_UV_PRIMARY].u + 15;
        packet->p[1].uv.v = effect_uv_origins[EFFECT_UV_PRIMARY].v;
        packet->p[2].uv.u = effect_uv_origins[EFFECT_UV_PRIMARY].u;
        packet->p[2].uv.v = effect_uv_origins[EFFECT_UV_PRIMARY].v + 15;
        packet->p[3].uv.u = effect_uv_origins[EFFECT_UV_PRIMARY].u + 15;
        packet->p[3].uv.v = effect_uv_origins[EFFECT_UV_PRIMARY].v + 15;
    }
    object->geometry = effect_quad_type4;
    object->parameters.animation.frame = (0xFFFFFFFF);
    first = randPSX();
    second = randPSX();
    random = first | (second << 16);
    x = object->pos[0];
    y = object->pos[1];
    object->velocity[1] = (0);
    result = ((sint32)random >> 2) & 127;
    x = x - 63 + (random & 127);
    y = y - 63 + result;
    object->pos[0] = (x);
    z = object->pos[2];
    object->pos[1] = (y);
    object->pos[2] = (z - 63 + (((sint32)random >> 4) & 127));
    return result;
}

static uint32 effect_step_type4(EFFECT_SLOT *object)
{
    POLY_FT4 *prim;
    uint32 frame, buffer, val, velocity, pos;
    FUNCTION_MARKER(0x80070E08, "SLUS_004.02");
    frame = object->parameters.animation.frame + 1;
    object->parameters.animation.frame = (frame);
    if ((sint32)frame >= 16)
        return effect_reset_slot(object);
    buffer = frame_clock.draw_bank;
    val = (uint16)effect_control.texs.pal_ramp[0][frame];
    prim = &object->packets[buffer];
    prim->p[0].attr = val;
    velocity = object->velocity[1];
    pos = object->pos[1];
    velocity += 0x12000;
    object->velocity[1] = (velocity);
    val = pos - (uint32)((sint32)velocity >> 16);
    object->pos[1] = (val);
    return val;
}

static uint32 effect_update_type5(EFFECT_SLOT *object)
{
    uint32 state;
    FUNCTION_MARKER(0x80070EA0, "SLUS_004.02");
    state = object->phase;
    if (!state)
        effect_init_type5(object);
    else if (state != 1)
        return 1;
    return effect_step_type5(object);
}

static uint32 effect_init_type5(EFFECT_SLOT *object)
{
    uint32 state, flags, idx, val, first, second, random, x, z;
    POLY_FT4 *packet;
    FUNCTION_MARKER(0x80070EF4, "SLUS_004.02");
    state = object->phase;
    flags = object->flags;
    object->phase = (uint8)(state + 1);
    object->flags = (uint8)(flags | 0x40);
    for (idx = 0; idx < 2; ++idx)
    {
        packet = &object->packets[idx];
        SetPolyFT4(packet);
        packet->rgbc.r = 128;
        packet->rgbc.g = 128;
        packet->rgbc.b = 128;
        val = (uint16)effect_control.texs.tex_page[0];
        packet->p[1].attr = val;
        val = (uint16)effect_control.texs.pal[1];
        packet->p[0].attr = val;
        SetSemiTrans(packet, 1);
    }
    for (idx = 0; idx < 2; ++idx)
    {
        packet = &object->packets[idx];
        packet->p[0].uv.u = effect_uv_origins[EFFECT_UV_PRIMARY].u;
        packet->p[0].uv.v = effect_uv_origins[EFFECT_UV_PRIMARY].v;
        packet->p[1].uv.u = effect_uv_origins[EFFECT_UV_PRIMARY].u + 15;
        packet->p[1].uv.v = effect_uv_origins[EFFECT_UV_PRIMARY].v;
        packet->p[2].uv.u = effect_uv_origins[EFFECT_UV_PRIMARY].u;
        packet->p[2].uv.v = effect_uv_origins[EFFECT_UV_PRIMARY].v + 15;
        packet->p[3].uv.u = effect_uv_origins[EFFECT_UV_PRIMARY].u + 15;
        packet->p[3].uv.v = effect_uv_origins[EFFECT_UV_PRIMARY].v + 15;
    }
    object->geometry = effect_quad_type5;
    object->parameters.animation.frame = (0xFFFFFFFF);
    object->velocity[1] = (0);
    first = randPSX();
    second = randPSX();
    random = first | (second << 16);
    x = object->pos[0];
    z = object->pos[2];
    x = x - 127 + (random & 255);
    z = z - 127 + (((sint32)random >> 4) & 255);
    object->pos[0] = (x);
    object->pos[2] = (z);
    return z;
}

static uint32 effect_step_type5(EFFECT_SLOT *object)
{
    POLY_FT4 *prim;
    uint32 frame, buffer, val, velocity, pos;
    FUNCTION_MARKER(0x80071110, "SLUS_004.02");
    frame = object->parameters.animation.frame + 1;
    object->parameters.animation.frame = (frame);
    if ((sint32)frame >= 32)
        return effect_reset_slot(object);
    frame = ((sint32)frame >> 1);
    buffer = frame_clock.draw_bank;
    val = (uint16)effect_control.texs.pal_ramp[0][frame];
    prim = &object->packets[buffer];
    prim->p[0].attr = val;
    velocity = object->velocity[1];
    pos = object->pos[1];
    velocity += 0x12000;
    object->velocity[1] = (velocity);
    val = pos - (uint32)((sint32)velocity >> 16);
    object->pos[1] = (val);
    return val;
}

static uint32 effect_update_type6(EFFECT_SLOT *object)
{
    const uint8 *script_header;
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 slot, code, flags, owner, buffer, state, x, y, z, vx, vy, vz, active, random, factor, threshold, result;
    EFFECT_SLOT *child;
    sint32 frame;
    FUNCTION_MARKER(0x800711AC, "SLUS_004.02");
    if (object->phase && object->parameters.projectile.attached)
    {
        slot = ((object->flags & 0x10) ? 0 : 1);
        animation = actor_motion_animation_rec(&actor_motion.playback[slot].animation);
        script_header = actor_motion_script_view(animation_resource_payload_input(&actor_motion.playback[slot].animation, animation_record_field(animation, special_script)), 1);
        XASSERT(script_header != NULL);
        code = script_header[0];
        result = 1;
        if (code == 24)
        {
            frame = (sint16)actor_motion.playback[slot].frame;
            result = frame < animation_record_field(animation, attack_first_frame);
        }
        if (result)
            object->parameters.projectile.attached = (0);
        owner = object->flags & 0x10;
        buffer = frame_clock.draw_bank;
        if (owner ? buffer != 0 : buffer == 0)
        {
            x = object->pos[0];
            y = object->pos[1];
            z = object->pos[2];
            object->prev_pos[0] = (x);
            object->prev_pos[1] = (y);
            object->prev_pos[2] = (z);
        }
    }
    state = object->phase;
    switch (state)
    {
        case 0:
            effect_init_type6(object);
            effect_step_type6_phase1(object);
            break;
        case 1:
            effect_step_type6_phase1(object);
            break;
        case 2:
            effect_step_type6_phase2(object);
            break;
        case 3:
            effect_step_type6_phase3(object);
            break;
        default:
            break;
    }
    vx = ((sint16)(object->velocity[0] >> 16));
    x = object->pos[0];
    vy = ((sint16)(object->velocity[1] >> 16));
    vz = ((sint16)(object->velocity[2] >> 16));
    object->pos[0] = (x + vx);
    y = object->pos[1];
    z = object->pos[2];
    object->pos[1] = (y + vy);
    object->pos[2] = (z + vz);
    if (((sint32)object->pos[1]) >= -215)
    {
        object->pos[1] = (uint32)(-216);
        object->angles[0] = (uint16)0;
        object->velocity[1] = (0);
        effect_compute_horizontal_velocity(object);
    }
    flags = object->flags;
    active = object->parameters.projectile.attached;
    object->flags = (uint8)(flags & 0xFD);
    if (active)
    {
        buffer = frame_clock.draw_bank;
        if ((flags & 0x10) ? buffer == 0 : buffer != 0)
            object->flags = (uint8)((flags & 0xFD) | 2);
    }
    random = randPSX();
    factor = 80 - (uint32)(sint16)effect_control.updated_count;
    threshold = (factor * 15) << 14;
    threshold = (uint32)((sint32)threshold / 80000) << 2;
    if ((sint32)random < (sint32)threshold)
    {
        child = effect_allocate(7);
        if (child)
        {
            child->pos[0] = (object->pos[0]);
            child->pos[1] = (object->pos[1]);
            child->pos[2] = (object->pos[2]);
            child->angles[0] = (object->angles[0]);
            child->angles[1] = (object->angles[1]);
        }
    }
    else if (object->pos[1] == (uint32)-216 && object->parameters.projectile.attached)
    {
        threshold = (factor * 9) << 14;
        threshold = (uint32)((sint32)threshold / 80000) << 2;
        random = randPSX();
        if ((sint32)random < (sint32)threshold)
        {
            child = effect_allocate(9);
            if (child)
            {
                child->pos[0] = (object->pos[0]);
                child->pos[2] = (object->pos[2]);
            }
        }
    }
    result = (uint32)object->phase - 1 < 2;
    if (result)
    {
        result = ((sint32)random >> 8) & 15;
        if (!result)
            return actor_render_start_light_pulse(object->pos, actor_light_pulse_orange);
    }
    return result;
}

static uint32 effect_update_type7(EFFECT_SLOT *event)
{
    uint32 state, val, x, y, z, vx, vy, vz;
    FUNCTION_MARKER(0x80071A24, "SLUS_004.02");
    state = event->phase;
    if (!state)
    {
        effect_init_type7(event);
        effect_step_type7_phase1(event);
    }
    else if (state == 1)
    {
        effect_step_type7_phase1(event);
    }
    else if (state == 2)
    {
        effect_step_type7_phase2(event);
    }
    val = event->velocity[1];
    event->velocity[1] = (val - 196608);
    vx = ((sint16)(event->velocity[0] >> 16));
    x = event->pos[0];
    vy = ((sint16)(event->velocity[1] >> 16));
    vz = ((sint16)(event->velocity[2] >> 16));
    event->pos[0] = (x + vx);
    y = event->pos[1];
    z = event->pos[2];
    event->pos[1] = (y + vy);
    event->pos[2] = (z + vz);
    val = event->pos[1];
    if ((sint32)val >= 0)
        return effect_reset_slot(event);
    return val;
}

static uint32 effect_update_type8(EFFECT_SLOT *event)
{
    const uint8 *script_header;
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 flags, slot, code, state, x, y, z, vx, vy, vz, threshold, random, result;
    EFFECT_SLOT *child;
    sint32 frame;
    FUNCTION_MARKER(0x80071E5C, "SLUS_004.02");
    flags = event->flags;
    if (flags & 2)
    {
        if (round_state.replay_state)
        {
            if (flags & 0x10)
            {
                if (effect_control.replay_side_mask & 8)
                    return effect_reset_slot(event);
            }
            else
            {
                if (effect_control.replay_side_mask & 0x10)
                    return effect_reset_slot(event);
                flags = event->flags;
            }
        }
        else
        {
            slot = ((event->flags & 0x10) ? 0 : 1);
            animation = actor_motion_animation_rec(&actor_motion.playback[slot].animation);
            script_header = actor_motion_script_view(animation_resource_payload_input(&actor_motion.playback[slot].animation, animation_record_field(animation, special_script)), 1);
            XASSERT(script_header != NULL);
            code = script_header[0];
            result = 1;
            if (code == 26)
            {
                frame = (sint16)actor_motion.playback[slot].frame;
                result = frame < animation_record_field(animation, attack_first_frame);
            }
            if (result)
                event->flags = (uint8)(event->flags & 0xFD);
            flags = event->flags;
        }
        if ((flags & 2) && (uint32)event->phase - 1 < 2)
        {
            slot = ((flags & 0x10) ? 1 : 0);
            if (actor_combat[slot].hit)
                return effect_reset_slot(event);
            if (actor_combat[slot].guarded)
                event->phase = (uint8)3;
        }
    }
    state = event->phase;
    switch (state)
    {
        case 0:
            effect_init_type8(event);
            effect_step_type8_phase1(event);
            break;
        case 1:
            effect_step_type8_phase1(event);
            break;
        case 2:
            effect_step_type8_phase2(event);
            break;
        case 3:
            effect_advance_type8_phase(event);
            effect_step_type8_phase4(event);
            break;
        case 4:
            effect_step_type8_phase4(event);
            break;
        default:
            break;
    }
    x = event->pos[0];
    y = event->pos[1];
    z = event->pos[2];
    event->prev_pos[0] = (x);
    event->prev_pos[1] = (y);
    event->prev_pos[2] = (z);
    vx = ((sint16)(event->velocity[0] >> 16));
    x = event->pos[0];
    vy = ((sint16)(event->velocity[1] >> 16));
    vz = ((sint16)(event->velocity[2] >> 16));
    event->pos[0] = (x + vx);
    y = event->pos[1];
    z = event->pos[2];
    event->pos[1] = (y + vy);
    event->pos[2] = (z + vz);
    if (((sint32)event->pos[1]) >= -215)
    {
        event->pos[1] = (uint32)(-216);
        event->angles[0] = (uint16)0;
        event->velocity[1] = (0);
        effect_compute_horizontal_velocity(event);
    }
    threshold = ((80 - (uint32)(sint16)effect_control.updated_count) * 15) << 14;
    threshold = (uint32)((sint32)threshold / 80000) << 2;
    random = randPSX();
    if ((sint32)random < (sint32)threshold)
    {
        child = effect_allocate(7);
        if (child)
        {
            child->pos[0] = (event->pos[0]);
            child->pos[1] = (event->pos[1]);
            child->pos[2] = (event->pos[2]);
            child->angles[0] = (event->angles[0]);
            child->angles[1] = (event->angles[1]);
        }
    }
    result = ((sint32)random >> 8) & 15;
    if (!result)
        return actor_render_start_light_pulse(event->pos, actor_light_pulse_orange);
    return result;
}

static uint32 effect_update_type9(EFFECT_SLOT *object)
{
    uint32 state, scaled, threshold, result, val;
    EFFECT_SLOT *created;
    sint32 level;
    FUNCTION_MARKER(0x800725EC, "SLUS_004.02");
    state = object->phase;
    if (!state)
    {
        effect_init_type9(object);
        effect_step_type9_phase1(object);
    }
    else if (state == 1)
    {
        effect_step_type9_phase1(object);
    }
    else if (state == 2)
    {
        effect_step_type9_phase2(object);
    }
    level = (sint16)effect_control.updated_count;
    scaled = ((80 - (uint32)level) * 10) << 14;
    threshold = (uint32)((sint32)scaled / 80000) << 2;
    result = randPSX() < (sint32)threshold;
    if (result)
    {
        created = effect_allocate(7);
        result = 0xFFFFFFFF;
        if (created)
        {
            created->pos[0] = (object->pos[0]);
            created->pos[1] = (object->pos[1]);
            val = object->pos[2];
            result = 1024;
            created->angles[0] = (uint16)1024;
            created->angles[1] = (uint16)0;
            created->pos[2] = (val);
        }
    }
    return result;
}

static uint32 effect_update_type10(EFFECT_SLOT *event)
{
    const uint8 *script_header;
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 kind, slot, script, clear, state, x, y, z, dx, dy, dz, result;
    sint32 frame;
    FUNCTION_MARKER(0x800729FC, "SLUS_004.02");
    if (event->flags & 2)
    {
        kind = event->parameters.spr.alternate ? 28 : 25;
        slot = ((event->flags & 0x10) ? 0 : 1);
        animation = actor_motion_animation_rec(&actor_motion.playback[slot].animation);
        script = animation_record_field(animation, special_script);
        script_header = actor_motion_script_view(animation_resource_payload_input(&actor_motion.playback[slot].animation, script), 1);
        XASSERT(script_header != NULL);
        clear = script_header[0] != kind;
        if (!clear)
        {
            frame = (sint16)actor_motion.playback[slot].frame;
            clear = frame < (sint32)animation_record_field(animation, attack_first_frame);
        }
        if (clear)
            event->flags = (uint8)(event->flags & 0xFD);
    }
    state = event->phase;
    if (state == 0)
    {
        effect_init_type10(event);
        effect_step_type10(event);
    }
    else if (state == 1)
        effect_step_type10(event);
    y = event->pos[1];
    x = event->pos[0];
    z = event->pos[2];
    event->prev_pos[1] = (y);
    event->prev_pos[0] = (x);
    event->prev_pos[2] = (z);
    dx = ((sint16)(event->velocity[0] >> 16));
    x = event->pos[0];
    dy = ((sint16)(event->velocity[1] >> 16));
    dz = ((sint16)(event->velocity[2] >> 16));
    event->pos[0] = (x + dx);
    y = event->pos[1];
    z = event->pos[2];
    result = y + dy;
    event->pos[1] = (result);
    event->pos[2] = (z + dz);
    return result;
}

static uint32 effect_update_type11(EFFECT_SLOT *event, uint32 light_pulse_phase)
{
    uint32 state;
    uint32 val;

    FUNCTION_MARKER(0x80072E74, "SLUS_004.02");
    state = event->phase;
    switch (state)
    {
        case 0:
            effect_init_type11(event);
            goto update_attached_effect;
        case 1:
        update_attached_effect:
            effect_step_type11_phase1(event);
            break;
        case 2:
            effect_step_type11_phase2(event);
            break;
        case 3:
            effect_step_type11_phase3(event);
            break;
        default:
            break;
    }
    state = event->phase;
    if (state != 1)
        return 1;
    val = light_pulse_phase & 15;
    if (val)
        return val;
    return actor_render_start_light_pulse(event->pos, actor_light_pulse_orange);
}

static uint32 effect_update_type12(EFFECT_SLOT *object)
{
    uint32 state;
    FUNCTION_MARKER(0x800734B4, "SLUS_004.02");
    state = object->phase;
    if (!state)
        effect_init_type12(object);
    else if (state != 1)
        return 1;
    return effect_step_type12(object);
}

static uint32 effect_init_type12(EFFECT_SLOT *object)
{
    uint32 state, flags, idx, val, first, second, random, x, y, result;
    POLY_FT4 *packet;
    sint32 delta_x, delta_y;
    FUNCTION_MARKER(0x80073508, "SLUS_004.02");
    state = object->phase;
    flags = object->flags;
    object->phase = (uint8)(state + 1);
    object->flags = (uint8)(flags | 0x40);
    for (idx = 0; idx < 2; ++idx)
    {
        packet = &object->packets[idx];
        SetPolyFT4(packet);
        packet->rgbc.r = 128;
        packet->rgbc.g = 128;
        packet->rgbc.b = 128;
        val = (uint16)effect_control.texs.tex_page[0];
        packet->p[1].attr = val;
        val = (uint16)effect_control.texs.pal[1];
        packet->p[0].attr = val;
        SetSemiTrans(packet, 1);
    }
    for (idx = 0; idx < 2; ++idx)
    {
        packet = &object->packets[idx];
        packet->p[0].uv.u = effect_uv_origins[EFFECT_UV_PRIMARY].u;
        packet->p[0].uv.v = effect_uv_origins[EFFECT_UV_PRIMARY].v;
        packet->p[1].uv.u = effect_uv_origins[EFFECT_UV_PRIMARY].u + 15;
        packet->p[1].uv.v = effect_uv_origins[EFFECT_UV_PRIMARY].v;
        packet->p[2].uv.u = effect_uv_origins[EFFECT_UV_PRIMARY].u;
        packet->p[2].uv.v = effect_uv_origins[EFFECT_UV_PRIMARY].v + 15;
        packet->p[3].uv.u = effect_uv_origins[EFFECT_UV_PRIMARY].u + 15;
        packet->p[3].uv.v = effect_uv_origins[EFFECT_UV_PRIMARY].v + 15;
    }
    object->geometry = effect_quad_type12;
    first = randPSX();
    second = randPSX();
    random = first | (second << 16);
    delta_x = ((sint32)(random & 2047) - 1023) * 2 / 3;
    object->parameters.burst.duration = ((((sint32)random >> 4) & 31) + 10);
    delta_y = ((((sint32)random >> 2) & 2047) - 1023) * 2 / 3;
    object->parameters.burst.start_scale = (((sint32)random >> 6) & 511);
    x = object->angles[0];
    object->parameters.burst.age = (0);
    object->parameters.burst.end_scale = ((((sint32)random >> 8) & 511) + 1664);
    object->angles[0] = (uint16)(x + (uint32)delta_x);
    y = object->angles[1];
    result = y + (uint32)delta_y;
    object->angles[1] = (uint16)result;
    return result;
}

static uint32 effect_step_type12(EFFECT_SLOT *event)
{
    POLY_FT4 *prim;
    uint32 counter, limit, numerator, quotient, bank, color, factor, start, end;
    uint32 x, y, z, dx, dy, dz;
    FUNCTION_MARKER(0x80073778, "SLUS_004.02");
    counter = event->parameters.burst.age + 1;
    limit = event->parameters.burst.duration;
    event->parameters.burst.age = (counter);
    if ((sint32)counter >= (sint32)limit)
        return effect_reset_slot(event);
    numerator = counter << 4;
    quotient = limit ? (uint32)((sint64)(sint32)numerator / (sint32)limit) : ((sint32)numerator < 0 ? 1 : 0xFFFFFFFF);
    bank = frame_clock.draw_bank;
    color = (uint16)effect_control.texs.pal_ramp[0][quotient];
    prim = &event->packets[bank];
    prim->p[0].attr = (uint16)color;
    counter = event->parameters.burst.age;
    limit = event->parameters.burst.duration;
    numerator = (counter << 10) - counter;
    quotient = limit ? (uint32)((sint64)(sint32)numerator / (sint32)limit) : ((sint32)numerator < 0 ? 1 : 0xFFFFFFFF);
    factor = rcos((quotient & 0x3FF));
    end = event->parameters.burst.end_scale;
    start = event->parameters.burst.start_scale;
    factor = (factor << 2) + 0x2000;
    factor = (end - start) * factor;
    start = ((uint16)event->parameters.burst.start_scale);
    event->mag = ((uint16)(start + (uint32)((sint32)factor >> 15)));
    effect_compute_velocity(event);
    dx = (sint32)((sint16)(event->velocity[0] >> 16));
    x = event->pos[0];
    dy = (sint32)((sint16)(event->velocity[1] >> 16));
    dz = (sint32)((sint16)(event->velocity[2] >> 16));
    event->pos[0] = (x + dx);
    y = event->pos[1];
    z = event->pos[2];
    event->pos[1] = (y + dy);
    event->pos[2] = (z + dz);
    y = event->pos[1];
    if ((sint32)y >= 0)
        return effect_reset_slot(event);
    return y;
}

static uint32 effect_update_type13(EFFECT_SLOT *object)
{
    uint32 state;
    FUNCTION_MARKER(0x800738AC, "SLUS_004.02");
    state = object->phase;
    if (!state)
        effect_init_type13(object);
    else if (state != 1)
        return 1;
    return effect_step_type13(object);
}

static uint32 effect_init_type13(EFFECT_SLOT *object)
{
    uint32 state, flags, idx, val, first, second, random, x, y, z, angle_x, angle_y, size, result;
    POLY_FT4 *packet;
    FUNCTION_MARKER(0x80073900, "SLUS_004.02");
    state = object->phase;
    flags = object->flags;
    object->phase = (uint8)(state + 1);
    object->flags = (uint8)(flags | 0x40);
    for (idx = 0; idx < 2; ++idx)
    {
        packet = &object->packets[idx];
        SetPolyFT4(packet);
        packet->rgbc.r = 128;
        packet->rgbc.g = 128;
        packet->rgbc.b = 128;
        val = (uint16)effect_control.texs.tex_page[0];
        packet->p[1].attr = val;
        val = (uint16)effect_control.texs.pal[1];
        packet->p[0].attr = val;
        SetSemiTrans(packet, 1);
    }
    for (idx = 0; idx < 2; ++idx)
    {
        packet = &object->packets[idx];
        packet->p[0].uv.u = effect_uv_origins[EFFECT_UV_PRIMARY].u;
        packet->p[0].uv.v = effect_uv_origins[EFFECT_UV_PRIMARY].v;
        packet->p[1].uv.u = effect_uv_origins[EFFECT_UV_PRIMARY].u + 15;
        packet->p[1].uv.v = effect_uv_origins[EFFECT_UV_PRIMARY].v;
        packet->p[2].uv.u = effect_uv_origins[EFFECT_UV_PRIMARY].u;
        packet->p[2].uv.v = effect_uv_origins[EFFECT_UV_PRIMARY].v + 15;
        packet->p[3].uv.u = effect_uv_origins[EFFECT_UV_PRIMARY].u + 15;
        packet->p[3].uv.v = effect_uv_origins[EFFECT_UV_PRIMARY].v + 15;
    }
    object->geometry = effect_quad_type12;
    first = randPSX();
    second = randPSX();
    random = first | (second << 16);
    size = 5 * (((sint32)random >> 12) & 2047) / 4;
    x = object->pos[0];
    y = object->pos[1];
    object->parameters.burst.duration = ((((sint32)random >> 10) & 31) + 20);
    object->parameters.burst.age = (0);
    object->pos[0] = (x - 127 + (random & 255));
    z = object->pos[2];
    object->pos[1] = (y - 127 + (((sint32)random >> 2) & 255));
    angle_x = object->angles[0] - 63 + (((sint32)random >> 6) & 127);
    object->pos[2] = (z - 127 + (((sint32)random >> 4) & 255));
    angle_y = object->angles[1] - 63 + (((sint32)random >> 8) & 127);
    object->angles[0] = (uint16)angle_x;
    object->angles[1] = (uint16)angle_y;
    object->mag = (uint16)size;
    effect_compute_velocity(object);
    val = object->velocity[0];
    x = object->pos[0];
    result = object->velocity[1];
    object->pos[0] = (x + ((sint32)val >> 13));
    y = object->pos[1];
    val = object->velocity[2];
    object->pos[1] = (y + ((sint32)result >> 13));
    z = object->pos[2];
    result = (sint32)val >> 13;
    object->pos[2] = (z + result);
    return result;
}

static uint32 effect_step_type13(EFFECT_SLOT *object)
{
    POLY_FT4 *prim;
    uint32 frame, duration, numerator, idx, buffer, val;
    uint32 dx, dy, dz, x, y, z;
    FUNCTION_MARKER(0x80073BD0, "SLUS_004.02");
    frame = object->parameters.burst.age;
    duration = object->parameters.burst.duration;
    frame += 1;
    object->parameters.burst.age = (frame);
    if ((sint32)frame >= (sint32)duration)
        return effect_reset_slot(object);
    numerator = frame << 4;
    idx = duration ? (uint32)((sint64)(sint32)numerator / (sint32)duration) : ((sint32)numerator < 0 ? 1 : 0xFFFFFFFF);
    buffer = frame_clock.draw_bank;
    val = (uint16)effect_control.texs.pal_ramp[0][idx];
    prim = &object->packets[buffer];
    prim->p[0].attr = val;
    dx = ((sint16)(object->velocity[0] >> 16));
    x = object->pos[0];
    dy = ((sint16)(object->velocity[1] >> 16));
    dz = ((sint16)(object->velocity[2] >> 16));
    object->pos[0] = (x + dx);
    y = object->pos[1];
    z = object->pos[2];
    object->pos[1] = (y + dy);
    object->pos[2] = (z + dz);
    val = object->pos[1];
    if ((sint32)val >= 0)
        return effect_reset_slot(object);
    return val;
}

static uint32 effect_update_type15(EFFECT_SLOT *object)
{
    uint32 context;
    ACTOR_RESOURCE_INPUT context_input;
    const BALL_EFFECT_RESOURCE_WIRE *context_wire;
    const BALL_KINEMATICS *motion;
    uint32 random;
    uint32 second_random;
    uint32 kind;
    uint32 phase;
    uint32 x;
    uint32 y;
    uint32 z;
    uint32 velocity;
    uint32 pos;
    uint32 state;
    uint32 variant;
    uint32 shift;
    uint32 mask;
    uint32 flags;

    FUNCTION_MARKER(0x80073C90, "SLUS_004.02");
    context = ball_legacy_arena_base();
    context_input = work_memory.mode_state;
    context_wire = context ? (const BALL_EFFECT_RESOURCE_WIRE *)context_input.data : &work_unallocated_carry.ball_effect;
    motion = work_memory.mode_state_kind == WORK_MODE_STORAGE_BALL ? &ball_control.motion : NULL;
    random = randPSX();
    second_random = randPSX();
    random |= second_random << 16;
    kind = object->parameters.ball.mode;
    if (kind == 0)
    {
        phase = object->phase;
        if (phase == 0)
            effect_init_type15(object);
        if (phase == 0 || phase == 1)
            effect_step_type15_variant0(object);
    }
    else if (kind == 1)
    {
        phase = object->phase;
        if (phase == 0)
            effect_init_type15(object);
        if (phase == 0 || phase == 1)
            effect_step_type15_variant1_phase1(object);
        else if (phase == 2)
            effect_step_type15_variant1_phase2(object);
    }
    x = object->pos[0];
    y = object->pos[1];
    z = object->pos[2];
    object->prev_pos[2] = (z);
    object->prev_pos[0] = (x);
    object->prev_pos[1] = (y);
    velocity = (motion ? motion->velocity[0] : context_wire->velocity[0]);
    pos = (motion ? motion->pos[0] : context_wire->pos[0]);
    object->pos[0] = (pos + (uint32)((sint32)velocity >> 8));
    velocity = (motion ? motion->velocity[1] : context_wire->velocity[1]);
    pos = (motion ? motion->pos[1] : context_wire->pos[1]);
    object->pos[1] = (pos + (uint32)((sint32)velocity >> 8));
    velocity = (motion ? motion->velocity[2] : context_wire->velocity[2]);
    pos = (motion ? motion->pos[2] : context_wire->pos[2]);
    object->pos[2] = (pos + (uint32)((sint32)velocity >> 8));
    state = motion ? ball_shared_resource_fields()->appearance : context_wire->appearance;
    if (state == 5)
        return 5;
    if (state == 8)
        return 8;
    kind = object->parameters.ball.mode;
    if (kind != 0 && kind != 1)
        return random & 15;
    if (kind == 0)
    {
        if (!(random & 15))
            actor_render_start_light_pulse(object->pos, actor_light_pulse_b);
        variant = object->parameters.ball.variant;
        state = motion ? ball_shared_resource_fields()->appearance : context_wire->appearance;
        if (variant == 0)
        {
            if (state == 6)
                return 6;
        }
        else if (state == 7)
        {
            return 7;
        }
    }
    else
    {
        if (!(random & 15))
            actor_render_start_light_pulse(object->pos, actor_light_pulse_orange);
        state = motion ? ball_shared_resource_fields()->appearance : context_wire->appearance;
        if (state == 9)
            return 9;
    }
    shift = object->parameters.ball.mode;
    variant = object->parameters.ball.variant;
    shift = (shift << 1) + variant;
    mask = (kind ? kind : 1u) << (shift & 31);
    flags = mask ? 0 : ball_control.active_effect_mask & 1;
    ball_control.active_effect_mask = (uint8)flags;
    return effect_reset_slot(object);
}

static uint32 effect_update_type16(EFFECT_SLOT *object)
{
    uint32 state;
    FUNCTION_MARKER(0x8007444C, "SLUS_004.02");
    state = object->phase;
    if (!state)
        object->phase = (uint8)1;
    else if (state == 1)
        return effect_step_type16(object);
    return 1;
}

static uint32 effect_update_type17(EFFECT_SLOT *object)
{
    uint32 timer, accelerated, state;
    FUNCTION_MARKER(0x800744E0, "SLUS_004.02");
    if (object->phase)
    {
        timer = object->parameters.sound.timer;
        accelerated = round_state.replay_state;
        object->parameters.sound.timer = (timer - 1);
        if (accelerated)
            object->parameters.sound.timer = (timer - 2);
    }
    state = object->phase;
    if (!state)
        return effect_init_type17(object);
    if (state == 1)
        return effect_step_type17_phase1(object);
    if (state == 2)
        return effect_step_type17_phase2(object);
    return 2;
}

static uint32 effect_update_type18(EFFECT_SLOT *object)
{
    uint32 state;
    FUNCTION_MARKER(0x80074668, "SLUS_004.02");
    state = object->phase;
    if (!state)
        return effect_init_type18(object);
    if (state == 1 || state == 2)
        return effect_step_type17(object);
    if (state == 3)
        return effect_reset_slot(object);
    return 3;
}

static uint32 effect_update_type19(EFFECT_SLOT *object)
{
    const uint8 *script_header;
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 slot, metadata, state, end;
    sint32 frame;
    FUNCTION_MARKER(0x800747EC, "SLUS_004.02");
    slot = ((object->flags & 0x10) ? 0 : 1);
    animation = actor_motion_animation_rec(&actor_motion.playback[slot].animation);
    metadata = animation_record_field(animation, special_script);
    script_header = actor_motion_script_view(animation_resource_payload_input(&actor_motion.playback[slot].animation, metadata), 1);
    XASSERT(script_header != NULL);
    if (script_header[0] != 27)
        return effect_reset_slot(object);
    frame = (sint16)actor_motion.playback[slot].frame;
    end = animation_record_field(animation, attack_first_frame);
    if (frame < (sint32)end)
        return effect_reset_slot(object);
    state = object->phase;
    if (!state)
        effect_init_type19(object);
    else if (state != 1)
        return 1;
    return effect_step_type19(object);
}

static uint32 effect_update_type20(EFFECT_SLOT *event)
{
    const uint8 *script_header;
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 slot, flags, x, y, z, state;
    sint32 frame;
    FUNCTION_MARKER(0x80074A30, "SLUS_004.02");
    if (event->flags & 2)
    {
        flags = event->flags;
        slot = ((flags & 0x10) ? 0 : 1);
        animation = actor_motion_animation_rec(&actor_motion.playback[slot].animation);
        script_header = actor_motion_script_view(animation_resource_payload_input(&actor_motion.playback[slot].animation, animation_record_field(animation, special_script)), 1);
        XASSERT(script_header != NULL);
        if (script_header[0] != 27)
        {
            flags = event->flags;
            event->flags = (uint8)(flags & 0xFD);
        }
        else
        {
            frame = (sint16)actor_motion.playback[slot].frame;
            if (frame < animation_record_field(animation, attack_first_frame))
            {
                flags = event->flags;
                event->flags = (uint8)(flags & 0xFD);
            }
        }
    }
    x = event->pos[0];
    y = event->pos[1];
    z = event->pos[2];
    state = event->phase;
    event->prev_pos[0] = (x);
    event->prev_pos[1] = (y);
    event->prev_pos[2] = (z);
    if (!state)
    {
        effect_init_type20(event);
        return effect_step_type20(event);
    }
    if (state == 1)
        return effect_step_type20(event);
    return 1;
}

uint32 effects_reset(void)
{
    FUNCTION_MARKER(0x8006E614, "SLUS_004.02");
    effects_reset_pool();
    effect_control.replay_reset_done = 0;
    effect_control.finish_reset_done = 0;
    effect_control.seg_count[EFFECT_SIDE_PRIMARY] = 0;
    effect_control.seg_count[EFFECT_SIDE_SECONDARY] = 0;
    actor_routing[0].back_color_override = (uint8)0;
    actor_routing[1].back_color_override = (uint8)0;
    actor_routing[2].back_color_override = (uint8)0;
    effect_control.actor_emission_mask[EFFECT_SIDE_PRIMARY] = 0;
    effect_control.actor_emission_mask[EFFECT_SIDE_SECONDARY] = 0;
    effect_spawn_attached(6);
    effect_spawn_attached(10);
    effect_spawn_attached(14);
    effect_spawn_attached(17);
    effect_spawn_attached(0x8006);
    effect_spawn_attached(0x800A);
    effect_spawn_attached(0x800E);
    return effect_spawn_attached(0x8011);
}

static uint32 effect_spawn_attached(uint32 val)
{
    EFFECT_SLOT *object;
    FUNCTION_MARKER(0x8006E958, "SLUS_004.02");
    object = effect_allocate(3);
    if (!object)
        return 0xFFFFFFFF;
    object->parameters.attached.bone = (val);
    return 3;
}

uint32 effects_emit_animation(const ACTOR_IDENTITY *actor, uint32 enabled)
{
    const uint8 *script_header;
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 sequence, category, flag;
    sint32 frame;
    FUNCTION_MARKER(0x8006F0F4, "SLUS_004.02");
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    sequence = animation_record_field(animation, special_script);
    script_header = actor_motion_script_view(animation_resource_payload_input(&motion_playback_actor->animation, sequence), 1);
    if (!enabled)
        return 0x800A0000;
    flag = effect_control.finish_reset_done;
    if (flag)
        return flag;
    XASSERT(script_header != NULL);
    category = script_header[0] - 24;
    if (category >= 5)
        return 0;
    frame = (sint16)motion_playback_actor->frame;
    if (frame < animation_record_field(animation, attack_first_frame))
        return 1;
    if (animation_record_field(animation, attack_last_frame) < frame)
        return 0x80020000;
    switch (category)
    {
        case 0:
            return effects_spawn_type6(actor);
        case 1:
            return effects_spawn_type10(actor, 0);
        case 2:
            return effects_spawn_type8(actor);
        case 3:
            return effects_spawn_type19(actor);
        default:
            return effects_spawn_type10(actor, 1);
    }
}

static uint32 effects_update_actor_masks(void)
{
    const uint8 *script_header;
    uint32 slot;
    uint32 *dst;
    ACTOR_ANIMATION_REFERENCE saved_animation;
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 commands;
    uint32 codes[4];
    uint32 row;
    uint32 idx;
    uint32 bit;
    uint32 val;
    uint32 enabled;
    sint32 frame;
    uint32 end;
    FUNCTION_MARKER(0x8006F2F0, "SLUS_004.02");
    effect_control.actor_emission_mask[EFFECT_SIDE_PRIMARY] = 0;
    effect_control.actor_emission_mask[EFFECT_SIDE_SECONDARY] = 0;
    for (row = 0; row < 2; ++row)
    {
        slot = row;
        dst = &effect_control.actor_emission_mask[row];
        enabled = (sint16)actor_combat[slot].counter_window_ticks;
        saved_animation = actor_motion.playback[slot].animation;
        if (!replay_update_auxiliary_byte((row ? REPLAY_TRACK_OTHER : REPLAY_TRACK_FIRST), enabled))
            continue;
        slot = row;
        if ((sint16)actor_identity[slot].character == 17)
        {
            val = *dst;
            *dst = val | 0x440;
            continue;
        }
        animation = actor_motion_animation_rec(&actor_motion.playback[slot].animation);
        commands = animation_record_field(animation, special_script);
        script_header = actor_motion_script_view(animation_resource_payload_input(&actor_motion.playback[slot].animation, commands), 4);
        XASSERT(script_header != NULL);
        codes[0] = script_header[0];
        codes[1] = script_header[1];
        codes[2] = script_header[2];
        codes[3] = script_header[3];
        if (!(codes[0] + codes[1] + codes[2] + codes[3]))
        {
            val = *dst;
            *dst = val | 0x440;
            continue;
        }
        frame = (sint16)actor_motion.playback[slot].frame;
        const ACTOR_ANIMATION_RECORD *saved_rec = actor_motion_animation_rec(&saved_animation);
        end = animation_record_field(saved_rec, attack_last_frame);
        if (frame > (sint32)end)
            continue;
        codes[1] = script_header[1];
        codes[2] = script_header[2];
        codes[3] = script_header[3];
        for (idx = 0; idx < 4; ++idx)
        {
            bit = effect_animation_code_bits[codes[idx]];
            if (bit)
            {
                val = *dst;
                val |= (1u << (bit & 31)) | 0x80000000;
                *dst = val;
            }
        }
    }
    return 0;
}

uint32 effects_reset_pool(void)
{
    uint32 base;
    ACTOR_RESOURCE_INPUT storage;
    uint32 idx;
    FUNCTION_MARKER(0x8006F468, "SLUS_004.02");
    storage = work_memory.effects;
    base = storage.address;
    if (!base && !storage.data)
        storage = (ACTOR_RESOURCE_INPUT){work_unallocated_carry.bytes, 0, sizeof(work_unallocated_carry)};
    effect_control.free_list.next = &effect_control.slots[0];
    effect_control.free_list.prev = &effect_control.slots[base ? EFFECT_SLOT_COUNT - 1 : 0];
    effect_control.active_list.next = &effect_control.active_list;
    effect_control.active_list.prev = &effect_control.active_list;
    effect_control.light_pulse_phase = (uint8)(base & 15);
    for (idx = 0; idx < EFFECT_SLOT_COUNT; ++idx)
    {
        EFFECT_SLOT *node = &effect_control.slots[idx];
        uint32 packet_offset = idx * EFFECT_STORAGE_BYTES + 80;
        XASSERT(storage.data != NULL && packet_offset <= storage.size && 2 * sizeof(*node->packets) <= storage.size - packet_offset);
        node->pos = (uint32 *)(storage.data + idx * EFFECT_STORAGE_BYTES + 40);
        node->prev_pos = node->pos + 3;
        node->packets = (POLY_FT4 *)(storage.data + packet_offset);
        node->prev = idx ? &effect_control.slots[idx - 1] : &effect_control.free_list;
        node->next = idx + 1 < EFFECT_SLOT_COUNT ? &effect_control.slots[idx + 1] : &effect_control.free_list;
    }
    return EFFECT_FREE_LIST_HANDLE;
}

static uint32 effect_recycle(EFFECT_SLOT *object)
{
    uint32 flags;
    EFFECT_SLOT *prev;
    EFFECT_SLOT *next;
    EFFECT_SLOT *head;
    FUNCTION_MARKER(0x8006F558, "SLUS_004.02");
    flags = object->flags & 128;
    if (!flags)
        return flags;
    prev = object->prev;
    next = object->next;
    head = effect_control.free_list.prev;
    prev->next = next;
    prev = object->prev;
    next->prev = prev;
    head->next = object;
    object->prev = head;
    object->next = &effect_control.free_list;
    effect_control.free_list.prev = object;
    object->flags = (uint8)0;
    return EFFECT_FREE_LIST_HANDLE;
}

static uint32 effect_init_type0(EFFECT_SLOT *object)
{
    uint32 state;
    FUNCTION_MARKER(0x8006FDB8, "SLUS_004.02");
    state = object->phase;
    object->parameters.cleanup.remaining = (2);
    object->phase = ((uint8)(state + 1));
    return state + 1;
}

static uint32 effect_step_type0(EFFECT_SLOT *object)
{
    uint32 count;
    FUNCTION_MARKER(0x8006FDD0, "SLUS_004.02");
    count = object->parameters.cleanup.remaining - 1;
    object->parameters.cleanup.remaining = (count);
    if ((sint32)count <= 0)
        return effect_recycle(object);
    return count;
}

static uint32 effect_step_type17(EFFECT_SLOT *object)
{
    uint32 timer, accelerated, result, sequence, channel, sound, state;
    FUNCTION_MARKER(0x80074750, "SLUS_004.02");
    timer = object->parameters.sound.timer;
    accelerated = round_state.replay_state;
    object->parameters.sound.timer = (timer - 1);
    if (accelerated)
        object->parameters.sound.timer = (timer - 2);
    result = object->parameters.sound.timer;
    if ((sint32)result >= 0)
        return result;
    sequence = effect_control.voice_sequence;
    channel = object->parameters.sound.channel;
    sequence = (sequence + 1) & 7;
    effect_control.voice_sequence = sequence;
    sound = object->parameters.sound.packed;
    state = object->phase;
    sound = (sound & 0xFFFFC3FF) | (sequence << 10);
    sound_play_effect(channel, sound, state | 0x80);
    result = object->phase;
    object->parameters.sound.timer = (15);
    result += 1;
    object->phase = (uint8)result;
    return result;
}

uint32 effects_spawn_type11(uint32 mode)
{
    uint32 slot, opponent, count = 10, row, flags, val, side_flag;
    EFFECT_SLOT *event;
    FUNCTION_MARKER(0x8006EF60, "SLUS_004.02");
    XASSERT(mode < 3);
    if (mode >= 3)
        return 0xFFFFFFFF;
    pad_queue_animation_rumble(mode, 0);
    slot = mode;
    opponent = actor_routing[slot].reaction_peer;
    if ((sint16)actor_identity[opponent].character == 17)
    {
        count = 1;
        flags = effect_control.replay_side_mask;
        side_flag = 16 >> (mode & 31);
        effect_control.replay_side_mask = (uint8)(flags | side_flag);
    }
    for (row = 0; row < count; ++row)
    {
        event = effect_allocate(11);
        if (!event)
            return 0xFFFFFFFF;
        opponent = actor_routing[slot].reaction_peer;
        if ((sint16)actor_identity[opponent].character == 17)
        {
            flags = event->flags;
            event->flags = ((uint8)(flags | 32));
        }
        event->parameters.tracked.row = (row);
        val = effect_tracked_bones[row];
        flags = event->flags;
        event->parameters.tracked.bone = (val);
        side_flag = 16 >> (mode & 31);
        event->flags = ((uint8)(flags | side_flag));
    }
    return 0;
}

const ACTOR_CONTACT_SEGMENT *effects_get_segs(uint32 side, uint32 idx)
{
    FUNCTION_MARKER(0x8006E51C, "SLUS_004.02");
    return &effect_control.seg[side][idx];
}

uint32 effects_spawn_type1(const EFFECT_BURST_SPAWN *payload)
{
    uint32 row, val;
    EFFECT_SLOT *event;
    FUNCTION_MARKER(0x8006E6B8, "SLUS_004.02");
    for (row = 0; row < 6; ++row)
    {
        event = effect_allocate(1);
        if (!event)
            return 0xFFFFFFFF;
        val = payload->pos[0];
        event->pos[0] = (val);
        val = payload->pos[1];
        event->pos[1] = (val);
        val = payload->pos[2];
        event->pos[2] = (val);
        val = payload->angle[0];
        event->angles[0] = ((uint16)val);
        val = payload->angle[1];
        event->angles[1] = ((uint16)val);
    }
    return 0;
}

uint32 effects_spawn_type2(const EFFECT_BURST_SPAWN *payload)
{
    uint32 row, val;
    EFFECT_SLOT *event;
    FUNCTION_MARKER(0x8006E760, "SLUS_004.02");
    for (row = 0; row < 20; ++row)
    {
        event = effect_allocate(2);
        if (!event)
            return 0xFFFFFFFF;
        val = payload->pos[0];
        event->pos[0] = (val);
        val = payload->pos[1];
        event->pos[1] = (val);
        val = payload->pos[2];
        event->pos[2] = (val);
        val = payload->angle[0];
        event->angles[0] = ((uint16)val);
        val = payload->angle[1];
        event->angles[1] = ((uint16)val);
    }
    return 0;
}

uint32 effects_spawn_type12(const EFFECT_BURST_SPAWN *payload)
{
    uint32 row, val;
    EFFECT_SLOT *event;
    FUNCTION_MARKER(0x8006E808, "SLUS_004.02");
    for (row = 0; row < 6; ++row)
    {
        event = effect_allocate(12);
        if (!event)
            return 0xFFFFFFFF;
        val = payload->pos[0];
        event->pos[0] = (val);
        val = payload->pos[1];
        event->pos[1] = (val);
        val = payload->pos[2];
        event->pos[2] = (val);
        val = payload->angle[0];
        event->angles[0] = ((uint16)val);
        val = payload->angle[1];
        event->angles[1] = ((uint16)val);
    }
    return 0;
}

uint32 effects_spawn_type13(const EFFECT_BURST_SPAWN *payload)
{
    uint32 row, val;
    EFFECT_SLOT *event;
    FUNCTION_MARKER(0x8006E8B0, "SLUS_004.02");
    for (row = 0; row < 20; ++row)
    {
        event = effect_allocate(13);
        if (!event)
            return 0xFFFFFFFF;
        val = payload->pos[0];
        event->pos[0] = (val);
        val = payload->pos[1];
        event->pos[1] = (val);
        val = payload->pos[2];
        event->pos[2] = (val);
        val = payload->angle[0];
        event->angles[0] = ((uint16)val);
        val = payload->angle[1];
        event->angles[1] = ((uint16)val);
    }
    return 0;
}

static uint32 effects_spawn_type6(const ACTOR_IDENTITY *identity_actor)
{
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 frame, row, flag, pos[2][3];
    EFFECT_SLOT *event;
    VECTOR t;
    FUNCTION_MARKER(0x8006E99C, "SLUS_004.02");
    uint32 slot = (uint32)(identity_actor - actor_identity);
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[slot];
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    frame = (sint32)(sint16)motion_playback_actor->frame;
    if (frame == animation_record_field(animation, attack_first_frame))
        pad_queue_animation_rumble(((sint32)identity_actor->side), 3);
    SetRotMatrix(&actor_pose_hierarchy[slot].node[2].world.sdk);
    for (row = 0; row < 2; ++row)
    {
        uint32 side = (sint32)identity_actor->side;
        SVECTOR offset = effect_type6_spawn_offsets[side][row];
        ApplyRotMatrix(&offset, &t);
        pos[row][0] = xport_gte_read_data(9);
        pos[row][1] = xport_gte_read_data(10);
        pos[row][2] = xport_gte_read_data(11);
        pos[row][0] += actor_pose_hierarchy[slot].node[2].world.word[5];
        pos[row][1] += actor_pose_hierarchy[slot].node[2].world.word[6];
        pos[row][2] += actor_pose_hierarchy[slot].node[2].world.word[7];
    }
    event = effect_allocate(6);
    if (event)
    {
        frame = (sint32)identity_actor->side;
        flag = event->flags;
        event->flags = ((uint8)(flag | (frame ? 8 : 16)));
        event->pos[0] = (pos[0][0]);
        event->pos[1] = (pos[0][1]);
        event->pos[2] = (pos[0][2]);
        geometry_vector_angles12(pos[1][0] - pos[0][0], pos[1][1] - pos[0][1], pos[1][2] - pos[0][2], event->angles);
    }
    return actor_render_start_light_pulse(pos[0], actor_light_pulse_orange);
}

static uint32 effects_spawn_type8(const ACTOR_IDENTITY *identity_actor)
{
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 frame, row, flag, pos[2][3];
    EFFECT_SLOT *event;
    VECTOR t;
    FUNCTION_MARKER(0x8006EB28, "SLUS_004.02");
    uint32 slot = (uint32)(identity_actor - actor_identity);
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[slot];
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    frame = (sint32)(sint16)motion_playback_actor->frame;
    if (frame == animation_record_field(animation, attack_first_frame))
        pad_queue_animation_rumble(((sint32)identity_actor->side), 4);
    SetRotMatrix(&actor_pose_hierarchy[slot].node[2].world.sdk);
    for (row = 0; row < 2; ++row)
    {
        SVECTOR offset = effect_type8_spawn_offsets[row];
        ApplyRotMatrix(&offset, &t);
        pos[row][0] = xport_gte_read_data(9);
        pos[row][1] = xport_gte_read_data(10);
        pos[row][2] = xport_gte_read_data(11);
        pos[row][0] += actor_pose_hierarchy[slot].node[2].world.word[5];
        pos[row][1] += actor_pose_hierarchy[slot].node[2].world.word[6];
        pos[row][2] += actor_pose_hierarchy[slot].node[2].world.word[7];
    }
    event = effect_allocate(8);
    if (event)
    {
        frame = (sint32)identity_actor->side;
        flag = event->flags;
        event->flags = ((uint8)(flag | (frame ? 8 : 16)));
        event->pos[0] = (pos[0][0]);
        event->pos[1] = (pos[0][1]);
        event->pos[2] = (pos[0][2]);
        geometry_vector_angles12(pos[1][0] - pos[0][0], pos[1][1] - pos[0][1], pos[1][2] - pos[0][2], event->angles);
    }
    return actor_render_start_light_pulse(pos[0], actor_light_pulse_orange);
}

static uint32 effects_spawn_type10(const ACTOR_IDENTITY *identity_actor, uint32 mode)
{
    uint32 row, character, flag, result, pos[2][3];
    EFFECT_SLOT *event;
    VECTOR t;
    FUNCTION_MARKER(0x8006ECA4, "SLUS_004.02");
    uint32 slot = (uint32)(identity_actor - actor_identity);
    SetRotMatrix(&actor_pose_hierarchy[slot].node[2].world.sdk);
    for (row = 0; row < 2; ++row)
    {
        SVECTOR offset = effect_type10_spawn_offsets[row];
        ApplyRotMatrix(&offset, &t);
        pos[row][0] = xport_gte_read_data(9);
        pos[row][1] = xport_gte_read_data(10);
        pos[row][2] = xport_gte_read_data(11);
        pos[row][0] += actor_pose_hierarchy[slot].node[2].world.word[5];
        pos[row][1] += actor_pose_hierarchy[slot].node[2].world.word[6];
        pos[row][2] += actor_pose_hierarchy[slot].node[2].world.word[7];
    }
    event = effect_allocate(10);
    if (!event)
        return 0xFFFFFFFF;
    character = (sint32)identity_actor->side;
    flag = event->flags;
    event->flags = ((uint8)(flag | (character ? 8 : 16)));
    event->pos[0] = (pos[0][0]);
    event->pos[1] = (pos[0][1]);
    event->pos[2] = (pos[0][2]);
    result = geometry_vector_angles12(pos[1][0] - pos[0][0], pos[1][1] - pos[0][1], pos[1][2] - pos[0][2], event->angles);
    event->parameters.spr.alternate = (mode);
    return result;
}

static uint32 effects_spawn_type19(const ACTOR_IDENTITY *identity_actor)
{
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 frame, row, character, flag, result, pos[2][3];
    EFFECT_SLOT *event;
    VECTOR t;
    FUNCTION_MARKER(0x8006EDFC, "SLUS_004.02");
    uint32 slot = (uint32)(identity_actor - actor_identity);
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[slot];
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    frame = (sint32)(sint16)motion_playback_actor->frame;
    result = animation_record_field(animation, attack_first_frame);
    if (frame != result)
        return result;
    SetRotMatrix(&actor_pose_hierarchy[slot].node[11].world.sdk);
    for (row = 0; row < 2; ++row)
    {
        SVECTOR offset = effect_type19_spawn_offsets[row];
        ApplyRotMatrix(&offset, &t);
        pos[row][0] = xport_gte_read_data(9);
        pos[row][1] = xport_gte_read_data(10);
        pos[row][2] = xport_gte_read_data(11);
        pos[row][0] += actor_pose_hierarchy[slot].node[11].world.word[5];
        pos[row][1] += actor_pose_hierarchy[slot].node[11].world.word[6];
        pos[row][2] += actor_pose_hierarchy[slot].node[11].world.word[7];
    }
    event = effect_allocate(19);
    if (!event)
        return 0xFFFFFFFF;
    character = (sint32)identity_actor->side;
    flag = event->flags;
    event->flags = ((uint8)(flag | (character ? 8 : 16)));
    event->pos[0] = (pos[0][0]);
    event->pos[1] = (pos[0][1]);
    event->pos[2] = (pos[0][2]);
    return geometry_vector_angles12(pos[1][0] - pos[0][0], pos[1][1] - pos[0][1], pos[1][2] - pos[0][2], event->angles);
}

uint32 effects_spawn_type16(void)
{
    FUNCTION_MARKER(0x8006F1D4, "SLUS_004.02");
    effect_allocate(16);
    return 16;
}

uint32 effects_spawn_type17(uint32 actor, uint32 sound)
{
    uint32 flag;
    EFFECT_SLOT *event;
    FUNCTION_MARKER(0x8006F208, "SLUS_004.02");
    flag = actor_combat[actor].flagged;
    if (flag)
        return flag;
    event = effect_allocate(17);
    if (!event)
        return 17;
    sound &= 0xFFFF;
    event->parameters.sound.channel = (actor);
    event->parameters.sound.packed = (sound);
    return sound;
}

uint32 effects_spawn_type18(uint32 actor, uint32 sound)
{
    EFFECT_SLOT *event;
    FUNCTION_MARKER(0x8006F29C, "SLUS_004.02");
    event = effect_allocate(18);
    if (!event)
        return 18;
    sound &= 0xFFFF;
    event->parameters.sound.channel = (actor);
    event->parameters.sound.packed = (sound);
    return sound;
}

static uint32 effect_compute_velocity(EFFECT_SLOT *object)
{
    uint32 angle, scale, s, c, product, horizontal, next_angle;
    FUNCTION_MARKER(0x8006E120, "SLUS_004.02");
    angle = (sint32)((sint16)object->angles[0]);
    scale = (sint32)((sint16)object->mag);
    angle = ((0 - angle) & 0xFFF) * 2;
    s = rsin((angle) >> 1);
    product = scale * s;
    scale = (sint32)((sint16)object->mag);
    object->velocity[1] = (product);
    c = rcos((angle) >> 1);
    product = scale * c;
    next_angle = (sint32)((sint16)object->angles[1]);
    next_angle = ((0 - next_angle) & 0xFFF) * 2;
    s = rsin((next_angle) >> 1);
    horizontal = ((sint32)product >> 12);
    object->velocity[0] = (horizontal * s);
    c = rcos((next_angle) >> 1);
    object->velocity[2] = (horizontal * c);
    return c;
}

static uint32 effect_compute_horizontal_velocity(EFFECT_SLOT *object)
{
    uint32 angle, mag, s, c;
    FUNCTION_MARKER(0x8006E0D0, "SLUS_004.02");
    angle = ((sint16)object->angles[1]);
    mag = ((sint16)object->mag);
    angle = ((0 - angle) & 0xFFF) * 2;
    s = rsin((angle) >> 1);
    object->velocity[0] = (mag * s);
    c = rcos((angle) >> 1);
    object->velocity[2] = (mag * c);
    return c;
}

uint32 effects_reserved_storage_size(void)
{
    FUNCTION_MARKER(0x8006E514, "SLUS_004.02");
    return 0x4100;
}

uint32 effects_spawn_ball_selector(uint32 selector)
{
    uint32 idx = selector & 255;
    uint32 mask = 1u << (idx & 31);
    uint32 result;
    EFFECT_SLOT *object;

    FUNCTION_MARKER(0x800B41CC, "SLUS_004.02-BNS-logical-03");
    result = ball_control.active_effect_mask & mask;
    if (result)
        return result;
    object = effect_allocate(15);
    if (!object)
        return 15;
    object->parameters.ball.variant = (selector & 1);
    result = ball_control.active_effect_mask;
    object->parameters.ball.mode = (idx >> 1);
    result |= mask;
    ball_control.active_effect_mask = (uint8)result;
    return result;
}

uint32 effects_spawn_ball_variant(uint32 variant, uint32 kind)
{
    uint32 selector = variant + (kind << 1);
    uint32 idx = selector & 255;
    uint32 mask = 1u << (idx & 31);
    uint32 result;
    EFFECT_SLOT *object;

    FUNCTION_MARKER(0x800B425C, "SLUS_004.02-BNS-logical-03");
    result = ball_control.active_effect_mask & mask;
    if (result)
        return result;
    object = effect_allocate(15);
    if (!object)
        return 15;
    object->parameters.ball.variant = (selector & 1);
    result = ball_control.active_effect_mask;
    object->parameters.ball.mode = (idx >> 1);
    result |= mask;
    ball_control.active_effect_mask = (uint8)result;
    return result;
}

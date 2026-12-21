#include <string.h>
#include <stddef.h>

#include "psx_gpu.h"
#include "particles.h"
#include "hd.h"
#include "game_functions.h"

enum
{
    PARTICLE_TEXTURE_CLUT_X,
    PARTICLE_TEXTURE_CLUT_Y,
    PARTICLE_TEXTURE_X,
    PARTICLE_TEXTURE_Y,
    PARTICLE_TEXTURE_WIDTH,
    PARTICLE_TEXTURE_HEIGHT
};

typedef struct PARTICLE_TEXTURE_VIEW
{
    const volatile uint16 *field[6];
} PARTICLE_TEXTURE_VIEW;

static PARTICLE_PROFILE_REFERENCE particle_profile_reference(uint32 byte_offset);
static PARTICLE_TEXTURE_VIEW particle_tex_view(uint32 byte_offset);
static const uint8 *particle_profile_color(const PARTICLE_PROFILE *profile);

typedef char PARTICLE_LAYOUT[(sizeof(PARTICLE) == 64 && sizeof(PARTICLE_VECTOR) == 12 && offsetof(PARTICLE, age) == 2 && offsetof(PARTICLE, pos) == 36 && offsetof(PARTICLE, velocity) == 48 && offsetof(PARTICLE, flip_u) == 60 && offsetof(PARTICLE, blend_mode) == 62) ? 1 : -1];

PARTICLE_SYSTEM particle_system;

const PARTICLE_TEXTURE_CONFIG particle_tex_cfg[3][4] = {
    {{0, 503, 368, 0, 16, 512},    {0, 0, 0, 0, 0, 0},           {0, 0, 0, 0, 0, 0},           {0, 0, 0, 0, 0, 0}          },
    {{16, 503, 496, 0, 16, 512},   {0, 0, 0, 0, 0, 0},           {0, 0, 0, 0, 0, 0},           {0, 0, 0, 0, 0, 0}          },
    {{32, 503, 896, 256, 64, 256}, {48, 503, 920, 352, 64, 256}, {64, 503, 896, 448, 64, 256}, {80, 503, 968, 288, 64, 256}},
};

static const PARTICLE_PROFILE particle_profiles[64] = {
    {30,    {255, 128, 0}  },
    {30,    {255, 192, 0}  },
    {30,    {128, 0, 255}  },
    {30,    {255, 255, 0}  },
    {30,    {0, 255, 0}    },
    {30,    {255, 192, 0}  },
    {30,    {0, 255, 255}  },
    {30,    {255, 255, 0}  },
    {30,    {255, 0, 255}  },
    {22,    {0, 192, 255}  },
    {30,    {255, 128, 0}  },
    {30,    {201, 201, 255}},
    {30,    {0, 255, 0}    },
    {22,    {0, 192, 255}  },
    {30,    {255, 0, 255}  },
    {30,    {0, 255, 64}   },
    {30,    {255, 255, 192}},
    {22,    {0, 255, 255}  },
    {30,    {255, 192, 0}  },
    {22,    {0, 192, 255}  },
    {30,    {255, 0, 255}  },
    {22,    {255, 255, 255}},
    {27,    {0, 0, 0}      },
    {21,    {0, 0, 0}      },
    {25,    {0, 0, 0}      },
    {27,    {0, 0, 0}      },
    {0,     {247, 1, 112}  },
    {0,     {16, 0, 0}     },
    {0,     {0, 0, 0}      },
    {0,     {0, 0, 0}      },
    {0,     {0, 0, 0}      },
    {0,     {0, 0, 0}      },
    {0,     {0, 0, 0}      },
    {0,     {0, 0, 0}      },
    {16,    {247, 1, 240}  },
    {0,     {16, 0, 0}     },
    {0,     {0, 0, 0}      },
    {0,     {0, 0, 0}      },
    {0,     {0, 0, 0}      },
    {0,     {0, 0, 0}      },
    {0,     {0, 0, 0}      },
    {0,     {0, 0, 0}      },
    {32,    {247, 1, 128}  },
    {256,   {64, 0, 0}     },
    {48,    {247, 1, 152}  },
    {352,   {64, 0, 0}     },
    {64,    {247, 1, 128}  },
    {448,   {64, 0, 0}     },
    {80,    {247, 1, 200}  },
    {288,   {64, 0, 0}     },
    {0,     {0, 0, 228}    },
    {32775, {252, 104, 7}  },
    {26900, {7, 128, 44}   },
    {32775, {68, 105, 7}   },
    {27468, {7, 128, 76}   },
    {32775, {76, 107, 7}   },
    {27468, {7, 128, 76}   },
    {32775, {76, 107, 7}   },
    {27468, {7, 128, 76}   },
    {32775, {76, 107, 7}   },
    {27468, {7, 128, 92}   },
    {32775, {6, 0, 12}     },
    {6,     {12, 0, 39}    },
    {6,     {12, 0, 6}     },
};

static const PARTICLE_PROFILE *particle_profile_at(uint32 offset)
{
    if (offset < 64u * 6u && offset % 6u == 0)
        return &particle_profiles[offset / 6u];
    if (offset == 0u - 0x80027950u)
        return &work_unallocated_carry.particle_profile;
    return NULL;
}

static uint16 particle_profile_frames(uint32 offset)
{
    const PARTICLE_PROFILE *profile = particle_profile_at(offset);

    XASSERT(profile != NULL);
    return profile->frames;
}

uint32 particles_init(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second)
{
    uint32 idx;
    uint32 row;
    uint32 key;
    FUNCTION_MARKER(0x8007641C, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_second = second;
    const ACTOR_IDENTITY *identity_first = first;
    if ((sint16)game_flow.scr == 6)
    {
        particle_system.profile_sources[0] = (PARTICLE_PROFILE_REFERENCE){&particle_profiles[9], 0x80027986};
        particle_system.profile_sources[4] = (PARTICLE_PROFILE_REFERENCE){&particle_profiles[4], 0x80027968};
    }
    else
    {
        key = (sint16)identity_first->character;
        particle_system.profile_sources[0] = (PARTICLE_PROFILE_REFERENCE){particle_profile_at(key * 6), 0x80027950 + key * 6};
        key = (sint16)identity_second->character;
        particle_system.profile_sources[4] = (PARTICLE_PROFILE_REFERENCE){particle_profile_at(key * 6), 0x80027950 + key * 6};
    }
    if (match_control.session.mode == 8)
    {
        const ACTOR_IDENTITY *object = force_opponent_actor(0);
        key = (sint16)object->character;
        particle_system.profile_sources[8] = (PARTICLE_PROFILE_REFERENCE){particle_profile_at(key * 6), 0x80027950 + key * 6};
    }
    else
        particle_system.profile_sources[8] = particle_system.profile_sources[4];
    for (idx = 0; idx < 4; ++idx)
        particle_system.profile_sources[12 + idx] = (PARTICLE_PROFILE_REFERENCE){&particle_profiles[22 + idx], 0x800279D4 + idx * 6};
    particle_system.profile_sources[14] = (PARTICLE_PROFILE_REFERENCE){&particle_profiles[23], 0x800279DA};
    particle_system.idx = 0;
    for (row = 0; row < 2; ++row)
    {
        for (idx = 0; idx < 3; ++idx)
        {
            POLY_FT4 *packet = &particle_system.packets[row][idx];
            particle_system.items[idx].age = 0;
            setPolyFT4(packet);
            setSemiTrans(packet, 1);
            setShadeTex(packet, 0);
            setRGB0(packet, 128, 128, 128);
        }
    }
    return 0;
}

void particles_clear(void)
{
    uint32 idx;
    FUNCTION_MARKER(0x8007666C, "SLUS_004.02");
    particle_system.idx = 0;
    for (idx = 0; idx < 3; ++idx)
        particle_system.items[idx].age = 0;
}

uint32 particle_init(PARTICLE *particle, uint32 bank, uint32 variant)
{
    uint32 sel = bank;
    PARTICLE_PROFILE_REFERENCE profile_src;
    uint32 profile_offset;
    uint32 cfg_offset;
    PARTICLE_TEXTURE_VIEW cfg;
    uint32 val;
    sint32 size;
    sint32 divisor;
    sint32 numerator;
    sint32 remainder;
    sint32 quotient;
    sint32 x;
    sint32 y;
    uint32 product;
    FUNCTION_MARKER(0x800766B4, "SLUS_004.02");
    XASSERT(bank < 4 && variant < 4);
    if (bank == 2)
        sel = match_control.ai_enabled[0] == 0;
    else if ((sint32)bank >= 3)
        sel = bank - 1;
    profile_offset = bank * 16 + variant * 4;
    profile_src = particle_profile_reference(profile_offset);
    particle->phase = 0;
    val = profile_src.native ? profile_src.native->frames : particle_profile_frames(profile_src.encoded - 0x80027950);
    particle->width = 32;
    particle->height = 32;
    size = (sint16)particle->width;
    particle->duration = val;
    cfg_offset = sel * 48 + variant * 12;
    cfg = particle_tex_view(cfg_offset);
    divisor = (size < 0 ? size + 3 : size) >> 2;
    particle->u_step = (uint32)divisor;
    numerator = (sint16)*cfg.field[PARTICLE_TEXTURE_WIDTH];
    quotient = divisor ? numerator / divisor : numerator < 0 ? 1 : -1;
    particle->column_count = (uint32)quotient;
    numerator = (sint16)*cfg.field[PARTICLE_TEXTURE_X];
    divisor = (sint16)*cfg.field[PARTICLE_TEXTURE_WIDTH];
    remainder = divisor ? numerator % divisor : numerator;
    particle->column = (uint32)((remainder < 0 ? remainder + 7 : remainder) >> 3);
    size = (sint16)*cfg.field[PARTICLE_TEXTURE_HEIGHT];
    particle->row_count = (uint32)((size < 0 ? size + 31 : size) >> 5);
    numerator = (sint16)*cfg.field[PARTICLE_TEXTURE_Y];
    divisor = (sint16)*cfg.field[PARTICLE_TEXTURE_HEIGHT];
    remainder = divisor ? numerator % divisor : numerator;
    particle->row = (uint32)((remainder < 0 ? remainder + 31 : remainder) >> 5);
    particle->blend_mode = 1;
    if (bank == 3 && variant == 3)
        particle->blend_mode = 0;
    val = *cfg.field[PARTICLE_TEXTURE_X];
    particle->initial_u = val;
    particle->u = val;
    val = *cfg.field[PARTICLE_TEXTURE_Y];
    x = (sint16)particle->u;
    particle->initial_v = val;
    particle->v = val;
    divisor = (sint16)*cfg.field[PARTICLE_TEXTURE_WIDTH];
    quotient = divisor ? x / divisor : x < 0 ? 1 : -1;
    product = (uint32)quotient * (uint32)divisor;
    y = (sint16)particle->v;
    particle->u_base = product;
    divisor = (sint16)*cfg.field[PARTICLE_TEXTURE_HEIGHT];
    quotient = divisor ? y / divisor : y < 0 ? 1 : -1;
    particle->v_base = (uint32)quotient * (uint32)divisor;
    val = *cfg.field[PARTICLE_TEXTURE_CLUT_X];
    particle->clut_x = val;
    val = *cfg.field[PARTICLE_TEXTURE_CLUT_Y];
    particle->clut_y = val;
    return val;
}

uint32 particles_spawn(uint32 mode, uint32 kind, const uint32 *payload, uint32 flags)
{
    uint32 idx, counter, val, x, y, z, len = 0, ox, oz, first, second;
    const sint16 *halves = (const sint16 *)payload;
    PARTICLE *particle;
    EFFECT_BURST_SPAWN burst;
    FUNCTION_MARKER(0x80076884, "SLUS_004.02");
    if (kind & 0x80)
    {
        idx = kind & 0x7F;
        if (idx >= 16)
            return 0x80020000;
        if (idx == 0 || idx == 1 || idx == 3 || idx == 4)
        {
            burst.pos[0] = payload[0];
            burst.pos[1] = payload[1];
            burst.pos[2] = payload[2];
            burst.angle[0] = (uint16)payload[4];
            burst.angle[1] = (uint16)(payload[4] >> 16);
        }
        switch (idx)
        {
            case 0:
                return effects_spawn_type1(&burst);
            case 1:
                return effects_spawn_type2(&burst);
            case 2:
                return effects_spawn_type11(mode);
            case 3:
                return effects_spawn_type12(&burst);
            case 4:
                return effects_spawn_type13(&burst);
            case 15:
                return effects_spawn_ball_selector(mode);
            default:
                return 0x80020000;
        }
    }
    XASSERT(mode < 4 && kind < 4);
    if (mode >= 4 || kind >= 4)
        return 0x80020000;
    counter = particle_system.idx;
    idx = (sint32)(sint16)particle_system.idx;
    ++counter;
    particle_system.idx = (uint16)counter;
    particle = &particle_system.items[idx];
    if ((sint16)counter >= 3)
        particle_system.idx = 0;
    particle_init(particle, mode, kind);
    hd_restart_particle(idx);
    particle->age = 1;
    if ((sint32)mode < 3)
    {
        uint32 profile_offset = (mode << 4) + (kind << 2);
        PARTICLE_PROFILE_REFERENCE profile_src = particle_profile_reference(profile_offset);
        const PARTICLE_PROFILE *profile = profile_src.native ? profile_src.native : particle_profile_at(profile_src.encoded - 0x80027950);
        actor_render_start_light_pulse(payload, particle_profile_color(profile));
    }
    val = payload[0];
    particle->pos.x = ((uint32)(val << 7));
    val = payload[1];
    particle->pos.y = ((uint32)(val << 7));
    val = payload[2];
    particle->pos.z = ((uint32)(val << 7));
    if (!flags)
    {
        x = (sint32)halves[8];
        y = (sint32)halves[9];
        z = (sint32)halves[10];
        len = geometry_gte_sq_root(x * x + y * y + z * z);
    }
    if (len)
    {
        val = (uint32)(sint32)halves[8] * 6400;
        particle->velocity.x = ((uint32)((uint32)((sint64)(sint32)val / (sint32)len)));
        val = (uint32)(sint32)halves[9] * 6400;
        particle->velocity.y = ((uint32)((uint32)((sint64)(sint32)val / (sint32)len)));
        val = (uint32)(sint32)halves[10] * 6400;
        particle->velocity.z = ((uint32)((uint32)((sint64)(sint32)val / (sint32)len)));
    }
    else
    {
        particle->velocity.z = ((uint32)(0));
        particle->velocity.y = ((uint32)(0));
        particle->velocity.x = ((uint32)(0));
    }
    z = (sint32)halves[10];
    val = payload[2];
    x = payload[0];
    oz = (camera_state.transform.data.pos.z);
    ox = (camera_state.transform.data.pos.x);
    first = (val - z - oz) * (x - ox);
    z = val - oz;
    y = (sint32)halves[8];
    second = (ox - (x - y)) * z;
    val = (first + second) >> 31;
    particle->flip_u = (uint16)val;
    return val;
}

void particles_emit(uint32 mode, const uint32 *payload, uint32 flags)
{
    FUNCTION_MARKER(0x80076B70, "SLUS_004.02");
    particles_spawn(mode, 0, payload, flags);
    attack_history_rec_event(mode, 0, payload);
}

void particles_emit_variant(uint32 first, const uint32 *second)
{
    FUNCTION_MARKER(0x80076BD0, "SLUS_004.02");
    particles_spawn(3, first, second, 0);
    attack_history_rec_event(3, first, second);
}

uint32 particles_update_and_draw(uint32 count, PARTICLE *particles, POLY_FT4 *packets, uint32 flags, uint32 hd_first)
{
    SVECTOR vertex = {0, 0, 0, 0};
    uint32 scr, row = 0, finished = 1;
    uint32 val, second, third, x, y, z, depth, divisor;
    uint32 width, height, left, top, right, bottom, page, clut, u, v, color;
    uint32 offset, velocity_x, velocity_y, velocity_z;
    uint32 counter, age, cursor, limit, step, base;
    PARTICLE *particle;
    POLY_FT4 *poly;
    FUNCTION_MARKER(0x80076E70, "SLUS_004.02");
    if ((sint32)count <= 0)
        return 1;
    do
    {
        particle = particles;
        if ((sint16)particle->age > 0)
        {
            y = particle->pos.y;
            if ((sint32)y >= -31999)
                y = -32000;
            x = particle->pos.x;
            particle->pos.y = ((uint32)(y));
            z = particle->pos.z;
            if (!frame_clock.catch_up_frame)
                hd_capture_particle(hd_first + row, particle, &camera_state.matrix.data, packets, frame_clock.draw_bank, flags);
            camera_apply_gte_origin(((sint32)x / 128), (uint32)((sint32)y / 128), (uint32)((sint32)z / 128));
            depth = geometry_project_point_quarter_depth(&vertex, &scr);
            if (depth)
            {
                divisor = depth << 2;
                val = (uint32)(sint16)particle->width * 11787;
                width = ((sint64)(sint32)val / (sint32)divisor);
                val = (uint32)(sint16)particle->height * 11787;
                val *= 1780;
                left = (uint16)scr;
                top = (sint32)(sint16)(scr >> 16);
                val = ((sint32)val / 1024);
                height = ((sint64)(sint32)val / (sint32)divisor);
                if ((width & 0xFFFF) >= 369)
                    width = 368;
                if ((height & 0xFFFF) >= 481)
                    height = 480;
                left -= (width & 0xFFFF) >> 1;
                top -= (height & 0xFFFF) >> 1;
                right = left + width;
                poly = packets;
                poly->p[0].xy.y = ((uint16)((uint16)top));
                poly->p[1].xy.y = ((uint16)((uint16)top));
                bottom = top + height;
                poly->p[0].xy.x = ((uint16)((uint16)left));
                poly->p[1].xy.x = ((uint16)((uint16)right));
                poly->p[2].xy.x = ((uint16)((uint16)left));
                poly->p[2].xy.y = ((uint16)((uint16)bottom));
                poly->p[3].xy.x = ((uint16)((uint16)right));
                poly->p[3].xy.y = ((uint16)((uint16)bottom));
                page = particle->blend_mode;
                val = particle->v;
                second = particle->u;
                page = ((page & 3) << 5) | ((val & 0x100) >> 4) | ((second & 0x3FF) >> 6);
                poly->p[1].attr = (uint16)page;
                clut = particle->clut_y;
                val = particle->clut_x;
                clut = (clut << 6) | ((val >> 4) & 63);
                poly->p[0].attr = (uint16)clut;
                val = (sint16)particle->u;
                val = ((sint32)val % 64);
                u = (val << 16) >> 14;
                val = (sint16)particle->v;
                v = ((sint32)val % 256);
                if ((sint16)particle->flip_u)
                {
                    val = (uint8)particle->width;
                    poly->p[0].uv.v = (uint8)v;
                    poly->p[1].uv.u = (uint8)u;
                    poly->p[1].uv.v = (uint8)v;
                    poly->p[0].uv.u = (uint8)(val + u - 1);
                    val = (uint8)particle->width;
                    poly->p[2].uv.u = (uint8)(val + u - 1);
                    val = (uint8)particle->height;
                    poly->p[3].uv.u = (uint8)u;
                    poly->p[2].uv.v = (uint8)(val + v - 1);
                }
                else
                {
                    poly->p[0].uv.u = (uint8)u;
                    poly->p[0].uv.v = (uint8)v;
                    val = (uint8)particle->width;
                    poly->p[1].uv.v = (uint8)v;
                    poly->p[2].uv.u = (uint8)u;
                    poly->p[1].uv.u = (uint8)(val + u - 1);
                    val = (uint8)particle->height;
                    poly->p[2].uv.v = (uint8)(val + v - 1);
                    val = (uint8)particle->width;
                    poly->p[3].uv.u = (uint8)(val + u - 1);
                }
                val = (uint8)particle->height;
                poly->p[3].uv.v = (uint8)(val + v - 1);
                color = 128;
                if ((sint16)particle->blend_mode == 1)
                {
                    val = (sint16)particle->age;
                    second = (sint16)particle->duration;
                    val = val - second + 10;
                    if ((sint32)val > 0)
                    {
                        val *= 39321;
                        color = (uint32)-128 - (uint32)((sint32)val / 4096);
                    }
                }
                setRGB0(poly, (uint8)color, (uint8)color, (uint8)color);
                offset = flags & 2 ? 1 : (uint32)((sint32)(depth - 110) >> 3);
                val = frame_clock.catch_up_frame;
                offset = (offset & 0x3FF) * 4;
                if (!val)
                    AddPrim(graphics_game_ordering_entry(work_memory.ordering_table, offset >> 2), poly);
            }
            if (flags & 1)
            {
                val = particle->velocity.x;
                second = particle->velocity.y;
                val = ((sint32)(val * 118) >> 7);
                particle->velocity.x = ((uint32)(val));
                velocity_x = particle->velocity.x;
                third = particle->velocity.z;
                second = ((sint32)(second * 118) >> 7);
                particle->velocity.y = ((uint32)(second));
                x = particle->pos.x;
                third = ((sint32)(third * 118) >> 7);
                particle->velocity.z = ((uint32)(third));
                y = particle->pos.y;
                velocity_z = particle->velocity.z;
                velocity_y = particle->velocity.y;
                particle->pos.x = ((uint32)(x + velocity_x));
                z = particle->pos.z;
                particle->pos.y = ((uint32)(y + velocity_y));
                particle->pos.z = ((uint32)(z + velocity_z));
                counter = particle->phase + 1;
                particle->phase = (uint16)counter;
                if ((sint32)(counter << 16) > 0)
                {
                    particle->phase = 0;
                    age = particle->age;
                    u = particle->u;
                    step = particle->u_step;
                    particle->age = (uint16)(age + 1);
                    cursor = particle->column;
                    particle->u = (uint16)(u + step);
                    limit = (sint16)particle->column_count;
                    ++cursor;
                    particle->column = (uint16)cursor;
                    if ((sint16)cursor >= (sint32)limit)
                    {
                        v = particle->v;
                        step = particle->height;
                        cursor = particle->row + 1;
                        particle->row = (uint16)cursor;
                        particle->v = (uint16)(v + step);
                        limit = (sint16)particle->row_count;
                        if ((sint16)cursor >= (sint32)limit)
                        {
                            val = particle->u_step;
                            second = particle->column_count;
                            base = particle->v_base;
                            third = particle->u_base;
                            particle->row = 0;
                            particle->v = (uint16)base;
                            particle->u_base = (uint16)(third + val * second);
                        }
                        val = particle->u_base;
                        particle->column = 0;
                        particle->u = (uint16)val;
                    }
                }
                age = (sint16)particle->age;
                limit = (sint16)particle->duration;
                if ((sint32)limit < (sint32)age)
                    particle->age = 0;
            }
            if ((sint16)particle->age > 0)
                finished = 0;
        }
        ++row;
        ++particles;
        ++packets;
    } while ((sint32)(sint16)row < (sint32)count);
    return finished;
}

uint32 particles_tick(uint32 update)
{
    uint32 bank;
    FUNCTION_MARKER(0x8007745C, "SLUS_004.02");
    bank = frame_clock.draw_bank;
    return particles_update_and_draw(PARTICLE_COUNT, particle_system.items, particle_system.packets[bank], update != 0, 0);
}

void particles_reset_history(void)
{
    uint32 idx;
    FUNCTION_MARKER(0x800774C4, "SLUS_004.02");
    particle_system.idx = 0;
    for (idx = 0; idx < 3; ++idx)
        particle_system.items[idx].age = 0;
    attack_history_reset();
}

void particles_update_history(void)
{
    uint32 bank;
    FUNCTION_MARKER(0x80077524, "SLUS_004.02");
    bank = frame_clock.draw_bank;
    particles_update_and_draw(PARTICLE_COUNT, particle_system.items, particle_system.packets[bank], 1, 0);
    attack_history_advance();
}

uint32 particles_upload_actor_texs(sint32 actor, sint32 kind, RESOURCE_ARCHIVE_SECTION resource)
{
    uint32 src = resource.address;
    uint8 *native_data = (uint8 *)resource.data;
    uint32 native_size = resource.size;
    uint32 profile_offset = (uint32)kind * 6;
    const PARTICLE_TEXTURE_CONFIG *cfg;
    uint32 x;
    uint32 y;
    sint32 stride_x;
    sint32 stride_y;
    sint32 quotient_x;
    sint32 quotient_y;
    sint32 remainder_x;
    sint32 remainder_y;
    uint32 base_x;
    uint16 base_y;
    uint32 column;
    uint32 row;
    uint32 idx = 0;
    sint32 count;
    FUNCTION_MARKER(0x8007619C, "SLUS_004.02");
    if (actor >= 2)
        return 0;
    cfg = &particle_tex_cfg[(uint32)actor & 1][0];
    frame_clock_adjust_draw_hold(1);
    x = cfg->x;
    stride_x = (sint16)cfg->width;
    quotient_x = stride_x ? (sint32)x / stride_x : -1;
    remainder_x = stride_x ? (sint32)x % stride_x : (sint32)x;
    y = cfg->y;
    stride_y = (sint16)cfg->height;
    quotient_y = stride_y ? (sint32)y / stride_y : -1;
    remainder_y = stride_y ? (sint32)y % stride_y : (sint32)y;
    base_x = (uint32)quotient_x * (uint32)stride_x;
    base_y = ((uint32)quotient_y * (uint32)stride_y);
    column = (uint32)(remainder_x < 0 ? remainder_x + 7 : remainder_x) >> 3;
    row = (uint32)(remainder_y < 0 ? remainder_y + 31 : remainder_y) >> 5;
    count = (sint16)particle_profile_frames(profile_offset);
    while ((sint32)idx < count)
    {
        TIM_RESOURCE_IMAGE tim;
        uint32 rec_origin = src;
        uint32 width;
        uint32 step;
        uint32 len;
        GpuTimImage decoded;
        uint32 native_rec = 0;
        uint32 clut_size;
        uint32 consumed;

        if (native_data && native_size >= 8)
        {
            uint32 magic;
            memcpy(&magic, native_data, sizeof(magic));
            if (magic == 16 && gpu_read_tim_body(native_data + 4, native_size - 4, &decoded) && decoded.clut_data)
            {
                uint32 clut_offset = (uint32)(decoded.clut_data - native_data);
                uint32 image_offset = (uint32)(decoded.pixel_data - native_data);
                uint32 image_size;
                uint32 clut_bytes = decoded.clut.w > 0 && decoded.clut.h > 0 ? (uint32)decoded.clut.w * (uint32)decoded.clut.h * 2 : 0;
                uint32 image_bytes = decoded.pixels.w > 0 && decoded.pixels.h > 0 ? (uint32)decoded.pixels.w * (uint32)decoded.pixels.h * 2 : 0;

                memcpy(&image_size, decoded.pixel_data - 12, sizeof(image_size));
                image_size &= 0xFFFFFFFC;
                if (image_size >= 12 && image_size <= native_size - (image_offset - 12) && clut_bytes <= native_size - clut_offset && image_bytes <= native_size - image_offset)
                {
                    native_rec = 1;
                    tim.mode = decoded.mode;
                    tim.clut_rect = (PSX_RECT *)(decoded.clut_data - 8);
                    tim.img_rect = (PSX_RECT *)(decoded.pixel_data - 8);
                    tim.pal_src = (TIM_PIXEL_SOURCE){decoded.clut_data, native_size - clut_offset, 0};
                    tim.pix_src = (TIM_PIXEL_SOURCE){decoded.pixel_data, native_size - image_offset, 0};
                }
            }
        }
        if (!native_rec)
        {
            ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
            uint32 offset = src - storage.address;

            XASSERT(storage.data != NULL && offset <= storage.size);
            tim_read((ACTOR_RESOURCE_INPUT){storage.data + offset, src, storage.size - offset}, &tim);
        }
        if (!idx)
        {
            tim.clut_rect->x = ((uint16)(cfg->clut_x));
            tim.clut_rect->y = ((uint16)(cfg->clut_y));
            tim_upload(tim.clut_rect, tim.pal_src);
            DrawSync(0);
        }
        tim.img_rect->x = ((uint16)(x));
        tim.img_rect->y = ((uint16)(y));
        hd_texture_image(tim.img_rect, tim.mode);
        tim_upload(tim.img_rect, tim.pix_src);
        DrawSync(0);
        ++column;
        stride_x = (sint16)cfg->width;
        width = (uint16)tim.img_rect->w;
        step = cfg->width;
        x += width;
        if ((sint16)column >= (stride_x < 0 ? stride_x + 7 : stride_x) >> 3)
        {
            uint32 height;
            ++row;
            height = (uint16)tim.img_rect->h;
            stride_y = (sint16)cfg->height;
            y += height;
            column = 0;
            if ((sint16)row >= (stride_y < 0 ? stride_y + 31 : stride_y) >> 5)
            {
                row = 0;
                y = base_y;
                base_x += step;
            }
            x = base_x;
        }
        src += 8;
        ++idx;
        if (native_rec)
            memcpy(&clut_size, native_data + 8, sizeof(clut_size));
        else
            clut_size = tim_read_rec_word(work_resource_storage_input(), rec_origin, TIM_RECORD_CLUT_SIZE, 0);
        clut_size &= 0xFFFFFFFC;
        src += clut_size;
        if (native_rec && clut_size <= native_size - 12)
            memcpy(&len, native_data + 8 + clut_size, sizeof(len));
        else
            len = tim_read_rec_word(work_resource_storage_input(), rec_origin, TIM_RECORD_IMAGE_SIZE, clut_size);
        len &= 0xFFFFFFFC;
        count = (sint16)particle_profile_frames(profile_offset);
        src += len;
        if (native_rec && (uint64)8 + clut_size + len <= native_size)
        {
            consumed = 8 + clut_size + len;
            native_data += consumed;
            native_size -= consumed;
        }
        else
        {
            native_data = NULL;
            native_size = 0;
        }
    }
    return frame_clock_adjust_draw_hold(0);
}

static PARTICLE_PROFILE_REFERENCE particle_profile_reference(uint32 byte_offset)
{
    XASSERT(byte_offset / sizeof(uint32) < sizeof(particle_system.profile_sources) / sizeof(particle_system.profile_sources[0]) && byte_offset % sizeof(uint32) == 0);
    return particle_system.profile_sources[byte_offset / sizeof(uint32)];
}

static PARTICLE_TEXTURE_VIEW particle_tex_view(uint32 byte_offset)
{
    const volatile PARTICLE_TEXTURE_CONFIG *cfg;
    PARTICLE_TEXTURE_VIEW view;
    uint32 field;

    XASSERT(byte_offset < sizeof(particle_tex_cfg) && byte_offset % 12u == 0);
    cfg = &particle_tex_cfg[byte_offset / 48u][byte_offset % 48u / 12u];
    for (field = 0; field < 6; ++field)
        view.field[field] = (const volatile uint16 *)((const volatile uint8 *)cfg + field * sizeof(uint16));
    return view;
}

static const uint8 *particle_profile_color(const PARTICLE_PROFILE *profile)
{
    XASSERT(profile != NULL);
    return profile->color;
}

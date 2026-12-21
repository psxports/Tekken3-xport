#include "ground_effects.h"
#include "hd.h"
#include "game_functions.h"
#include "psx_gpu.h"

enum
{
    GROUND_EFFECT_GROUP_COUNT = 3,
    GROUND_EFFECT_PARTICLE_COUNT = 6
};

typedef struct GROUND_EFFECT_GROUP
{
    uint16 counter;
    uint16 initial_tex_u;
    PARTICLE_VECTOR origin;
    PARTICLE particles[GROUND_EFFECT_PARTICLE_COUNT];
} GROUND_EFFECT_GROUP;

typedef struct GROUND_EFFECTS_STATE
{
    uint16 idx;
    GROUND_EFFECT_GROUP grps[GROUND_EFFECT_GROUP_COUNT];
    POLY_FT4 packets[GROUND_EFFECT_GROUP_COUNT][2][GROUND_EFFECT_PARTICLE_COUNT];
} GROUND_EFFECTS_STATE;

static GROUND_EFFECTS_STATE ground_effects;

typedef union GROUND_OFFSET
{
    SVECTOR vector;
    sint16 component[4];
} GROUND_OFFSET;

static const GROUND_OFFSET ground_offsets[6] = {
    {{0, 0, 0, 0}},
    {{445, 0, 324, 0}},
    {{-124, 0, 380, 0}},
    {{-500, 0, 0, 0}},
    {{-139, 0, -427, 0}},
    {{486, 0, -354, 0}},
};

uint32 ground_effects_reset(void)
{
    uint32 grp;
    FUNCTION_MARKER(0x8004A83C, "SLUS_004.02");
    ground_effects.idx = 0;
    for (grp = 0; grp < GROUND_EFFECT_GROUP_COUNT; ++grp)
    {
        GROUND_EFFECT_GROUP *effect = &ground_effects.grps[grp];
        uint32 idx;
        uint32 row;
        for (idx = 0; idx < GROUND_EFFECT_PARTICLE_COUNT; ++idx)
        {
            PARTICLE *particle = &effect->particles[idx];
            particle_init(particle, 3, 3);
            hd_restart_particle(PARTICLE_COUNT + grp * GROUND_EFFECT_PARTICLE_COUNT + idx);
            particle->age = 0;
            particle->velocity.z = ((uint32)(0));
            particle->velocity.y = ((uint32)(0));
            particle->velocity.x = ((uint32)(0));
            particle->flip_u = 0;
        }
        effect->counter = 0;
        effect->initial_tex_u = ground_effects.grps[0].particles[0].u;
        for (row = 0; row < 2; ++row)
        {
            for (idx = 0; idx < GROUND_EFFECT_PARTICLE_COUNT; ++idx)
            {
                POLY_FT4 *packet = &ground_effects.packets[grp][row][idx];
                setPolyFT4(packet);
                setSemiTrans(packet, 1);
                setShadeTex(packet, 1);
            }
        }
    }
    return 0;
}

uint32 ground_effects_spawn(const uint32 *pos)
{
    uint32 counter, idx, x, z, offset, origin;
    GROUND_EFFECT_GROUP *effect;
    PARTICLE *particle;
    FUNCTION_MARKER(0x8004A990, "SLUS_004.02");
    counter = ground_effects.idx;
    idx = (sint32)(sint16)ground_effects.idx;
    ++counter;
    effect = &ground_effects.grps[idx];
    ground_effects.idx = (uint16)counter;
    if ((sint16)counter >= GROUND_EFFECT_GROUP_COUNT)
        ground_effects.idx = 0;
    effect->counter = 1;
    x = pos[0];
    effect->origin.y = -32000;
    effect->origin.x = (x << 7);
    z = pos[2];
    effect->origin.z = (z << 7);
    particle = &effect->particles[0];
    particle_init(particle, 3, 3);
    hd_restart_particle(PARTICLE_COUNT + idx * GROUND_EFFECT_PARTICLE_COUNT);
    particle->age = 1;
    offset = (sint32)ground_offsets[0].vector.vx;
    origin = effect->origin.x;
    particle->pos.x = ((uint32)(origin + (offset << 7)));
    offset = (sint32)ground_offsets[0].vector.vy;
    origin = effect->origin.y;
    particle->pos.y = ((uint32)(origin + (offset << 7)));
    offset = (sint32)ground_offsets[0].vector.vz;
    origin = effect->origin.z;
    offset <<= 7;
    particle->pos.z = ((uint32)(origin + offset));
    return offset;
}

static uint32 ground_effects_update(uint32 update)
{
    uint32 row, counter, item, axis, offset, origin, bank, flags;
    PARTICLE *particle;
    FUNCTION_MARKER(0x8004AA90, "SLUS_004.02");
    update = (sint32)(sint16)update;
    for (row = 0; row < GROUND_EFFECT_GROUP_COUNT; ++row)
    {
        GROUND_EFFECT_GROUP *effect = &ground_effects.grps[row];
        if ((sint16)effect->counter <= 0)
            continue;
        flags = 0;
        if (update)
        {
            counter = effect->counter;
            if (!(counter & 1))
            {
                item = ((sint16)counter / 2);
                if ((sint32)item < GROUND_EFFECT_PARTICLE_COUNT)
                {
                    particle = &effect->particles[item];
                    particle_init(particle, 3, 3);
                    hd_restart_particle(PARTICLE_COUNT + row * GROUND_EFFECT_PARTICLE_COUNT + item);
                    particle->age = 1;
                    for (axis = 0; axis < 3; ++axis)
                    {
                        offset = ground_offsets[item].component[axis];
                        origin = effect->origin.v[axis];
                        particle->pos.v[axis] = ((uint32)(origin + (offset << 7)));
                    }
                }
            }
            counter = effect->counter;
            effect->counter = (uint16)(counter + 1);
            flags = 1;
        }
        bank = frame_clock.draw_bank;
        if (particles_update_and_draw(GROUND_EFFECT_PARTICLE_COUNT, effect->particles, ground_effects.packets[row][bank], flags | 2, PARTICLE_COUNT + row * GROUND_EFFECT_PARTICLE_COUNT) == 1)
            effect->counter = 0;
    }
    return 0;
}

uint32 ground_effects_tick(uint32 update)
{
    FUNCTION_MARKER(0x8004AC24, "SLUS_004.02");
    return ground_effects_update(((sint32)(sint16)update));
}

uint32 ground_effects_init(void)
{
    FUNCTION_MARKER(0x8004AC64, "SLUS_004.02");
    return ground_effects_reset();
}

void ground_effects_emit(const uint32 *pos)
{
    FUNCTION_MARKER(0x8004AC84, "SLUS_004.02");
    ground_effects_spawn(pos);
    attack_history_rec_type1(pos);
}

uint32 ground_effects_update_active(void)
{
    FUNCTION_MARKER(0x8004ACB4, "SLUS_004.02");
    return ground_effects_update(1);
}

void ground_effects_initialize_state(void)
{
    ground_effects = (GROUND_EFFECTS_STATE){0};
}

sint32 ground_effects_register_packets(void)
{
    return gpu_register_packet_range(ground_effects.packets, (uint32)sizeof(ground_effects.packets));
}

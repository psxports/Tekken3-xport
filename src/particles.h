#ifndef PARTICLES_H
#define PARTICLES_H

#include <stddef.h>

#include "xport.h"
#include "actor.h"
#include "resource_queue.h"
#include "psx.h"

typedef struct PARTICLE_TEXTURE_CONFIG
{
    uint16 clut_x;
    uint16 clut_y;
    uint16 x;
    uint16 y;
    uint16 width;
    uint16 height;
} PARTICLE_TEXTURE_CONFIG;

typedef char PARTICLE_TEXTURE_CONFIG_LAYOUT[(sizeof(PARTICLE_TEXTURE_CONFIG) == 12 && offsetof(PARTICLE_TEXTURE_CONFIG, clut_x) == 0 && offsetof(PARTICLE_TEXTURE_CONFIG, clut_y) == 2 && offsetof(PARTICLE_TEXTURE_CONFIG, x) == 4 && offsetof(PARTICLE_TEXTURE_CONFIG, y) == 6 && offsetof(PARTICLE_TEXTURE_CONFIG, width) == 8 && offsetof(PARTICLE_TEXTURE_CONFIG, height) == 10) ? 1 : -1];

extern const PARTICLE_TEXTURE_CONFIG particle_tex_cfg[3][4];

enum
{
    PARTICLE_COUNT = 3
};

typedef union PARTICLE_VECTOR
{
    struct
    {
        sint32 x, y, z;
    };

    sint32 v[3];
} PARTICLE_VECTOR;

typedef struct PARTICLE
{
    uint16 phase;
    uint16 age;
    uint16 duration;
    uint16 width;
    uint16 height;
    uint16 u_step;
    uint16 column_count;
    uint16 column;
    uint16 row_count;
    uint16 row;
    uint16 initial_u;
    uint16 initial_v;
    uint16 u;
    uint16 v;
    uint16 u_base;
    uint16 v_base;
    uint16 clut_x;
    uint16 clut_y;
    PARTICLE_VECTOR pos;
    PARTICLE_VECTOR velocity;
    uint16 flip_u;
    uint16 blend_mode;
} PARTICLE;

typedef struct PARTICLE_PROFILE
{
    uint16 frames;
    uint8 color[3];
} PARTICLE_PROFILE;

typedef char PARTICLE_PROFILE_LAYOUT[(sizeof(PARTICLE_PROFILE) == 6 && offsetof(PARTICLE_PROFILE, color) == 2) ? 1 : -1];

typedef struct PARTICLE_PROFILE_REFERENCE
{
    const struct PARTICLE_PROFILE *native;
    uint32 encoded;
} PARTICLE_PROFILE_REFERENCE;

typedef struct PARTICLE_SYSTEM
{
    uint16 idx;
    PARTICLE items[PARTICLE_COUNT];
    PARTICLE_PROFILE_REFERENCE profile_sources[16];
    POLY_FT4 packets[2][PARTICLE_COUNT];
} PARTICLE_SYSTEM;

extern PARTICLE_SYSTEM particle_system;

uint32 particles_init(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second);
void particles_clear(void);
uint32 particle_init(PARTICLE *particle, uint32 bank, uint32 variant);
uint32 particles_spawn(uint32 mode, uint32 kind, const uint32 *payload, uint32 flags);
void particles_emit(uint32 mode, const uint32 *payload, uint32 flags);
void particles_emit_variant(uint32 first, const uint32 *second);
uint32 particles_update_and_draw(uint32 count, PARTICLE *particles, POLY_FT4 *packets, uint32 flags, uint32 hd_first);
uint32 particles_tick(uint32 update);
void particles_reset_history(void);
void particles_update_history(void);

uint32 particles_upload_actor_texs(sint32 actor, sint32 kind, RESOURCE_ARCHIVE_SECTION resource);

#endif

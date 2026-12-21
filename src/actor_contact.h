#ifndef ACTOR_CONTACT_H
#define ACTOR_CONTACT_H

#include <stddef.h>

#include "psx.h"
#include "xport.h"
#include "actor.h"

typedef struct CONTACT_PAIR
{
    uint32 distance;
    sint32 dx;
    sint32 dz;
    uint16 angle;
    uint16 reserved;
} CONTACT_PAIR;

typedef char CONTACT_PAIR_LAYOUT[(sizeof(CONTACT_PAIR) == 16 && offsetof(CONTACT_PAIR, angle) == 12) ? 1 : -1];

typedef union ACTOR_CONTACT_VECTOR
{
    struct
    {
        sint32 x, y, z;
    };

    sint32 v[3];
} ACTOR_CONTACT_VECTOR;

typedef char ACTOR_CONTACT_VECTOR_ALIAS[(sizeof(ACTOR_CONTACT_VECTOR) == sizeof(sint32) * 3 && offsetof(ACTOR_CONTACT_VECTOR, x) == 0 && offsetof(ACTOR_CONTACT_VECTOR, y) == sizeof(sint32) && offsetof(ACTOR_CONTACT_VECTOR, z) == sizeof(sint32) * 2) ? 1 : -1];

typedef struct ACTOR_CONTACT_SEGMENT
{
    ACTOR_CONTACT_VECTOR p[2];
} ACTOR_CONTACT_SEGMENT;

typedef struct ACTOR_CONTACT_TRANSFORM
{
    sint32 sine, cosine, pivot_sine, pivot_cosine, turn;
    ACTOR_CONTACT_VECTOR pivot;
} ACTOR_CONTACT_TRANSFORM;

typedef struct ACTOR_CONTACT_SAMPLE
{
    uint16 parameter;
    ACTOR_CONTACT_VECTOR origin;
} ACTOR_CONTACT_SAMPLE;

typedef struct ACTOR_CONTACT_SPHERE
{
    ACTOR_CONTACT_VECTOR pos;
    uint16 radius;
} ACTOR_CONTACT_SPHERE;

typedef struct ACTOR_CONTACT_HIT_SPHERE
{
    ACTOR_CONTACT_VECTOR pos;
    sint16 radius;
    uint32 radius_sq;
} ACTOR_CONTACT_HIT_SPHERE;

typedef enum ACTOR_HIT_FLAG
{
    ACTOR_HIT_SOURCE,
    ACTOR_HIT_ACTIVE,
    ACTOR_HIT_GUARD,
    ACTOR_HIT_CHIP,
    ACTOR_HIT_HIT,
    ACTOR_HIT_COUNTER,
    ACTOR_HIT_SPECIAL,
    ACTOR_HIT_AIR,
    ACTOR_HIT_ZERO_DAMAGE,
    ACTOR_HIT_FLAG_COUNT
} ACTOR_HIT_FLAG;

typedef struct ACTOR_HIT_RESULT
{
    ACTOR_CONTACT_VECTOR pos;
    uint32 anchor_extra;
    uint16 dir[3];
    uint16 part;
    uint16 base_damage, damage;
    uint8 flags[ACTOR_HIT_FLAG_COUNT];
} ACTOR_HIT_RESULT;

typedef struct ACTOR_CONTACT_KINEMATICS
{
    ACTOR_CONTACT_VECTOR hit_anchor;
    ACTOR_CONTACT_VECTOR root_prev;
    ACTOR_CONTACT_VECTOR root_delta;
    ACTOR_CONTACT_VECTOR attack_delta;
    ACTOR_CONTACT_VECTOR received_delta;
} ACTOR_CONTACT_KINEMATICS;

typedef char ACTOR_CONTACT_KINEMATICS_SIZE[(sizeof(ACTOR_CONTACT_KINEMATICS) == 60) ? 1 : -1];

typedef struct ACTOR_CONTACT_STATE
{
    ACTOR_HIT_RESULT result[3][2];
    const ACTOR_HIT_RESULT *sel_result[3];
    CONTACT_PAIR pair_zero;
    CONTACT_PAIR pair[3];
    uint32 first_actor_distance;
    ACTOR_CONTACT_SAMPLE sample[3];
    ACTOR_CONTACT_VECTOR displacement[3];
    ACTOR_CONTACT_KINEMATICS motion[3];
    ACTOR_CONTACT_SPHERE body[3][8];
    ACTOR_CONTACT_HIT_SPHERE hit[3][14];
    ACTOR_CONTACT_HIT_SPHERE ball_sphere;
    ACTOR_CONTACT_SEGMENT seg[3][4];
    ACTOR_CONTACT_SEGMENT ball_trail[4];
    ACTOR_CONTACT_VECTOR prev_origin[3];
    ACTOR_CONTACT_VECTOR prev_end[3][2];
    uint32 seg_selector[3];
    ACTOR_CONTACT_TRANSFORM transform;
} ACTOR_CONTACT_STATE;

extern ACTOR_CONTACT_STATE actor_contact_state;
extern const uint32 actor_contact_hit_bones[14];

CONTACT_PAIR *actor_contact_pair(uint32 id0, uint32 id1);
uint32 actor_contact_distance(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second);

uint32 actor_contact_init_samples(void);
uint32 actor_contact_sample_origin(const ACTOR_IDENTITY *object);
uint32 actor_contact_resolve_pair(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second);

uint32 actor_contact_update_body_radii(const ACTOR_IDENTITY *actor);
uint32 actor_contact_update_geometry(const ACTOR_IDENTITY *actor);

void actor_contact_select_segs(const ACTOR_IDENTITY *object);
uint32 actor_contact_sample_delta(const ACTOR_IDENTITY *object);
uint32 actor_contact_seed_root_motion(const ACTOR_IDENTITY *object);
uint32 actor_contact_update_root_motion(const ACTOR_IDENTITY *object);
uint32 actor_contact_accept_attack_delta(const ACTOR_IDENTITY *dst, const ACTOR_IDENTITY *src);

uint32 actor_contact_reset_results(const ACTOR_IDENTITY *object);
uint32 actor_contact_update_hit(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
uint32 actor_contact_classify_hit(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, ACTOR_HIT_RESULT *flags);
uint32 actor_contact_compute_damage(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, ACTOR_HIT_RESULT *rec);
const ACTOR_HIT_RESULT *actor_contact_select_result(const ACTOR_IDENTITY *actor);
uint32 actor_contact_apply_result(const ACTOR_IDENTITY *dst, const ACTOR_HIT_RESULT *src);
void actor_contact_emit_hit(const ACTOR_IDENTITY *actor, const ACTOR_HIT_RESULT *event, uint32 val);

uint32 actor_contact_init_hit_radii(const ACTOR_IDENTITY *object);
uint32 actor_contact_test_recs(const ACTOR_IDENTITY *first_actor, const ACTOR_IDENTITY *second_actor, const ACTOR_CONTACT_SEGMENT *recs);
uint32 actor_contact_test_sphere(const ACTOR_IDENTITY *first_actor, const ACTOR_IDENTITY *second_actor, const ACTOR_CONTACT_HIT_SPHERE *sphere, VECTOR *output);

uint32 actor_contact_begin_frame(const ACTOR_IDENTITY *actor);

#endif

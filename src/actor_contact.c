#include <stdlib.h>
#include <string.h>

#include "actor_contact.h"
#include "game_functions.h"

ACTOR_CONTACT_STATE actor_contact_state;

const uint32 actor_contact_hit_bones[14] = {17, 14, 10, 6, 16, 13, 9, 5, 2, 8, 4, 0, 15, 12};

static const uint32 actor_contact_body_bones[8] = {2, 9, 5, 0, 16, 13, 17, 14};

typedef char CONTACT_OFFSET_VECTOR_LAYOUT[(sizeof(SVECTOR) == 8 && offsetof(SVECTOR, vx) == 0 && offsetof(SVECTOR, vy) == 2 && offsetof(SVECTOR, vz) == 4 && offsetof(SVECTOR, pad) == 6) ? 1 : -1];

static const SVECTOR actor_contact_probe_offsets[6] = {
    {100, -720, 0,   0},
    {100, -360, 0,   0},
    {100, -500, 0,   0},
    {800, 0,    600, 0},
    {200, 900,  0,   0},
    {400, 0,    100, 0},
};

static const uint16 actor_contact_body_radius_profiles[3][8] = {
    {240, 96, 96, 300, 120, 120, 120, 120},
    {300, 96, 96, 375, 120, 120, 120, 120},
    {480, 96, 96, 375, 120, 120, 120, 120},
};

static const sint16 actor_contact_hit_radius_profiles[4][14] = {
    {200, 200, 120, 120, 300, 300, 100, 100, 250, 300, 300, 200, 400, 400},
    {300, 300, 200, 200, 450, 450, 150, 150, 450, 450, 450, 400, 600, 600},
    {300, 300, 200, 200, 450, 450, 150, 150, 400, 450, 450, 400, 600, 600},
    {300, 300, 200, 200, 450, 450, 150, 150, 675, 450, 450, 400, 600, 600},
};

static const uint8 actor_contact_radius_profile_keys[22][2] = {
    {0, 0},
    {0, 0},
    {0, 0},
    {0, 0},
    {0, 0},
    {0, 0},
    {0, 0},
    {0, 0},
    {0, 0},
    {0, 0},
    {0, 0},
    {1, 1},
    {0, 0},
    {0, 0},
    {0, 0},
    {0, 0},
    {1, 1},
    {0, 2},
    {0, 0},
    {0, 0},
    {2, 3},
    {0, 0},
};

CONTACT_PAIR *actor_contact_pair(uint32 id0, uint32 id1)
{
    FUNCTION_MARKER(0x800439A8, "SLUS_004.02");
    XASSERT(id0 < 3 && id1 < 3);
    if ((sint32)id0 >= 2)
        id0 = 1u << ((id0 - 1) & 31);
    if ((sint32)id1 >= 2)
        id1 = 1u << ((id1 - 1) & 31);
    if (id0 + id1 == 0)
        return &actor_contact_state.pair_zero;
    if (id0 + id1 == 4)
        return &camera_state.result_view[0].contact;
    return &actor_contact_state.pair[id0 + id1 - 1];
}

uint32 actor_contact_distance(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second)
{
    FUNCTION_MARKER(0x800439F0, "SLUS_004.02");

    return actor_contact_pair((uint32)(first - actor_identity), (uint32)(second - actor_identity))->distance;
}

uint32 actor_contact_init_samples(void)
{
    uint32 idx;
    FUNCTION_MARKER(0x80046CD4, "SLUS_004.02");
    for (idx = 0; idx < 3; ++idx)
        actor_contact_state.sample[2 - idx].parameter = 100;
    return 0x8009E6E8;
}

uint32 actor_contact_sample_origin(const ACTOR_IDENTITY *object)
{
    uint32 idx;
    uint32 val;
    ACTOR_CONTACT_SAMPLE *sample;
    FUNCTION_MARKER(0x80046D00, "SLUS_004.02");
    idx = (uint32)(object - actor_identity);
    val = actor_pose_root[(uint32)(object - actor_identity)].word[5];
    sample = &actor_contact_state.sample[idx];
    sample->origin.x = val;
    val = actor_pose_root[(uint32)(object - actor_identity)].word[6];
    sample->origin.y = val;
    val = actor_pose_root[(uint32)(object - actor_identity)].word[7];
    sample->origin.z = val;
    return val;
}

static uint32 actor_contact_compute_displacement(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second)
{
    ACTOR_CONTACT_SPHERE snapshot[8];
    ACTOR_ANIMATION_REFERENCE first_animation, second_animation;
    const uint32 *first_origin = &actor_pose_root[(uint32)(first - actor_identity)].word[5];
    const uint32 *second_origin = &actor_pose_root[(uint32)(second - actor_identity)].word[5];
    uint32 first_reference, second_reference, row, shape_idx, pair;
    uint32 penetration = 0, crossing = 0, x, y, z, radius, distance, candidate;
    uint32 first_x, first_y, first_z, second_x, second_y, second_z;
    uint32 first_len, second_len, heading, first_heading, second_heading, difference;
    uint32 first_c, first_s, second_c, second_s, first_share, second_share, total;
    uint32 adjusted_first_x, adjusted_first_z, adjusted_second_x, adjusted_second_z, result;
    FUNCTION_MARKER(0x80046D34, "SLUS_004.02");
    const ACTOR_TRANSFORM *transform_second = &actor_transform[(uint32)(second - actor_identity)];
    const ACTOR_TRANSFORM *transform_first = &actor_transform[(uint32)(first - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_second = &actor_motion.playback[(uint32)(second - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_first = &actor_motion.playback[(uint32)(first - actor_identity)];
    ACTOR_CONTACT_VECTOR *first_delta;
    ACTOR_CONTACT_VECTOR *second_delta;
    const ACTOR_CONTACT_SAMPLE *first_sample;
    const ACTOR_CONTACT_SAMPLE *second_sample;
    first_reference = (uint32)(first - actor_identity);
    second_reference = (uint32)(second - actor_identity);
    first_delta = &actor_contact_state.displacement[first_reference];
    second_delta = &actor_contact_state.displacement[second_reference];
    first_delta->x = (0);
    first_delta->y = (0);
    first_delta->z = (0);
    second_delta->x = (0);
    second_delta->y = (0);
    second_delta->z = (0);
    first_sample = &actor_contact_state.sample[first_reference];
    second_sample = &actor_contact_state.sample[second_reference];
    for (row = 0; row < 8; ++row)
        snapshot[row] = actor_contact_state.body[second_reference][row];
    for (shape_idx = 0; shape_idx < 8; ++shape_idx)
    {
        const ACTOR_CONTACT_SPHERE *own = &actor_contact_state.body[first_reference][shape_idx];
        if (!(sint16)own->radius)
            continue;
        for (pair = 0; pair < 8; ++pair)
        {
            const ACTOR_CONTACT_SPHERE *other = &snapshot[pair];
            uint32 other_y, own_y, other_z, own_z, own_radius, own_x;
            if (!(sint16)other->radius)
                continue;
            other_y = (uint16)other->pos.y;
            own_y = (uint16)own->pos.y;
            other_z = (uint16)other->pos.z;
            own_z = (uint16)own->pos.z;
            own_radius = own->radius;
            own_x = (uint16)own->pos.x;
            radius = own_radius + other->radius;
            x = (sint32)(sint16)((uint16)other->pos.x - own_x);
            y = (sint32)(sint16)(other_y - own_y);
            z = (sint32)(sint16)(other_z - own_z);
            if ((sint32)((sint32)x < 0 ? 0 - x : x) >= (sint32)(uint16)radius || (sint32)((sint32)y < 0 ? 0 - y : y) >= (sint32)(uint16)radius || (sint32)((sint32)z < 0 ? 0 - z : z) >= (sint32)(uint16)radius)
                continue;
            distance = geometry_gte_sq_root(x * x + y * y + z * z);
            candidate = radius - distance;
            if ((sint32)(penetration << 16) < (sint32)(candidate << 16))
                penetration = (uint16)candidate;
        }
    }
    first_animation = motion_playback_first->animation;
    second_animation = motion_playback_second->animation;
    if (animation_record_field(actor_motion_animation_rec(&first_animation), attack_first_frame) && animation_record_field(actor_motion_animation_rec(&second_animation), attack_first_frame))
    {
        uint32 close_y = (sint16)penetration > 0;
        if (!close_y)
        {
            y = first_origin[1];
            z = second_origin[1];
            difference = y - z;
            close_y = (sint32)((sint32)difference < 0 ? z - y : difference) < 300;
        }
        if (close_y)
        {
            sint32 angle = (sint16)transform_first->angle[1];
            uint32 delta_x = transform_second->pos[0];
            uint32 own_x = transform_first->pos[0];
            uint32 delta_z = transform_second->pos[2];
            uint32 own_z = transform_first->pos[2];
            uint32 c, s, first_point_x, first_point_z, second_point_x, second_point_z;
            delta_x -= own_x;
            delta_z -= own_z;
            heading = (1024 - angle / 16) & 0xFFF;
            c = (uint32)rcos(heading) * 200;
            s = (uint32)rsin(heading) * 200;
            first_point_x = first_origin[0] + (uint32)((sint32)c / 4096);
            y = first_origin[2];
            angle = (sint16)transform_second->angle[1];
            first_point_z = y + (uint32)((sint32)s / 4096);
            heading = (1024 - angle / 16) & 0xFFF;
            c = (uint32)rcos(heading) * 200;
            s = (uint32)rsin(heading) * 200;
            second_point_x = second_origin[0] + (uint32)((sint32)c / 4096);
            second_point_z = second_origin[2] + (uint32)((sint32)s / 4096);
            x = second_point_x - first_point_x;
            z = second_point_z - first_point_z;
            if ((sint32)((sint32)x < 0 ? 0 - x : x) < 500 && (sint32)((sint32)z < 0 ? 0 - z : z) < 500 && (sint32)(delta_x * x + delta_z * z) < 0)
            {
                crossing = 1;
                if ((sint16)penetration < 400)
                    penetration = 400;
            }
        }
    }
    result = penetration << 16;
    if ((sint32)result <= 0)
        return result;
    first_x = first_origin[0];
    x = (sint32)(sint16)(first_x - (uint16)first_sample->origin.x);
    first_y = first_origin[1];
    y = (sint32)(sint16)(first_y - (uint16)first_sample->origin.y);
    first_z = first_origin[2];
    z = (sint32)(sint16)(first_z - (uint16)first_sample->origin.z);
    second_x = second_origin[0];
    second_z = second_origin[2];
    second_y = second_origin[1];
    first_len = (uint16)geometry_gte_sq_root(x * x + y * y + z * z);
    x = (sint32)(sint16)(second_x - (uint16)second_sample->origin.x);
    y = (sint32)(sint16)(second_y - (uint16)second_sample->origin.y);
    z = (sint32)(sint16)(second_z - (uint16)second_sample->origin.z);
    second_len = geometry_gte_sq_root(x * x + y * y + z * z);
    first_heading = 1024 - (sint16)transform_first->angle[1] / 16;
    x = second_origin[0];
    y = first_origin[0];
    z = second_origin[2];
    radius = first_origin[2];
    heading = geometry_dir_angle12(x - y, z - radius);
    difference = (first_heading - (uint32)(sint32)(sint16)heading) & 0xFFF;
    if ((difference < 2048 ? difference : 4096 - difference) > 1024)
        first_heading += 2048;
    second_heading = 1024 - (sint16)transform_second->angle[1] / 16;
    difference = (second_heading - (uint32)(sint32)(sint16)(heading + 2048)) & 0xFFF;
    if ((difference < 2048 ? difference : 4096 - difference) > 1024)
        second_heading += 2048;
    second_heading = (second_heading & 0xFFF) * 2;
    first_heading = (first_heading & 0xFFF) * 2;
    second_c = rcos((second_heading) >> 1);
    first_s = (uint16)rsin(first_heading >> 1);
    first_c = (uint16)rcos(first_heading >> 1);
    second_s = rsin((second_heading) >> 1);
    first_s = (sint32)(sint16)first_s;
    first_c = (sint32)(sint16)first_c;
    adjusted_first_x = first_x + (uint32)((sint32)(second_c * (uint16)second_len) / 4096);
    adjusted_first_z = first_z + (uint32)((sint32)(second_s * (uint16)second_len) / 4096);
    adjusted_second_x = second_x + (uint32)((sint32)(first_c * first_len) / 4096);
    adjusted_second_z = second_z + (uint32)((sint32)(first_s * first_len) / 4096);
    second_len = (uint16)second_len;
    if (!(first_len | second_len))
        first_len = second_len = 1;
    total = first_len + second_len;
    if (!total)
        total = 1;
    first_share = ((sint32)((uint32)(sint32)(sint16)penetration * first_len) / (sint32)total);
    second_share = ((sint32)((uint32)(sint32)(sint16)penetration * second_len) / (sint32)total);
    adjusted_first_x -= (uint32)((sint32)(first_c * first_share) / 4096);
    adjusted_first_z -= (uint32)((sint32)(first_s * first_share) / 4096);
    adjusted_second_x -= (uint32)((sint32)(second_c * second_share) / 4096);
    adjusted_second_z -= (uint32)((sint32)(second_s * second_share) / 4096);
    result = adjusted_first_x - first_origin[0];
    first_delta->x = (crossing ? result : (uint32)((sint32)result >> 1));
    result = first_y - first_origin[1];
    first_delta->y = (crossing ? result : (uint32)((sint32)result >> 1));
    result = adjusted_first_z - first_origin[2];
    first_delta->z = (crossing ? result : (uint32)((sint32)result >> 1));
    result = adjusted_second_x - second_origin[0];
    second_delta->x = (crossing ? result : (uint32)((sint32)result >> 1));
    result = second_y - second_origin[1];
    second_delta->y = (crossing ? result : (uint32)((sint32)result >> 1));
    result = adjusted_second_z - second_origin[2];
    if (!crossing)
        result = ((sint32)result >> 1);
    second_delta->z = (result);
    return result;
}

static uint32 actor_contact_query_displacement(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second)
{
    FUNCTION_MARKER(0x800476D0, "SLUS_004.02");
    return actor_contact_compute_displacement(first, second);
}

uint32 actor_contact_resolve_pair(const ACTOR_IDENTITY *first, const ACTOR_IDENTITY *second)
{
    const ACTOR_IDENTITY *actor, *other;
    uint32 first_side, second_side, val, row, x, y, z, dx, dy, dz;
    uint32 matrix_x, matrix_y, matrix_z;
    FUNCTION_MARKER(0x80043D84, "SLUS_004.02");
    const ACTOR_COMBAT_STATE *combat_second = &actor_combat[(uint32)(second - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_first = &actor_combat[(uint32)(first - actor_identity)];
    ACTOR_CONTACT_VECTOR *delta;
    first_side = (uint32)(first - actor_identity);
    second_side = (uint32)(second - actor_identity);

    val = actor_contact_pair(first_side, second_side)->distance;
    if (val >= 3001)
        return 0;
    if (combat_first->body_locked)
    {
        val = combat_second->body_locked;
        if (val)
            return val;
    }
    val = combat_first->col_disabled;
    if (val == 1)
        return val;
    val = combat_second->col_disabled;
    if (val == 1)
        return val;
    if (!combat_first->active || !combat_second->active)
        return 0;
    actor_contact_query_displacement(first, second);
    for (row = 0; row < 2; ++row)
    {
        actor = row ? second : first;
        delta = &actor_contact_state.displacement[(uint32)(actor - actor_identity)];
        other = row ? first : second;
        if (!(uint32)delta->x && !(uint32)delta->y && !(uint32)delta->z)
            continue;
        actor_combat[(uint32)(actor - actor_identity)].body_contact = (uint8)1;
        val = (uint32)(other - actor_identity);
        actor_combat[(uint32)(actor - actor_identity)].contact_actor[val] = 1;
        if (match_control.session.mode == 8 && (sint32)round_state.flagged_actor_count >= 2)
        {
            if (actor_combat[(uint32)(actor - actor_identity)].body_locked)
            {
                delta->z = (0);
                delta->y = (0);
                delta->x = (0);
            }
            else
            {
                dx = delta->x;
                dz = delta->z;
                delta->x = (dx << 1);
                dy = delta->y;
                delta->z = (dz << 1);
                delta->y = (dy << 1);
            }
        }
        x = actor_transform[(uint32)(actor - actor_identity)].pos[0];
        dx = delta->x;
        y = actor_transform[(uint32)(actor - actor_identity)].pos[1];
        dy = delta->y;
        actor_transform[(uint32)(actor - actor_identity)].pos[0] = (x + dx);
        z = actor_transform[(uint32)(actor - actor_identity)].pos[2];
        dz = delta->z;
        actor_transform[(uint32)(actor - actor_identity)].pos[1] = (y + dy);
        matrix_x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
        dx = delta->x;
        actor_transform[(uint32)(actor - actor_identity)].pos[2] = (z + dz);
        matrix_y = actor_pose_root[(uint32)(actor - actor_identity)].word[6];
        dy = delta->y;
        actor_pose_root[(uint32)(actor - actor_identity)].word[5] = (matrix_x + dx);
        matrix_z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
        dz = delta->z;
        actor_pose_root[(uint32)(actor - actor_identity)].word[6] = (matrix_y + dy);
        actor_pose_root[(uint32)(actor - actor_identity)].word[7] = (matrix_z + dz);
    }
    return 0;
}

uint32 actor_contact_update_body_radii(const ACTOR_IDENTITY *actor)
{
    const ACTOR_ANIMATION_RECORD *animation;
    const uint16 *radii;
    uint32 character, flags, mode, row, val, active = 0, start;
    sint32 frame;
    FUNCTION_MARKER(0x8003EC64, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    const ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    ACTOR_CONTACT_SPHERE *body = actor_contact_state.body[(uint32)(actor - actor_identity)];
    character = (sint16)identity_actor->character;
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    flags = animation_record_field(animation, contact_shape_flags);
    radii = actor_contact_body_radius_profiles[actor_contact_radius_profile_keys[character][0]];
    mode = flags & 15;
    if (!mode)
    {
        if (!(flags & 0x1000))
        {
            active = 1;
        }
        else
        {
            start = animation_record_field(animation, attack_first_frame);
            if (!start)
            {
                active = 1;
            }
            else
            {
                frame = (sint16)motion_playback_actor->frame;
                if ((sint32)start - 8 < frame)
                    active = frame < animation_record_field(animation, attack_last_frame);
            }
        }
        for (row = 0; row < 8; ++row)
        {
            if (active && ((((sint16)flags) >> (row + 4)) & 1))
                val = 0;
            else
                val = radii[row];
            body[row].radius = (uint16)val;
        }
    }
    else if (mode == 2 || mode == 4)
    {
        for (row = 8; row; --row)
            body[row - 1].radius = (uint16)(mode == 2);
    }
    else
    {
        for (row = 0; row < 8; ++row)
        {
            if (mode == 1 || mode == 5)
            {
                if (!row || row == 3)
                {
                    val = radii[row];
                    if (mode == 5)
                        val = ((sint16)val >> 1);
                }
                else
                {
                    val = 1;
                }
            }
            else if (mode == 6)
            {
                if (!row)
                    val = radii[0] + 60;
                else if (row >= 4)
                    val = 1;
                else
                    val = radii[row];
            }
            else
            {
                val = radii[row];
                if (mode == 3)
                    val = ((sint16)val >> 1);
                else if (mode == 7)
                    val += 100;
            }
            body[row].radius = (uint16)val;
        }
    }
    for (row = 0; row < 8; ++row)
    {
        animation = actor_motion_animation_rec(&motion_playback_actor->animation);
        if (animation_record_field(animation, attack_first_frame))
        {
            if (row - 1 < 2)
                body[row].radius = 0;
        }
        else if (combat_actor->airborne && motion_control_actor->reaction_active)
        {
            if (row - 6 < 2)
                body[row].radius = 0;
        }
        else
        {
            animation = actor_motion_animation_rec(&motion_playback_actor->animation);
            val = animation_record_field(animation, flags);
            if ((val & 0x20000) && (row - 6 < 2 || row == 4 || row == 5))
                body[row].radius = 0;
        }
    }
    return 0;
}

static void actor_contact_decode_packed_point(const uint8 *bytes, ACTOR_CONTACT_VECTOR *dst)
{
    uint32 packed = (uint32)bytes[0] | (uint32)bytes[1] << 8 | (uint32)bytes[2] << 16 | (uint32)bytes[3] << 24;
    uint32 tail = (uint32)bytes[3] | (uint32)bytes[4] << 8;

    dst->x = (sint32)(packed & 0x1FFF) - 4096;
    dst->y = (sint32)((packed >> 13) & 0x1FFF) - 4096;
    dst->z = (sint32)((tail >> 2) & 0x3FFF) - 8192;
}

static uint32 actor_contact_decode_point(ACTOR_RESOURCE_INPUT input, ACTOR_CONTACT_VECTOR *dst)
{
    uint32 src = input.address;
    const uint8 *bytes;
    FUNCTION_MARKER(0x80069714, "SLUS_004.02");
    bytes = actor_motion_script_view(input, 5);
    XASSERT(bytes != NULL);
    if (src > 0x7FFFFFFA && src <= 0x7FFFFFFF)
        xport_mips_overflow_exception(0x8006971C);
    actor_contact_decode_packed_point(bytes, dst);
    return src + 5;
}

static uint32 actor_contact_transform_point(ACTOR_CONTACT_VECTOR *output, const ACTOR_CONTACT_VECTOR *delta, const ACTOR_CONTACT_VECTOR *origin)
{
    uint32 x;
    uint32 y;
    uint32 z;
    uint32 dx;
    uint32 dy;
    uint32 dz;
    uint32 enabled;
    uint32 pivot_x;
    uint32 pivot_z;
    uint32 s;
    uint32 c;
    uint32 offset_x;
    uint32 offset_z;
    uint32 product;
    uint32 rotated_x;
    uint32 rotated_z;
    uint32 first;
    uint32 second;
    uint32 result;
    FUNCTION_MARKER(0x8006A230, "SLUS_004.02");
    x = origin->v[0];
    z = origin->v[2];
    dx = delta->v[0];
    dy = delta->v[1];
    dz = delta->v[2];
    enabled = actor_contact_state.transform.turn;
    y = origin->v[1];
    if (enabled)
    {
        pivot_x = actor_contact_state.transform.pivot.x;
        c = actor_contact_state.transform.pivot_cosine;
        offset_x = pivot_x - x;
        pivot_z = actor_contact_state.transform.pivot.z;
        s = actor_contact_state.transform.pivot_sine;
        offset_z = pivot_z - z;
        product = offset_x * c - offset_z * s;
        rotated_x = ((sint32)product / 4096);
        product = offset_x * s + offset_z * c;
        rotated_z = ((sint32)product / 4096);
        x = pivot_x - rotated_x;
        z = pivot_z - rotated_z;
    }
    c = actor_contact_state.transform.cosine;
    product = dx * c;
    first = ((sint32)product / 4096);
    s = actor_contact_state.transform.sine;
    product = dz * s;
    second = ((sint32)product / 4096);
    output->x = (x + first - second);
    output->y = (y + dy);
    s = actor_contact_state.transform.sine;
    product = dx * s;
    first = ((sint32)product / 4096);
    c = actor_contact_state.transform.cosine;
    product = dz * c;
    second = ((sint32)product / 4096);
    result = z + first + second;
    output->z = (result);
    return result;
}

static void actor_contact_update_segs(const ACTOR_IDENTITY *actor)
{
    ACTOR_CONTACT_VECTOR origin, prev_origin, first_delta, second_delta;
    ACTOR_CONTACT_SEGMENT *first, *second;
    const ACTOR_ANIMATION_RECORD *animation;
    ACTOR_ANIMATION_REFERENCE script_src;
    const uint8 *script_header;
    uint32 side, sequence, val, other, offset, header, selector, mode, frame, cursor, x, y, z, row;
    sint32 angle;
    FUNCTION_MARKER(0x8006A3BC, "SLUS_004.02");
    const ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(actor - actor_identity)];
    const ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    script_src = motion_playback_actor->animation;
    side = (uint32)(actor - actor_identity);
    sequence = animation_record_field(animation, special_script);
    first = &actor_contact_state.seg[side][0];
    second = &actor_contact_state.seg[side][1];
    val = motion_control_actor->active_seg_count;
    if (!val)
        return;
    script_header = actor_motion_script_view(animation_resource_payload_input(&script_src, sequence), 1);
    XASSERT(script_header != NULL);
    if (script_header[0] >= 24)
        return;
    val = (sint16)transform_actor->facing[0].heading;
    other = (sint16)transform_actor->angle[1];
    angle = (val - other);
    actor_contact_state.transform.turn = ((uint32)angle);
    if (angle)
    {
        for (row = 0; row < 3; ++row)
        {
            val = actor_pose_root[(uint32)(actor - actor_identity)].word[5 + row];
            actor_contact_state.transform.pivot.v[row] = val;
        }
        angle = -angle;
        if (angle < 0)
            angle += 15;
        offset = ((uint32)(angle >> 3)) & 0x1FFE;
        val = rsin((offset) >> 1);
        actor_contact_state.transform.pivot_sine = (val);
        val = rcos((offset) >> 1);
        actor_contact_state.transform.pivot_cosine = (val);
    }
    angle = -(sint16)transform_actor->facing[0].heading;
    if (angle < 0)
        angle += 15;
    offset = ((uint32)(angle >> 3)) & 0x1FFE;
    val = rsin((offset) >> 1);
    actor_contact_state.transform.sine = (val);
    val = rcos((offset) >> 1);
    actor_contact_state.transform.cosine = (val);
    script_header = actor_motion_script_view(animation_resource_payload_input(&script_src, sequence), 6);
    XASSERT(script_header != NULL);
    val = script_header[4];
    other = script_header[5];
    header = (val << 8) | other;
    selector = actor_contact_state.seg_selector[side];
    offset = 0;
    if (selector == 1)
        offset = (header & 0x7FFF) >> 4;
    else if (selector == 2)
    {
        if (header & 0x8000)
            offset = (header & 0x7FFE) >> 3;
    }
    else if (selector)
    {
        return;
    }
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    frame = (sint16)motion_playback_actor->frame;
    val = animation_record_field(animation, attack_first_frame);
    mode = header & 15;
    frame -= val;
    if (mode >= 15)
        return;
    cursor = sequence + offset + 6;
    switch (mode)
    {
        case 0:
            cursor += frame * 10;
            break;
        case 1:
            cursor += frame * 5 + 5;
            break;
        case 2:
            cursor += frame * 10 + 10;
            break;
        case 3:
        case 4:
            cursor += frame * 15 + 5;
            break;
        case 5:
            cursor += frame * 20;
            break;
        case 6:
        case 7:
        case 9:
            cursor += frame * 10 + 5;
            break;
        case 10:
        case 12:
        case 13:
        case 14:
            cursor += frame * 15;
            break;
        default:
            return;
    }
    origin.v[0] = (transform_actor->pos[0]);
    origin.v[1] = (transform_actor->pos[1]);
    origin.v[2] = (transform_actor->pos[2]);
    prev_origin.v[0] = ((uint32)actor_contact_state.prev_origin[side].v[0]);
    prev_origin.v[1] = ((uint32)actor_contact_state.prev_origin[side].v[1]);
    prev_origin.v[2] = ((uint32)actor_contact_state.prev_origin[side].v[2]);
    if (mode == 1 || mode == 2 || mode == 4 || mode == 6 || mode == 7)
    {
        if (!frame)
        {
            actor_contact_decode_point(animation_resource_payload_input(&script_src, cursor - (mode == 2 ? 10 : 5)), &first_delta);
            actor_contact_transform_point(&first->p[0], &first_delta, &prev_origin);
        }
        else
        {
            for (row = 0; row < 3; ++row)
            {
                val = actor_contact_state.prev_end[side][0].v[row];
                first->p[0].v[row] = val;
            }
        }
        cursor = actor_contact_decode_point(animation_resource_payload_input(&script_src, cursor), &second_delta);
    }
    else
    {
        cursor = actor_contact_decode_point(animation_resource_payload_input(&script_src, cursor), &first_delta);
        actor_contact_transform_point(&first->p[0], &first_delta, &origin);
        cursor = actor_contact_decode_point(animation_resource_payload_input(&script_src, cursor), &second_delta);
    }
    actor_contact_transform_point(&first->p[1], &second_delta, &origin);
    switch (mode)
    {
        case 2:
        case 3:
            if (!frame)
            {
                actor_contact_decode_point(animation_resource_payload_input(&script_src, cursor - (mode == 2 ? 10 : 15)), &first_delta);
                actor_contact_transform_point(&second->p[0], &first_delta, &prev_origin);
            }
            else
            {
                for (row = 0; row < 3; ++row)
                {
                    val = actor_contact_state.prev_end[side][1].v[row];
                    second->p[0].v[row] = val;
                }
            }
            actor_contact_decode_point(animation_resource_payload_input(&script_src, cursor), &second_delta);
            actor_contact_transform_point(&second->p[1], &second_delta, &origin);
            return;
        case 4:
        case 5:
            cursor = actor_contact_decode_point(animation_resource_payload_input(&script_src, cursor), &first_delta);
            actor_contact_transform_point(&second->p[0], &first_delta, &origin);
            actor_contact_decode_point(animation_resource_payload_input(&script_src, cursor), &second_delta);
            actor_contact_transform_point(&second->p[1], &second_delta, &origin);
            return;
        case 6:
        case 10:
            actor_contact_decode_point(animation_resource_payload_input(&script_src, cursor), &first_delta);
            actor_contact_transform_point(&second->p[0], &first_delta, &origin);
            x = first->p[1].v[0];
            y = first->p[1].v[1];
            z = first->p[1].v[2];
            second->p[1].v[0] = (x);
            second->p[1].v[1] = (y);
            second->p[1].v[2] = (z);
            return;
        case 7:
        case 11:
            actor_contact_decode_point(animation_resource_payload_input(&script_src, cursor), &second_delta);
            x = first->p[1].v[0];
            y = first->p[1].v[1];
            z = first->p[1].v[2];
            second->p[0].v[0] = (x);
            second->p[0].v[1] = (y);
            second->p[0].v[2] = (z);
            actor_contact_transform_point(&second->p[1], &second_delta, &origin);
            return;
        case 9:
            if (!frame)
            {
                actor_contact_decode_point(animation_resource_payload_input(&script_src, cursor - 5), &first_delta);
                actor_contact_transform_point(&second->p[0], &first_delta, &prev_origin);
            }
            else
            {
                for (row = 0; row < 3; ++row)
                {
                    val = actor_contact_state.prev_end[side][1].v[row];
                    second->p[0].v[row] = val;
                }
            }
            break;
        case 12:
            actor_contact_decode_point(animation_resource_payload_input(&script_src, cursor), &first_delta);
            actor_contact_transform_point(&second->p[0], &first_delta, &origin);
            break;
        case 13:
            actor_contact_decode_point(animation_resource_payload_input(&script_src, cursor), &second_delta);
            x = first->p[0].v[0];
            y = first->p[0].v[1];
            z = first->p[0].v[2];
            second->p[0].v[0] = (x);
            second->p[0].v[1] = (y);
            second->p[0].v[2] = (z);
            actor_contact_transform_point(&second->p[1], &second_delta, &origin);
            return;
        case 14:
            actor_contact_decode_point(animation_resource_payload_input(&script_src, cursor), &second_delta);
            actor_contact_transform_point(&second->p[1], &second_delta, &origin);
            x = second->p[1].v[0];
            y = second->p[1].v[1];
            z = second->p[1].v[2];
            second->p[0].v[0] = (x);
            second->p[0].v[1] = (y);
            second->p[0].v[2] = (z);
            return;
        default:
            return;
    }
    x = first->p[0].v[0];
    y = first->p[0].v[1];
    z = first->p[0].v[2];
    second->p[1].v[0] = (x);
    second->p[1].v[1] = (y);
    second->p[1].v[2] = (z);
    return;
}

uint32 actor_contact_seed_root_motion(const ACTOR_IDENTITY *object)
{
    uint32 result;
    FUNCTION_MARKER(0x800409E8, "SLUS_004.02");
    actor_contact_state.motion[(uint32)(object - actor_identity)].root_prev.v[0] = (actor_pose_root[(uint32)(object - actor_identity)].word[5]);
    actor_contact_state.motion[(uint32)(object - actor_identity)].root_prev.v[1] = (actor_pose_root[(uint32)(object - actor_identity)].word[6]);
    result = actor_pose_root[(uint32)(object - actor_identity)].word[7];
    actor_contact_state.motion[(uint32)(object - actor_identity)].root_prev.v[2] = (result);
    return result;
}

uint32 actor_contact_update_root_motion(const ACTOR_IDENTITY *object)
{
    uint32 cur;
    uint32 prev;
    uint32 first;
    FUNCTION_MARKER(0x80040A0C, "SLUS_004.02");
    cur = actor_pose_root[(uint32)(object - actor_identity)].word[5];
    prev = actor_contact_state.motion[(uint32)(object - actor_identity)].root_prev.v[0];
    actor_contact_state.motion[(uint32)(object - actor_identity)].root_delta.v[0] = (cur - prev);
    cur = actor_pose_root[(uint32)(object - actor_identity)].word[6];
    prev = actor_contact_state.motion[(uint32)(object - actor_identity)].root_prev.v[1];
    first = actor_pose_root[(uint32)(object - actor_identity)].word[5];
    actor_contact_state.motion[(uint32)(object - actor_identity)].root_delta.v[1] = (cur - prev);
    cur = actor_pose_root[(uint32)(object - actor_identity)].word[7];
    prev = actor_contact_state.motion[(uint32)(object - actor_identity)].root_prev.v[2];
    actor_contact_state.motion[(uint32)(object - actor_identity)].root_prev.v[0] = (first);
    actor_contact_state.motion[(uint32)(object - actor_identity)].root_delta.v[2] = (cur - prev);
    actor_contact_state.motion[(uint32)(object - actor_identity)].root_prev.v[1] = (actor_pose_root[(uint32)(object - actor_identity)].word[6]);
    cur = actor_pose_root[(uint32)(object - actor_identity)].word[7];
    actor_contact_state.motion[(uint32)(object - actor_identity)].root_prev.v[2] = (cur);
    return cur;
}

uint32 actor_contact_accept_attack_delta(const ACTOR_IDENTITY *dst, const ACTOR_IDENTITY *src)
{
    uint32 result;
    FUNCTION_MARKER(0x80040A94, "SLUS_004.02");
    actor_contact_state.motion[(uint32)(dst - actor_identity)].received_delta.v[0] = ((uint32)actor_contact_state.motion[(uint32)(src - actor_identity)].attack_delta.v[0]);
    actor_contact_state.motion[(uint32)(dst - actor_identity)].received_delta.v[1] = ((uint32)actor_contact_state.motion[(uint32)(src - actor_identity)].attack_delta.v[1]);
    result = actor_contact_state.motion[(uint32)(src - actor_identity)].attack_delta.v[2];
    actor_contact_state.motion[(uint32)(dst - actor_identity)].received_delta.v[2] = (result);
    return result;
}

uint32 actor_contact_update_geometry(const ACTOR_IDENTITY *actor)
{
    SVECTOR vectors[6];
    VECTOR t;
    const ACTOR_ANIMATION_RECORD *animation;
    ACTOR_ANIMATION_REFERENCE script_src;
    const uint8 *script_header;
    uint32 row, axis, translation, val, sequence, count, bone;
    ACTOR_POSE_MATRIX *matrix;
    uint32 *output;
    const uint32 *src;
    sint32 frame, type;
    FUNCTION_MARKER(0x80041F6C, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    const ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    uint32 actor_id = (uint32)(actor - actor_identity);
    ACTOR_CONTACT_SPHERE *body = actor_contact_state.body[actor_id];
    ACTOR_CONTACT_HIT_SPHERE *hit = actor_contact_state.hit[actor_id];
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    frame = (sint16)motion_playback_actor->frame;
    if (frame >= animation_record_field(animation, attack_first_frame) && frame <= animation_record_field(animation, attack_last_frame))
    {
        actor_contact_update_segs(actor);
    }
    else
    {
        for (row = 0; row < 6; ++row)
        {
            vectors[row] = actor_contact_probe_offsets[row];
        }
        type = (sint16)identity_actor->motion_character;
        if (type == 4)
        {
            for (row = 0; row < 2; ++row)
            {
                matrix = &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[10].world;
                output = &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[row ? 19 : 18].world.word[5];
                ApplyMatrix(&matrix->sdk, &vectors[row + 0], &t);
                output[0] = t.vx;
                output[1] = t.vy;
                output[2] = t.vz;
                for (axis = 0; axis < 3; ++axis)
                {
                    translation = matrix->word[5 + axis];
                    val = output[axis];
                    output[axis] = val + translation;
                }
            }
            type = (sint16)identity_actor->motion_character;
        }
        if (type == 14)
        {
            if ((sint16)identity_actor->character == 20)
            {
                for (row = 0; row < 2; ++row)
                {
                    matrix = &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[row ? 2 : 11].world;
                    output = &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[row ? 23 : 22].world.word[5];
                    ApplyMatrix(&matrix->sdk, &vectors[row + 2], &t);
                    output[0] = t.vx;
                    output[1] = t.vy;
                    output[2] = t.vz;
                    for (axis = 0; axis < 3; ++axis)
                    {
                        translation = matrix->word[5 + axis];
                        val = output[axis];
                        output[axis] = val + translation;
                    }
                }
            }
            type = (sint16)identity_actor->motion_character;
        }
        if (type == 19)
        {
            for (row = 0; row < 2; ++row)
            {
                matrix = &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[row ? 2 : 11].world;
                output = &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[row ? 23 : 21].world.word[5];
                ApplyMatrix(&matrix->sdk, &vectors[row + 4], &t);
                output[0] = t.vx;
                output[1] = t.vy;
                output[2] = t.vz;
                for (axis = 0; axis < 3; ++axis)
                {
                    translation = matrix->word[5 + axis];
                    val = output[axis];
                    output[axis] = val + translation;
                }
            }
        }
        animation = actor_motion_animation_rec(&motion_playback_actor->animation);
        script_src = motion_playback_actor->animation;
        count = motion_control_actor->active_seg_count;
        sequence = animation_record_field(animation, special_script);
        script_header = actor_motion_script_view(animation_resource_payload_input(&script_src, sequence), 4);
        if (count)
        {
            row = 0;
            do
            {
                ACTOR_CONTACT_SEGMENT *dst = &actor_contact_state.seg[actor_id][row];
                XASSERT(script_header != NULL);
                bone = script_header[row * 2];
                if (bone == 19 && (sint16)identity_actor->character == 14)
                    bone = 6;
                if (bone < 24)
                {
                    src = &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[bone].world.word[5];
                    val = src[0];
                    dst->p[1].v[0] = val;
                    val = src[1];
                    dst->p[1].v[1] = val;
                    val = src[2];
                    dst->p[1].v[2] = val;
                }
                bone = script_header[row * 2 + 1];
                if (bone)
                {
                    if (bone == 19 && (sint16)identity_actor->character == 14)
                        bone = 6;
                    if (bone < 24)
                    {
                        src = &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[bone].world.word[5];
                        val = src[0];
                        dst->p[0].v[0] = val;
                        val = src[1];
                        dst->p[0].v[1] = val;
                        val = src[2];
                        dst->p[0].v[2] = val;
                    }
                }
                count = motion_control_actor->active_seg_count;
                ++row;
                sequence += 2;
            } while (row < count);
        }
    }
    for (row = 0; row < 14; ++row)
    {
        bone = actor_contact_hit_bones[row];
        src = &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[bone].world.word[5];
        ACTOR_CONTACT_HIT_SPHERE *sphere = &hit[row];
        val = src[0];
        sphere->pos.x = val;
        val = src[1];
        sphere->pos.y = val;
        val = src[2];
        sphere->pos.z = val;
        if (row == 8)
        {
            val = sphere->pos.y;
            sphere->pos.y = (val - 120);
        }
        if (row == 11)
        {
            val = sphere->pos.y;
            sphere->pos.y = (val - 60);
        }
    }
    for (row = 0; row < 8; ++row)
    {
        bone = actor_contact_body_bones[row];
        src = &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[bone].world.word[5];
        ACTOR_CONTACT_SPHERE *sphere = &body[row];
        val = src[0];
        sphere->pos.x = val;
        val = src[1];
        sphere->pos.y = val;
        val = src[2];
        sphere->pos.z = val;
    }
    val = hit[0].pos.x;
    actor_contact_state.motion[(uint32)(actor - actor_identity)].hit_anchor.v[0] = (val);
    val = hit[0].pos.y;
    actor_contact_state.motion[(uint32)(actor - actor_identity)].hit_anchor.v[1] = (val);
    val = hit[0].pos.z;
    actor_contact_state.motion[(uint32)(actor - actor_identity)].hit_anchor.v[2] = (val);
    return val;
}

static uint32 actor_contact_seg_intersects(const ACTOR_CONTACT_SEGMENT *seg, const ACTOR_CONTACT_HIT_SPHERE *sphere)
{
    uint32 order[3] = {0, 8, 4};
    uint32 axis, offset, first, last, difference, extent, center, radius, point, x0, z0, x1, z1, dx, dy, dz, y0, y1, lower, upper, ratio, numerator, product_x, product_z, endpoint, pass, clip, val, norm, proj, relative_x, relative_z, sphere_x, sphere_z, distance;
    FUNCTION_MARKER(0x8004770C, "SLUS_004.02");
    for (axis = 0; axis < 3; ++axis)
    {
        offset = order[axis];
        last = seg->p[1].v[offset >> 2];
        first = seg->p[0].v[offset >> 2];
        difference = last - first;
        if ((sint32)difference < 0)
            difference = first - last;
        extent = ((sint32)difference / 2);
        last = seg->p[1].v[offset >> 2];
        first = seg->p[0].v[offset >> 2];
        center = ((sint32)(last + first) / 2);
        radius = sphere->radius;
        point = sphere->pos.v[offset >> 2];
        extent += radius;
        difference = point - center;
        if ((sint32)difference < 0)
            difference = center - point;
        if ((sint32)extent < (sint32)difference)
            return 0;
    }
    first = seg->p[0].v[0];
    last = seg->p[1].v[0];
    dy = seg->p[1].v[1];
    y0 = seg->p[0].v[1];
    dz = seg->p[1].v[2];
    val = seg->p[0].v[2];
    x0 = first;
    z0 = seg->p[0].v[2];
    x1 = seg->p[1].v[0];
    dx = last - first;
    z1 = seg->p[1].v[2];
    dy -= y0;
    y0 = seg->p[0].v[1];
    y1 = seg->p[1].v[1];
    dz -= val;
    if (y0 != y1)
    {
        radius = sphere->radius;
        point = sphere->pos.y;
        lower = point - radius;
        upper = point + radius;
        for (pass = 0; pass < 2; ++pass)
        {
            if (!pass)
            {
                clip = (sint32)upper < (sint32)((sint32)y1 < (sint32)y0 ? y0 : y1);
                numerator = (upper - y0) << 12;
                endpoint = (sint32)y1 < (sint32)y0 ? 0 : 1;
            }
            else if ((sint32)y1 < (sint32)y0)
            {
                val = seg->p[1].v[1];
                clip = (sint32)val < (sint32)lower;
                if (clip)
                    y0 = seg->p[0].v[1];
                numerator = (lower - y0) << 12;
                endpoint = 1;
            }
            else
            {
                val = seg->p[0].v[1];
                clip = (sint32)val < (sint32)lower;
                numerator = (lower - val) << 12;
                endpoint = 0;
            }
            if (clip)
            {
                ratio = ((sint64)(sint32)numerator / (sint64)(sint32)dy);
                product_x = ratio * dx;
                product_z = ratio * dz;
                first = seg->p[0].v[0];
                first += (uint32)((sint32)product_x / 4096);
                last = seg->p[0].v[2];
                last += (uint32)((sint32)product_z / 4096);
                if (!endpoint)
                {
                    x0 = first;
                    z0 = last;
                }
                else
                {
                    x1 = first;
                    z1 = last;
                }
            }
        }
    }
    dx = x1 - x0;
    dz = z1 - z0;
    sphere_x = sphere->pos.x;
    relative_x = x0 - sphere_x;
    sphere_z = sphere->pos.z;
    relative_z = z0 - sphere_z;
    norm = dx * dx + dz * dz;
    proj = 0 - (dx * relative_x + dz * relative_z);
    if (!norm || (sint32)proj < 0)
    {
        distance = relative_x * relative_x + relative_z * relative_z;
    }
    else if ((sint32)norm < (sint32)proj)
    {
        relative_x = x1 - sphere_x;
        relative_z = z1 - sphere_z;
        distance = relative_x * relative_x + relative_z * relative_z;
    }
    else
    {
        numerator = dx * proj;
        relative_x += (uint32)((sint64)(sint32)numerator / (sint64)(sint32)norm);
        numerator = dz * proj;
        relative_z += (uint32)((sint64)(sint32)numerator / (sint64)(sint32)norm);
        distance = relative_x * relative_x + relative_z * relative_z;
    }
    return (sint32)sphere->radius_sq >= (sint32)distance;
}

static uint32 actor_contact_find_attack_hit(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, ACTOR_HIT_RESULT *output)
{
    const ACTOR_CONTACT_SEGMENT *seg;
    uint32 count;
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 model;
    uint32 part;
    FUNCTION_MARKER(0x80047BBC, "SLUS_004.02");
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_opponent = &actor_combat[(uint32)(opponent - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    model = animation_record_field(animation, special_script);
    const uint8 *script_header = actor_motion_script_view(animation_resource_payload_input(&motion_playback_actor->animation, model), 1);
    XASSERT(script_header != NULL);
    if (script_header[0] < 24)
    {
        count = combat_actor->attack_seg_count;
        seg = actor_contact_state.seg[(uint32)(actor - actor_identity)];
        if (count >= 5)
            count = 4;
    }
    else
    {
        uint32 side = (uint32)(actor - actor_identity);
        if (!side)
            count = effect_control.seg_count[EFFECT_SIDE_PRIMARY];
        else
            count = effect_control.seg_count[EFFECT_SIDE_SECONDARY];
        seg = effects_get_segs(side != 0, 0);
    }
    for (part = 0; (sint32)part < (sint32)count; ++part)
    {
        const ACTOR_CONTACT_HIT_SPHERE *sphere;
        uint32 idx;
        if ((sint16)combat_opponent->hit_pause_ticks)
            return 0;
        sphere = actor_contact_state.hit[(uint32)(opponent - actor_identity)];
        for (idx = 0; idx < 14; ++idx)
        {
            if (actor_contact_seg_intersects(seg, sphere))
            {
                uint32 val;
                uint32 start;
                output->part = (uint16)idx;
                val = seg->p[1].v[0];
                output->pos.x = (val);
                val = seg->p[1].v[1];
                output->pos.y = (val);
                val = seg->p[1].v[2];
                output->pos.z = (val);
                val = (uint16)seg->p[1].v[0];
                start = (uint16)seg->p[0].v[0];
                output->dir[0] = ((uint16)(val - start));
                val = (uint16)seg->p[1].v[1];
                start = (uint16)seg->p[0].v[1];
                output->dir[1] = ((uint16)(val - start));
                val = (uint16)seg->p[1].v[2];
                start = (uint16)seg->p[0].v[2];
                output->dir[2] = ((uint16)(val - start));
                return 1;
            }
            ++sphere;
        }
        ++seg;
    }
    return 0;
}

static uint32 actor_contact_test_attack(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, ACTOR_HIT_RESULT *output)
{
    uint32 result;
    FUNCTION_MARKER(0x80047D5C, "SLUS_004.02");
    result = actor_contact_find_attack_hit(actor, opponent, output);
    return (sint32)(sint16)result;
}

uint32 actor_contact_init_hit_radii(const ACTOR_IDENTITY *object)
{
    uint32 character;
    const sint16 *radii;
    uint32 idx;
    FUNCTION_MARKER(0x8003F044, "SLUS_004.02");
    ACTOR_CONTACT_HIT_SPHERE *hit = actor_contact_state.hit[(uint32)(object - actor_identity)];
    character = (sint16)object->character;
    radii = actor_contact_hit_radius_profiles[actor_contact_radius_profile_keys[character][1]];
    for (idx = 0; idx < 14; ++idx)
    {
        sint32 val = radii[idx];
        hit[idx].radius = (sint16)val;
        hit[idx].radius_sq = (val * val);
    }
    return 0;
}

uint32 actor_contact_test_recs(const ACTOR_IDENTITY *first_actor, const ACTOR_IDENTITY *second_actor, const ACTOR_CONTACT_SEGMENT *recs)
{
    const ACTOR_IDENTITY *actor;
    uint32 pass, category, rec_idx, mask, bit, end, start;
    FUNCTION_MARKER(0x80047F14, "SLUS_004.02");
    const ACTOR_CONTACT_HIT_SPHERE *capsule;
    const ACTOR_CONTACT_SEGMENT *rec;
    ACTOR_HIT_RESULT *output;
    mask = 0;
    actor = first_actor;
    bit = 2;
    for (pass = 0; pass < 2; ++pass)
    {
        output = &actor_contact_state.result[(uint32)(actor - actor_identity)][0];
        capsule = actor_contact_state.hit[(uint32)(actor - actor_identity)];
        for (category = 0; category < 14; ++category, ++capsule)
        {
            if (capsule->radius == 0)
                continue;
            rec = recs;
            for (rec_idx = 0; rec_idx < 4; ++rec_idx, ++rec)
            {
                if (!actor_contact_seg_intersects(rec, capsule))
                    continue;
                output->part = (uint16)category;
                output->pos.x = ((uint32)rec->p[1].v[0]);
                output->pos.y = ((uint32)rec->p[1].v[1]);
                output->pos.z = ((uint32)rec->p[1].v[2]);
                end = (uint16)rec->p[1].v[0];
                start = (uint16)rec->p[0].v[0];
                output->dir[0] = (uint16)(end - start);
                end = (uint16)rec->p[1].v[1];
                start = (uint16)rec->p[0].v[1];
                output->dir[1] = (uint16)(end - start);
                end = (uint16)rec->p[1].v[2];
                start = (uint16)rec->p[0].v[2];
                mask |= bit;
                output->dir[2] = (uint16)(end - start);
                break;
            }
            if (rec_idx < 4)
                break;
        }
        actor = second_actor;
        bit = 1;
    }
    return mask;
}

uint32 actor_contact_test_sphere(const ACTOR_IDENTITY *first_actor, const ACTOR_IDENTITY *second_actor, const ACTOR_CONTACT_HIT_SPHERE *sphere, VECTOR *output)
{
    const ACTOR_IDENTITY *actor = first_actor;
    const ACTOR_CONTACT_SEGMENT *seg;
    uint32 count;
    uint32 mask = 0;
    uint32 bit = 2;
    uint32 pass;
    uint32 part;
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 model;
    uint32 side;
    uint32 end;
    uint32 start;

    FUNCTION_MARKER(0x80047D98, "SLUS_004.02");
    for (pass = 0; pass < 2; ++pass)
    {
        animation = actor_motion_animation_rec(&actor_motion.playback[(uint32)(actor - actor_identity)].animation);
        model = animation_record_field(animation, special_script);
        const uint8 *script_header = actor_motion_script_view(animation_resource_payload_input(&actor_motion.playback[(uint32)(actor - actor_identity)].animation, model), 1);
        XASSERT(script_header != NULL);
        if (script_header[0] < 24)
        {
            count = actor_combat[(uint32)(actor - actor_identity)].attack_seg_count;
            seg = actor_contact_state.seg[(uint32)(actor - actor_identity)];
            if (count >= 5)
                count = 4;
        }
        else
        {
            side = (uint32)(actor - actor_identity);
            mask |= 8;
            count = (side ? effect_control.seg_count[EFFECT_SIDE_SECONDARY] : effect_control.seg_count[EFFECT_SIDE_PRIMARY]);
            seg = effects_get_segs(side != 0, 0);
        }
        for (part = 0; (sint32)part < (sint32)count; ++part, ++seg)
        {
            if (!actor_contact_seg_intersects(seg, sphere))
                continue;
            end = seg->p[1].v[0];
            start = seg->p[0].v[0];
            output->vx = (end - start);
            end = seg->p[1].v[1];
            start = seg->p[0].v[1];
            output->vy = (end - start);
            end = seg->p[1].v[2];
            start = seg->p[0].v[2];
            mask |= bit;
            output->vz = (end - start);
            break;
        }
        actor = second_actor;
        bit = 1;
    }
    return mask;
}

static uint32 actor_contact_sample_segs(const ACTOR_IDENTITY *object)
{
    uint32 slot;
    ACTOR_CONTACT_SEGMENT *segs;
    uint32 first;
    uint32 second;
    uint32 third;
    uint32 fourth;
    uint32 fifth;
    uint32 sixth;
    FUNCTION_MARKER(0x8006AA9C, "SLUS_004.02");
    const ACTOR_TRANSFORM *transform_object = &actor_transform[(uint32)(object - actor_identity)];
    slot = (uint32)(object - actor_identity);
    segs = actor_contact_state.seg[slot];
    actor_contact_state.prev_origin[slot].v[0] = (transform_object->pos[0]);
    actor_contact_state.prev_origin[slot].v[1] = (transform_object->pos[1]);
    actor_contact_state.prev_origin[slot].v[2] = (transform_object->pos[2]);
    actor_contact_state.prev_end[slot][0].v[0] = ((uint32)segs[0].p[1].v[0]);
    actor_contact_state.prev_end[slot][0].v[1] = ((uint32)segs[0].p[1].v[1]);
    actor_contact_state.prev_end[slot][0].v[2] = ((uint32)segs[0].p[1].v[2]);
    actor_contact_state.prev_end[slot][1].v[0] = ((uint32)segs[1].p[1].v[0]);
    actor_contact_state.prev_end[slot][1].v[1] = ((uint32)segs[1].p[1].v[1]);
    actor_contact_state.prev_end[slot][1].v[2] = ((uint32)segs[1].p[1].v[2]);
    first = segs[0].p[1].v[0];
    second = segs[0].p[1].v[1];
    third = segs[0].p[1].v[2];
    fourth = segs[1].p[1].v[0];
    fifth = segs[1].p[1].v[1];
    sixth = segs[1].p[1].v[2];
    segs[0].p[0].v[0] = (first);
    segs[0].p[0].v[1] = (second);
    segs[0].p[0].v[2] = (third);
    segs[1].p[0].v[0] = (fourth);
    segs[1].p[0].v[1] = (fifth);
    segs[1].p[0].v[2] = (sixth);
    return first;
}

void actor_contact_select_segs(const ACTOR_IDENTITY *object)
{
    uint32 state;
    uint32 idx;
    FUNCTION_MARKER(0x8006A370, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_object = object;
    state = identity_object->character;
    idx = (uint32)(object - actor_identity);
    if (state - 14 < 2)
    {
        actor_contact_state.seg_selector[idx] = 1;
        return;
    }
    actor_contact_state.seg_selector[idx] = 0;
    return;
}

uint32 actor_contact_sample_delta(const ACTOR_IDENTITY *object)
{
    uint32 cur_x;
    uint32 prev_x;
    uint32 prev_y;
    uint32 prev_z;
    uint32 cur_y;
    uint32 cur_z;
    uint32 result;
    FUNCTION_MARKER(0x80040A60, "SLUS_004.02");
    const ACTOR_CONTACT_SEGMENT *segs = actor_contact_state.seg[(uint32)(object - actor_identity)];
    cur_x = segs[0].p[1].v[0];
    prev_x = segs[0].p[0].v[0];
    prev_y = segs[0].p[0].v[1];
    prev_z = segs[0].p[0].v[2];
    actor_contact_state.motion[(uint32)(object - actor_identity)].attack_delta.v[0] = (cur_x - prev_x);
    cur_y = segs[0].p[1].v[1];
    cur_z = segs[0].p[1].v[2];
    result = cur_y - prev_y;
    actor_contact_state.motion[(uint32)(object - actor_identity)].attack_delta.v[1] = (result);
    actor_contact_state.motion[(uint32)(object - actor_identity)].attack_delta.v[2] = (cur_z - prev_z);
    return result;
}

uint32 actor_contact_reset_results(const ACTOR_IDENTITY *object)
{
    uint32 idx;
    FUNCTION_MARKER(0x80044008, "SLUS_004.02");
    ACTOR_COMBAT_STATE *combat_object = &actor_combat[(uint32)(object - actor_identity)];
    combat_object->attack_connected = (uint8)0;
    combat_object->attack_missed = (uint8)0;
    combat_object->contact_pending = (uint8)0;
    combat_object->hit_freeze_frames = (uint16)0;
    combat_object->received_special_hit = (uint8)0;
    for (idx = 0; idx < 2; ++idx)
    {
        ACTOR_HIT_RESULT *dst = &actor_contact_state.result[(uint32)(object - actor_identity)][idx];
        uint32 offset;
        dst->base_damage = (uint16)0;
        dst->damage = (uint16)0;
        for (offset = 0; offset < ACTOR_HIT_FLAG_COUNT; ++offset)
            dst->flags[offset] = 0;
    }
    return 0;
}

uint32 actor_contact_update_hit(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    ACTOR_HIT_RESULT *rec = NULL;
    uint32 row, side, val, other, kind, attack, hit;
    ACTOR_ANIMATION_REFERENCE animation;
    sint32 frame;
    FUNCTION_MARKER(0x8004406C, "SLUS_004.02");
    ACTOR_ROUTING *routing_actor = &actor_routing[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_CONTROL *motion_control_opponent = &actor_motion.control[(uint32)(opponent - actor_identity)];
    ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_opponent = &actor_motion.playback[(uint32)(opponent - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    ACTOR_COMBAT_STATE *combat_opponent = &actor_combat[(uint32)(opponent - actor_identity)];
    ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    for (row = 0; row < 2; ++row)
    {
        if (!actor_contact_state.result[(uint32)(opponent - actor_identity)][row].flags[ACTOR_HIT_ACTIVE])
            rec = &actor_contact_state.result[(uint32)(opponent - actor_identity)][row];
    }
    if (!rec || combat_actor->col_disabled || combat_opponent->col_disabled || !combat_actor->active || !combat_opponent->active)
        goto animation_end;
    side = (uint32)(opponent - actor_identity);
    if (motion_control_actor->attack_seen[side])
        goto animation_end;
    if (motion_playback_actor->attack_mask == 0x10F && motion_playback_opponent->hit_height == 12)
    {
        animation = motion_playback_opponent->animation;
        frame = (sint16)motion_playback_opponent->frame;
        if (frame >= animation_record_field(actor_motion_animation_rec(&animation), secondary_kind) && frame <= (sint32)animation_record_field(actor_motion_animation_rec(&animation), airborne_last_frame) - 5)
            goto animation_end;
        if (combat_opponent->airborne)
            goto animation_end;
    }
    if (match_control.session.mode - 7 < 2 && combat_opponent->flagged)
        goto animation_end;
    kind = motion_control_opponent->pose_variant;
    attack = motion_playback_actor->attack_mask;
    if (kind == 2)
        attack |= 1;
    if (combat_actor->special_hit && combat_opponent->ai_enabled && combat_opponent->contact_actor[(uint32)(actor - actor_identity)])
    {
        for (row = 0; row < 3; ++row)
        {
            val = actor_pose_root[(uint32)(opponent - actor_identity)].word[5 + row];
            rec->pos.v[row] = val;
        }
        for (row = 0; row < 3; ++row)
        {
            val = actor_pose_root[(uint32)(actor - actor_identity)].word[5 + row];
            other = actor_pose_root[(uint32)(opponent - actor_identity)].word[5 + row];
            rec->dir[row] = (uint16)((sint32)(val - other) >> 1);
        }
        hit = 1;
        sound_play_special_contact();
    }
    else
    {
        hit = actor_contact_test_attack(actor, opponent, rec);
    }
    if (!hit)
        goto animation_end;
    val = (uint16)motion_playback_opponent->properties;
    if (!(attack & val & 7))
        goto animation_end;
    side = (uint32)(opponent - actor_identity);
    motion_control_actor->attack_seen[side] = 1;
    motion_control_actor->attack_registered = (uint8)1;
    combat_actor->attack_connected = (uint8)1;
    side = (uint32)(opponent - actor_identity);
    routing_actor->connected_peer = ((uint8)side);
    motion_control_opponent->reaction_active = (uint8)1;
    combat_opponent->contact_pending = (uint8)1;
    animation = motion_playback_actor->animation;
    val = animation_record_field(actor_motion_animation_rec(&animation), metadata_type);
    combat_opponent->hit_freeze_frames = ((uint16)val);
    rec->flags[ACTOR_HIT_ACTIVE] = (uint8)1;
    val = (uint32)(actor - actor_identity);
    rec->flags[ACTOR_HIT_SOURCE] = ((uint8)val);
    val = combat_actor->special_hit;
    combat_opponent->received_special_hit = ((uint8)val);
    if ((sint16)motion_control_actor->action == 2200)
        combat_opponent->hit_freeze_frames = (uint16)30;
    if ((sint16)motion_playback_actor->power || combat_opponent->airborne)
        combat_opponent->hit_pause_ticks = (uint16)4;
animation_end:
    animation = motion_playback_actor->animation;
    val = animation_record_field(actor_motion_animation_rec(&animation), attack_last_frame);
    frame = (sint16)motion_playback_actor->frame;
    if (val == (uint32)frame)
    {
        val = motion_control_actor->attack_registered;
        if (!val)
            combat_actor->attack_missed = (uint8)1;
        return 1;
    }
    return frame;
}

uint32 actor_contact_classify_hit(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, ACTOR_HIT_RESULT *flags)
{
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 idx;
    uint32 val;
    uint32 first;
    uint32 second;
    uint32 active = 0;
    sint32 limit;
    sint32 frame;
    FUNCTION_MARKER(0x80044A8C, "SLUS_004.02");
    const ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_opponent = &actor_motion.playback[(uint32)(opponent - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_opponent = &actor_combat[(uint32)(opponent - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    if (!(sint16)motion_playback_opponent->power)
    {
        flags->flags[ACTOR_HIT_ZERO_DAMAGE] = (uint8)1;
        return 1;
    }
    animation = actor_motion_animation_rec(&motion_playback_opponent->animation);
    idx = animation_record_field(animation, contact_limit_idx);
    if (idx)
    {
        limit = actor_motion_contact_limit((uint16)idx);
        val = actor_contact_state.first_actor_distance;
        if (val < (uint32)limit)
            flags->flags[ACTOR_HIT_SPECIAL] = (uint8)1;
    }
    first = motion_playback_actor->guard_mask;
    second = motion_playback_opponent->attack_mask;
    if ((first & second) && transform_actor->facing[0].mag < 0x4000)
    {
        flags->flags[ACTOR_HIT_GUARD] = (uint8)1;
        val = match_control.guard_damage;
        if (!val)
            val = (sint16)combat_opponent->counter_window_ticks;
        if (val)
            flags->flags[ACTOR_HIT_CHIP] = (uint8)1;
        return val;
    }
    flags->flags[ACTOR_HIT_HIT] = (uint8)1;
    if ((sint16)motion_playback_actor->power)
    {
        animation = actor_motion_animation_rec(&motion_playback_actor->animation);
        frame = (sint16)motion_playback_actor->frame;
        val = animation_record_field(animation, attack_first_frame);
        active = frame < (sint32)val;
    }
    if (!active)
        active = (sint16)combat_actor->counter_window_ticks != 0;
    if (!active)
        active = (sint16)combat_opponent->counter_window_ticks != 0;
    if (active)
        flags->flags[ACTOR_HIT_COUNTER] = (uint8)1;
    val = combat_actor->airborne;
    if (!val)
    {
        animation = actor_motion_animation_rec(&motion_playback_actor->animation);
        val = animation_record_field(animation, action_flags) & 0x400;
    }
    if (val)
        flags->flags[ACTOR_HIT_AIR] = (uint8)1;
    return 1;
}

static const sint16 actor_contact_damage_weights[14] = {90, 90, 90, 90, 100, 100, 120, 120, 130, 100, 100, 140, 125, 125};

static uint32 actor_contact_scale_part_damage(uint32 damage, uint32 idx)
{
    sint32 factor;
    sint32 product;
    sint32 scaled;
    FUNCTION_MARKER(0x80045038, "SLUS_004.02");
    factor = actor_contact_damage_weights[idx];
    product = (sint32)(sint16)damage * factor;
    scaled = product / 100;
    return (sint32)(sint16)scaled;
}

uint32 actor_contact_compute_damage(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, ACTOR_HIT_RESULT *rec)
{
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 damage, guarded, val, divisor, numerator, result;
    sint32 power, extra, frame;
    FUNCTION_MARKER(0x80044BD8, "SLUS_004.02");
    const ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_opponent = &actor_motion.playback[(uint32)(opponent - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_opponent = &actor_combat[(uint32)(opponent - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    damage = motion_playback_opponent->power;
    guarded = rec->flags[ACTOR_HIT_GUARD];
    rec->base_damage = ((uint16)damage);
    if (guarded)
    {
        damage = rec->flags[ACTOR_HIT_CHIP] ? (uint32)((sint16)damage / 10 + 2) : 0;
    }
    else
    {
        if (rec->flags[ACTOR_HIT_SPECIAL])
        {
            damage += (uint32)((sint16)damage / 2);
        }
        else
        {
            val = (sint16)rec->part;
            damage = actor_contact_scale_part_damage(((sint32)(sint16)damage), val);
        }
        if (rec->flags[ACTOR_HIT_COUNTER])
        {
            power = (sint16)motion_playback_actor->power;
            if (power < 0)
                power = -power;
            extra = (3 * (sint16)power) / 10;
            if (!(sint16)combat_actor->counter_window_ticks && !(sint16)combat_opponent->counter_window_ticks)
            {
                animation = actor_motion_animation_rec(&motion_playback_actor->animation);
                divisor = animation_record_field(animation, attack_first_frame);
                if (!divisor || (sint32)divisor < (sint16)motion_playback_actor->frame)
                    divisor = motion_playback_actor->frame;
                power = (3 * (sint16)extra) / 10;
                frame = (sint16)motion_playback_actor->frame;
                numerator = (uint32)power * (uint32)frame;
                divisor = (sint32)(sint16)divisor;
                if (!divisor)
                    extra = (sint32)numerator < 0 ? 1 : -1;
                else
                    extra = ((sint64)(sint32)numerator / (sint64)(sint32)divisor);
            }
            damage = (uint32)extra + (uint32)((12 * (sint16)damage) / 10);
        }
        if (rec->flags[ACTOR_HIT_AIR])
        {
            if (!(sint16)motion_control_actor->vertical_mode)
            {
                damage = ((80 * (sint16)damage) / 100);
            }
            else
            {
                val = (sint32)(sint16)damage;
                damage = (val + (val >> 31)) >> 1;
            }
        }
    }
    result = rec->damage + damage;
    rec->damage = ((uint16)result);
    return result;
}

const ACTOR_HIT_RESULT *actor_contact_select_result(const ACTOR_IDENTITY *actor)
{
    static const ACTOR_HIT_FLAG priorities[7] = {ACTOR_HIT_ZERO_DAMAGE, ACTOR_HIT_GUARD, ACTOR_HIT_CHIP, ACTOR_HIT_SPECIAL, ACTOR_HIT_HIT, ACTOR_HIT_COUNTER, ACTOR_HIT_AIR};
    const ACTOR_HIT_RESULT *recs, *best, *candidate;
    uint32 pass, item;
    FUNCTION_MARKER(0x80044E34, "SLUS_004.02");
    recs = actor_contact_state.result[(uint32)(actor - actor_identity)];
    best = &recs[0];
    candidate = &recs[1];
    for (pass = 0; pass < 2; ++pass)
    {
        if (candidate->flags[ACTOR_HIT_ACTIVE])
        {
            uint32 best_score = 0, candidate_score = 0;
            for (item = 0; item < 7; ++item)
                if (best->flags[priorities[item]])
                    best_score += item + 1;
            for (item = 0; item < 7; ++item)
                if (candidate->flags[priorities[item]])
                    candidate_score += item + 1;
            if (best_score < candidate_score)
                best = candidate;
            else if (best_score == candidate_score)
            {
                sint32 other = (sint16)candidate->damage;
                sint32 cur = (sint16)best->damage;
                if (cur < other)
                    best = candidate;
            }
        }
        candidate = &recs[pass + 1];
    }
    return best;
}

uint32 actor_contact_apply_result(const ACTOR_IDENTITY *dst, const ACTOR_HIT_RESULT *src)
{
    sint32 mag;
    uint32 result;
    FUNCTION_MARKER(0x80044FE4, "SLUS_004.02");
    ACTOR_COMBAT_STATE *combat_dst = &actor_combat[(uint32)(dst - actor_identity)];
    mag = (sint16)src->damage;
    if (mag < 0)
        mag = -mag;
    combat_dst->damage_mag = ((uint16)mag);
    combat_dst->range_hit = (src->flags[ACTOR_HIT_SPECIAL]);
    combat_dst->guarded = (src->flags[ACTOR_HIT_GUARD]);
    combat_dst->hit = (src->flags[ACTOR_HIT_HIT]);
    combat_dst->counter_hit = (src->flags[ACTOR_HIT_COUNTER]);
    result = src->flags[ACTOR_HIT_SOURCE];
    actor_routing[(uint32)(dst - actor_identity)].reaction_peer = (uint8)result;
    return result;
}

static void actor_contact_spawn_hit_particles(uint32 val, const ACTOR_IDENTITY *actor, uint32 side, const uint32 *event)
{
    uint32 sel_slot, character, slot, kind;
    uint16 angles[2];
    EFFECT_BURST_SPAWN burst;

    union
    {
        uint32 words[6];
        uint16 halves[12];
    } payload;

    FUNCTION_MARKER(0x80076C28, "SLUS_004.02");
    particles_spawn(3, 0, event, 0);
    attack_history_rec_event(3, 0, event);
    if ((sint32)val >= 21)
    {
        particles_spawn(side, 0, event, 1);
        attack_history_rec_event(side, 0, event);
    }
    sel_slot = side;
    const ACTOR_ANIMATION_REFERENCE *animation_reference = &actor_motion.playback[sel_slot].animation;
    uint32 script = (animation_record_field(actor_motion_animation_view(animation_reference), special_script));
    const uint8 *script_header = actor_motion_script_view(animation_resource_payload_input(animation_reference, script), 1);
    XASSERT(script_header != NULL);
    character = script_header[0];
    if (character == 25)
        return;
    if (character == 27)
        return;
    if (character == 28)
        return;
    if (character == 24 || character == 26)
    {
        effects_spawn_type11((uint32)(actor - actor_identity));
        slot = (uint32)(actor - actor_identity);
        attack_history_rec_event(slot, 0x82, 0);
        return;
    }
    if ((sint32)val < 21)
        return;
    sel_slot = side ? 1 : 0;
    const ACTOR_CONTACT_SEGMENT *segs = actor_contact_state.seg[sel_slot];
    geometry_vector_angles12((uint32)segs[0].p[1].v[0] - (uint32)segs[0].p[0].v[0], (uint32)segs[0].p[1].v[1] - (uint32)segs[0].p[0].v[1], (uint32)segs[0].p[1].v[2] - (uint32)segs[0].p[0].v[2], angles);
    payload.words[0] = event[0];
    payload.words[1] = event[1];
    payload.words[2] = event[2];
    payload.halves[8] = angles[0];
    payload.halves[10] = (uint16)val;
    payload.halves[9] = angles[1];
    burst.pos[0] = payload.words[0];
    burst.pos[1] = payload.words[1];
    burst.pos[2] = payload.words[2];
    burst.angle[0] = angles[0];
    burst.angle[1] = angles[1];
    if ((sint16)actor_combat[sel_slot].counter_window_ticks)
    {
        effects_spawn_type13(&burst);
        attack_history_rec_event(side, 0x84, payload.words);
        effects_spawn_type12(&burst);
        kind = 0x83;
    }
    else
    {
        effects_spawn_type2(&burst);
        attack_history_rec_event(side, 0x81, payload.words);
        effects_spawn_type1(&burst);
        kind = 0x80;
    }
    attack_history_rec_event(side, kind, payload.words);
    return;
}

void actor_contact_emit_hit(const ACTOR_IDENTITY *actor, const ACTOR_HIT_RESULT *event, uint32 val)
{
    uint32 flag;
    uint32 minimum;
    uint32 side;
    sint32 signed_minimum;

    union
    {
        uint32 words[6];
        uint16 halves[12];
    } payload;

    FUNCTION_MARKER(0x800448E0, "SLUS_004.02");
    const ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    payload.words[0] = event->pos.x;
    payload.words[1] = event->pos.y;
    payload.words[2] = event->pos.z;
    payload.words[3] = event->anchor_extra;
    payload.halves[8] = event->dir[0];
    payload.halves[9] = event->dir[1];
    payload.halves[10] = event->dir[2];
    flag = event->flags[ACTOR_HIT_HIT];
    if (!flag)
        flag = combat_actor->knocked_out;
    if (flag)
    {
        signed_minimum = (sint16)event->base_damage;
        minimum = event->base_damage;
        if ((sint16)val < signed_minimum)
            val = minimum;
        if (match_control.session.mode == 7)
        {
            side = (uint32)(actor - actor_identity);
            actor_contact_spawn_hit_particles(((sint32)(sint16)val), actor, 1 - side, payload.words);
            return;
        }
        side = event->flags[ACTOR_HIT_SOURCE];
        actor_contact_spawn_hit_particles(((sint32)(sint16)val), actor, side, payload.words);
        return;
    }
    if (event->flags[ACTOR_HIT_GUARD])
    {
        particles_emit_variant(2, payload.words);
        return;
    }
    flag = event->flags[ACTOR_HIT_ZERO_DAMAGE];
    if (flag)
        particles_emit_variant(1, payload.words);
}

uint32 actor_contact_begin_frame(const ACTOR_IDENTITY *actor)
{
    FUNCTION_MARKER(0x80041F4C, "SLUS_004.02");
    return actor_contact_sample_segs(actor);
}

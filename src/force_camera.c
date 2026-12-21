#include "force.h"
#include "game_functions.h"

FORCE_CAMERA_STATE force_camera;

uint32 force_camera_set_mode(uint32 mode)
{
    uint32 center;
    FUNCTION_MARKER(0x800B4EFC, "SLUS_004.02-BNS-logical-02");
    if (!mode)
        force_camera.right_threshold = (1);
    else if (mode == 2)
    {
        center = force_camera.center_x;
        force_camera.left_threshold = ((uint32)-100);
        force_camera.right_threshold = (60);
        force_camera.min_x = (center - 5000);
        force_camera.max_x = (center + 5000);
    }
    force_camera.mode = (mode);
    return 0x800B0000;
}

uint32 force_camera_init(void)
{
    const ACTOR_IDENTITY *actor;
    uint32 val;
    FUNCTION_MARKER(0x800B4F78, "SLUS_004.02-BNS-logical-02");
    camera_state.transform.data.roll = (match_control.session.progress.data.battle_idx == 3 ? 130 : 0);
    force_camera.right_threshold = (1);
    force_camera.base_y = (0xFFFFF254);
    force_camera.base_z = (0xFFFFE4A8);
    force_camera.mode = (0);
    force_camera.center_x = (0);
    force_camera.pitch_q6 = (0x2AAA);
    force_camera.yaw_q6 = (0);
    force_camera.focal_distance = (500);
    force_camera.target_pitch_q6 = (0x2AAA);
    force_camera.target_x = (0);
    actor = force_primary_actor();
    force_camera.actor = actor;
    val = force_camera.center_x;
    force_camera.ox = (val);
    return 0x800B0000;
}

void force_camera_update(void)
{
    uint32 pitch_angle;
    uint32 roll_angle;
    const ACTOR_IDENTITY *actor;
    uint32 prev_x;
    uint32 actor_x;
    uint32 delta_x;
    uint32 c;
    uint32 s;
    uint32 base_y;
    uint32 negative_y;
    uint32 base_z;
    uint32 horizontal;
    uint32 vertical;
    uint32 delta_z;
    uint32 pitch_s;
    uint32 pitch_c;
    uint32 depth;
    uint32 elevation;
    uint32 quotient;
    uint32 mode;
    uint32 displacement;
    sint32 scale;
    uint32 limit;
    uint32 cur;
    uint32 target;
    uint32 x, y, z, pitch_q6, yaw_q6, focal_distance;
    FUNCTION_MARKER(0x800B5020, "SLUS_004.02-BNS-logical-02");
    pitch_angle = 0 - force_camera.pitch_q6;
    if ((sint32)pitch_angle < 0)
        pitch_angle += 63;
    roll_angle = (camera_state.transform.data.roll);
    actor = force_camera.actor;
    prev_x = force_camera.center_x;
    roll_angle = ((0 - roll_angle) & 0xFFF) << 1;
    actor_x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
    c = rcos((roll_angle) >> 1);
    delta_x = actor_x - prev_x;
    base_y = force_camera.base_y;
    s = rsin((roll_angle) >> 1);
    negative_y = 0 - base_y;
    base_z = force_camera.base_z;
    horizontal = c * delta_x - s * negative_y;
    pitch_angle = (uint32)((sint32)pitch_angle >> 5) & 0x1FFE;
    delta_z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
    pitch_s = rsin((pitch_angle) >> 1);
    pitch_c = rcos((pitch_angle) >> 1);
    delta_z -= base_z;
    horizontal = ((sint32)horizontal / 4096);
    vertical = s * delta_x + c * negative_y;
    vertical = ((sint32)vertical / 4096);
    depth = pitch_c * delta_z - pitch_s * vertical;
    elevation = pitch_s * delta_z + pitch_c * vertical;
    depth = ((sint32)depth / 4096);
    elevation = ((sint32)elevation / 4096);
    quotient = camera_divide(elevation * 2500, depth);
    mode = force_camera.mode;
    scale = (sint32)quotient / 3;
    displacement = camera_divide(horizontal * 500, depth);
    force_camera.target_x = (prev_x);
    if (mode == 0 || mode == 2)
    {
        if (mode == 2)
        {
            limit = force_camera.left_threshold;
            if ((sint32)displacement < (sint32)limit)
                force_camera.target_x = (prev_x - (limit - displacement) * 5);
        }
        limit = force_camera.right_threshold;
        if ((sint32)limit < (sint32)displacement)
        {
            cur = force_camera.center_x;
            force_camera.target_x = (cur + (displacement - limit) * 5);
        }
    }
    if ((sint32)displacement > 0)
    {
        cur = force_camera.center_x;
        target = force_camera.target_x;
        if ((sint32)cur < (sint32)target)
            force_camera.center_x = (target);
    }
    else if ((sint32)displacement < 0)
    {
        cur = force_camera.center_x;
        target = force_camera.target_x;
        if ((sint32)target < (sint32)cur)
            force_camera.center_x = (target);
    }
    if (force_camera.mode == 2)
    {
        cur = force_camera.center_x;
        limit = force_camera.min_x;
        if ((sint32)cur < (sint32)limit)
            force_camera.center_x = (limit);
        cur = force_camera.center_x;
        limit = force_camera.max_x;
        if ((sint32)limit < (sint32)cur)
            force_camera.center_x = (limit);
    }
    if (scale >= 213)
    {
        cur = force_camera.pitch_q6;
        force_camera.target_pitch_q6 = (cur + 728);
    }
    else if (scale < 188)
    {
        cur = force_camera.pitch_q6;
        force_camera.target_pitch_q6 = (cur - 728);
    }
    cur = force_camera.pitch_q6;
    target = force_camera.target_pitch_q6;
    if (cur != target)
    {
        uint32 difference = cur - target;
        uint32 step = ((sint32)difference / 8);
        force_camera.pitch_q6 = (cur - step);
    }
    cur = force_camera.pitch_q6;
    if ((sint32)cur < 0x2AAA)
        force_camera.pitch_q6 = (0x2AAA);
    else if ((sint32)cur > 0x10000)
        force_camera.pitch_q6 = (0x10000);
    x = force_camera.center_x;
    y = force_camera.base_y;
    z = force_camera.base_z;
    pitch_q6 = force_camera.pitch_q6;
    yaw_q6 = force_camera.yaw_q6;
    focal_distance = force_camera.focal_distance;
    camera_write_view(x, y, z, pitch_q6, yaw_q6, focal_distance, 0);
    camera_apply_view(0);
}

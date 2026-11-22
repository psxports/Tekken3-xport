#include <string.h>

#include "game_functions.h"
#include "render_scratch.h"
#include "hd.h"

static void ball_native_model(MATRIXF *matrix, uint32 shadow)
{
    MATRIXF orientation, stretch, inverse;
    VECTORF angles = {RAD12 * (float)(sint16)ball_control.rotation.x, RAD12 * (float)(sint16)ball_control.rotation.y, RAD12 * (float)(sint16)ball_control.rotation.z};
    VECTORF deform = {RAD12 * (float)(sint16)ball_control.deform.rotation.x, RAD12 * (float)(sint16)ball_control.deform.rotation.y, RAD12 * (float)(sint16)ball_control.deform.rotation.z};
    float amount = (float)(sint16)ball_control.deform.amount / ONE;
    VECTORF scale = {1.0f - amount, 1.0f + amount, 1.0f + amount};
    VECTORF translation = {(float)(sint32)ball_control.motion.pos[0], shadow ? 0.0f : (float)(sint32)ball_control.motion.pos[1], (float)(sint32)ball_control.motion.pos[2]};

    if (shadow)
        angles.vx = angles.vz = deform.vx = deform.vz = 0.0f;
    IdentityMatrixf(matrix);
    RotMatrixf(&angles, matrix);
    if (shadow || amount != 0.0f)
    {
        IdentityMatrixf(&orientation);
        RotMatrixf(&deform, &orientation);
        TransposeMatrixf(&orientation, &inverse);
        stretch = orientation;
        ScaleMatrixf(&stretch, &scale);
        if (!shadow)
            MulMatrix0f(&stretch, &inverse, &stretch);
        MulMatrix0f(&stretch, matrix, matrix);
    }
    if (shadow)
    {
        float width = 1.0f + (float)(sint32)ball_control.motion.pos[1] / (2.0f * ONE);
        VECTORF flatten = {width, 1.0f, width};

        ScaleMatrixf(matrix, &flatten);
    }
    TransMatrixf(matrix, &translation);
}

static uint32 ball_spawn_impact_particles(const BALL_KINEMATICS *motion, uint32 high)
{
    uint32 idx;
    uint32 first;
    uint32 second;
    uint32 random;
    EFFECT_SLOT *effect;
    uint32 val;
    uint32 z;

    FUNCTION_MARKER(0x800B42F0, "SLUS_004.02-BNS-logical-03");
    for (idx = 0; idx < 16; ++idx)
    {
        first = randPSX();
        second = randPSX();
        random = (first << 16) + second;
        effect = effect_allocate(1);
        if (!effect)
            return 0xFFFFFFFF;
        val = motion->pos[0];
        effect->pos[0] = (val - 255 + (random >> 23));
        val = motion->pos[1];
        effect->pos[1] = (val - 255 + ((random >> 14) & 0x1FF));
        z = motion->pos[2] - 255 + ((random >> 5) & 0x1FF);
        if (high == 0)
        {
            effect->angles[0] = (uint16)1024;
            effect->pos[2] = (z);
            val = randPSX();
            effect->angles[1] = (uint16)((val - 2048) & 0x100);
        }
        else
        {
            effect->pos[2] = (z);
            val = (uint16)motion->velocity[0];
            effect->angles[0] = (uint16)val;
            val = (uint16)motion->velocity[1];
            effect->angles[1] = (uint16)val;
        }
    }
    return 0;
}

uint32 ball_draw_model(uint32 owner)
{
    WORK_ORDERING_TABLE *ot_owner_header;
    BALL_RENDER_PACKETS *packets;
    uint32 *packet_tag;
    uint32 *ordering_tag;
    MATRIX stretch = {0};
    MATRIX orientation = {0};
    MATRIX inverse = {0};
    MATRIX light;
    SVECTOR n;
    SVECTOR angles = {0};
    SVECTOR ball_rotation = {0};
    SVECTOR deform_angles = {0};
    VECTOR scale;
    MATRIX *matrix;
    uint32 *proj;
    BALL_VERTEX_SCRATCH *scratch;
    BALL_COLOR_SCRATCH *color;
    uint32 disabled;
    const BALL_PROFILE *profile;
    uint32 exponent;
    uint32 deform;
    uint32 ambient_r;
    uint32 ambient_g;
    uint32 ambient_b;
    uint32 scr;
    uint32 depth;
    ACTOR_RESOURCE_INPUT ordering;
    uint32 ordering_offset;
    const uint32 *color_table = ball_face_colors[0];
    uint32 colored;
    uint32 phase;
    uint32 pass;
    uint32 count;
    uint32 vertex_count;
    const uint8(*faces)[4];
    uint32 bank;
    uint32 vertex;
    uint32 point[3];
    uint32 shadow_scr[4];
    uint32 val;
    uint32 tag;
    uint32 link;
    uint32 idx;
    uint32 first;
    uint32 second;
    uint32 saved_y;
    sint32 face;
    HD_BALL_FLASH_EDGE flash_edges[4];

    FUNCTION_MARKER(0x800B2CD0, "SLUS_004.02-BNS-logical-03");
    disabled = frame_clock.catch_up_frame;
    if (disabled)
        return disabled;
    proj = render_workspace.words;
    scratch = &render_workspace.ball_vertices.val;
    color = &render_workspace.ball_color.val;
    ball_control.model_matrix.t[0] = (ball_control.motion.pos[0]);
    ball_control.model_matrix.t[1] = (ball_control.motion.pos[1]);
    ball_control.model_matrix.t[2] = (ball_control.motion.pos[2]);
    profile = &ball_profiles[match_control.session.variant.result.totals.byte[1]];
    exponent = (uint8)profile->color_parameters;
    matrix = &ball_control.model_matrix;
    ball_rotation.vx = ball_control.rotation.x;
    ball_rotation.vy = ball_control.rotation.y;
    ball_rotation.vz = ball_control.rotation.z;
    actor_pose_build_scene_rotation(&ball_rotation, matrix);
    actor_render_apply_light_pulse(ball_control.motion.pos);
    deform = ((sint16)ball_control.deform.amount);
    if (deform)
    {
        stretch.m[0][0] = (sint16)(4096 - deform);
        stretch.m[1][1] = (sint16)(deform + 4096);
        stretch.m[2][2] = stretch.m[1][1];
        deform_angles.vz = ball_control.deform.rotation.z;
        deform_angles.vx = ball_control.deform.rotation.x;
        deform_angles.vy = ball_control.deform.rotation.y;
        actor_pose_build_scene_rotation(&deform_angles, &orientation);
        TransposeMatrix(&orientation, &inverse);
        MulMatrix(&orientation, &stretch);
        MulMatrix(&orientation, &inverse);
        MulMatrix2(&orientation, matrix);
    }
    ball_set_light_matrix(matrix);
    ReadLightMatrix(&light);
    light.m[0][0] = (sint16)((uint32)(uint16)light.m[0][0] << 1);
    light.m[0][2] = (sint16)((uint32)(uint16)light.m[0][2] << 1);
    light.m[0][1] = (sint16)((uint32)(uint16)light.m[0][1] << 1);
    SetLightMatrix(&light);
    const uint8 *appearance;
    if (work_memory.mode_state_kind == WORK_MODE_STORAGE_BALL)
    {
        appearance = &ball_shared_resource_fields()->appearance;
    }
    else if (!owner)
    {
        appearance = &work_unallocated_carry.ball_effect.appearance;
    }
    else
    {
        ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
        const uint8 *resource_bytes = storage.data;
        uint32 wire_address = owner + 326;

        XASSERT(resource_bytes != NULL && wire_address >= storage.address && wire_address - storage.address < storage.size);
        appearance = resource_bytes + (wire_address - storage.address);
    }
    if (*appearance == 4 && round_state.pause.sim_owner == 0)
    {
        ambient_r = graphics_triangle_wave(frame_clock.sampled_tick << 4);
        ambient_g = ambient_r;
        ambient_b = ambient_r;
    }
    else
    {
        ambient_r = (uint8)(profile->color_parameters >> 8);
        ambient_g = (uint8)(profile->color_parameters >> 16);
        ambient_b = (uint8)(profile->color_parameters >> 24);
    }
    SetBackColor(ambient_r, (sint32)ambient_g, (sint32)ambient_b);
    ball_apply_camera_matrix(&camera_state.matrix.data, matrix);
    scratch->origin.vx = 0;
    scratch->origin.vy = 0;
    scratch->origin.vz = 0;
    depth = geometry_project_point_quarter_depth(&scratch->origin, &scr);
    if ((depth & 0xFFFF) >= 0x4000)
        return 10;
    phase = *appearance;
    if (phase == 10 || phase == 0)
    {
        ordering = work_memory.ui_ordering;
        ordering_offset = 0;
    }
    else
    {
        XASSERT(((depth >> 1) & 0x1FFC) < WORK_ORDERING_TAG_BYTES);
        ordering = work_memory.ordering_table->tags;
        ordering_offset = (depth >> 1) & 0x1FFC;
    }
    geometry_project_vertices(ball_vertices, proj, scratch->depths, 42);
    phase = *appearance;
    colored = 0;
    switch (phase)
    {
        case 0:
            for (vertex = 0; vertex < 3; ++vertex)
                color->channel[vertex] = 0u - (ball_control.gameplay.phase_val << 3);
            break;
        case 1:
            for (vertex = 0; vertex < 3; ++vertex)
                color->channel[vertex] = (ball_control.gameplay.phase_val << 3) - 1;
            break;
        case 2:
        case 5:
        case 8:
            color->word = 0xFFFFFFFF;
            break;
        default:
            color_table = ball_face_colors[match_control.session.variant.result.totals.byte[1]];
            colored = 1;
            break;
    }
    {
        ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
        const uint8 *resource_bytes = storage.data;
        uint32 wire_address = owner + BALL_PACKET_OFFSET;

        if (!owner)
        {
            packets = &work_unallocated_carry.ball_render.packets;
        }
        else
        {
            uint32 offset = wire_address - storage.address;

            XASSERT(resource_bytes != NULL && offset <= storage.size && sizeof(*packets) <= storage.size - offset);
            packets = (BALL_RENDER_PACKETS *)(resource_bytes + offset);
        }
    }
    if (ordering_offset < WORK_ORDERING_TAG_BYTES)
    {
        HD_BALL_MODEL_SOURCE source = {.vertices = ball_vertices, .normals = ball_normals, .triangles = ball_triangles, .quads = ball_quads, .colors = ball_face_colors[match_control.session.variant.result.totals.byte[1]], .flat_color = color->word, .lit = colored, .exponent = exponent, .overlay = *appearance == 0 || *appearance == 10};
        MATRIX original_light;

        hd_camera_transform(&source.camera, 0);
        ball_native_model(&source.model, 0);
        source.light_base = *actor_render_get_native_light();
        ReadLightMatrix(&original_light);
        ReadColorMatrix(&source.color);
        memcpy(source.background, original_light.t, sizeof(source.background));
        bank = frame_clock.draw_bank;
        hd_capture_ball_model(&source, graphics_ordering_tag(ordering, ordering_offset), packets->model_triangles[bank], packets->model_quads[bank], bank);
    }
    for (pass = 0; pass < 2; ++pass)
    {
        if (pass == 0)
        {
            count = 16;
            vertex_count = 3;
            faces = ball_triangles;
            bank = frame_clock.draw_bank;
            color->channel[3] = 0x30;
        }
        else
        {
            count = 32;
            vertex_count = 4;
            faces = ball_quads;
            if (colored)
                color_table += 8;
            bank = frame_clock.draw_bank;
            color->channel[3] = 0x38;
        }
        for (face = (sint32)count - 1; face >= 0; --face)
        {
            POINT_C *points;
            if (pass == 0)
            {
                POLY_G3 *poly = &packets->model_triangles[bank][face];
                points = poly->p;
                packet_tag = &poly->tag;
            }
            else
            {
                POLY_G4 *poly = &packets->model_quads[bank][face];
                points = poly->p;
                packet_tag = &poly->tag;
            }
            for (vertex = 0; vertex < vertex_count; ++vertex)
            {
                idx = faces[face][vertex];
                val = proj[idx];
                points[vertex].xy.xy = val;
                if (vertex < 3)
                    point[vertex] = val;
            }
            if (NormalClip(point[0], (sint32)point[1], (sint32)point[2]) >= 0)
            {
                phase = *appearance;
                if (phase < 3 || phase == 5 || phase == 8)
                {
                    for (vertex = 0; vertex < vertex_count; ++vertex)
                        points[vertex].rgbc.rgbc = color->word;
                }
                else
                {
                    val = color_table[(uint32)face & 7];
                    color->word = val;
                    for (vertex = 0; vertex < vertex_count; ++vertex)
                    {
                        idx = faces[face][vertex];
                        n = ball_normals[idx];
                        ColorMatCol(&n, &color->vector, (CVECTOR *)&points[vertex].rgbc, exponent);
                    }
                }
                tag = *packet_tag;
                if (ordering_offset < WORK_ORDERING_TAG_BYTES)
                {
                    ordering_tag = graphics_ordering_tag(ordering, ordering_offset);
                    link = *ordering_tag;
                    *packet_tag = (tag & 0xFF000000) | (link & 0x00FFFFFF);
                    link = *ordering_tag;
                    *ordering_tag = (link & 0xFF000000) | gpu_packet_link((uintptr_t)packet_tag);
                }
            }
        }
    }
    if (*appearance == 2)
    {
        if (round_state.pause.sim_owner == 0)
        {
            if (ball_control.gameplay.phase_val == 5)
                ball_spawn_impact_particles(&ball_control.motion, (sint32)ball_control.motion.pos[1] < -384);
            for (idx = 0; idx < 4; ++idx)
            {
                bank = frame_clock.draw_bank;
                POLY_G3 *poly = &packets->flash[bank][idx];
                packet_tag = &poly->tag;
                poly->p[0].xy.xy = scr;
                val = randPSX();
                flash_edges[idx].first_x = (sint16)(((sint32)val >> 4) - 1024);
                flash_edges[idx].second_x = (sint16)(flash_edges[idx].first_x + (ball_control.gameplay.phase_val << 3));
                flash_edges[idx].y = (sint16)(idx & 2 ? 0 : 480);
                val = (scr & 0xFFFF) + (uint32)((sint32)val >> 4) - 1024;
                poly->p[1].xy.x = (sint16)val;
                val += ball_control.gameplay.phase_val << 3;
                poly->p[2].xy.x = (sint16)val;
                poly->p[2].xy.y = (sint16)(idx & 2 ? 0 : 480);
                val = (uint16)poly->p[2].xy.y;
                poly->p[1].xy.y = (sint16)val;
                ordering = work_memory.ui_ordering;
                ordering_offset = 0;
                tag = *packet_tag;
                ordering_tag = graphics_ordering_tag(ordering, ordering_offset);
                link = *ordering_tag;
                *packet_tag = (tag & 0xFF000000) | (link & 0x00FFFFFF);
                link = *ordering_tag;
                *ordering_tag = (link & 0xFF000000) | gpu_packet_link((uintptr_t)packet_tag);
            }
        }
        else
        {
            for (idx = 0; idx < 4; ++idx)
            {
                bank = frame_clock.draw_bank;
                POLY_G3 *poly = &packets->flash[bank][idx];
                const POLY_G3 *prev = &packets->flash[1 - bank][idx];
                packet_tag = &poly->tag;
                poly->p[0].xy.xy = scr;
                val = prev->p[1].xy.xy;
                poly->p[1].xy.xy = val;
                val = prev->p[2].xy.xy;
                poly->p[2].xy.xy = val;
                flash_edges[idx] = (HD_BALL_FLASH_EDGE){poly->p[1].xy.x, poly->p[2].xy.x, poly->p[2].xy.y};
                ordering = work_memory.ui_ordering;
                ordering_offset = 0;
                tag = *packet_tag;
                ordering_tag = graphics_ordering_tag(ordering, ordering_offset);
                link = *ordering_tag;
                *packet_tag = (tag & 0xFF000000) | (link & 0x00FFFFFF);
                link = *ordering_tag;
                *ordering_tag = (link & 0xFF000000) | gpu_packet_link((uintptr_t)packet_tag);
            }
        }
        bank = frame_clock.draw_bank;
        const VECTOR flash_position = {.vx = ball_control.motion.pos[0], .vy = ball_control.motion.pos[1], .vz = ball_control.motion.pos[2]};

        hd_capture_ball_flash(&camera_state.matrix.data, &flash_position, flash_edges, packets->flash[bank], bank, round_state.pause.sim_owner != 0, graphics_ordering_tag(work_memory.ui_ordering, 0));
        packet_tag = &packets->flash_mode[bank].tag;
        ordering = work_memory.ui_ordering;
        ordering_offset = 0;
        tag = *packet_tag;
        ordering_tag = graphics_ordering_tag(ordering, ordering_offset);
        link = *ordering_tag;
        *packet_tag = (tag & 0xFF000000) | (link & 0x00FFFFFF);
        link = *ordering_tag;
        *ordering_tag = (link & 0xFF000000) | gpu_packet_link((uintptr_t)packet_tag);
    }
    saved_y = ball_control.model_matrix.t[1];
    ball_control.model_matrix.t[1] = (0);
    angles.vy = ball_control.rotation.y;
    actor_pose_build_scene_rotation(&angles, matrix);
    deform = ((sint16)ball_control.deform.amount);
    stretch.m[0][0] = (sint16)(4096 - deform);
    stretch.m[1][1] = (sint16)(deform + 4096);
    stretch.m[2][2] = stretch.m[1][1];
    angles.vy = ball_control.deform.rotation.y;
    actor_pose_build_scene_rotation(&angles, &orientation);
    MulMatrix(&orientation, &stretch);
    MulMatrix2(&orientation, matrix);
    scale.vy = 4096;
    scale.vx = ((uint32)((sint32)ball_control.motion.pos[1] >> 1) + 4096);
    scale.vz = ((uint32)((sint32)ball_control.motion.pos[1] >> 1) + 4096);
    ScaleMatrix(matrix, &scale);
    ball_apply_camera_matrix(&camera_state.matrix.data, matrix);
    MATRIXF native_shadow;

    ball_native_model(&native_shadow, 1);
    for (idx = 0; idx < 4; ++idx)
    {
        bank = frame_clock.draw_bank;
        first = ball_vertices[18 + idx].words[0];
        second = ball_vertices[18 + idx].words[1];
        scratch->vertices[0].words[0] = first;
        scratch->vertices[0].words[1] = second;
        first = ball_vertices[19 + idx].words[0];
        second = ball_vertices[19 + idx].words[1];
        scratch->vertices[1].words[0] = first;
        scratch->vertices[1].words[1] = second;
        first = ball_vertices[18 + ((idx + 5) & 7)].words[0];
        second = ball_vertices[18 + ((idx + 5) & 7)].words[1];
        scratch->vertices[2].words[0] = first;
        scratch->vertices[2].words[1] = second;
        first = ball_vertices[18 + ((idx + 4) & 7)].words[0];
        second = ball_vertices[18 + ((idx + 4) & 7)].words[1];
        scratch->vertices[3].words[0] = first;
        scratch->vertices[3].words[1] = second;
        scratch->vertices[3].vector.vy = 0;
        scratch->vertices[2].vector.vy = 0;
        scratch->vertices[1].vector.vy = 0;
        scratch->vertices[0].vector.vy = 0;
        packet_tag = &packets->shadow[bank][idx].tag;
        hd_capture_ball_shadow(idx, scratch->vertices, &camera_state.matrix.data, &native_shadow, &packets->shadow[bank][idx], bank);
        geometry_project_vertices(scratch->vertices, shadow_scr, scratch->depths, 4);
        for (vertex = 0; vertex < 4; ++vertex)
            packets->shadow[bank][idx].p[vertex].xy = shadow_scr[vertex];
        ot_owner_header = work_memory.ordering_table;
        ordering = ot_owner_header->tags;
        ordering_offset = 0xFBC;
        tag = *packet_tag;
        ordering_tag = graphics_ordering_tag(ordering, ordering_offset);
        link = *ordering_tag;
        *packet_tag = (tag & 0xFF000000) | (link & 0x00FFFFFF);
        link = *ordering_tag;
        *ordering_tag = (link & 0xFF000000) | gpu_packet_link((uintptr_t)packet_tag);
    }
    ball_control.model_matrix.t[1] = (saved_y);
    return 0;
}

uint32 ball_draw_court(uint32 first, uint32 second, uint32 owner)
{
    WORK_ORDERING_TABLE *ordering_owner_header;
    BALL_RENDER_PACKETS *packets;
    uint32 *packet_tag;
    uint32 *ordering_tag;
    SVECTOR angles;
    uint32 val;
    uint32 bank;
    uint32 *scr;
    uint32 *proj;
    uint16 *depths;
    uint32 *ordering;
    uint32 tag;
    uint32 link;
    uint32 idx;
    FUNCTION_MARKER(0x800B38DC, "SLUS_004.02-BNS-logical-03");
    val = frame_clock.catch_up_frame;
    if (val)
        return val;
    val = first + second;
    ball_control.court_matrix.t[2] = ((uint32)((sint32)val >> 1));
    angles.vz = 0;
    angles.vy = 0;
    angles.vx = 0;
    actor_pose_build_scene_rotation(&angles, &ball_control.court_matrix);
    ball_apply_camera_matrix(&camera_state.matrix.data, &ball_control.court_matrix);
    proj = render_workspace.words;
    depths = render_workspace.ball_vertices.val.depths;
    geometry_project_vertices(ball_control.court_vertices[0], proj, depths, 18);
    scr = proj + 17;
    bank = frame_clock.draw_bank;
    {
        ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
        const uint8 *resource_bytes = storage.data;
        uint32 wire_address = owner + BALL_PACKET_OFFSET;

        if (!owner)
        {
            packets = &work_unallocated_carry.ball_render.packets;
        }
        else
        {
            uint32 offset = wire_address - storage.address;

            XASSERT(resource_bytes != NULL && offset <= storage.size && sizeof(*packets) <= storage.size - offset);
            packets = (BALL_RENDER_PACKETS *)(resource_bytes + offset);
        }
    }
    MATRIXF native_court;
    VECTORF native_origin = {(float)ball_control.court_matrix.t[0], (float)ball_control.court_matrix.t[1], ((float)(sint32)first + (float)(sint32)second) * 0.5f};

    IdentityMatrixf(&native_court);
    TransMatrixf(&native_court, &native_origin);
    hd_capture_ball_court(ball_control.court_vertices, &camera_state.matrix.data, &native_court, packets->court_quads[bank], packets->court_lines[bank], bank);
    for (idx = 0; idx < 8; ++idx)
    {
        val = *scr;
        --scr;
        POLY_G4 *poly = &packets->court_quads[bank][7 - idx];
        packet_tag = &poly->tag;
        poly->p[3].xy.xy = val;
        val = *scr;
        --scr;
        poly->p[2].xy.xy = val;
        val = *scr;
        --scr;
        poly->p[1].xy.xy = val;
        val = *scr;
        ++scr;
        poly->p[0].xy.xy = val;
        ordering_owner_header = work_memory.ordering_table;
        ordering = graphics_game_ordering_entry(ordering_owner_header, 0xFD8 / 4);
        tag = *packet_tag;
        ordering_tag = ordering;
        link = *ordering_tag;
        *packet_tag = (tag & 0xFF000000) | (link & 0x00FFFFFF);
        link = *ordering_tag;
        val = (link & 0xFF000000) | gpu_packet_link((uintptr_t)packet_tag);
        *ordering_tag = val;
    }
    geometry_project_vertices(ball_control.court_vertices[1], proj, depths, 18);
    scr = proj + 17;
    bank = frame_clock.draw_bank;
    for (idx = 0; idx < 8; ++idx)
    {
        val = *scr;
        --scr;
        LINE_G2 *line = packets->court_lines[bank][7 - idx];
        packet_tag = &line[1].tag;
        line[0].p[1].xy.xy = val;
        val = *scr;
        --scr;
        line[1].p[1].xy.xy = val;
        val = *scr;
        --scr;
        line[0].p[0].xy.xy = val;
        val = *scr;
        ++scr;
        line[1].p[0].xy.xy = val;
        ordering_owner_header = work_memory.ordering_table;
        ordering = graphics_game_ordering_entry(ordering_owner_header, 0xFD8 / 4);
        tag = *packet_tag;
        ordering_tag = ordering;
        link = *ordering_tag;
        *packet_tag = (tag & 0xFF000000) | (link & 0x00FFFFFF);
        link = *ordering_tag;
        val = (link & 0xFF000000) | gpu_packet_link((uintptr_t)packet_tag);
        *ordering_tag = val;
        ordering = graphics_game_ordering_entry(ordering_owner_header, 0xFD8 / 4);
        packet_tag = &line[0].tag;
        tag = *packet_tag;
        ordering_tag = ordering;
        link = *ordering_tag;
        *packet_tag = (tag & 0xFF000000) | (link & 0x00FFFFFF);
        link = *ordering_tag;
        val = (link & 0xFF000000) | gpu_packet_link((uintptr_t)packet_tag);
        *ordering_tag = val;
    }
    bank = frame_clock.draw_bank;
    packet_tag = &packets->court_mode[bank].tag;
    ordering_owner_header = work_memory.ordering_table;
    ordering = graphics_game_ordering_entry(ordering_owner_header, 0xFD8 / 4);
    tag = *packet_tag;
    ordering_tag = ordering;
    link = *ordering_tag;
    *packet_tag = (tag & 0xFF000000) | (link & 0x00FFFFFF);
    link = *ordering_tag;
    val = (link & 0xFF000000) | gpu_packet_link((uintptr_t)packet_tag);
    *ordering_tag = val;
    return val;
}

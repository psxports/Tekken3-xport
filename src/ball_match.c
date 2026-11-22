#include <string.h>

#include "game_functions.h"

static uint32 ball_choose_opponent(MATCH_SESSION *owner);

uint32 ball_legacy_arena_base(void)
{
    FUNCTION_MARKER(0x800B07A8, "SLUS_004.02-BNS-logical-03");
    return work_memory.mode_state.address;
}

uint32 ball_init_match_round(void)
{
    const BALL_PROFILE *profile;
    uint32 fourth;
    uint32 fifth;
    uint32 idx;
    const ACTOR_IDENTITY *actor;

    FUNCTION_MARKER(0x800B07C8, "SLUS_004.02-BNS-logical-03");
    profile = &ball_profiles[match_control.session.variant.result.totals.byte[1]];
    ball_control.parameters.deflection_scale = ((uint16)profile->deflection_scale);
    ball_control.parameters.power_scale = ((uint16)profile->power_scale);
    ball_control.parameters.gravity_step = ((uint16)profile->gravity_step);
    fourth = (uint16)profile->score_percent;
    fifth = (uint16)profile->court_half_width;
    ball_control.parameters.score_percent = (uint16)fourth;
    ball_control.parameters.court_half_width = (uint16)fifth;
    ball_reset_round();
    for (idx = 0; idx < 2; ++idx)
    {
        actor = &actor_identity[idx];
        actor_transform[(uint32)(actor - actor_identity)].pos[0] = (idx ? 0x1400 : 0xFFFFEC00);
        actor_transform[(uint32)(actor - actor_identity)].pos[2] = (0);
        actor_transform[(uint32)(actor - actor_identity)].angle[1] = (uint16)(idx ? 0xC000 : 0x4000);
        actor_reset_round(actor, &actor_identity[1 - idx], 0);
    }
    ball_messages_reset();
    hud_reset_ball_power();
    match_control.session.variant.result.player[0].word = (0);
    match_control.session.variant.result.player[1].word = (2);
    ball_control.active_effect_mask = 0;
    ball_control.contact_sound_ticks = (0);
    return 0x800B0000;
}

static uint32 ball_init_court(void)
{
    FUNCTION_MARKER(0x800B0910, "SLUS_004.02-BNS-logical-03");
    force_script.wait_count = 0;
    ball_copy_default_matrix(&ball_control.court_matrix);
    return ball_reset_round();
}

uint32 ball_update_pause_prompt(uint32 side)
{
    WORK_ORDERING_TABLE *ordering_owner_header;
    PSX_RECT rect;
    uint32 val;
    uint32 packet;
    uint32 *ordering;
    uint32 x;
    uint32 y;
    uint32 width;
    FUNCTION_MARKER(0x800B3BC0, "SLUS_004.02-BNS-logical-03");
    val = frame_clock.catch_up_frame;
    if (val)
        return val;
    val = round_state.pause.menu_cooldown;
    if (val)
    {
        --val;
        round_state.pause.menu_cooldown = (uint8)val;
        return val;
    }
    val = (side == 1 ? pad_input.pressed[0] : pad_input.pressed[1]) & 0x8F0;
    if (val)
    {
        round_state.pause.menu_cursor = (uint8)0;
        round_state.pause.menu_action = (uint8)0;
        round_state.pause.menu_cooldown = (uint8)3;
        sound_play_effect(0, 0x50F4, 0);
    }
    x = ((uint16)render_viewport.x);
    y = ((uint16)render_viewport.y);
    rect.x = (sint16)x;
    ordering_owner_header = work_memory.ordering_table;
    rect.w = render_viewport.w;
    rect.h = render_viewport.h;
    rect.y = (sint16)y;
    ordering = graphics_game_ordering_entry(ordering_owner_header, 2);
    packet = work_memory.packet_cursor;
    packet = graphics_append_native_draw_area(ordering, packet, &rect);
    ordering = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = packet;
    packet = graphics_append_native_four_word_packet(ordering + 7, packet, 0x65000000, 0x00800038, 0x00CC0100, 0x7C040000);
    ordering = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = packet;
    packet = graphics_append_native_three_word_packet(ordering + 7, packet, 0x60FFFFFF, 0x00780034, 0x00DC0108);
    ordering = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = packet;
    packet = graphics_append_native_three_word_packet(ordering + 7, packet, 0x60000000, 0x0084003C, 0x00DC0108);
    ordering = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = packet;
    packet = graphics_append_native_draw_mode(ordering + 7, packet, 26);
    ordering = graphics_ui_ordering_entry(0);
    rect.x = 52;
    rect.y = 120;
    rect.w = 278;
    work_memory.packet_cursor = packet;
    rect.h = 232;
    packet = graphics_append_native_draw_area(ordering + 7, packet, &rect);
    x = ((uint16)render_viewport.x);
    y = ((uint16)render_viewport.y);
    width = ((uint16)render_viewport.w);
    ordering_owner_header = work_memory.ordering_table;
    rect.h = render_viewport.h;
    work_memory.packet_cursor = packet;
    rect.x = (sint16)x;
    rect.y = (sint16)y;
    rect.w = (sint16)width;
    ordering = graphics_game_ordering_tail(ordering_owner_header);
    packet = graphics_append_native_draw_area(ordering, packet, &rect);
    work_memory.packet_cursor = packet;
    return packet;
}

uint32 ball_prepare_match_opponent(MATCH_SESSION *owner)
{
    uint32 val;
    uint32 side;
    uint32 sel;
    FUNCTION_MARKER(0x800B47BC, "SLUS_004.02-BNS-logical-03");
    val = match_control.difficulty;
    match_control.ai_level = (uint8)((val << 2) + 1);
    sel = owner->human_count;
    if (sel != 1)
        return 1;
    ball_choose_opponent(owner);
    side = owner->cpu_side;
    val = owner->variant.ball.last_character;
    match_control.sel_character[((side << 1)) >> 1] = (uint16)((uint32)((sint32)val >> 2));
    match_control.sel_costume[((side << 1)) >> 1] = (uint16)(val & 3);
    match_control.ai_enabled[((side << 1)) >> 1] = sel;
    return match_reconcile_costumes(side);
}

uint32 ball_finish_match(MATCH_SESSION *owner)
{
    uint32 state;
    uint32 side;
    uint32 other;
    FUNCTION_MARKER(0x800B4860, "SLUS_004.02-BNS-logical-03");
    state = owner->human_count;
    if (state == 1)
    {
        side = owner->human_side;
        score_rec_played(match_control.sel_character[((side << 1)) >> 1]);
        other = owner->winner;
        side = owner->human_side;
        if (other == side)
        {
            side = owner->cpu_side;
            game_settings_rec_character17_unlock(match_control.sel_character[((side << 1)) >> 1]);
        }
    }
    else if (state == 2)
    {
        score_rec_played(match_control.sel_character[0]);
        score_rec_played(match_control.sel_character[1]);
        side = owner->loser;
        match_control.human_enabled[((side << 1)) >> 1] = (uint16)0;
    }
    match_control.selection_retained[1] = (uint16)0;
    match_control.selection_retained[0] = (uint16)0;
    game_flow.phase = (uint16)0;
    return 0x800B0000;
}

uint32 ball_hud_prompt_kind(MATCH_SESSION *context, uint32 actor_idx)
{
    uint32 state;
    FUNCTION_MARKER(0x800B4D4C, "SLUS_004.02-BNS-logical-03");
    state = context->human_count;
    if (state == 1)
    {
        if (actor_idx != context->human_side)
            return 1;
        return match_control.human_enabled[((actor_idx << 1)) >> 1] ? 9 : 1;
    }
    if (state == 2 && !actor_idx)
        return 9;
    return 0;
}

static uint32 ball_choose_opponent(MATCH_SESSION *owner)
{
    GAME_VALUE_PAIR pairs[22];
    uint32 mask;
    uint32 count;
    uint32 eligible;
    uint32 idx;
    uint32 threshold;
    uint32 random;
    uint32 sel;
    uint32 packed;
    uint32 result;
    FUNCTION_MARKER(0x800B4DC8, "SLUS_004.02-BNS-logical-03");
    mask = game_settings.character_unlocks & 0x53FFF;
    count = 0;
    for (idx = 0; idx < 22; ++idx)
    {
        if (mask & (1 << idx))
        {
            pairs[count].key = idx;
            pairs[count].val = owner->variant.ball.frequency[idx];
            ++count;
        }
    }
    eligible = 0;
    if (count)
    {
        game_sort_val_pairs(pairs, count, 0);
        threshold = pairs[0].val + 4;
        while (eligible < count && pairs[eligible].val <= threshold)
            ++eligible;
    }
    if (!game_settings.unlock_initialized)
    {
        game_settings.unlock_initialized = (uint8)1;
        // Count the character selected by the first-use branch
        sel = 17;
        packed = 0x44;
    }
    else
    {
        random = random_next_effect();
        // Keep the first-use character when the candidate pool is empty
        sel = eligible ? pairs[(random % eligible)].key : 17;
        packed = sel * 4 + (frame_clock.sampled_tick & 1);
    }
    owner->variant.ball.last_character = (packed);
    result = owner->variant.ball.frequency[sel] + 1;
    owner->variant.ball.frequency[sel] = (uint16)result;
    return result;
}

uint32 ball_draw_selection_panel(uint32 *ordering, uint32 packet)
{
    FUNCTION_MARKER(0x800B4F1C, "SLUS_004.02-BNS-logical-03");
    packet = graphics_append_native_three_word_packet(ordering, packet, 0x62404040, 0x013B0058, 0x005000C0);
    packet = graphics_append_native_gouraud_quad(ordering, packet, 0x3A000000, 0x00404040, 0, 0x00404040, 0x013B0030, 0x013B0058, 0x018B0030, 0x018B0058);
    packet = graphics_append_native_gouraud_quad(ordering, packet, 0x3A404040, 0, 0x00404040, 0, 0x013B0118, 0x013B0140, 0x018B0118, 0x018B0140);
    packet = graphics_append_native_three_word_packet(ordering, packet, 0x62404040, 0x018B00A8, 0x00160020);
    packet = graphics_append_native_gouraud_quad(ordering, packet, 0x3A404040, 0x00404040, 0x00404040, 0x00404040, 0x018B009A, 0x018B00A8, 0x01A100A6, 0x01A100A8);
    packet = graphics_append_native_gouraud_quad(ordering, packet, 0x3A404040, 0x00404040, 0x00404040, 0x00404040, 0x018B00C8, 0x018B00D6, 0x01A100C8, 0x01A100CA);
    return graphics_append_native_draw_mode(ordering, packet, 64);
}

uint32 ball_update_selection(void)
{
    uint32 side;
    uint32 first;
    uint32 second;
    uint32 third;
    uint32 target;
    uint32 cur;
    uint32 val;
    uint32 difference;
    uint16 *input;
    uint32 result = 0;
    uint32 *ordering;
    uint32 packet;

    FUNCTION_MARKER(0x800B51D8, "SLUS_004.02-BNS-logical-03");
    side = match_control.session.variant.result.totals.byte[0];
    match_control.session.variant.result.totals.byte[3] = (uint8)3;
    first = ball_control.rotation.x;
    second = ball_control.rotation.y;
    target = ball_control.motion.velocity[0];
    ball_control.rotation.y = (uint16)(second + 8);
    third = ball_control.rotation.z;
    ball_control.rotation.x = (uint16)(first + 1);
    cur = ball_control.motion.pos[0];
    difference = target - cur;
    val = cur + (uint32)((sint32)difference >> 3);
    ball_control.motion.pos[0] = (val);
    ball_control.rotation.z = (uint16)(third + 2);
    if ((sint32)val < -2047 && (sint16)ball_control.motion.heading == -1)
    {
        val = match_control.session.variant.result.totals.byte[1] + 1;
        match_control.session.variant.result.totals.byte[1] = (uint8)val;
        if ((val & 0xFF) >= 3)
            match_control.session.variant.result.totals.byte[1] = (uint8)0;
        ball_control.motion.pos[0] = (2048);
        ball_control.motion.velocity[0] = (0);
    }
    if ((sint32)ball_control.motion.pos[0] >= 2048 && (sint16)ball_control.motion.heading == 1)
    {
        val = match_control.session.variant.result.totals.byte[1];
        val = val ? val - 1 : 2;
        match_control.session.variant.result.totals.byte[1] = (uint8)val;
        ball_control.motion.pos[0] = ((uint32)-2048);
        ball_control.motion.velocity[0] = (0);
    }
    input = &pad_input.pressed[(side * 2) >> 1];
    if (*input & 0x8000)
    {
        ball_control.motion.velocity[0] = ((uint32)-4096);
        ball_control.motion.heading = (uint16)0xFFFF;
        sound_play_effect(0, 0x55F5, 0);
    }
    if (*input & 0x2000)
    {
        ball_control.motion.velocity[0] = (4096);
        ball_control.motion.heading = (uint16)1;
        sound_play_effect(0, 0x55F5, 0);
    }
    cur = ball_control.motion.pos[0];
    target = ball_control.motion.velocity[0];
    difference = cur - target;
    if ((sint32)difference < 0)
    {
        if ((sint32)(target - cur) >= 64)
            return 0;
    }
    else if ((sint32)difference >= 64)
        return 0;
    if (*input & 0x100)
        result = 0xFFFFFFFF;
    if (frame_clock.sampled_tick & 0x20)
    {
        ordering = graphics_ui_ordering_entry(0);
        packet = work_memory.packet_cursor;
        packet = graphics_append_flat_triangle(ordering, packet, 0x2000FFFF, 0x014E00FC, 0x015E00FC, 0x01560104);
        ordering = graphics_ui_ordering_entry(0);
        work_memory.packet_cursor = packet;
        packet = graphics_append_flat_triangle(ordering, packet, 0x2000FFFF, 0x014E0074, 0x015E0074, 0x0156006C);
        work_memory.packet_cursor = packet;
    }
    if (*input & 0xF0)
    {
        sound_play_effect(0, 0x50F4, 0);
        result = 1;
    }
    return result;
}

uint32 ball_init_selection_view(void)
{
    uint32 owner;
    CAMERA_MATRIX scr;
    uint32 pair;
    uint32 first;
    uint32 second;
    uint32 result;

    FUNCTION_MARKER(0x800B56A8, "SLUS_004.02-BNS-logical-03");
    owner = ball_legacy_arena_base();
    match_control.session.variant.result.totals.byte[3] = (uint8)0;
    ball_init_court();
    ball_control.motion.vertical_acceleration = (544);
    ball_control.motion.heading = (uint16)1;
    if (work_memory.mode_state_kind == WORK_MODE_STORAGE_BALL)
        ball_shared_resource_fields()->appearance = 10;
    else if (owner)
        ((BALL_EFFECT_RESOURCE_WIRE *)work_memory.mode_state.data)->appearance = 10;
    else
        work_unallocated_carry.ball_effect.appearance = 10;
    ball_control.motion.pos[0] = (0);
    ball_control.motion.pos[1] = (0);
    ball_control.motion.pos[2] = (0);
    ball_control.motion.velocity[0] = (0);
    gs_get_screen_matrix(&scr.data);
    for (pair = 0; pair < 4; ++pair)
    {
        first = scr.word[pair * 2];
        second = scr.word[pair * 2 + 1];
        camera_state.matrix.word[pair * 2] = first;
        camera_state.matrix.word[pair * 2 + 1] = second;
    }
    camera_state.matrix.data.t[0] = (sint32)((uint32)-64);
    camera_state.matrix.data.t[1] = (1088);
    camera_state.matrix.data.t[2] = (4992);
    result = actor_render_init_lighting(5);
    SetBackColor(64, 64, 64);
    return result;
}

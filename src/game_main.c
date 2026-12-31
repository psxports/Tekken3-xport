#include <stdlib.h>
#include <string.h>

#include "xport.h"
#include "game_functions.h"
#include "hd.h"
#include "multiplayer.h"
#include "psx_gpu.h"
#include "render_scratch.h"

/* Unresolved until the original PsyQ graph type storage is audited */
const uint32 xport_gpu_graph_type_address = 0u;

/* Unresolved CD bindings until original storage is audited */
const uint32 xport_cd_sync_callback_address = 0u;
const uint32 xport_cd_ready_callback_address = 0u;
const uint32 xport_cd_status_address = 0u;
const uint32 xport_cd_setloc_table_address = 0u;

RENDER_WORKSPACE render_workspace;
static XportCleanup game_previous_cleanup;

static void game_cleanup(void)
{
    multiplayer_close();
    hd_free();
    if (game_previous_cleanup)
        game_previous_cleanup();
}

uint32 game_exit(uint32 mode)
{
    XASSERT(0 && "unexpected game exit");
    return mode;
}

void xport_main(void)
{
    game_previous_cleanup = xport_get_cleanup();
    xport_set_cleanup(game_cleanup);
    graphics_initialize_ordering_packets();
    extras_results_initialize_background();
    if (!work_resource_register_packets())
        abort();
    memset(&work_unallocated_carry, 0, sizeof(work_unallocated_carry));
    if (!gpu_register_packet_range_at(work_unallocated_carry.bytes, sizeof(work_unallocated_carry), 0))
        abort();
    memset(&render_viewport, 0, sizeof(render_viewport));
    frame_clock = frame_clock_defaults;
    pad_input = pad_input_defaults;
    resource_queue_initialize_state();
    resource_loading_initialize_state();
    resource_cache_initialize_state();
    game_flow = game_flow_defaults;
    memset(&frontend_menu, 0, sizeof(frontend_menu));
    memset(&stage_selection, 0, sizeof(stage_selection));
    option_menu_reset_state();
    game_settings = game_settings_defaults;
    score_flow = score_flow_defaults;
    memcpy(score_recs, score_rec_defaults, sizeof(score_recs));
    memset(&round_state, 0, sizeof(round_state));
    round_state.pause.training_entry = 1;
    round_state.pause.menu_cursor = 255;
    memset(&camera_state, 0, sizeof(camera_state));
    camera_hit_weights = camera_hit_weight_defaults;
    memset(&actor_contact_state, 0, sizeof(actor_contact_state));
    memset(&actor_input_state, 0, sizeof(actor_input_state));
    memset(&force_script, 0, sizeof(force_script));
    memset(&force_player, 0, sizeof(force_player));
    memset(&force_run, 0, sizeof(force_run));
    memset(&force_ball, 0, sizeof(force_ball));
    memset(&force_court, 0, sizeof(force_court));
    memset(&force_presentation, 0, sizeof(force_presentation));
    ball_control.court_matrix = (MATRIX){0};
    memset(ball_control.court_vertices, 0, sizeof(ball_control.court_vertices));
    memset(&force_camera, 0, sizeof(force_camera));
    memset(&force_enemies[0], 0, sizeof(force_enemies[0]));
    memset(&force_enemies[1], 0, sizeof(force_enemies[1]));
    memset(&force_pickups[0], 0, sizeof(force_pickups[0]));
    memset(&force_pickups[1], 0, sizeof(force_pickups[1]));
    memset(actor_health, 0, sizeof(actor_health));
    memset(actor_identity, 0, sizeof(actor_identity));
    memset(actor_routing, 0, sizeof(actor_routing));
    memset(actor_transform, 0, sizeof(actor_transform));
    memset(actor_combat, 0, sizeof(actor_combat));
    actor_sound_initialize_sequences();
    memset(actor_pose_blend, 0, sizeof(actor_pose_blend));
    memset(actor_pose_secondary, 0, sizeof(actor_pose_secondary));
    memset(actor_pose_hierarchy, 0, sizeof(actor_pose_hierarchy));
    memset(actor_pose_frame_cache, 0, sizeof(actor_pose_frame_cache));
    actor_pose_reset_render();
    memset(actor_pose_root, 0, sizeof(actor_pose_root));
    memset(&actor_pose_decode_workspace, 0, sizeof(actor_pose_decode_workspace));
    memset(&actor_pose_look, 0, sizeof(actor_pose_look));
    command_text_initialize_state();
    text_render_initialize_state();
    ui_transition_reset_text_bindings();
    ui_image_cache = ui_image_cache_defaults;
    memset(&hud_state, 0, sizeof(hud_state));
    movelist_initialize_state();
    memset(&actor_ai_context, 0, sizeof(actor_ai_context));
    memset(&actor_ai_scheduler, 0, sizeof(actor_ai_scheduler));
    memset(&actor_ai_states[0], 0, sizeof(actor_ai_states[0]));
    memset(&actor_ai_states[1], 0, sizeof(actor_ai_states[1]));
    actor_ai_init_candidate_pool();
    memset(&actor_motion, 0, sizeof(actor_motion));
    memset(&replay_control, 0, sizeof(replay_control));
    memset(&actor_pose_workspace, 0, sizeof(actor_pose_workspace));
    memset(&actor_render_state, 0, sizeof(actor_render_state));
    memset(&stage_scene, 0, sizeof(stage_scene));
    memset(&particle_system, 0, sizeof(particle_system));
    ground_effects_initialize_state();
    if (!gpu_register_packet_range(particle_system.packets, (uint32)sizeof(particle_system.packets)) || !ground_effects_register_packets() || !gpu_register_packet_range(&stage_scene.tiles, (uint32)sizeof(stage_scene.tiles)) || !gpu_register_packet_range(&stage_scene.floor_packets, (uint32)sizeof(stage_scene.floor_packets)) || !gpu_register_packet_range(stage_scene.object_ordering, (uint32)sizeof(stage_scene.object_ordering)) || !gpu_register_packet_range(stage_scene.polygon_packets, (uint32)sizeof(stage_scene.polygon_packets)) || !gpu_register_packet_range_at(work_memory.ordering_tags, (uint32)sizeof(work_memory.ordering_tags), 0x000A6588u) || !gpu_register_packet_range_at(work_memory.ui_frame_words, (uint32)sizeof(work_memory.ui_frame_words), 0x000A8D78u))
        abort();
    memset(&attack_history, 0, sizeof(attack_history));
    memset(&work_memory, 0, sizeof(work_memory));
    work_memory.grid_carry = work_unallocated_carry.bytes;
    image_transfer_initialize_state();
    memset(&effect_control, 0, sizeof(effect_control));
    camera_state.orbit_yaw_vel = 1;
    memset(&sound_cache, 0, sizeof(sound_cache));
    memset(sound_sides, 0, sizeof(sound_sides));
    music_volume_initialize_state();
    memset(&media_state, 0, sizeof(media_state));
    memset(&gallery_state, 0, sizeof(gallery_state));
    effect_random_seed = 0;
    ai_random_seed = 0;
    simulation_random_seed = 0;
    memset(&match_control, 0, sizeof(match_control));
    game_save_reset();
    actor_reset_correction_state();
    game_flow_run();
}

void game_initialize(void)
{
    uint32 idx;
    uint32 active;
    ACTOR_RESOURCE_INPUT work;
    FUNCTION_MARKER(0x800B0548, "SLUS_004.02");
    work_memory_configure(0);
    ResetCallback();
    media_init();
    graphics_reset_boot_framebuffer();
    graphics_init_default();
    sound_initialize();
    sound_stop_music_and_voices(0);
    game_save_initialize();
    pad_init();
    pad_reset_rumble_events();
    image_transfer_reset();
    resource_cache_invalidate_all();
    frame_clock_query(0);
    work_memory.ordering_table = &work_memory.ordering_tables[0];
    for (idx = 0; idx < 2; ++idx)
    {
        uint32 address = 0x800A6588 + idx * WORK_ORDERING_TAG_BYTES;

        work_memory.ordering_tables[idx].tags = (ACTOR_RESOURCE_INPUT){(uint8 *)work_memory.ordering_tags[idx], address, WORK_ORDERING_TAG_BYTES};
        work_memory.ordering_tables[idx].rank = 10;
    }
    actor_identity[0].side = (uint16)0;
    actor_identity[1].side = (uint16)1;
    actor_identity[2].side = (uint16)1;
    actor_motion_invalidate(-1);
    SetGeomScreen(500);
    game_flow.scr = (uint16)0;
    game_flow.phase = (uint16)0;
    frame_clock.i = 0;
    match_control.human_enabled[1] = (uint16)0;
    match_control.human_enabled[0] = (uint16)0;
    match_control.demo_active = (uint16)1;
    SetRCnt(0xF2000001, 0xFFFF, 0x2000);
    StartRCnt(0xF2000001);
    active = GsGetActiveBuff();
    work = work_memory.draw_banks[active].primary[0];
    frame_clock.draw_bank = active;
    GsSetWorkBase((uint32 *)work.data);
    graphics_prepare_ui_bank(frame_clock.draw_bank);
    graphics_clear_game_ordering(work_memory.ordering_table);
    GsSortClearNative(0, 0, 0, graphics_game_ordering_tail(work_memory.ordering_table));
    random_seed_simulation(0x800B0000);
    camera_disable_approach_view();
    camera_setup_noop();
    camera_prepare_hit_weights();
    round_state.simulation_hold = (0);
    round_state.pause.sim_owner = (0);
    frame_clock_init();
}

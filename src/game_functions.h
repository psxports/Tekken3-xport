#ifndef GAME_FUNCTIONS_H
#define GAME_FUNCTIONS_H

#include "xport.h"
#include "resource_files.h"
#include "psx.h"
#include "random.h"
#include "frame_clock.h"
#include "pad.h"
#include "resource_queue.h"
#include "resource_loading.h"
#include "resource_cache.h"
#include "music_volume.h"
#include "sound.h"
#include "media.h"
#include "gallery.h"
#include "credits.h"
#include "match.h"
#include "team.h"
#include "selection_navigation.h"
#include "selection_overlay.h"
#include "extras_results.h"
#include "game_flow.h"
#include "stage_selection.h"
#include "option_menu.h"
#include "key_config.h"
#include "game_settings.h"
#include "game_save.h"
#include "score_flow.h"
#include "round.h"
#include "hud.h"
#include "ball_control.h"
#include "ball_messages.h"
#include "ball_background.h"
#include "training.h"
#include "training_commands.h"
#include "actor.h"
#include "force.h"
#include "actor_contact.h"
#include "actor_motion.h"
#include "actor_input.h"
#include "actor_ai.h"
#include "replay.h"
#include "actor_pose.h"
#include "actor_render.h"
#include "geometry.h"
#include "image_transfer.h"
#include "tim.h"
#include "effects.h"
#include "work_memory.h"
#include "command_text.h"
#include "text_renderer.h"
#include "sprites.h"
#include "ui_transition.h"
#include "movelist.h"
#include "attack_history.h"
#include "ground_effects.h"
#include "particles.h"
#include "stage_scene.h"
#include "camera.h"

typedef struct GAME_VALUE_PAIR
{
    uint32 key;
    uint32 val;
} GAME_VALUE_PAIR;

typedef char GAME_VALUE_PAIR_LAYOUT[(sizeof(GAME_VALUE_PAIR) == 8 && offsetof(GAME_VALUE_PAIR, val) == 4) ? 1 : -1];

extern PSX_RECT render_viewport;

uint32 graphics_init_default(void);
uint32 graphics_reset_boot_framebuffer(void);
uint32 selection_scr_draw_border(uint32 *ordering_entry, uint32 packet, uint32 translucent, uint32 replacement_color);
uint32 graphics_append_native_flat_line(uint32 *ordering, uint32 packet, uint32 first, uint32 second, uint32 third);

void game_initialize(void);
uint32 graphics_prepare_ui_bank(uint32 buffer_idx);
void frontend_attract_update(void);
sint32 movie_play_series(uint32 kind, uint32 selection, sint32 repeat, const XportFmvPresentation *presentation);
void intro_presentation_update(void);
void selection_scr_restore_component(uint32 component);
uint32 selection_scr_update(void);

uint32 graphics_append_native_three_word_packet(uint32 *ordering, uint32 packet, uint32 first, uint32 second, uint32 third);
uint32 graphics_append_native_draw_mode(uint32 *ordering, uint32 packet, uint32 tex_page);
uint32 graphics_append_native_textured_quad(uint32 *ordering, uint32 packet, uint32 first, uint32 second, uint32 fourth, uint32 sixth, uint32 eighth, uint32 third, uint32 fifth, uint32 split);
uint32 game_exit(uint32 mode);
uint32 graphics_append_native_draw_area(uint32 *ordering, uint32 packet, const PSX_RECT *rect);
uint32 graphics_append_native_gouraud_quad(uint32 *ordering, uint32 packet, uint32 color0, uint32 color1, uint32 color2, uint32 color3, uint32 xy0, uint32 xy1, uint32 xy2, uint32 xy3);
uint32 *graphics_ui_ordering_entry(uint32 byte_offset);
uint32 graphics_scale_rgb(uint32 color, uint32 scale);
uint32 game_count_set_bits(uint32 val);
uint32 graphics_triangle_wave(uint32 phase);
uint32 text_count_hex_digits(uint32 val);

uint32 graphics_append_native_four_word_packet(uint32 *ordering, uint32 packet, uint32 first, uint32 second, uint32 fourth, uint32 third);
const uint32 *intro_showcase_animation_recs(void);
void intro_showcase_get_auxiliary(uint32 idx, ACTOR_AUX_RESOURCE_SOURCE *src);

void graphics_clear_game_ordering(WORK_ORDERING_TABLE *ordering);
uint32 *graphics_game_ordering_tail(const WORK_ORDERING_TABLE *ordering);
uint32 *graphics_game_ordering_entry(const WORK_ORDERING_TABLE *ordering, uint32 entry);
uint32 *graphics_ordering_tag(ACTOR_RESOURCE_INPUT tags, uint32 byte_offset);

void scr_draw_namco_presents(sint32 mode, sint32 fade);
uint32 scr_append_opaque_backdrop(uint32 *ordering, uint32 packet, uint32 rgb);
uint32 scr_append_fade(uint32 *ordering, uint32 packet, sint32 level);

uint32 text_pack_decimal(uint32 val);

uint32 frontend_load_texs(void);
uint32 frontend_clear_letterbox(void);
uint32 frontend_configure_match(uint32 scr, uint32 mode);
void frontend_draw_background(uint32 draw_mode);
uint32 movie_prepare(uint32 selection);
uint32 movie_poll(void);
uint32 frontend_apply_disp_settings(void);
void frontend_draw_face_button(uint32 x, uint32 y, uint32 button);
uint32 frontend_draw_face_button_icons(uint32 x, uint32 y);
uint32 frontend_draw_selection_highlight(uint32 x, uint32 y, uint32 width, uint32 pulse);
uint32 frontend_select_demo_fighters(void);
void intro_showcase_load_resources(void);
void intro_showcase_start_music(void);

uint32 graphics_link_ui_packet(uint32 *ordering, void *packet);

uint32 text_draw_two_digit_number(uint32 number, uint32 x, uint32 y, uint32 pal);
void scr_draw_pad_prompt(uint32 pad, uint32 x, uint32 y, uint32 color);
uint32 match_resolve_duplicate_costumes(MATCH_COSTUME_INPUT *input);

void graphics_initialize_ordering_packets(void);
void graphics_clear_object_ordering(uint32 *ordering, uint32 count, uint32 diagnostic_address);

uint32 matrix_apply_long_software(const MATRIX *matrix, uint32 x, uint32 y, uint32 z, uint32 *output_x, uint32 *output_y, uint32 *output_z);

uint32 game_sort_val_pairs(GAME_VALUE_PAIR *pairs, uint32 count, uint32 dir);

sint32 CD_getsector(uint32 guest_dst, uint32 words);

uint32 game_wrap_val(sint32 minimum, uint32 val, sint32 maximum);
uint32 game_ratio_per_thousand(uint32 numerator, uint32 denominator);
uint32 graphics_append_gouraud_textured_quad(uint32 *ordering, uint32 packet, uint32 color0, uint32 color1, uint32 color2, uint32 color3, uint32 xy0, uint32 xy1, uint32 xy2, uint32 xy3, uint32 uv0, uint32 uv1, uint32 uv23);
uint32 graphics_append_flat_quad(uint32 *ordering, uint32 packet, uint32 color, uint32 xy0, uint32 xy1, uint32 xy2, uint32 xy3);
uint32 graphics_append_flat_triangle(uint32 *ordering, uint32 packet, uint32 color, uint32 xy0, uint32 xy1, uint32 xy2);

uint32 game_settings_rec_character17_unlock(uint32 character);
void game_settings_rec_arcade_ending(uint32 character, uint32 costume);

#endif

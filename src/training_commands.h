#ifndef TRAINING_COMMANDS_H
#define TRAINING_COMMANDS_H

#include "training.h"

uint32 training_clear_recorded_commands(uint32 idx);
void training_rewind_command_playback(uint32 idx);
sint32 training_load_command_sequence(uint32 idx, uint32 sequence);
uint32 training_recorded_command_pos(uint32 idx);
void training_rec_command_input(uint32 idx);
void training_finish_command_recording(uint32 idx);
uint32 training_apply_command_playback(uint32 idx);
void training_capture_action_history(uint32 idx);
uint32 training_load_action_sequence(uint32 side, uint32 selection);
uint32 training_get_sequence_count(TRAINING_CONTROL *control);
void training_draw_command_history(TRAINING_CONTROL *control);
void training_draw_dir_icon(uint32 x, uint32 y, uint32 input, uint32 color);
void training_draw_button_icon(uint32 x, uint32 y, uint32 input, uint32 color);

#endif

#ifndef REPLAY_H
#define REPLAY_H

#include "xport.h"
#include "actor.h"

typedef enum REPLAY_ACTOR_TRACK
{
    REPLAY_TRACK_FIRST = 0,
    REPLAY_TRACK_OTHER = 1
} REPLAY_ACTOR_TRACK;

typedef struct REPLAY_FIGHTER_SNAPSHOT
{
    uint8 variant_key;
    uint8 motion_character;
    uint8 sound_character;
} REPLAY_FIGHTER_SNAPSHOT;

typedef struct REPLAY_CONTROL_STATE
{
    uint32 mode;
    uint32 reset_marker;
    uint32 rec_frame;
    uint32 play_step;
    uint32 start_step;
    uint32 event_offset;
    uint32 stop_requested;
    uint32 boundary_marker;
    uint32 available_frames;
    uint32 stage_snapshot;
    REPLAY_FIGHTER_SNAPSHOT fighters[2];
    uint32 ball_rec_frame;
    uint32 ball_rec_count;
} REPLAY_CONTROL_STATE;

extern REPLAY_CONTROL_STATE replay_control;

enum
{
    REPLAY_ARENA_BYTES = 0x8330
};

uint32 replay_reset_control(sint32 mode);
uint32 replay_set_actor_cursor(const ACTOR_IDENTITY *actor);
void replay_begin_playback(uint32 val);
void replay_reserved_hook(void);
uint32 replay_update(void);
uint32 replay_is_finished(void);
uint32 replay_request_stop(void);
uint32 replay_update_pos(const ACTOR_IDENTITY *actor, REPLAY_ACTOR_TRACK track);
uint32 replay_update_angles(REPLAY_ACTOR_TRACK track, uint16 *angles);
uint32 replay_rec_actor(const ACTOR_IDENTITY *object, REPLAY_ACTOR_TRACK track);
uint32 replay_update_actor(const ACTOR_IDENTITY *object, REPLAY_ACTOR_TRACK track);
uint32 replay_update_flags(REPLAY_ACTOR_TRACK track, uint32 val);
uint32 replay_update_channel(REPLAY_ACTOR_TRACK track, uint32 val, uint32 idx);
uint32 replay_update_amplitude(REPLAY_ACTOR_TRACK track, uint32 val);
uint32 replay_update_auxiliary_byte(REPLAY_ACTOR_TRACK track, uint32 val);
uint32 replay_rec_event(uint32 kind, uint32 actor, uint32 val);
uint32 replay_is_even_step(void);
uint32 replay_update_ball(void);

uint32 replay_reserved_storage_size(void);

#endif

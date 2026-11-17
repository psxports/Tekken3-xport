#ifndef GAME_SOUND_H
#define GAME_SOUND_H

#include "xport.h"
#include "actor.h"
#include "resource_queue.h"

enum { ACTOR_VAB_HEADER_BYTES = 3616 };

typedef enum SOUND_HEADER_SLOT
{
    SOUND_HEADER_UNBOUND,
    SOUND_HEADER_BANK_2,
    SOUND_HEADER_BANK_3,
    SOUND_HEADER_DISCARD
} SOUND_HEADER_SLOT;

typedef struct SOUND_HEADER_DESTINATION
{
    SOUND_HEADER_SLOT slot;
    uint8 *native_data;
} SOUND_HEADER_DESTINATION;

typedef struct SOUND_BANK_REQUEST
{
    uint32 resource;
    SOUND_HEADER_SLOT header_slot;
    uint32 bank;
} SOUND_BANK_REQUEST;

typedef struct SOUND_CACHE_STATE
{
    SOUND_BANK_REQUEST request[3];
    uint8 wanted[2];
    uint8 loaded[2];
    uint8 active_bank[2];
    uint32 actor_headers[3][ACTOR_VAB_HEADER_BYTES / sizeof(uint32)];
} SOUND_CACHE_STATE;

typedef struct SOUND_SIDE_STATE
{
    uint32 hit_voice_cooldown;
    uint16 voice_cooldown;
    uint16 suppress_impact;
} SOUND_SIDE_STATE;

extern SOUND_SIDE_STATE sound_sides[2];

extern SOUND_CACHE_STATE sound_cache;

uint32 actor_reset_sound_sequence(const ACTOR_IDENTITY *object);
void actor_sound_initialize_sequences(void);
void actor_sound_clone_sequence(uint32 src_slot);

uint32 sound_result_cue_reset(void);
uint32 sound_result_cue_request(void);
uint32 sound_result_cue_update(void);

void sound_restore_game_banks(void);
void sound_prepare_actor_banks(void);
uint32 sound_actor_bank_resource(uint32 idx);
uint32 sound_header_legacy_address(SOUND_HEADER_SLOT slot);
SOUND_HEADER_DESTINATION sound_actor_bank_header(uint32 idx);
void sound_load_actor_bank(uint32 actor, uint32 resource, SOUND_HEADER_DESTINATION header, RESOURCE_ARCHIVE_SECTION body);

uint16 sound_event_code(uint32 idx);
uint32 sound_play_effect(uint32 actor_idx, uint32 code, uint32 flags);
uint32 sound_play_common(uint32 packed_event);

uint32 actor_update_sound_events(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
uint32 sound_key_off_voice_zero(void);

uint32 sound_rec_common_event(uint32 val);
uint32 sound_rec_voice_event(uint32 actor, uint32 character, uint32 val);
uint32 sound_rec_effect_event(uint32 actor, uint32 val);

uint32 sound_play_transition_effect(void);

void sound_initialize(void);

uint32 sound_stop_music_and_voices(uint32 preserve_voice_three);

uint32 sound_stop_unreserved_voices(uint32 preserve_reserved);

uint32 sound_remap_character15(sint32 idx, uint32 sound);

uint32 sound_play_special_contact(void);

#endif

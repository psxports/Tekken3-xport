#include <stdlib.h>
#include <string.h>

#include "sound.h"
#include "boot_assets.h"
#include "gallery_assets.h"
#include "psx_spu.h"
#include "resource_files.h"
#include "game_functions.h"
#include "sound_event_sequences.h"

static uint32 actor_play_character16_hit_sound(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
static uint32 actor_play_character15_variant_hit_sound(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent);
static uint32 actor_update_voice_zero_key_off(const ACTOR_IDENTITY *object);
static uint32 actor_play_frame_end_sound(const ACTOR_IDENTITY *object);
static void actor_dispatch_sound_command(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *recipient, uint32 mode);
static uint32 actor_play_attack_contact_sound(const ACTOR_IDENTITY *actor);
static uint32 sound_voice_kind_blocked(uint32 actor_index, uint32 kind);
static uint32 sound_play_voice_event(uint32 actor, uint32 character, uint32 value);
static uint32 sound_play_effect_event(uint32 actor, uint32 value);
static uint32 sound_set_mono(void);
static void sound_start_sequence_timer(void);
static uint32 sound_reverb_writes_enabled(void);

typedef struct SOUND_ANIMATION_EVENTS
{
    const uint8 *data;
    size_t size;
} SOUND_ANIMATION_EVENTS;

static SOUND_ANIMATION_EVENTS sound_animation_events(ACTOR_RESOURCE_INPUT input);
static uint16 sound_animation_event(SOUND_ANIMATION_EVENTS input, uint32 event);
static uint8 sound_script_kind(const uint8 *native_header);

typedef struct ACTOR_SOUND_SEQUENCE_STATE
{
    sint16 sequence;
    uint16 prev_sequence;
    uint16 event_idx;
    uint16 event_frame;
} ACTOR_SOUND_SEQUENCE_STATE;

static ACTOR_SOUND_SEQUENCE_STATE actor_sound_sequences[3];

static void sound_transfer_vab_body(RESOURCE_ARCHIVE_SECTION body, sint32 bank);

typedef struct RESULT_SOUND_CUE_STATE
{
    uint8 phase;
    uint8 delay;
} RESULT_SOUND_CUE_STATE;

static RESULT_SOUND_CUE_STATE result_sound_cue;

SOUND_CACHE_STATE sound_cache;
SOUND_SIDE_STATE sound_sides[2];

static const sint16 actor_character15_hit_sounds[5] = {
    28826,
    28827,
    28828,
    28829,
    28830,
};

static const sint16 actor_power_hit_sounds[2][9] = {
    {28737, 28772, 28773, 0, 28738, 28775, 28739, 0,     28740},
    {28737, 28772, 28773, 0, 28738, 28773, 28739, 28775, 28740},
};

static const sint16 actor_random_command_sounds[3] = {4183, 4184, 4215};

static const sint16 character15_sound_remap[14][2] = {
    {92,  -7991 },
    {128, -7862 },
    {140, -16373},
    {141, -7860 },
    {145, -16243},
    {152, -7986 },
    {153, -7985 },
    {143, -7792 },
    {171, -7855 },
    {148, -7534 },
    {125, -5805 },
    {131, -7788 },
    {147, -5547 },
    {-1,  0     },
};

static const uint8 sound_volume[16] = {45, 70, 77, 81, 84, 88, 92, 96, 100, 104, 108, 112, 115, 119, 123, 127};

static const uint8 sound_character_bank_bytes[256] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x0B, 0xFF, 0x00, 0xB0, 0x12, 0x01, 0x00, 0xB0, 0xF4, 0x00, 0x00, 0x20, 0x07, 0x01, 0x00, 0x90, 0x99, 0x00, 0x00, 0x70, 0x32, 0x01, 0x00, 0xA0, 0x47, 0x01, 0x00, 0xA0, 0x9C, 0x00, 0x00, 0x40, 0xC6, 0x00, 0x00, 0xC0, 0x30, 0x01, 0x00, 0x70, 0x95, 0x00, 0x00, 0x80, 0xC9, 0x00, 0x00, 0x40, 0xD9, 0x00, 0x00, 0x10, 0xA7, 0x00, 0x00, 0xB0, 0xB3, 0x00, 0x00, 0x70, 0x48, 0x01, 0x00, 0xD0, 0x2B, 0x01, 0x00, 0xD0, 0x49, 0x01, 0x00, 0x80, 0x55, 0x01, 0x00, 0xE0, 0xFA, 0x00, 0x00, 0x50, 0x09, 0x01, 0x00, 0x70, 0x10, 0x01, 0x00, 0x2D, 0x46, 0x4D, 0x51, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x68, 0x6C, 0x70, 0x73, 0x77, 0x7B, 0x7F, 0x10, 0x10, 0x00, 0x00,
    0xC0, 0xD9, 0x03, 0x00, 0x20, 0x60, 0x05, 0x00, 0x03, 0x00, 0x00, 0x00, 0x01, 0x01, 0x01, 0x02, 0x01, 0x01, 0x02, 0x03, 0x02, 0x02, 0x03, 0x01, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x03, 0x03, 0x02, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x6C, 0x5E, 0x07, 0x80, 0x88, 0x5E, 0x07, 0x80, 0xA4, 0x5E, 0x07, 0x80, 0xB0, 0x5E, 0x07, 0x80, 0xBC, 0x5E, 0x07, 0x80, 0xC8, 0x5E, 0x07, 0x80, 0x1E, 0x00, 0xFF, 0x80, 0x00, 0x00, 0x1E, 0x00, 0xFF, 0xC0, 0x00, 0x00, 0x1E, 0x00, 0x80, 0x00, 0xFF, 0x00, 0x1E, 0x00, 0xFF, 0xFF, 0x00, 0x00, 0x1E, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x1E, 0x00, 0xFF, 0xC0, 0x00, 0x00, 0x1E, 0x00, 0x00, 0xFF, 0xFF, 0x00, 0x1E, 0x00, 0xFF, 0xFF, 0x00, 0x00, 0x1E, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0x16, 0x00, 0x00, 0xC0, 0xFF, 0x00, 0x1E, 0x00, 0xFF, 0x80,
};

static const uint32 sound_bank_addresses[3] = {0x1010, 0x3d9c0, 0x56020};

static uint32 sound_load_base_bank(RESOURCE_ARCHIVE_SECTION header, RESOURCE_ARCHIVE_SECTION body, uint32 bank)
{
    sint32 signed_bank = (sint16)bank;
    uint32 sound_address;

    FUNCTION_MARKER(0x80075970, "SLUS_004.02");
    sound_address = sound_bank_addresses[bank];
    spu_vab_open_head_sticky(header.data, header.size, signed_bank, sound_address);
    spu_vab_trans_body_native(body.data, body.size, signed_bank);
    return (sint32)SsVabTransCompleted(1);
}

static void sound_transfer_vab_body(RESOURCE_ARCHIVE_SECTION body, sint32 bank)
{
    ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
    uint32 offset = body.address - storage.address;

    if (storage.data && offset <= storage.size && body.data == storage.data + offset && body.size <= storage.size - offset)
        spu_vab_trans_body_with_dma_tail(body.data, body.size, storage.size - offset, (sint16)bank);
    else
        spu_vab_trans_body_native(body.data, body.size, (sint16)bank);
}

static uint32 sound_key_on_voice(sint32 voice, sint32 bank, uint32 program, uint32 tone, uint32 note, uint32 fine, uint32 left, uint32 right)
{
    return (sint32)SsUtKeyOnV((sint16)voice, (sint16)bank, (sint16)program, (sint16)tone, (sint16)note, (sint16)fine, (sint16)left, (sint16)right);
}

static uint32 sound_key_off_voice(sint32 voice)
{
    uint16 sel = voice;

    xport_audio_lock();
    if (spu_sequence_scheduler.processing == 1 || spu_vm_state()->immediate_key_on_busy == 1 || sel >= 24)
    {
        xport_audio_unlock();
        return 0xFFFFFFFF;
    }
    spu_vm_state()->note.voice = sel;
    spu_sequence_vm_key_off_now();
    xport_audio_unlock();
    return 0;
}

static uint32 sequence_read_delta(sint16 sequence, sint16 separation)
{
    return spu_sequence_scheduler_read_delta(&spu_sequence_scheduler, sequence, separation);
}

static uint32 sequence_read_next(sint16 sequence, sint16 separation)
{
    return spu_sequence_scheduler_next_separation(&spu_sequence_scheduler, sequence, separation);
}

static uint32 sequence_end(sint16 sequence, sint16 separation)
{
    return spu_sequence_scheduler_end_of_track(&spu_sequence_scheduler, sequence, separation, sequence_read_next, spu_sequence_vm_sequence_key_off);
}

static uint32 sequence_dispatch_event(sint16 sequence, sint16 separation)
{
    return spu_sequence_scheduler_read_event(&spu_sequence_scheduler, sequence, separation, &spu_sequence_handlers, sequence_read_delta, sequence_end);
}

static uint32 sequence_play(sint16 sequence, sint16 separation)
{
    return spu_sequence_scheduler_play_tick(&spu_sequence_scheduler, sequence, separation, sequence_dispatch_event);
}

static uint32 sequence_get_volume(sint16 handle, uint16 *left, uint16 *right)
{
    return spu_sequence_vm_get_sequence_volume(&spu_sequence_scheduler, handle, left, right);
}

static uint32 sequence_set_volume(sint16 handle, sint16 left, sint16 right, sint16 mode)
{
    return spu_sequence_vm_set_sequence_volume(&spu_sequence_scheduler, handle, left, right, mode);
}

static uint32 sequence_crescendo(sint16 sequence, sint16 separation)
{
    return spu_sequence_scheduler_crescendo(&spu_sequence_scheduler, sequence, separation, sequence_get_volume, sequence_set_volume);
}

static uint32 sequence_decrescendo(sint16 sequence, sint16 separation)
{
    return spu_sequence_scheduler_decrescendo(&spu_sequence_scheduler, sequence, separation, sequence_get_volume, sequence_set_volume);
}

static void sequence_tempo(sint16 sequence, sint16 separation)
{
    spu_sequence_scheduler_tempo_ramp(&spu_sequence_scheduler, sequence, separation);
}

static uint32 sequence_pause(sint16 sequence, sint16 separation)
{
    return spu_sequence_scheduler_pause(&spu_sequence_scheduler, sequence, separation, spu_sequence_vm_sequence_key_off);
}

static void sequence_resume(sint16 sequence, sint16 separation)
{
    spu_sequence_scheduler_resume(&spu_sequence_scheduler, sequence, separation);
}

static uint32 sequence_stop(sint16 sequence, sint16 separation)
{
    return spu_sequence_scheduler_stop(&spu_sequence_scheduler, sequence, separation, spu_sequence_vm_sequence_key_off);
}

static void sequence_bind_callbacks(void)
{
    static const SpuSequencePumpOps operations = {spu_sequence_vm_flush, sequence_play, sequence_crescendo, sequence_decrescendo, sequence_tempo, sequence_pause, sequence_resume, sequence_stop};

    spu_voice_modulation_callbacks.volume = spu_sequence_vm_volume_modulation_tick;
    spu_voice_modulation_callbacks.pitch = spu_sequence_vm_pan_modulation_tick;
    spu_sequence_bind_pump(&operations);
}

static void sound_init_banks(void)
{
    uint32 bank;
    FUNCTION_MARKER(0x80074E10, "SLUS_004.02");
    SsVabClose(0);
    SsVabClose(1);
    for (bank = 0; bank < 2; ++bank)
    {
        const BOOT_SOUND_BANK *src = &boot_sound_banks[bank];
        RESOURCE_ARCHIVE_SECTION header = {src->header.data, 0, src->header.size};
        RESOURCE_ARCHIVE_SECTION body = {src->body.data, 0, src->body.size};

        sound_load_base_bank(header, body, bank);
    }
    sound_cache.loaded[1] = (uint8)0xFF;
    sound_cache.loaded[0] = (uint8)0xFF;
    sound_cache.request[2].resource = (0xFFFFFFFF);
    sound_cache.request[2].header_slot = SOUND_HEADER_DISCARD;
    return;
}

void sound_restore_game_banks(void)
{
    SpuReverbAttr reverb;
    RESOURCE_ARCHIVE_SECTION header = {credits_vab_header.data, 0, credits_vab_header.bytes};
    RESOURCE_ARCHIVE_SECTION body = {credits_vab_body.data, 0, credits_vab_body.bytes};
    FUNCTION_MARKER(0x80074E94, "SLUS_004.02");
    SsVabClose(2);
    SsVabClose(3);
    sound_load_base_bank(header, body, 2);
    sound_cache.active_bank[0] = 2;
    sound_cache.loaded[1] = (uint8)255;
    sound_cache.loaded[0] = (uint8)255;
    reverb.mask = 7;
    reverb.mode = 1;
    reverb.depth.left = 0x1FFF;
    reverb.depth.right = 0x1FFF;
    SpuSetReverbModeParam(&reverb);
    SpuReserveReverbWorkArea(1);
    SpuClearReverbWorkArea(1);
    SpuSetReverb(1);
    SpuSetReverbDepth(&reverb);
    SpuSetReverbVoice(1, 2);
}

void sound_prepare_actor_banks(void)
{
    SpuReverbAttr reverb;
    uint32 key;
    uint32 first_byte;
    uint32 second_key;
    sint32 first;
    sint32 second;
    sint32 prev;
    uint32 missing = 0;
    uint32 toggle;
    uint32 bank;
    FUNCTION_MARKER(0x80074F44, "SLUS_004.02");
    if (sound_reverb_writes_enabled() == 1)
    {
        reverb.mask = 7;
        reverb.mode = 1;
        reverb.depth.left = 0;
        reverb.depth.right = 0;
        SpuSetReverb(0);
        SpuSetReverbDepth(&reverb);
        SpuReserveReverbWorkArea(0);
    }
    key = actor_identity[0].sound_character;
    first_byte = sound_character_bank_bytes[key];
    second_key = actor_identity[1].sound_character;
    sound_cache.wanted[0] = ((uint8)first_byte);
    sound_cache.wanted[1] = (sound_character_bank_bytes[second_key]);
    first = (sint8)first_byte;
    if ((sint8)sound_cache.loaded[0] == first)
        sound_cache.active_bank[0] = 2;
    else if ((sint8)sound_cache.loaded[1] == first)
        sound_cache.active_bank[0] = 3;
    else
        missing = 1;
    prev = (sint8)sound_cache.loaded[0];
    second = (sint8)sound_cache.wanted[1];
    if (prev == second)
        sound_cache.active_bank[1] = 2;
    else if ((sint8)sound_cache.loaded[1] == second)
        sound_cache.active_bank[1] = 3;
    else
        missing |= 2;
    switch (missing)
    {
        case 0:
            sound_cache.request[0].resource = (0xFFFFFFFF);
            sound_cache.request[1].resource = (0xFFFFFFFF);
            sound_cache.request[0].header_slot = SOUND_HEADER_DISCARD;
            sound_cache.request[1].header_slot = SOUND_HEADER_DISCARD;
            return;
        case 1:
            toggle = (sint8)sound_cache.active_bank[1];
            sound_cache.request[1].header_slot = SOUND_HEADER_DISCARD;
            first = (sint8)sound_cache.wanted[0];
            toggle = (toggle + 1) & 1;
            bank = toggle + 2;
            sound_cache.request[0].resource = ((uint32)first);
            sound_cache.active_bank[0] = (uint8)bank;
            sound_cache.request[0].header_slot = SOUND_HEADER_BANK_2 + toggle;
            sound_cache.request[0].bank = (bank);
            return;
        case 2:
            toggle = (sint8)sound_cache.active_bank[0];
            sound_cache.request[0].header_slot = SOUND_HEADER_DISCARD;
            second = (sint8)sound_cache.wanted[1];
            toggle = (toggle + 1) & 1;
            bank = toggle + 2;
            sound_cache.active_bank[1] = (uint8)bank;
            sound_cache.request[1].resource = ((uint32)second);
            sound_cache.request[1].header_slot = SOUND_HEADER_BANK_2 + toggle;
            sound_cache.request[1].bank = (bank);
            return;
        default:
            first = (sint8)sound_cache.wanted[0];
            sound_cache.active_bank[0] = 2;
            sound_cache.request[0].header_slot = SOUND_HEADER_BANK_2;
            sound_cache.request[0].bank = (2);
            sound_cache.request[0].resource = ((uint32)first);
            second = (sint8)sound_cache.wanted[1];
            if (first == second)
            {
                sound_cache.active_bank[1] = 2;
                sound_cache.request[1].header_slot = SOUND_HEADER_DISCARD;
                return;
            }
            sound_cache.active_bank[1] = 3;
            sound_cache.request[1].resource = ((uint32)second);
            sound_cache.request[1].header_slot = SOUND_HEADER_BANK_3;
            sound_cache.request[1].bank = (3);
            return;
    }
}

uint32 sound_actor_bank_resource(uint32 idx)
{
    FUNCTION_MARKER(0x80075200, "SLUS_004.02");
    if ((sint16)game_flow.scr == 6)
        return 0xFFFFFFFF;
    return sound_cache.request[idx].resource;
}

SOUND_HEADER_DESTINATION sound_actor_bank_header(uint32 idx)
{
    SOUND_HEADER_SLOT slot;
    FUNCTION_MARKER(0x80075240, "SLUS_004.02");
    XASSERT(idx < sizeof(sound_cache.request) / sizeof(sound_cache.request[0]));
    slot = sound_cache.request[idx].header_slot;
    XASSERT(slot >= SOUND_HEADER_UNBOUND && slot <= SOUND_HEADER_DISCARD);
    if (slot >= SOUND_HEADER_BANK_2 && slot <= SOUND_HEADER_DISCARD)
    {
        uint32 bank = slot - SOUND_HEADER_BANK_2;
        return (SOUND_HEADER_DESTINATION){slot, (uint8 *)sound_cache.actor_headers[bank]};
    }
    return (SOUND_HEADER_DESTINATION){SOUND_HEADER_UNBOUND, NULL};
}

static const uint32 sound_actor_body_bytes[21] = {
    0x112B0, 0xF4B0, 0x10720, 0x9990, 0x13270, 0x147A0, 0x9CA0, 0xC640, 0x130C0, 0x9570, 0xC980, 0xD940, 0xA710, 0xB3B0, 0x14870, 0x12BD0, 0x149D0, 0x15580, 0xFAE0, 0x10950, 0x11070,
};

static const uint32 sound_actor_signed_body_bytes[256] = {
    0x03580316, 0x01720156, 0x01A20158, 0x01CC01A2, 0x019C0170, 0x01BA0124, 0x01A00168, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x03020100, 0x07060504, 0x0B0A0908, 0x0F0E0D0C, 0x13121110, 0x00FF0B14,
    0x000112B0, 0x0000F4B0, 0x00010720, 0x00009990, 0x00013270, 0x000147A0, 0x00009CA0, 0x0000C640, 0x000130C0, 0x00009570, 0x0000C980, 0x0000D940, 0x0000A710, 0x0000B3B0, 0x00014870, 0x00012BD0, 0x000149D0, 0x00015580, 0x0000FAE0, 0x00010950, 0x00011070, 0x514D462D, 0x605C5854, 0x706C6864, 0x7F7B7773, 0x00001010, 0x0003D9C0, 0x00056020, 0x00000003, 0x02010101, 0x03020101, 0x01030202, 0x02020202, 0x03030202, 0x00010102, 0x00000000, 0x80075E6C, 0x80075E88, 0x80075EA4, 0x80075EB0, 0x80075EBC, 0x80075EC8, 0x80FF001E, 0x001E0000, 0x0000C0FF, 0x0080001E, 0x001E00FF, 0x0000FFFF, 0xFF00001E, 0x001E0000, 0x0000C0FF, 0xFF00001E, 0x001E00FF, 0x0000FFFF, 0x00FF001E, 0x001600FF, 0x00FFC000, 0x80FF001E, 0x001E0000, 0x00FFC9C9, 0xFF00001E, 0x00160000, 0x00FFC000, 0x00FF001E,
    0x001E00FF, 0x0040FF00, 0xFFFF001E, 0x001600C0, 0x00FFFF00, 0xC0FF001E, 0x00160000, 0x00FFC000, 0x00FF001E, 0x001600FF, 0x00FFFFFF, 0x0000001B, 0x00150000, 0x00000000, 0x00000019, 0x001B0000, 0x00000000, 0x01F70000, 0x00000170, 0x02000010, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x01F70010, 0x000001F0, 0x02000010, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x01F70020, 0x01000380, 0x01000040, 0x01F70030, 0x01600398, 0x01000040, 0x01F70040, 0x01C00380, 0x01000040, 0x01F70050, 0x012003C8, 0x01000040, 0x00000000, 0x800768E4, 0x800768FC, 0x80076914, 0x8007692C, 0x80076944, 0x80076B4C, 0x80076B4C, 0x80076B4C, 0x80076B4C, 0x80076B4C,
};

void sound_load_actor_bank(uint32 actor, uint32 resource, SOUND_HEADER_DESTINATION header, RESOURCE_ARCHIVE_SECTION body)
{
    sint32 kind;
    uint32 bank;
    uint32 address;
    sint32 short_bank;
    FUNCTION_MARKER(0x80075288, "SLUS_004.02");
    kind = actor_identity[actor].sound_character;
    bank = sound_cache.request[actor].bank;
    if (kind == 22)
        return;
    if (header.slot == SOUND_HEADER_DISCARD)
        return;
    short_bank = (sint16)bank;
    SsVabClose((sint16)short_bank);
    if (bank == 3)
        address = 0x80000 - sound_actor_signed_body_bytes[(sint32)resource + 128];
    else
        address = sound_bank_addresses[bank];
    spu_vab_open_head_sticky(header.native_data, ACTOR_VAB_HEADER_BYTES, (sint16)short_bank, address);
    sound_transfer_vab_body(body, (sint16)bank);
    SsVabTransCompleted(1);
    sound_cache.loaded[bank - 2] = (uint8)resource;
    return;
}

static const uint16 sound_effect_codes[172] = {
    0x0000, 0x8780, 0x0000, 0x0000, 0x0000, 0x86D0, 0x8711, 0x8652, 0x8693, 0x8694, 0x8715, 0x8716, 0x8717, 0x8698, 0x0000, 0x0000, 0x0000, 0x86CA, 0x868B, 0x8682, 0x86C3, 0x86C4, 0x8685, 0x86C6, 0x8687, 0x87C8, 0x8649, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x86D0, 0x8711, 0x8652, 0x8693, 0x8694, 0x8715, 0x86CC, 0x870D, 0x8781, 0x8716, 0x8717, 0x8698, 0x86D9, 0x61A2, 0x60C8, 0x6151, 0x6187, 0x62C9, 0x6290, 0x6153, 0x6246, 0x604A, 0x604A, 0x604A, 0x604A, 0x60C3, 0x60C3, 0x6941, 0x6941, 0x6941, 0x6941, 0x6845, 0x684C, 0x684C,
    0x6263, 0x61A4, 0x61A4, 0x688E, 0x68CD, 0x60C4, 0xE0CD, 0x60CB, 0x0000, 0x0000, 0x0000, 0x62D5, 0x0000, 0x0000, 0x60D7, 0x61A5, 0x0000, 0x60D7, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x6198, 0x0000, 0x62D9, 0x0000, 0x0000, 0x61A6, 0x625A, 0x625B, 0xE182, 0xE183, 0x0000, 0xE953, 0x0000, 0x6A5C, 0xE14E, 0x61A0, 0x0000, 0xE154, 0x604A, 0x604A, 0x604A, 0x604A, 0xE181, 0x69D6, 0x69D6, 0x0000, 0xC010, 0xE14D, 0x61D2, 0xE153, 0x60D4, 0xC08C, 0x0000, 0xEA51, 0xE291, 0x0000, 0x0000, 0x0000, 0xE0CE, 0xE0CF, 0xE244, 0xE245, 0xE246, 0xE247, 0xE248, 0x68C4, 0x0000, 0x0000, 0x0000, 0x6182, 0x0000, 0x0000, 0x0000, 0x6A44, 0x0000, 0x0000, 0x0000, 0xE192,
};

uint16 sound_event_code(uint32 idx)
{
    XASSERT(idx < sizeof(sound_effect_codes) / sizeof(sound_effect_codes[0]));
    return sound_effect_codes[idx];
}

uint32 sound_remap_character15(sint32 idx, uint32 sound)
{
    uint32 entry = 0, key, val;
    FUNCTION_MARKER(0x80075548, "SLUS_004.02");
    key = character15_sound_remap[entry][0];
    for (;;)
    {
        val = sound_effect_codes[key];
        if (sound == val)
            return character15_sound_remap[entry][1];
        ++entry;
        key = character15_sound_remap[entry][0];
        if (key == 0xFFFFFFFF)
            return sound;
    }
}

static uint32 sound_play_common_entry(uint32 val)
{
    uint32 offset = ((sint32)(val << 16) >> 15);
    uint32 sound;
    uint32 bank;
    uint32 voice;
    uint32 volume;
    FUNCTION_MARKER(0x80075600, "SLUS_004.02");
    XASSERT((offset >> 1) < sizeof(sound_effect_codes) / sizeof(sound_effect_codes[0]));
    if ((offset >> 1) >= sizeof(sound_effect_codes) / sizeof(sound_effect_codes[0]))
        return 0;
    sound = sound_event_code(offset >> 1);
    bank = sound & 0xC000;
    if (!bank)
        return 0;
    bank = (bank >> 14) - 1;
    voice = (sound >> 10) & 15;
    volume = sound_volume[(sound >> 6) & 15];
    sound_key_off_voice(voice);
    return sound_key_on_voice(voice, (sint16)bank, (sound & 48) >> 4, sound & 15, (sound & 15) + 60, 0, volume, volume);
}

uint32 sound_play_effect(uint32 actor_idx, uint32 code, uint32 flags)
{
    uint32 physical_side;
    uint32 result = 15;
    uint32 bank;
    uint32 voice;
    uint32 volume;
    FUNCTION_MARKER(0x800753BC, "SLUS_004.02");
    if ((sint32)actor_idx >= 2)
        actor_idx = 1;
    physical_side = (sint16)actor_identity[(actor_idx & 0x3FFFFFFF)].side;
    if ((sint16)actor_identity[physical_side].character == 15)
    {
        result = sound_remap_character15(physical_side, code);
        code = result;
    }
    bank = code & 0xC000;
    if (!bank)
        return result;
    if (bank == 0xC000)
        bank = (sint8)sound_cache.active_bank[physical_side];
    else
        bank = (bank >> 14) - 1;
    voice = (code >> 10) & 15;
    if (flags & 128)
        voice += 16;
    else if (voice >= 6)
        voice += physical_side;
    voice = (sint32)(sint16)voice;
    volume = sound_volume[(code >> 6) & 15] >> (flags & 31);
    sound_key_off_voice(voice);
    return sound_key_on_voice(voice, (sint16)bank, (code & 48) >> 4, code & 15, (code & 15) + 60, 0, volume, volume);
}

uint32 sound_play_common(uint32 packed_event)
{
    FUNCTION_MARKER(0x80040C00, "SLUS_004.02");
    return sound_play_common_entry(packed_event & 0xFFF);
}

static uint32 sound_stop_effect(uint32 actor_idx, uint32 code)
{
    uint32 voice;
    FUNCTION_MARKER(0x800755A4, "SLUS_004.02");
    if ((sint32)actor_idx >= 2)
        actor_idx = 1;
    if (!(code & 0xC000))
        return 0;
    voice = (code & 0x3C00) >> 10;
    if (voice >= 6)
        voice += actor_idx;
    return sound_key_off_voice((sint16)voice);
}

typedef struct SOUND_VOICE_PROFILE
{
    const sint16 *grps;
    const sint16 *idle;
    const sint16 *hit;
    uint16 cooldown;
    uint16 interrupt;
} SOUND_VOICE_PROFILE;

static const sint16 sound_voice_words[792] = {
    8,     5,     3,     5,     -9916,  -9915,  -9914,  -9913,  -9912,  -9905,  -9904,  -9903,  -9919,  -9918,  -9917,  -9919,  -9918,  -9911,  -9910,  -9909,  -9908,  -9908,  -9906,  -9907,  -9906,  0,      8,      5,      3,      3,      -9916,  -9915,  -9914,  -10041, -9912, -10033, -10032, -10031, -9855,  -9854,  -9855, -9917, -9917, -10039, -10038, -10037, -10036, -10035, -10034, 0,     8,      5,     4,     1,      -10043, -9914,  -9913,  -10040, -10039, -10035, -10034, -10033, -10046, -10045, -9908,  -10045, -10046, -10044, -9846,  -10046, -10111, -9845,  6,     9,      1,     2,      -9849,  -9912, -9847,  -9846,  -9845,  -9850,  -9853,  -9663,  -9854,  -9916,  -9851,  -9916,  -9853,  -9663,  -9851, -9854, -9908,  -9908,  7,      7,      1,      3,      -9791,  -9854, -9661, -9788, -9784, -9847,  -9910,  -9786, -9657, -9657, -9786,  -9657, -9657, -9786, -9787,  -9791,
    -9845, -9844, 8,     5,     4,      2,      -10043, -10042, -10041, -10104, -10103, -10096, -10031, -10094, -9919,  -9918,  -9917,  -9916,  -9917,  -9909,  -10036, -9971,  -10038, -9906,  -9905,  0,      9,      5,      3,      3,      -9914,  -9913,  -9912,  -9911,  -9910, -9908,  -9905,  -9905,  -9905,  -9855,  -9918, -9917, -9852, -9855,  -9851,  -9907,  -9906,  -9909,  -9914,  -9913, 8,      5,     3,     1,      -10106, -10105, -10104, -10103, -10102, -10101, -10098, -10097, -10047, -10046, -10045, -10045, -10043, -10044, -10043, -10164, -10099, 0,      11,    5,      3,     4,      -10044, -9915, -10042, -10041, -10040, -10039, -10038, -10101, -10038, -10101, -10041, -10047, -10046, -10046, -9917, -9917, -10036, -10035, -10034, -10097, -10096, -10097, -10096, 0,     8,     5,     3,     4,      -9852,  -9851, -9850, -9849, -9848,  -9908, -9907, -9906, -9855,  -9854,
    -9853, -9854, -9853, -9911, -9910,  -9909,  -9848,  -9850,  -9907,  -9849,  8,      5,      4,      3,      -10043, -10042, -10041, -10040, -10039, -10099, -10098, -10033, -10047, -10046, -10109, -10044, -10046, -10044, -10101, -10036, -10102, -10098, -10042, -10043, 7,     8,      1,      1,      -10044, -10043, -9914, -9913, -9912, -10039, -10038, -9919,  -10046, -9917,  -9917,  -9919, -10046, -9917, -9917, -10046, -10044, 0,      7,      8,      1,      1,      -9915,  -9914,  -9913,  -9915,  -9914,  -9913,  -9915,  -9919,  -9982,  -10045, -10044, -10044, -9919, -10045, -9982, -10044, -9912,  0,     8,      5,      2,      4,      -9979,  -9978,  -9977,  -9656,  -9783,  -9974,  -9973,  -10035, -9919, -9919, -9982,  -9919,  -9982,  -9917,  -9980,  -9973,  -10100, -9977, -9974, 0,     9,     4,      3,      3,     -9845, -9914, -9849,  -9848, -9847, -9910, -9908,  -9908,
    -9907, -9855, -9854, -9853, -9853,  -9906,  -9916,  -9851,  -9905,  -9648,  -10031, 0,      8,      5,      3,      3,      -9789,  -9852,  -9787,  -9850,  -9849,  -9904,  -9784,  -9847,  -9791,  -9854,  -9791,  -9791,  -9854,  -10038, -10037, -9908,  -9907,  -9906,  -9905, 0,      0,      0,      0,      0,      0,     0,     0,     0,      0,      0,      0,      0,      0,      0,     0,      0,     0,     0,      0,      0,      0,      0,      0,      0,      0,      0,      0,      0,      0,      0,      0,      0,      0,      0,      0,      0,      0,     0,      0,     0,      0,      0,     0,      0,      6,      3,      1,      1,      -9915,  -10044, -10106, -9912,  -10045, -10105, -9911, -9910, -9919,  -10110, -9909,  0,      10,     2,      1,      1,     -9909, -9908, -9907, -10046, -10045, -9916, -9659, -9850, -10041, -9912, -9911, -9846, -10047, -9906,
    6,     4,     1,     3,     -10170, -10105, -10168, -10167, -10166, -10162, -10174, -10173, -10172, -10043, -10175, -10101, -10100, -10035, 7,      4,      1,      4,      -9851,  -9850,  -9849,  -9784,  -9847,  -9846,  -9841,  -9919,  -9917,  -9852,  -9840,  -9854,  -9845, -9908,  -9843,  -9906,  6,      8192,   8194,  8195,  8196,  8198,   8199,   0,      6,      8192,   8193,   8194,  8195,   8196,  8199,  0,      6,      8192,   8193,   8194,   8195,   8196,   8198,   0,      6,      8192,   8193,   8194,   8195,   8196,   8197,   0,      6,      8192,   8193,  8194,   8195,  8197,   8198,   0,     6,      8192,   8193,   8194,   8195,   8196,   8197,   0,      6,      8192,   8193,   8194,   8195,  8196,  8197,   0,      8,      8192,   8193,   8194,   8195,   8196,  8197,  8198,  8199,  0,      8,      8192,  8193,  8194,  8195,   8196,  8197,  8198,  8199,   0,
    8,     8192,  8193,  8194,  8195,   8196,   8197,   8198,   8199,   0,      6,      8193,   8194,   8195,   8196,   8197,   8199,   0,      7,      8192,   8193,   8194,   8195,   8196,   8197,   8198,   3,      8192,   8193,   8194,   7,      8192,   8193,   8194,   8195,  8196,   8197,   8198,   6,      8192,   8193,  8194,  8195,  8196,   8197,   0,      8,      8192,   8193,   8194,  8195,   8196,  8197,  8198,   8199,   0,      0,      0,      4,      8192,   8193,   8195,   8196,   0,      3,      8192,   8193,   8194,   8,      8192,   8193,   8194,   8195,  8196,   8197,  8198,   8199,   0,     6,      8192,   8193,   8194,   8195,   8196,   8197,   0,      2,      2,      12288,  12289,  12289, 12290, 2,      2,      12288,  12289,  12289,  12291,  2,      2,     12288, 12290, 12289, 12290,  3,      2,     12289, 12291, 12292,  12288, 12290, 0,     1,      1,
    12288, 12289, 3,     2,     12288,  12289,  12290,  12290,  12291,  0,      3,      2,      12288,  12289,  12291,  12290,  12291,  0,      2,      2,      12288,  12289,  12289,  12290,  4,      4,      12288,  12289,  12291,  12292,  12288,  12289,  12291,  12292,  2,     2,      12288,  12289,  12289,  12290,  2,     2,     12289, 12290,  12288,  12290,  2,      2,      12288,  12290, 12288,  12289, 2,     2,      12288,  12290,  12289,  12291,  2,      2,      12288,  12290,  12288,  12290,  3,      3,      12288,  12289,  12290,  12288,  12289,  12290,  2,     2,      12288, 12289,  12288,  12289, 0,      0,      2,      2,      12288,  12289,  12289,  12290,  2,      2,      12288,  12289,  12288, 12289, 2,      2,      12288,  12291,  12289,  12290,  2,      2,     12288, 12290, 12289, 12291,  4183,   4184,  4215,  0,
};

static const SOUND_VOICE_PROFILE sound_voice_profiles[23] = {
    {sound_voice_words + 0,   sound_voice_words + 494, sound_voice_words + 656, 10, 8192},
    {sound_voice_words + 26,  sound_voice_words + 502, sound_voice_words + 662, 10, 8192},
    {sound_voice_words + 50,  sound_voice_words + 510, sound_voice_words + 668, 10, 8192},
    {sound_voice_words + 72,  sound_voice_words + 518, sound_voice_words + 674, 10, 8192},
    {sound_voice_words + 94,  sound_voice_words + 526, sound_voice_words + 682, 10, 8192},
    {sound_voice_words + 116, sound_voice_words + 534, sound_voice_words + 686, 10, 8192},
    {sound_voice_words + 140, sound_voice_words + 542, sound_voice_words + 694, 10, 8192},
    {sound_voice_words + 164, sound_voice_words + 550, sound_voice_words + 702, 10, 8192},
    {sound_voice_words + 186, sound_voice_words + 560, sound_voice_words + 708, 10, 8192},
    {sound_voice_words + 214, sound_voice_words + 570, sound_voice_words + 718, 10, 8192},
    {sound_voice_words + 238, sound_voice_words + 580, sound_voice_words + 724, 10, 8192},
    {sound_voice_words + 262, sound_voice_words + 588, sound_voice_words + 730, 10, 8192},
    {sound_voice_words + 284, sound_voice_words + 596, sound_voice_words + 736, 10, 8192},
    {sound_voice_words + 306, sound_voice_words + 600, sound_voice_words + 742, 10, 8192},
    {sound_voice_words + 330, sound_voice_words + 608, sound_voice_words + 748, 10, 8192},
    {sound_voice_words + 354, sound_voice_words + 616, sound_voice_words + 756, 10, 8192},
    {sound_voice_words + 378, sound_voice_words + 626, sound_voice_words + 762, 10, 8192},
    {sound_voice_words + 422, sound_voice_words + 628, sound_voice_words + 764, 10, 8192},
    {sound_voice_words + 438, sound_voice_words + 634, sound_voice_words + 770, 10, 8192},
    {sound_voice_words + 456, sound_voice_words + 638, sound_voice_words + 776, 10, 8192},
    {sound_voice_words + 474, sound_voice_words + 648, sound_voice_words + 782, 10, 8192},
    {sound_voice_words + 262, sound_voice_words + 588, sound_voice_words + 730, 10, 8192},
    {sound_voice_words + 378, sound_voice_words + 626, sound_voice_words + 762, 10, 8192},
};

static const SOUND_VOICE_PROFILE *sound_voice_profile(uint32 character)
{
    return character < 23 ? &sound_voice_profiles[character] : NULL;
}

uint32 actor_update_sound_events(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    const uint8 *script_header;
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 events, metadata, health, identity, other_identity;
    uint32 voice, other_voice, sel, category, lower;
    const SOUND_VOICE_PROFILE *voice_profile;
    ACTOR_ANIMATION_REFERENCE event_src;
    ACTOR_ANIMATION_REFERENCE script_src;
    uint16 *cooldown;
    uint32 random, product, sound, word, owner, owner_voice;
    uint32 frame, val, active, event_idx, idx, base;
    sint32 count, opponent_kind, signed_sound;
    int voiced = 0, knockout = 0;
    FUNCTION_MARKER(0x80040EA0, "SLUS_004.02");
    ACTOR_SOUND_SEQUENCE_STATE *sequence_state = &actor_sound_sequences[(uint32)(actor - actor_identity)];
    const ACTOR_IDENTITY *identity_opponent = opponent;
    const ACTOR_IDENTITY *identity_actor = actor;
    const ACTOR_MOTION_PLAYBACK *motion_playback_opponent = &actor_motion.playback[(uint32)(opponent - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_opponent = &actor_combat[(uint32)(opponent - actor_identity)];
    ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    const ACTOR_HEALTH_STATE *health_state = &actor_health[(uint32)(actor - actor_identity)];
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    event_src = motion_playback_actor->animation;
    identity = identity_actor->side;
    other_identity = identity_opponent->side;
    events = animation_record_field(animation, halfword_events);
    voice = identity_actor->sound_character;
    other_voice = identity_opponent->sound_character;
    voice_profile = &sound_voice_profiles[voice];
    sound_sides[identity].suppress_impact = 0;
    actor_update_voice_zero_key_off(actor);
    if (combat_actor->knocked_out)
    {
        random = randPSX();
        count = voice_profile->grps[2];
        product = (random & 255) * (uint32)count;
        sound = (uint32)((sint32)product >> 8) | 0x4000;
        signed_sound = (sint16)sound;
        if (!sound_voice_kind_blocked(identity, (signed_sound >> 12)))
            replay_rec_event(2, identity, signed_sound);
        sound_play_voice_event(identity, voice, signed_sound);
        voiced = 1;
    }
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    health = actor_health[(uint32)(opponent - actor_identity)].cur;
    script_src = motion_playback_actor->animation;
    metadata = animation_record_field(animation, special_script);
    script_header = actor_motion_script_view(animation_resource_payload_input(&script_src, metadata), 1);
    if (!health && combat_opponent->hit)
    {
        sound = sound_script_kind(script_header) < 11 ? 0x7044 : 0x7048;
        replay_rec_event(3, identity, sound);
        sound_play_effect_event(identity, sound);
        knockout = 1;
    }
    cooldown = &sound_sides[identity].voice_cooldown;
    if (events)
    {
        ACTOR_RESOURCE_INPUT input = animation_resource_payload_input(&event_src, events);
        SOUND_ANIMATION_EVENTS event = sound_animation_events(input);
        for (event_idx = 0; event_idx < 3; ++event_idx)
        {
            sel = sound_animation_event(event, event_idx);
            if (sel == 0xFFFF)
                break;
            category = sel >> 12;
            lower = sel & 0xFFF;
            switch (category)
            {
                case 1:
                case 7:
                    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
                    active = combat_actor->attack_connected;
                    script_src = motion_playback_actor->animation;
                    metadata = animation_record_field(animation, special_script);
                    script_header = actor_motion_script_view(animation_resource_payload_input(&script_src, metadata), 1);
                    if (!active || knockout)
                        break;
                    if (combat_opponent->guarded)
                    {
                        opponent_kind = (sint16)identity_opponent->character;
                        if (opponent_kind == 15 && round_state.character15_button_variant[(uint32)identity_opponent->side])
                            sound = sound_script_kind(script_header) < 12 ? 0x707B : 0x707A;
                        else
                            sound = sound_script_kind(script_header) < 12 ? 0x704D : 0x704E;
                        replay_rec_event(3, other_identity, sound);
                        sound_play_effect_event(other_identity, sound);
                        break;
                    }
                    actor_reset_sound_sequence(opponent);
                    opponent_kind = (sint16)identity_opponent->character;
                    if (opponent_kind == 16)
                    {
                        actor_play_character16_hit_sound(actor, opponent);
                        break;
                    }
                    if (opponent_kind == 15 && round_state.character15_button_variant[(uint32)identity_opponent->side])
                    {
                        actor_play_character15_variant_hit_sound(actor, opponent);
                        break;
                    }
                    if (sel == 0x7000 || sel == 0x7041 || sel == 0x7042 || sel == 0x7045)
                    {
                        actor_play_attack_contact_sound(actor);
                        break;
                    }
                    goto direct_event_sound;
                case 2:
                case 3:
                    if ((sint16)motion_playback_actor->frame == 1 && health_state->cur && !(sint16)*cooldown && !voiced)
                    {
                        signed_sound = (sint16)sel;
                        if (!sound_voice_kind_blocked(identity, (signed_sound >> 12)))
                            replay_rec_event(2, identity, signed_sound);
                        sound_play_voice_event(identity, voice, signed_sound);
                        if (category == 2)
                        {
                            val = voice_profile->cooldown;
                            *cooldown = val;
                        }
                        else
                        {
                            voiced = 1;
                        }
                    }
                    break;
                case 4:
                case 5:
                direct_event_sound:
                    signed_sound = (sint16)sel;
                    replay_rec_event(3, identity, signed_sound);
                    sound_play_effect_event(identity, signed_sound);
                    break;
                case 8:
                    if (lower && sequence_state->prev_sequence != (sint32)lower)
                    {
                        frame = motion_playback_actor->frame;
                        sequence_state->sequence = lower;
                        sequence_state->prev_sequence = lower;
                        sequence_state->event_idx = (uint16)0;
                        sequence_state->event_frame = (uint16)(frame - 1);
                    }
                    break;
                case 9:
                    actor_dispatch_sound_command(actor, opponent, lower);
                    break;
                default:
                    break;
            }
        }
    }
    if (combat_actor->contact_pending)
        actor_reset_sound_sequence(actor);
    if (sequence_state->sequence != -1 && round_allows_sequence_sound())
    {
        uint32 sequence_start;
        const uint32 *native_sequence;
        idx = sequence_state->sequence;
        frame = sequence_state->event_frame;
        XASSERT(idx < SOUND_EVENT_SEQUENCE_COUNT);
        if (idx >= SOUND_EVENT_SEQUENCE_COUNT)
        {
            actor_reset_sound_sequence(actor);
            goto decrement_timers;
        }
        sequence_start = sound_event_sequence_starts[idx];
        native_sequence = sound_event_words + sequence_start;
        sequence_state->event_frame = (uint16)(frame + 1);
        for (;;)
        {
            idx = (sint16)sequence_state->event_idx;
            XASSERT(idx < SOUND_EVENT_WORD_COUNT - sequence_start);
            if (idx >= SOUND_EVENT_WORD_COUNT - sequence_start)
            {
                actor_reset_sound_sequence(actor);
                goto decrement_timers;
            }
            word = native_sequence[idx];
            lower = word & 0xFFF;
            if (!lower)
            {
                actor_reset_sound_sequence(actor);
                goto decrement_timers;
            }
            frame = (sint16)sequence_state->event_frame;
            if ((sint32)frame < (sint32)lower)
                goto decrement_timers;
            if (frame == lower)
            {
                category = (word >> 12) & 15;
                sound = category < 4 ? word >> 16 : 0;
                if (!category)
                {
                    signed_sound = (sint16)sound;
                    replay_rec_event(1, 0, signed_sound);
                    sound_play_common(signed_sound);
                }
                else if (category == 1 || category == 2)
                {
                    owner = category == 1 ? identity : other_identity;
                    owner_voice = category == 1 ? voice : other_voice;
                    signed_sound = (sint16)sound;
                    if ((sound >> 12) - 2u < 4)
                    {
                        if (!sound_voice_kind_blocked(owner, (signed_sound >> 12)))
                            replay_rec_event(2, owner, signed_sound);
                        sound_play_voice_event(owner, owner_voice, signed_sound);
                    }
                    else
                    {
                        replay_rec_event(3, owner, signed_sound);
                        sound_play_effect_event(owner, signed_sound);
                    }
                }
                else if (category == 3)
                {
                    actor_dispatch_sound_command(actor, opponent, sound & 0xFFF);
                }
            }
            idx = sequence_state->event_idx;
            sequence_state->event_idx = (uint16)(idx + 1);
        }
    }
    if (!voiced && health_state->cur && combat_actor->hit)
    {
        val = sound_sides[identity].hit_voice_cooldown;
        active = frame_clock.i;
        if (!val && (active & 1))
        {
            opponent_kind = (sint16)motion_playback_opponent->power;
            base = 2;
            if (opponent_kind < 20)
            {
                count = voice_profile->hit[0];
            }
            else
            {
                base = (voice_profile->hit[0]);
                count = voice_profile->hit[1];
                base += 2;
            }
            voiced = 1;
            if (count)
            {
                random = randPSX();
                product = (random & 255) * (uint32)count;
                idx = base + (uint32)((sint32)product >> 8);
                sound = (uint16)voice_profile->hit[idx];
                signed_sound = (sint16)sound;
                if (!sound_voice_kind_blocked(identity, (signed_sound >> 12)))
                    replay_rec_event(2, identity, signed_sound);
                sound_play_voice_event(identity, voice, signed_sound);
                sound_sides[identity].hit_voice_cooldown = 40;
                voiced = 1;
            }
        }
    }
    if (!(sint16)*cooldown && !voiced && (sint16)motion_playback_actor->power && !(sint16)motion_playback_actor->mode && combat_actor->animation_committed && !(randPSX() & 3))
    {
        random = randPSX();
        count = voice_profile->idle[0];
        product = (uint32)count * (random & 255);
        idx = ((sint32)product >> 8);
        sound = (uint16)voice_profile->idle[idx + 1];
        signed_sound = (sint16)sound;
        if (!sound_voice_kind_blocked(identity, (signed_sound >> 12)))
            replay_rec_event(2, identity, signed_sound);
        sound_play_voice_event(identity, voice, signed_sound);
        val = voice_profile->cooldown;
        *cooldown = val;
    }
    if (!(sint16)sound_sides[identity].suppress_impact)
    {
        animation = actor_motion_animation_rec(&motion_playback_actor->animation);
        frame = (sint16)motion_playback_actor->frame;
        val = animation_record_field(animation, secondary_kind);
        if (frame == val && frame != 1)
        {
            replay_rec_event(3, identity, 0x1053);
            sound_play_effect_event(identity, 0x1053);
        }
        if (combat_actor->soft_landing && !(sint16)sound_sides[identity].suppress_impact)
        {
            replay_rec_event(3, identity, 0x1054);
            sound_play_effect_event(identity, 0x1054);
        }
        if (combat_actor->hard_landing && !(sint16)sound_sides[identity].suppress_impact)
        {
            replay_rec_event(3, identity, 0x104F);
            sound_play_effect_event(identity, 0x104F);
        }
    }
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    val = animation_record_field(animation, attack_first_frame);
    frame = (sint16)motion_playback_actor->frame;
    if (frame == val - 1)
        actor_play_frame_end_sound(actor);
decrement_timers:
    count = (sint16)*cooldown;
    val = *cooldown;
    if (count > 0)
        *cooldown = (val - 1);
    val = sound_sides[identity].hit_voice_cooldown;
    if ((sint32)val > 0)
        sound_sides[identity].hit_voice_cooldown = val - 1;
    return val - 1;
}

static uint32 actor_play_character16_hit_sound(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    uint32 identity, sound;
    FUNCTION_MARKER(0x80041B70, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_opponent = opponent;
    const ACTOR_MOTION_PLAYBACK *motion_playback_opponent = &actor_motion.playback[(uint32)(opponent - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    if ((sint16)motion_playback_actor->power < 7 || (sint16)motion_playback_opponent->power < 16)
        sound = 0x705D;
    else
        sound = (frame_clock.sampled_tick & 3) ? 0x7098 : 0x7099;
    identity = identity_opponent->side;
    replay_rec_event(3, identity, sound);
    return sound_play_effect_event(identity, sound);
}

static uint32 actor_play_character15_variant_hit_sound(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    uint32 random, idx, identity, sound;
    FUNCTION_MARKER(0x80041C40, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_opponent = opponent;
    random = (uint32)randPSX() & 255;
    idx = (random * 5) >> 8;
    identity = identity_opponent->side;
    sound = actor_character15_hit_sounds[idx];
    replay_rec_event(3, identity, sound);
    return sound_play_effect_event(identity, sound);
}

static uint32 actor_update_voice_zero_key_off(const ACTOR_IDENTITY *object)
{
    FUNCTION_MARKER(0x8004B720, "SLUS_004.02");
    const ACTOR_MOTION_PLAYBACK *motion_playback_object = &actor_motion.playback[(uint32)(object - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_object = &actor_combat[(uint32)(object - actor_identity)];
    if (combat_object->hit)
        return sound_key_off_voice_zero();
    if ((sint16)motion_playback_object->mode < 0 && (sint16)motion_playback_object->animation_age == 1)
        return sound_key_off_voice_zero();
    return 1;
}

static uint32 actor_play_frame_end_sound(const ACTOR_IDENTITY *object)
{
    sint32 idx;
    FUNCTION_MARKER(0x80041B30, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_object = object;
    idx = identity_object->side;
    replay_rec_event(3, idx, 24650);
    return sound_play_effect_event(idx, 24650);
}

uint32 sound_key_off_voice_zero(void)
{
    FUNCTION_MARKER(0x8004B770, "SLUS_004.02");
    return sound_key_off_voice(0);
}

static void actor_dispatch_sound_command(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *recipient, uint32 mode)
{
    uint32 character, action, packed, result, random_val;
    FUNCTION_MARKER(0x800419B0, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_recipient = recipient;
    const ACTOR_IDENTITY *identity_actor = actor;
    ACTOR_SOUND_SEQUENCE_STATE *sequence_state = &actor_sound_sequences[(uint32)(recipient - actor_identity)];
    mode = (sint32)(sint16)mode;
    if (mode == 1)
    {
        const SOUND_VOICE_PROFILE *profile;
        if (sequence_state->sequence == -1)
            return;
        action = identity_actor->sound_character;
        character = (sint32)identity_actor->side;
        profile = &sound_voice_profiles[action];
        packed = profile->interrupt;
        packed = (sint32)(sint16)packed;
        result = sound_voice_kind_blocked(character, ((sint32)packed >> 12));
        if (!result)
            replay_rec_event(2, character, packed);
        result = sound_play_voice_event(character, action, packed);
        sequence_state->sequence = -1;
        sequence_state->prev_sequence = 0;
        sequence_state->event_idx = (uint16)0;
        sequence_state->event_frame = (uint16)0;
        return;
    }
    if (!mode || mode == 2)
    {
        character = (sint32)identity_actor->side;
        if (mode)
            sound_sides[character].voice_cooldown = 1;
        else
            sound_sides[character].suppress_impact = 1;
        return;
    }
    if ((sint32)mode < 2)
        return;
    if (mode != 3)
        return;
    random_val = (uint32)randPSX() & 0xFF;
    character = (sint32)identity_recipient->side;
    action = (sint32)actor_random_command_sounds[(random_val * 3) >> 8];
    replay_rec_event(3, character, action);
    sound_play_effect_event(character, action);
    return;
}

static uint32 actor_play_attack_contact_sound(const ACTOR_IDENTITY *actor)
{
    const uint8 *script_header;
    const ACTOR_ANIMATION_RECORD *animation;
    ACTOR_ANIMATION_REFERENCE script_src;
    uint32 sequence, random_val, sound, character;
    sint32 type, amount;
    FUNCTION_MARKER(0x80041CB4, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    script_src = motion_playback_actor->animation;
    sequence = animation_record_field(animation, special_script);
    script_header = actor_motion_script_view(animation_resource_payload_input(&script_src, sequence), 1);
    if (sound_script_kind(script_header) >= 12)
    {
        amount = (sint16)motion_playback_actor->power;
        sound = amount < 13 ? 0x7045 : (amount < 23 ? 0x7046 : (amount < 33 ? 0x7047 : 0x7048));
        character = identity_actor->side;
    }
    else
    {
        type = (sint16)identity_actor->character;
        const sint16 *profile = actor_power_hit_sounds[type == 5 || type == 7 || type == 10 || type == 18 ? 0 : 1];
        amount = (sint16)motion_playback_actor->power;
        random_val = randPSX();
        character = identity_actor->side;
        if (amount < 13)
            sound = profile[((random_val >> 6) & 2) / 2];
        else
            sound = profile[(amount < 23 ? 8 : (amount < 33 ? 12 : 16)) / 2];
    }
    replay_rec_event(3, character, sound);
    return sound_play_effect_event(character, sound);
}

static uint32 sound_voice_kind_blocked(uint32 actor_idx, uint32 kind)
{
    FUNCTION_MARKER(0x80075914, "SLUS_004.02");
    if (!actor_combat[actor_idx].flagged)
        return 0;
    return (sint16)kind == 4;
}

uint32 sound_rec_common_event(uint32 val)
{
    uint32 sound = (sint32)(sint16)val;
    FUNCTION_MARKER(0x80040BC0, "SLUS_004.02");
    replay_rec_event(1, 0, sound);
    return sound_play_common(sound);
}

uint32 sound_rec_voice_event(uint32 actor, uint32 character, uint32 val)
{
    sint32 sound = (sint16)val;
    FUNCTION_MARKER(0x80040C20, "SLUS_004.02");
    if (!sound_voice_kind_blocked(actor, (sound >> 12)))
        replay_rec_event(2, actor, sound);
    return sound_play_voice_event(actor, character, sound);
}

uint32 sound_rec_effect_event(uint32 actor, uint32 val)
{
    uint32 signed_actor = (sint32)(sint16)actor;
    uint32 signed_val = (sint32)(sint16)val;
    FUNCTION_MARKER(0x80040DA0, "SLUS_004.02");
    replay_rec_event(3, signed_actor, signed_val);
    return sound_play_effect_event(signed_actor, signed_val);
}

static uint32 sound_play_voice_event(uint32 actor, uint32 character, uint32 val)
{
    const SOUND_VOICE_PROFILE *profile;
    uint32 kind;
    uint32 grp;
    uint32 sound;
    uint32 offset = 0;
    uint32 idx;
    uint32 flag;
    FUNCTION_MARKER(0x80040C90, "SLUS_004.02");
    profile = sound_voice_profile(character);
    kind = (val & 0xFFFF) >> 12;
    grp = kind - 2;
    if (grp >= 4)
        return 0;
    sound = val & 0xFFF;
    if (profile->grps[grp] - 1 < (sint32)sound)
        return 1;
    for (idx = 0; idx < grp; ++idx)
        offset += (uint32)profile->grps[idx];
    sound_play_effect(actor, (profile->grps[sound + offset + 4]), 0);
    if (kind == 4)
    {
        effects_spawn_type17(actor, (profile->grps[sound + offset + 4]));
        return sound_key_off_voice_zero();
    }
    flag = round_state.replay_state;
    if (flag)
        return effects_spawn_type18(actor, (profile->grps[sound + offset + 4]));
    return flag;
}

static uint32 sound_play_effect_event(uint32 actor, uint32 val)
{
    uint32 kind = ((sint32)(val << 16) >> 28);
    uint32 sound = val & 0xFFF;
    uint32 flag;
    FUNCTION_MARKER(0x80040DF4, "SLUS_004.02");
    if (!sound)
        return kind;
    XASSERT(sound < sizeof(sound_effect_codes) / sizeof(sound_effect_codes[0]));
    if (sound >= sizeof(sound_effect_codes) / sizeof(sound_effect_codes[0]))
        return kind;
    actor = (sint32)(sint16)actor;
    if (!kind)
        return sound_stop_effect(actor, sound_event_code(sound));
    sound_play_effect(actor, sound_event_code(sound), 0);
    flag = round_state.replay_state;
    if (flag)
        return effects_spawn_type18(actor, sound_event_code(sound));
    return flag;
}

uint32 sound_result_cue_update(void)
{
    sint32 state;
    uint32 result;
    FUNCTION_MARKER(0x80075864, "SLUS_004.02");
    state = (sint8)result_sound_cue.phase;
    result = result_sound_cue.phase;
    if (state == 1)
        goto increment_state;
    if (state < 2)
        return 2;
    if (state == 2)
    {
        result = SpuGetKeyStatus(2);
        if (result == 1)
            return result;
        result = result_sound_cue.phase;
    increment_state:
        result += 1;
        result_sound_cue.phase = (uint8)result;
        return result;
    }
    if (state != 3)
        return 3;
    result = result_sound_cue.delay - 1;
    result_sound_cue.delay = (uint8)result;
    result <<= 24;
    if ((sint32)result <= 0)
    {
        result = sound_play_effect(0, 0x86DA, 0);
        result_sound_cue.phase = (uint8)0;
    }
    return result;
}

uint32 sound_result_cue_reset(void)
{
    FUNCTION_MARKER(0x80075834, "SLUS_004.02");
    result_sound_cue.phase = (uint8)(0);
    result_sound_cue.delay = (uint8)(15);
    return 15;
}

uint32 sound_result_cue_request(void)
{
    uint32 val;
    FUNCTION_MARKER(0x8007584C, "SLUS_004.02");
    val = result_sound_cue.phase + 1;
    result_sound_cue.phase = (uint8)(val);
    return val;
}

uint32 sound_play_transition_effect(void)
{
    FUNCTION_MARKER(0x8004B5F4, "SLUS_004.02");
    return sound_play_effect(0, 19648, 0);
}

void sound_initialize(void)
{
    FUNCTION_MARKER(0x80074DA4, "SLUS_004.02");
    sequence_bind_callbacks();
    SsInitHot();
    SsSetTickMode(4096);
    sound_set_mono();
    sound_start_sequence_timer();
    SsSetMVol(127, 127);
    sound_init_banks();
    SsSetSerialAttr(0, 0, 1);
    SsSetSerialVol(0, 128, 128);
}

uint32 sound_stop_music_and_voices(uint32 preserve_voice_three)
{
    sint32 voice;

    FUNCTION_MARKER(0x8004B61C, "SLUS_004.02");
    music_stop(0);
    for (voice = 0; voice < 24; ++voice)
    {
        if (preserve_voice_three == 0 || voice != 3)
            sound_key_off_voice(voice);
    }
    return 0;
}

uint32 sound_stop_unreserved_voices(uint32 preserve_reserved)
{
    uint32 voice;

    FUNCTION_MARKER(0x8004B688, "SLUS_004.02");
    for (voice = 0; voice < 24; ++voice)
    {
        if (voice != 3 && voice != 2 && (preserve_reserved == 0 || (voice - 6 >= 2 && voice != 1)))
            sound_key_off_voice(voice);
    }
    return 0;
}

uint32 sound_header_legacy_address(SOUND_HEADER_SLOT slot)
{
    if (slot < SOUND_HEADER_BANK_2 || slot > SOUND_HEADER_DISCARD)
        return 0;
    return 0x800A09A0 + (uint32)(slot - SOUND_HEADER_BANK_2) * ACTOR_VAB_HEADER_BYTES;
}

static uint32 sound_set_mono(void)
{
    FUNCTION_MARKER(0x8008A958, "SLUS_004.02");
    xport_audio_lock();
    spu_vm_state()->mono_mode = 1;
    xport_audio_unlock();
    return 1;
}

static void sound_start_sequence_timer(void)
{
    FUNCTION_MARKER(0x80087E98, "SLUS_004.02");
    spu_sequence_start_timer(1);
}

static uint32 sound_reverb_writes_enabled(void)
{
    SpuReverbControl state;
    FUNCTION_MARKER(0x8008C818, "SLUS_004.02");
    spu_reverb_export(&state);
    return (state.control & 0x80) != 0;
}

uint32 sound_play_special_contact(void)
{
    FUNCTION_MARKER(0x80041F24, "SLUS_004.02");
    return sound_play_effect(0, 0x4951, 0);
}

uint32 actor_reset_sound_sequence(const ACTOR_IDENTITY *object)
{
    FUNCTION_MARKER(0x80041998, "SLUS_004.02");
    ACTOR_SOUND_SEQUENCE_STATE *sequence_state = &actor_sound_sequences[(uint32)(object - actor_identity)];
    sequence_state->sequence = -1;
    sequence_state->prev_sequence = 0;
    sequence_state->event_idx = (uint16)0;
    sequence_state->event_frame = (uint16)0;
    return 0xFFFFFFFF;
}

void actor_sound_initialize_sequences(void)
{
    uint32 idx;
    for (idx = 0; idx < 3; ++idx)
        actor_sound_sequences[idx] = (ACTOR_SOUND_SEQUENCE_STATE){0};
}

void actor_sound_clone_sequence(uint32 src_slot)
{
    actor_sound_sequences[2] = actor_sound_sequences[src_slot];
}

static SOUND_ANIMATION_EVENTS sound_animation_events(ACTOR_RESOURCE_INPUT input)
{
    XASSERT(input.data != NULL && input.size >= 3 * sizeof(uint16));
    return (SOUND_ANIMATION_EVENTS){input.data, input.size};
}

static uint16 sound_animation_event(SOUND_ANIMATION_EVENTS input, uint32 event)
{
    size_t byte;

    XASSERT(input.data != NULL && event <= input.size / sizeof(uint16));
    byte = (size_t)event * sizeof(uint16);
    XASSERT(byte <= input.size && sizeof(uint16) <= input.size - byte);
    return (uint16)((uint16)input.data[byte] | ((uint16)input.data[byte + 1] << 8));
}

static uint8 sound_script_kind(const uint8 *native_header)
{
    XASSERT(native_header != NULL);
    return native_header[0];
}

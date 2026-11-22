#include "music_volume.h"
#include "media.h"
#include "game_functions.h"

static uint32 music_volume_apply_mix(CdlATV *volume);

typedef struct MUSIC_VOLUME_STATE
{
    uint16 master;
    uint16 scale;
    uint16 cur;
    uint16 fade_start;
    uint16 fade_target;
    uint16 fade_duration;
    uint16 fade_remaining;
} MUSIC_VOLUME_STATE;

static MUSIC_VOLUME_STATE music_volume;

uint32 music_volume_set_scale(uint32 volume)
{
    FUNCTION_MARKER(0x8006B540, "SLUS_004.02");
    music_volume.scale = volume;
    return 0x800A0000;
}

uint32 music_volume_set_master(sint32 volume)
{
    sint32 prev;
    uint32 scaled;
    uint32 val;
    sint64 product;
    uint32 high;

    FUNCTION_MARKER(0x8006B978, "SLUS_004.02");
    prev = (sint16)music_volume.master;
    if (volume >= 0)
    {
        scaled = (uint32)(sint32)(sint16)volume * 127;
        val = (uint32)(sint16)music_volume.scale * scaled;
        product = (sint64)(sint32)val * (sint32)0x82061029;
        music_volume.master = volume;
        music_volume.fade_remaining = 1;
        high = (uint32)(sint32)(product >> 32) + val;
        val = (uint32)((sint32)high >> 13) - (uint32)((sint32)val >> 31);
        music_volume.fade_target = val;
    }
    return prev;
}

uint32 music_volume_update(void)
{
    sint32 state;
    sint32 remaining;
    uint32 val;
    uint32 result;
    uint32 scaled;
    sint64 product;
    sint32 high;
    CdlATV mix;
    FUNCTION_MARKER(0x8006BA44, "SLUS_004.02");
    state = (sint16)media_state.play_state;
    if (!state)
    {
        if (music_playback_status(NULL) == 1 || xport_fmv_ready())
        {
            media_state.play_state = 1;
            val = (sint16)music_volume.fade_target;
            (void)game_settings.bgm_selection;
            music_volume.cur = (uint16)val;
            if (game_settings.speaker_output)
            {
                mix.val0 = (uint8)val;
                mix.val1 = 0;
                mix.val2 = (uint8)val;
                mix.val3 = 0;
            }
            else
            {
                scaled = val * 80;
                product = (sint64)(sint32)scaled * 0x51EB851F;
                high = (product >> 32);
                val = (uint32)(high >> 5) - (uint32)((sint32)scaled >> 31);
                mix.val3 = (uint8)val;
                mix.val2 = (uint8)val;
                mix.val1 = (uint8)val;
                mix.val0 = (uint8)val;
            }
            music_volume_apply_mix(&mix);
        }
    }
    else if (state == 2)
    {
        media_state.play_state = 3;
        val = (sint16)music_volume.fade_target;
        music_volume.cur = (uint16)val;
        if (game_settings.speaker_output)
        {
            mix.val0 = (uint8)val;
            mix.val1 = 0;
            mix.val2 = (uint8)val;
            mix.val3 = 0;
        }
        else
        {
            scaled = val * 80;
            product = (sint64)(sint32)scaled * 0x51EB851F;
            high = (product >> 32);
            val = (uint32)(high >> 5) - (uint32)((sint32)scaled >> 31);
            mix.val3 = (uint8)val;
            mix.val2 = (uint8)val;
            mix.val1 = (uint8)val;
            mix.val0 = (uint8)val;
        }
        music_volume_apply_mix(&mix);
    }
    remaining = (sint16)music_volume.fade_remaining;
    result = music_volume.fade_remaining - 1;
    if (remaining <= 0)
        return result;
    music_volume.fade_remaining = (uint16)result;
    if ((sint16)result < 0)
        music_volume.fade_remaining = 0;
    {
        uint32 target = (sint16)music_volume.fade_start;
        uint32 start = (sint16)music_volume.fade_target;
        uint32 count = (sint16)music_volume.fade_remaining;
        uint32 numerator = (target - start) * count;
        sint32 denominator = (sint16)music_volume.fade_duration;
        uint32 quotient;
        if (!denominator)
            quotient = (sint32)numerator < 0 ? 1 : 0xFFFFFFFF;
        else if (numerator == 0x80000000 && denominator == -1)
            quotient = 0x80000000;
        else
            quotient = ((sint32)numerator / denominator);
        val = quotient + start;
    }
    state = (sint16)media_state.play_state;
    music_volume.cur = (uint16)val;
    if (state == 0 || state == 2)
    {
        mix.val0 = 0;
        mix.val1 = 0;
        mix.val2 = 0;
        mix.val3 = 0;
    }
    else if (game_settings.speaker_output)
    {
        mix.val0 = (uint8)val;
        mix.val1 = 0;
        mix.val2 = (uint8)val;
        mix.val3 = 0;
    }
    else
    {
        scaled = val * 80;
        product = (sint64)(sint32)scaled * 0x51EB851F;
        high = (product >> 32);
        val = (uint32)(high >> 5) - (uint32)((sint32)scaled >> 31);
        mix.val3 = (uint8)val;
        mix.val2 = (uint8)val;
        mix.val1 = (uint8)val;
        mix.val0 = (uint8)val;
    }
    return music_volume_apply_mix(&mix);
}

uint32 music_volume_fade(sint32 level, sint32 duration)
{
    sint32 scale;
    sint32 prev;
    sint32 master;
    sint32 cur_volume;
    sint32 prev_volume;
    sint32 mode;
    sint32 narrowed;
    uint32 cur_product;
    uint32 prev_product;
    CdlATV mix;

    FUNCTION_MARKER(0x8006BC98, "SLUS_004.02");
    scale = (sint16)music_volume.scale;
    cur_product = (uint32)level * (uint32)scale;
    prev = (sint16)music_volume.cur;
    prev_product = (uint32)prev * (uint32)scale;
    master = (sint16)music_volume.master;
    cur_product *= (uint32)master;
    prev_product *= (uint32)master;
    cur_volume = (sint32)cur_product / 16129;
    prev_volume = (sint32)prev_product / 16129;
    music_volume.fade_remaining = (uint16)duration;
    music_volume.fade_duration = (uint16)duration;
    music_volume.fade_target = (uint16)cur_volume;
    music_volume.fade_start = (uint16)prev_volume;
    if (duration > 0)
        return prev_volume;
    music_volume.fade_start = (uint16)cur_volume;
    mode = (sint16)media_state.play_state;
    narrowed = (sint16)cur_volume;
    music_volume.cur = (uint16)narrowed;
    if (mode == 0 || mode == 2)
    {
        mix.val0 = 0;
        mix.val1 = 0;
        mix.val2 = 0;
        mix.val3 = 0;
    }
    else if (game_settings.speaker_output != 0)
    {
        mix.val0 = (uint8)narrowed;
        mix.val1 = 0;
        mix.val2 = (uint8)narrowed;
        mix.val3 = 0;
    }
    else
    {
        uint8 volume = (narrowed * 80 / 100);
        mix.val3 = volume;
        mix.val2 = volume;
        mix.val1 = volume;
        mix.val0 = volume;
    }
    return music_volume_apply_mix(&mix);
}

static uint32 music_volume_apply_mix(CdlATV *volume)
{
    FUNCTION_MARKER(0x80090A88, "SLUS_004.02");
    CD_vol(volume);
    return 1;
}

void music_volume_initialize_state(void)
{
    music_volume = (MUSIC_VOLUME_STATE){0};
}

void music_volume_initialize_levels(void)
{
    music_volume.master = 127;
    music_volume.scale = 127;
}

uint32 music_volume_is_silent(void)
{
    return (sint16)music_volume.cur == 0;
}

#include "game_settings.h"
#include "game_functions.h"

GAME_SETTINGS game_settings;
const GAME_SETTINGS game_settings_defaults = {
    1023, 2, 0, 0, 0, 1, 0, 1, 1, 2, 0, 0, 0, {0, 0},
                 {88, 88},
                 0, 0, 22, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0, 0, 0},
                 254, 0, 0, 0, {{12, 12, 12, 12, 1, 3, 2, 0}, {12, 12, 12, 12, 1, 3, 2, 0}},
};

static const struct
{
    uint8 kind;
    uint8 bit_idx;
} unlock_steps[14] = {
    {1, 11},
    {1, 10},
    {1, 16},
    {1, 15},
    {1, 18},
    {1, 12},
    {1, 13},
    {1, 14},
    {1, 20},
    {4, 0 },
    {2, 8 },
    {1, 17},
    {1, 19},
    {5, 0 },
};

static uint32 game_settings_apply_unlock_level(uint32 level)
{
    uint32 idx, kind, bit_idx, mask, flags, j;
    FUNCTION_MARKER(0x800561E0, "SLUS_004.02");
    if (level >= 15)
        level = 14;
    for (idx = 0; idx < level; ++idx)
    {
        kind = unlock_steps[idx].kind;
        bit_idx = unlock_steps[idx].bit_idx;
        switch (kind)
        {
            case 0:
                game_settings.unlock_counter = (uint16)0;
                break;
            case 1:
                flags = game_settings.character_unlocks;
                mask = 1u << (bit_idx & 31);
                if (!(flags & mask))
                {
                    game_settings.last_score_character = (uint8)bit_idx;
                    game_settings.unlock_counter = (uint16)0;
                }
                game_settings.character_unlocks = (flags | mask);
                break;
            case 2:
                flags = game_settings.costume_unlocks;
                mask = 1u << (bit_idx & 31);
                if (!(flags & mask))
                    game_settings.unlock_counter = (uint16)0;
                game_settings.costume_unlocks = ((flags | mask) & 0x50382);
                break;
            case 3:
                if ((game_settings.ending_unlocks & 0x3FF) == 0x3FF && !game_settings.ending_gallery_unlocked)
                {
                    game_settings.ending_gallery_unlocked = (uint8)1;
                    game_settings.unlock_counter = (uint16)0;
                }
                break;
            case 4:
                if (!game_settings.ball_unlocked)
                {
                    game_settings.ball_unlocked = (uint8)1;
                    game_settings.unlock_counter = (uint16)0;
                }
                break;
            case 5:
                for (j = 0; j < 22; ++j)
                {
                    mask = 1u << j;
                    if ((0x1FFFFF >> j) & 1)
                    {
                        flags = game_settings.character_unlocks;
                        if (!(flags & mask))
                        {
                            game_settings.last_score_character = (uint8)j;
                            game_settings.unlock_counter = (uint16)0;
                        }
                        game_settings.character_unlocks = (flags | mask);
                    }
                    if ((0x50382 >> j) & 1)
                    {
                        flags = game_settings.costume_unlocks;
                        if (!(flags & mask))
                            game_settings.unlock_counter = (uint16)0;
                        game_settings.costume_unlocks = ((flags | mask) & 0x50382);
                    }
                }
                if (!game_settings.ball_unlocked)
                {
                    game_settings.ball_unlocked = (uint8)1;
                    game_settings.unlock_counter = (uint16)0;
                }
                if (!game_settings.ending_gallery_unlocked)
                {
                    game_settings.ending_gallery_unlocked = (uint8)1;
                    game_settings.unlock_counter = (uint16)0;
                }
                flags = game_settings.character_unlocks;
                if (flags & 0x80000)
                    game_settings.intro_limit = (uint8)2;
                else
                    game_settings.intro_limit = (uint8)(game_count_set_bits(flags) >= 15);
                break;
            default:
                break;
        }
    }
    if ((game_settings.ending_unlocks & 0x3FF) == 0x3FF && !game_settings.ending_gallery_unlocked)
    {
        game_settings.ending_gallery_unlocked = (uint8)1;
        game_settings.unlock_counter = (uint16)0;
    }
    flags = game_settings.character_unlocks;
    if (flags & 0x80000)
    {
        game_settings.intro_limit = (uint8)2;
        return 2;
    }
    game_settings.intro_limit = (uint8)(game_count_set_bits(flags) >= 15);
    return 1;
}

uint32 game_settings_rec_character17_unlock(uint32 character)
{
    uint32 flags;
    uint32 val;
    uint32 mode;
    FUNCTION_MARKER(0x80056684, "SLUS_004.02");
    if (character != 17)
        return 17;
    flags = game_settings.character_unlocks;
    val = flags & 0x20000;
    if (val)
        return val;
    mode = match_control.session.mode;
    if (mode != 0 && mode != 7)
        return 7;
    val = flags | 0x20000;
    game_settings.last_score_character = (uint8)(character);
    game_settings.unlock_counter = (uint16)(0);
    game_settings.character_unlocks = (uint32)(val);
    return val;
}

void game_settings_rec_arcade_ending(uint32 character, uint32 costume)
{
    uint32 first;
    uint32 second;
    uint32 count;
    const uint32 unlock_level_mask = 0x83FF;
    uint32 idx;
    uint32 level = 0;
    FUNCTION_MARKER(0x800B1E88, "SLUS_004.02-BNS-logical-00");
    if (match_control.session.mode != 0)
        return;
    first = game_settings.ending_unlocks;
    second = game_settings.feature_flags;
    game_settings.last_score_character = (uint8)22;
    if (character == 8)
    {
        if ((sint32)costume < 2)
            first |= 0x100;
        else
            second |= 0x100;
    }
    else if (character == 11)
    {
        if (costume == 1)
            second |= 0x800;
        else
            first |= 0x800;
    }
    else if (character == 16)
    {
        if (first & 0x10000)
            second |= 0x10000;
        else
            first |= 0x10000;
    }
    else
    {
        first |= 1u << (character & 31);
    }
    first &= 0x1FFFFF;
    second &= 0x1FFFFF;
    game_settings.ending_unlocks = (first);
    game_settings.feature_flags = (second);
    count = game_count_set_bits(first | second);
    if (count)
    {
        idx = 0;
        do
        {
            if (unlock_level_mask & (1u << (idx & 31)))
                ++level;
            ++idx;
        } while (idx < count);
    }
    game_settings_apply_unlock_level(level);
}

uint32 game_settings_unlock_character(uint32 kind)
{
    uint32 flags;
    uint32 mask;
    uint32 present;

    FUNCTION_MARKER(0x800561B0, "SLUS_004.02");
    flags = game_settings.character_unlocks;
    mask = (uint32)1 << (kind & 31);
    present = flags & mask;
    if (!present)
    {
        game_settings.last_score_character = (uint8)(kind);
        game_settings.unlock_counter = (uint16)(0);
    }
    game_settings.character_unlocks = (uint32)(flags | mask);
    return present;
}

uint32 game_settings_refresh_unlocks(void)
{
    uint32 flags, val, threshold;
    FUNCTION_MARKER(0x800564B8, "SLUS_004.02");
    if ((sint32)score_usage_total(9) >= 50)
    {
        flags = game_settings.costume_unlocks;
        if (!(flags & 0x200))
            game_settings.unlock_counter = (uint16)0;
        game_settings.costume_unlocks = ((flags | 0x200) & 0x50382);
    }
    if ((sint32)score_usage_total(7) >= 50)
    {
        flags = game_settings.costume_unlocks;
        if (!(flags & 0x80))
            game_settings.unlock_counter = (uint16)0;
        game_settings.costume_unlocks = ((flags | 0x80) & 0x50382);
    }
    if ((sint32)score_usage_total(18) >= 25)
    {
        flags = game_settings.costume_unlocks;
        if (!(flags & 0x40000))
            game_settings.unlock_counter = (uint16)0;
        game_settings.costume_unlocks = ((flags | 0x40000) & 0x50382);
    }
    if ((sint32)score_usage_total(16) >= 10)
    {
        flags = game_settings.costume_unlocks;
        if (!(flags & 0x10000))
            game_settings.unlock_counter = (uint16)0;
        game_settings.costume_unlocks = ((flags | 0x10000) & 0x50382);
    }
    flags = game_settings.character_unlocks;
    if (flags & 0x80000)
        game_settings.intro_limit = (uint8)2;
    else
        game_settings.intro_limit = (uint8)(game_count_set_bits(flags) >= 15);
    threshold = game_settings.unlock_accelerated ? 50 : 100;
    if (game_settings.unlock_counter >= threshold)
    {
        val = game_settings.unlock_rotation;
        game_settings.unlock_accelerated = (uint8)1;
        val += 1;
        game_settings.unlock_counter = (uint16)0;
        if (val >= 15)
            val = 14;
        game_settings.unlock_rotation = (uint8)val;
        return game_settings_apply_unlock_level(val);
    }
    return 1;
}

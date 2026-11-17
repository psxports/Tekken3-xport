#include "game_functions.h"

typedef struct SELECTION_NAV_CHAIN
{
    SELECTION_NAV_ROW *first;
    SELECTION_NAV_ROW *cur;
    SELECTION_NAV_ROW *last;
    uint16 x;
    uint16 y;
    uint8 side;
    uint8 phase;
    uint8 alternate;
    uint8 pause_at;
    uint8 leading;
    uint8 remaining;
    uint8 trailing;
    uint8 total;
} SELECTION_NAV_CHAIN;

SELECTION_NAV_ROW selection_navigation[23] = {
    {0},
    {0},
    {0},
    {0},
    {0},
    {0},
    {0},
    {0},
    {0},
    {0},
    {0},
    {0},
    {0},
    {0},
    {0},
    {0},
    {0},
    {0},
    {0},
    {0},
    {0},
    {0},
    {22, {22, 22, 22, 22}, 0, 22, 0, 0}
};

static const uint8 selection_navigation_characters[22] = {
    7, 4, 5, 1, 6, 8, 0, 3, 2, 9, 17, 19, 12, 11, 13, 14, 20, 10, 16, 15, 18, 17
};

static uint32 selection_navigation_layout(SELECTION_NAV_CHAIN *first, SELECTION_NAV_CHAIN *second);
static SELECTION_NAV_ROW *selection_navigation_advance(SELECTION_NAV_CHAIN *control, SELECTION_NAV_ROW *entry);

uint32 selection_navigation_build(void)
{
    SELECTION_NAV_CHAIN chains[2];
    uint32 row;
    uint32 side;
    SELECTION_NAV_ROW *entry;
    uint32 mask;
    uint32 enabled = 0;
    uint32 character;
    uint32 count;
    uint32 found;
    uint32 regular;
    SELECTION_NAV_ROW *prev;
    uint32 next_id;
    uint32 prev_id;
    FUNCTION_MARKER(0x8010D5E4, "SLUS_004.02-BNS-logical-04");
    selection_overlay_control.extra_fighter_prompt_ticks = (0);
    mask = game_settings.character_unlocks & 0x1FFFFF;
    for (row = 0; row < 22; ++row)
    {
        entry = &selection_navigation[row];
        entry->idx = (uint8)row;
        character = selection_navigation_characters[row];
        if (((mask >> (character & 31)) & 1) != 0)
        {
            entry->character = ((uint16)character);
            if (row % 11 < 10)
                entry->visible = 1;
            else
            {
                entry->visible = 0;
                selection_overlay_control.extra_fighter_prompt_ticks = (180);
            }
            enabled |= (uint32)1 << (character & 31);
        }
        else
        {
            entry->character = 22;
            entry->visible = 0;
        }
        entry->neighbor[0] = 22;
        entry->neighbor[1] = 22;
        entry->neighbor[2] = 22;
        entry->neighbor[3] = 22;
    }
    count = game_count_set_bits(enabled);
    selection_overlay_control.available_character_count = (count);
    selection_overlay_control.available_character_mask = (enabled);
    for (side = 0; side < 2; ++side)
    {
        chains[side].side = (uint8)side;
        chains[side].phase = 0;
        chains[side].alternate = 0;
        chains[side].pause_at = 22;
        chains[side].leading = 0;
        chains[side].remaining = 0;
        chains[side].trailing = 0;
        chains[side].first = &selection_navigation[side * 11];
        chains[side].cur = chains[side].first;
        chains[side].last = chains[side].first;
        chains[side].x = 11;
        chains[side].y = (uint16)(side * 62);
    }
    for (side = 0; side < 2; ++side)
    {
        prev = chains[side].first;
        found = 0;
        count = 0;
        regular = 0;
        for (row = 0; row < 11; ++row)
        {
            entry = chains[side].first + row;
            if (entry->character != 22)
            {
                if (found != 0)
                {
                    next_id = entry->idx;
                    prev_id = prev->idx;
                    prev->neighbor[3] = (uint8)next_id;
                    entry->neighbor[2] = (uint8)prev_id;
                }
                else
                {
                    chains[side].cur = entry;
                    found = 1;
                }
                ++count;
                prev = entry;
                if (row < 10)
                    ++regular;
            }
        }
        prev_id = prev->idx;
        next_id = chains[side].cur->idx;
        prev->neighbor[3] = (uint8)next_id;
        chains[side].cur->neighbor[2] = (uint8)prev_id;
        chains[side].last = prev;
        chains[side].total = (uint8)count;
        chains[side].remaining = (uint8)regular;
    }
    selection_overlay_control.alternate_layout = (chains[1].remaining != 0);
    return selection_navigation_layout(&chains[0], &chains[1]);
}

static uint32 selection_navigation_layout(SELECTION_NAV_CHAIN *first, SELECTION_NAV_CHAIN *second)
{
    uint32 first_count;
    uint32 second_count;
    SELECTION_NAV_CHAIN *longer;
    SELECTION_NAV_CHAIN *shorter;
    uint32 difference;
    uint32 val;
    uint32 x;
    SELECTION_NAV_ROW *long_entry;
    SELECTION_NAV_ROW *short_entry;
    uint32 count;
    uint32 row;
    uint32 offset;
    uint32 result;
    FUNCTION_MARKER(0x8010D410, "SLUS_004.02-BNS-logical-04");
    first_count = first->remaining;
    second_count = second->remaining;
    longer = first_count < second_count ? second : first;
    shorter = first_count < second_count ? first : second;
    if (longer->remaining == 0)
    {
        longer->cur = &selection_navigation[22];
        longer->phase = 3;
    }
    if (shorter->remaining != 0)
    {
        val = longer->remaining;
        difference = val - shorter->remaining;
        if ((difference & 1) != 0)
            shorter->alternate = 1;
        val = shorter->remaining;
        shorter->trailing = (uint8)(difference >> 1);
        shorter->leading = (uint8)(difference >> 1);
        shorter->pause_at = (uint8)((val >> 1) + 1);
        val = (10 - shorter->remaining) * 35;
        x = shorter->x;
        result = ((sint32)val >> 1);
        shorter->x = (uint16)(x + result);
    }
    else
    {
        shorter->cur = &selection_navigation[22];
        result = 3;
        shorter->phase = 3;
    }
    long_entry = longer->cur;
    count = longer->remaining;
    short_entry = shorter->cur;
    row = 0;
    while (row < count)
    {
        if (longer->phase < 3)
        {
            offset = longer->side != 0 ? 1 : 2;
            long_entry->neighbor[offset - 1] = short_entry->idx;
        }
        if (shorter->phase < 3)
        {
            offset = shorter->side != 0 ? 1 : 2;
            short_entry->neighbor[offset - 1] = long_entry->idx;
        }
        long_entry = selection_navigation_advance(longer, long_entry);
        short_entry = selection_navigation_advance(shorter, short_entry);
        ++row;
        result = row < count;
    }
    return result;
}

static SELECTION_NAV_ROW *selection_navigation_advance(SELECTION_NAV_CHAIN *control, SELECTION_NAV_ROW *entry)
{
    uint32 phase;
    uint32 val;
    uint32 remaining;
    uint32 x;
    FUNCTION_MARKER(0x8010D1F0, "SLUS_004.02-BNS-logical-04");
    phase = control->phase;
    if (phase == 2)
        goto finalize_entry;
    if (phase != 1)
    {
        if (phase != 0)
            return entry;
        if (control->leading != 0)
        {
            val = control->side != 0 ? entry->neighbor[0] : entry->neighbor[1];
            entry->neighbor[2] = (uint8)val;
            control->leading = (uint8)(control->leading - 1);
            return entry;
        }
        if (control->alternate != 0)
        {
            val = control->side != 0 ? entry->neighbor[0] : entry->neighbor[1];
            entry->neighbor[2] = (uint8)val;
        }
        control->phase = (uint8)(control->phase + 1);
    }
    remaining = control->remaining;
    if (remaining != 0)
    {
        if (control->alternate != 0 && remaining == control->pause_at)
        {
            control->pause_at = 255;
            return entry;
        }
        entry->x = ((uint16)control->x);
        entry->y = ((uint16)control->y);
        x = control->x;
        remaining = (control->remaining - 1) & 255;
        control->remaining = (uint8)remaining;
        control->x = (uint16)(x + 35);
        if (remaining != 0)
            return &selection_navigation[entry->neighbor[3]];
    }
    control->phase = (uint8)(control->phase + 1);
finalize_entry:
    if (control->alternate != 0)
    {
        val = control->side != 0 ? entry->neighbor[0] : entry->neighbor[1];
        entry->neighbor[3] = (uint8)val;
    }
    else if (control->trailing != 0)
    {
        val = control->side != 0 ? entry->neighbor[0] : entry->neighbor[1];
        entry->neighbor[3] = selection_navigation[val].neighbor[3];
    }
    control->phase = (uint8)(control->phase + 1);
    return entry;
}

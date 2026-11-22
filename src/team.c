#include "game_functions.h"
#include "hd.h"

static void team_fill_roster(uint32 human, MATCH_TEAM *team, MATCH_TEAM *other)
{
    GAME_VALUE_PAIR pairs[22];
    uint8 pool[22];
    uint32 mask;
    uint32 chosen;
    uint32 reserved;
    uint32 sel;
    uint32 total;
    uint32 count;
    uint32 idx;
    uint32 label;
    uint32 needed;
    uint32 delta;
    uint32 threshold;
    uint32 eligible;
    uint32 missing;
    uint32 random;
    uint32 choice;
    uint32 last;
    uint32 costume;
    uint32 packed;
    uint32 other_count;
    uint32 scan;
    uint32 col;
    uint32 frequency;

    FUNCTION_MARKER(0x800B225C, "SLUS_004.02-BNS-logical-00");
    mask = game_settings.character_unlocks;
    sel = team->sel_count;
    mask &= 0x1F7FFF;
    for (idx = 0; idx < sel; ++idx)
    {
        label = team->fighter[idx] >> 2;
        mask &= ~(1u << (label & 31));
    }
    reserved = 0;
    chosen = 0;
    if (human && team->total >= 3)
    {
        count = 0;
        for (idx = 0; idx < 22; ++idx)
        {
            if (mask & (1 << idx))
            {
                pairs[count].val = score_usage_total(idx);
                pairs[count].key = idx;
                ++count;
            }
        }
        if (count)
            game_sort_val_pairs(pairs, count, 1);
        if (count >= 2)
        {
            reserved = 1;
            random = random_next_effect();
            label = pairs[(random & 1)].key;
            chosen |= 1 << (label & 31);
            mask &= ~(1 << (label & 31));
        }
    }
    count = 0;
    for (idx = 0; idx < 22; ++idx)
    {
        if (mask & (1 << idx))
        {
            frequency = match_control.session.variant.team.frequency[idx];
            pairs[count].key = idx;
            pairs[count].val = frequency;
            ++count;
        }
    }
    if (count)
        game_sort_val_pairs(pairs, count, 1);
    sel = team->sel_count;
    total = team->total;
    needed = total - (sel + reserved);
    delta = 0;
    do
    {
        threshold = pairs[0].val + delta;
        eligible = 0;
        while (eligible < count && threshold >= pairs[eligible].val)
            ++eligible;
        ++delta;
    } while ((sint32)eligible < (sint32)needed);
    mask = 0;
    for (idx = 0; idx < eligible; ++idx)
        mask |= 1 << (pairs[idx].key & 31);
    count = 0;
    for (idx = 0; idx < 22; ++idx)
    {
        if (mask & (1 << idx))
            pool[count++] = idx;
    }
    match_control.roster_pool_count = count;
    total = team->total;
    sel = team->sel_count;
    missing = total - sel;
    for (idx = reserved; (sint32)idx < (sint32)missing; ++idx)
    {
        random = random_next_effect();
        count = match_control.roster_pool_count;
        choice = random % count;
        --count;
        match_control.roster_pool_count = count;
        last = pool[count];
        label = pool[choice];
        chosen |= 1 << (label & 31);
        pool[choice] = last;
    }
    count = 0;
    for (idx = 0; idx < 22; ++idx)
    {
        if (chosen & (1 << idx))
            pool[count++] = idx;
    }
    match_control.roster_pool_count = count;
    total = team->total;
    sel = team->sel_count;
    costume = team->costume;
    if (sel < total)
    {
        for (idx = sel; idx < total; ++idx)
        {
            random = random_next_effect();
            count = match_control.roster_pool_count;
            choice = random % count;
            --count;
            match_control.roster_pool_count = count;
            last = pool[count];
            label = pool[choice];
            pool[choice] = last;
            other_count = other->sel_count;
            packed = label * 4 + costume;
            col = 0;
            for (scan = 0; scan < other_count; ++scan)
            {
                if (other->fighter[scan] == packed)
                {
                    col = 1;
                    break;
                }
            }
            if (col)
                packed = label * 4 + (costume ^ 1);
            team->fighter[idx] = (uint8)packed;
        }
        total = team->total;
    }
    for (idx = 0; idx < total; ++idx)
    {
        label = team->fighter[idx] >> 2;
        frequency = match_control.session.variant.team.frequency[label];
        match_control.session.variant.team.frequency[label] = (uint16)(frequency + 1);
    }
    return;
}

uint32 team_init(MATCH_SESSION *state)
{
    uint32 idx;
    MATCH_TEAM *team;
    MATCH_TEAM *other;
    uint16 *flags;
    uint32 val;

    FUNCTION_MARKER(0x800B0808, "SLUS_004.02-BNS-logical-00");
    state->progress.data.battle_idx = (0);
    state->progress.data.match_count = (0);
    state->variant.team.history_count = (uint8)0;
    for (idx = 0; idx < 16; ++idx)
        state->variant.team.history[15 - idx] = (uint16)0;
    for (idx = 0; idx < 2; ++idx)
    {
        team = &state->variant.team.team[idx];
        other = &state->variant.team.team[(idx + 1) & 1];
        flags = &match_control.human_enabled[idx];
        team->cur_slot = (uint8)0xFF;
        team->next_slot = (uint8)0;
        if (*flags == 0)
        {
            val = other->total;
            team->sel_count = (uint8)0;
            team->total = (uint8)val;
            team->costume = (uint8)(other->costume == 0);
        }
        team_fill_roster(*flags, team, other);
    }
    return 0;
}

uint32 team_prepare_match(MATCH_SESSION *state)
{
    uint32 pad;
    MATCH_TEAM *team;
    uint32 row;
    uint32 packed;
    uint32 character;
    uint32 costume;
    uint32 offset;
    uint32 difficulty;
    uint32 variation;
    uint32 next;
    uint32 total;

    FUNCTION_MARKER(0x800B09B0, "SLUS_004.02-BNS-logical-00");
    for (pad = 0; pad < 2; ++pad)
    {
        team = &state->variant.team.team[pad];
        row = team->next_slot;
        if (row != team->cur_slot)
        {
            team->cur_slot = (uint8)row;
            actor_health_clear(pad);
            packed = team->fighter[row];
            offset = pad * 2;
            match_control.sel_character[offset >> 1] = (uint16)(packed >> 2);
            match_control.sel_costume[offset >> 1] = (uint16)(packed & 3);
            match_control.ai_enabled[offset >> 1] = match_control.human_enabled[offset >> 1] == 0;
            match_reconcile_costumes(pad);
            character = match_control.sel_character[offset >> 1];
            costume = match_control.sel_costume[offset >> 1];
            team->fighter[row] = (uint8)((character << 2) | costume);
        }
    }
    difficulty = 0;
    if (state->human_count == 1)
    {
        pad = state->cpu_side;
        team = &state->variant.team.team[pad];
        difficulty = match_control.difficulty;
        variation = frame_clock.sampled_tick;
        next = team->next_slot;
        total = team->total;
        difficulty += 3 + (variation & 3);
        if (next + 2 == total)
            ++difficulty;
        else if (next + 1 == total)
            difficulty += 3;
        if ((sint32)difficulty >= 10)
            difficulty = 9;
    }
    match_control.ai_level = (uint8)difficulty;
    return 0x800B0000;
}

void team_finish_match(MATCH_SESSION *state)
{
    uint32 history;
    uint32 result;
    uint32 type;
    uint32 side;
    uint32 other;
    uint32 human;
    MATCH_TEAM *entry;
    uint32 first;
    uint32 second;
    uint32 total;
    uint32 character;
    uint32 opponent;
    uint32 idx;
    uint32 flags;
    uint32 continuing;
    FUNCTION_MARKER(0x800B1228, "SLUS_004.02-BNS-logical-00");
    history = state->variant.team.history_count;
    result = state->result;
    state->variant.team.history[history] = (uint16)result;
    result = state->result;
    if (result == 1 || result == 2)
    {
        side = state->winner;
        match_rec_win(side);
        other = state->loser;
        entry = &state->variant.team.team[other];
        first = entry->next_slot;
        entry->next_slot = (uint8)(first + 1);
        type = state->human_count;
        if (type == 1)
        {
            other = state->loser;
            human = state->human_side;
            if (other == human)
            {
                character = match_control.sel_character[(human * 2) >> 1];
                score_rec_played(character);
            }
        }
        else if (type == 2)
        {
            side = state->winner;
            other = state->loser;
            character = match_control.sel_character[(side * 2) >> 1];
            opponent = match_control.sel_character[(other * 2) >> 1];
            score_rec_win(character, opponent);
        }
    }
    else if (result == 3)
    {
        first = state->variant.team.team[1].next_slot;
        second = state->variant.team.team[0].next_slot;
        state->variant.team.team[1].next_slot = (uint8)(first + 1);
        type = state->human_count;
        state->variant.team.team[0].next_slot = (uint8)(second + 1);
        if (type == 1)
        {
            human = state->human_side;
            character = match_control.sel_character[(human * 2) >> 1];
            score_rec_played(character);
        }
        else if (type == 2)
        {
            character = match_control.sel_character[0];
            opponent = match_control.sel_character[1];
            score_rec_draw(character, opponent);
        }
    }
    history = state->variant.team.history_count;
    first = state->variant.team.team[0].next_slot;
    total = state->variant.team.team[0].total;
    state->variant.team.history_count = (uint8)(history + 1);
    continuing = first < total;
    if (continuing)
    {
        second = state->variant.team.team[1].next_slot;
        total = state->variant.team.team[1].total;
        continuing = second < total;
    }
    if (continuing)
    {
        game_flow.phase = (uint16)2;
        return;
    }
    for (idx = 0; idx < 2; ++idx)
    {
        entry = &state->variant.team.team[idx];
        first = entry->next_slot;
        total = entry->total;
        if (first < total)
        {
            flags = state->human_mask;
            if ((flags >> idx) & 1)
            {
                result = state->result;
                if (result != 3)
                {
                    character = match_control.sel_character[(idx * 2) >> 1];
                    score_rec_played(character);
                }
            }
        }
        match_control.human_enabled[(idx * 2) >> 1] = (uint16)0;
        match_control.selection_retained[(idx * 2) >> 1] = (uint16)0;
    }
    game_flow_open_extra(12);
}

uint32 team_draw_round_markers(void)
{
    uint32 packet;
    uint32 *ordering;
    uint32 side;
    uint32 result;
    MATCH_TEAM *team;
    uint32 x;
    uint32 step;
    uint32 u;
    uint32 next_u;
    uint32 split;
    uint32 active;
    uint32 idx;
    uint32 completed;
    uint32 tex;
    uint32 right;
    FUNCTION_MARKER(0x800B1764, "SLUS_004.02-BNS-logical-00");
    packet = work_memory.packet_cursor;
    ordering = graphics_ui_ordering_entry(0);
    for (side = 0; side < 2; ++side)
    {
        result = match_control.session.result;
        team = &match_control.session.variant.team.team[side];
        if (side == 0)
        {
            x = 156;
            step = -9;
            u = 64;
            next_u = 74;
            active = result - 2 < 2;
        }
        else
        {
            x = 202;
            step = 9;
            u = 73;
            next_u = 63;
            active = result == 1 || result == 3;
        }
        if (team->total == 0)
            continue;
        split = u | ((next_u | 0xF800) << 16) | 0xF800;
        idx = 0;
        do
        {
            completed = team->next_slot;
            if (idx < completed || (idx == completed && active))
            {
                packet = graphics_append_native_four_word_packet(ordering, packet, 0x65000000, (x & 0xFFFF) | 0x430000, 0x15000A, 0x7ED1E04A);
                completed = team->next_slot;
            }
            tex = 0x7ED0;
            if (idx < completed)
                tex = 0x7ED1;
            else if (idx == completed && active)
            {
                if (!(frame_clock.sampled_tick & 0x10))
                    tex = 0x7ED1;
            }
            right = (x + 10) & 0xFFFF;
            packet = graphics_append_native_textured_quad(ordering, packet, 0x2D000000, (x & 0xFFFF) | 0x400000, right | 0x400000, (x & 0xFFFF) | 0x580000, right | 0x580000, u | (tex << 16) | 0xE000, next_u | 0x1FE000, split);
            ++idx;
            x += step;
        } while (idx < team->total);
    }
    packet = graphics_append_native_draw_mode(ordering, packet, 31);
    work_memory.packet_cursor = packet;
    return packet;
}

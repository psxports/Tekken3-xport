#include "stage_selection.h"
#include "game_functions.h"

STAGE_SELECTION_STATE stage_selection;

void stage_select_for_match(MATCH_SESSION *context)
{
    uint32 mode;
    uint32 pad;
    uint32 key;
    const ACTOR_CHARACTER_RECORD *desc;
    uint32 first;
    uint32 second;
    uint32 character;
    uint32 variant;
    FUNCTION_MARKER(0x8004F3B0, "SLUS_004.02");
    mode = context->mode;
    switch (mode)
    {
        case 1:
        {
            uint8 selections[2];
            uint32 other_character;
            uint32 other_variant;
            uint32 prev;
            character = match_control.sel_character[0];
            variant = match_control.sel_costume[0];
            if (character >= 22 || variant >= 4)
            {
                character = 22;
                variant = 0;
            }
            other_character = match_control.sel_character[1];
            other_variant = match_control.sel_costume[1];
            selections[0] = ((character << 2) | variant);
            if (other_character >= 22 || other_variant >= 4)
            {
                other_character = 22;
                other_variant = 0;
            }
            pad = match_control.secondary_player;
            selections[1] = ((other_character << 2) | other_variant);
            prev = context->variant.result.stage_key.word;
            key = selections[pad];
            if (prev != 0xFFFFFFFF && selections[0] != context->variant.result.opponent.word && selections[1] != context->variant.result.recent_idx.word)
                key = prev;
            context->variant.result.stage_key.word = (key);
            context->variant.result.opponent.word = (selections[0]);
            context->variant.result.recent_idx.word = (selections[1]);
            goto lookup_descriptor;
        }
        case 2:
        case 5:
            pad = match_control.secondary_player;
            break;
        case 8:
            pad = force_player.human_pad;
            character = match_control.sel_character[(pad * 2) >> 1];
            variant = match_control.sel_costume[(pad * 2) >> 1];
            key = (character << 2) | variant;
            first = context->progress.data.battle_idx + 15;
            desc = actor_lookup_character_rec(key);
            second = desc->music;
            if ((sint32)first >= 19)
            {
                first = 15;
                second = 25;
            }
            goto save_result;
        default:
        {
            uint32 count = context->human_count;
            // The original menu producer limits count to 0..2
            if (!count)
                pad = 0;
            else if (count == 1)
                pad = context->cpu_side;
            else
                pad = match_control.secondary_player;
            break;
        }
    }
    character = match_control.sel_character[(pad * 2) >> 1];
    variant = match_control.sel_costume[(pad * 2) >> 1];
    key = (character << 2) | variant;
lookup_descriptor:
    desc = actor_lookup_character_rec(key);
    if (mode == 7)
        first = 19;
    else
        first = desc->stage;
    second = desc->music;
save_result:
    stage_selection.stage = (uint16)first;
    stage_selection.music = (uint16)second;
    match_control.session.stage = ((uint8)first);
    match_control.session.music = ((uint8)second);
    return;
}

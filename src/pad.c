#include "pad.h"
#include "multiplayer.h"
#include "game_functions.h"

typedef struct PAD_START_PROMPT
{
    const uint8 *text;
    uint32 offset;
} PAD_START_PROMPT;

static const uint8 pad_start_format[9] = "%H%V%c%s";

static const uint8 pad_start_coin[12] = "INSERT COIN";

static const uint8 pad_start_player0[21] = "PUSH P1 START BUTTON";

static const uint8 pad_start_player1[21] = "PUSH P2 START BUTTON";

static const uint8 pad_start_both[25] = "PUSH P1 AND/OR P2 BUTTON";

static const PAD_START_PROMPT pad_start_prompts[4] = {
    {pad_start_coin,    49 },
    {pad_start_player0, 90 },
    {pad_start_player1, 90 },
    {pad_start_both,    108},
};

static const uint8 rumble_slots[28] = {3, 0, 0, 0, 1, 1, 1, 2, 1, 1, 2, 3, 2, 2, 3, 1, 2, 2, 2, 2, 2, 2, 3, 3, 2, 1, 1, 0};

static const uint16 rumble_commands[94] = {0x0000, 0x0000, 0x2000, 0x0000, 0x203C, 0x0000, 0x180A, 0x170A, 0x160A, 0x150A, 0x2405, 0x0000, 0x1B0A, 0x1907, 0x1807, 0x1707, 0x1607, 0x1507, 0x2405, 0x0000, 0x120A, 0x140A, 0x160A, 0x180A, 0x2A14, 0x0000, 0x120A, 0x140A, 0x160A, 0x170A, 0x2814, 0x0000, 0x1E0A, 0x1C03, 0x1903, 0x1603, 0x2403, 0x0000, 0x1C0A, 0x1A03, 0x1703, 0x1403, 0x2203, 0x0000, 0x1C05, 0x1903, 0x1603, 0x2303, 0x1F05, 0x1C03, 0x1903, 0x2603, 0x1F0A, 0x1D05, 0x1B05, 0x1905, 0x2705, 0x0000, 0x1E08, 0x1A03, 0x1803, 0x1603, 0x2403, 0x0000, 0x170D, 0x2000, 0x180F, 0x1606, 0x2408, 0x0000, 0x282D, 0x0000, 0x293C, 0x0000, 0x2C50, 0x0000, 0x2D0B, 0x0000, 0x2D0D, 0x0000, 0x2D41, 0x0000, 0x2E0D, 0x0000, 0x2E0F, 0x0000, 0x2F0D, 0x0000, 0x2F0E, 0x0000, 0x2F10, 0x0000, 0x2F14, 0x0000};

static const uint16 *const rumble_events[28][2] = {
    {rumble_commands + 2,  rumble_commands + 2 },
    {rumble_commands + 0,  rumble_commands + 0 },
    {rumble_commands + 0,  rumble_commands + 6 },
    {rumble_commands + 0,  rumble_commands + 12},
    {rumble_commands + 78, rumble_commands + 0 },
    {rumble_commands + 78, rumble_commands + 44},
    {rumble_commands + 82, rumble_commands + 48},
    {rumble_commands + 82, rumble_commands + 48},
    {rumble_commands + 82, rumble_commands + 48},
    {rumble_commands + 86, rumble_commands + 52},
    {rumble_commands + 86, rumble_commands + 52},
    {rumble_commands + 86, rumble_commands + 52},
    {rumble_commands + 70, rumble_commands + 72},
    {rumble_commands + 76, rumble_commands + 58},
    {rumble_commands + 4,  rumble_commands + 20},
    {rumble_commands + 84, rumble_commands + 32},
    {rumble_commands + 78, rumble_commands + 0 },
    {rumble_commands + 88, rumble_commands + 0 },
    {rumble_commands + 90, rumble_commands + 64},
    {rumble_commands + 90, rumble_commands + 64},
    {rumble_commands + 90, rumble_commands + 64},
    {rumble_commands + 92, rumble_commands + 66},
    {rumble_commands + 92, rumble_commands + 66},
    {rumble_commands + 80, rumble_commands + 74},
    {rumble_commands + 78, rumble_commands + 6 },
    {rumble_commands + 0,  rumble_commands + 6 },
    {rumble_commands + 4,  rumble_commands + 26},
    {rumble_commands + 84, rumble_commands + 38},
};

static const uint8 rumble_patterns[16] = {0x00, 0x00, 0x00, 0x00, 0x03, 0x07, 0x33, 0x1B, 0x0F, 0x67, 0x37, 0x1F, 0x77, 0x3F, 0x7F, 0xFF};

typedef struct PAD_RUMBLE_CHANNEL
{
    const uint16 *sequence;
    uint8 active;
    uint8 level;
    uint16 ticks;
} PAD_RUMBLE_CHANNEL;

typedef struct PAD_RUMBLE_STATE
{
    uint16 pending[4];
    PAD_RUMBLE_CHANNEL channel[2][4];
    uint16 output[2];
} PAD_RUMBLE_STATE;

struct PAD_STATE
{
    uint16 buttons;
    uint8 packet[34];
    uint8 motors[2];
    uint8 align_phase;
    uint8 port;
    uint8 kind;
    uint8 rumble_enabled;
    PAD_RUMBLE_STATE rumble;
};

static PAD_STATE pad_state[2];
static uint8 connected_mask;
static uint8 rumble_initialized;
static const uint8 pad_ports[2] = {0, 16};
static const uint8 actuator_alignment[6] = {0, 1, 255, 255, 255, 255};

PAD_INPUT_STATE pad_input;
const PAD_INPUT_STATE pad_input_defaults = {
    {{1, 2, 4, 8, 16, 32, 64, 128, 256, 0, 0, 2048, 4096, 8192, 16384, 32768}, {1, 2, 4, 8, 16, 32, 64, 128, 256, 0, 0, 2048, 4096, 8192, 16384, 32768}},
    {{0},                                                                      {0}                                                                     },
    {0,                                                                        0                                                                       },
    {0,                                                                        0                                                                       },
    {0,                                                                        0                                                                       },
    {0,                                                                        0                                                                       },
    {0,                                                                        0                                                                       }
};

static uint32 pad_update_device(PAD_STATE *state)
{
    uint32 result;
    uint32 port;
    uint32 high;
    uint32 low;
    uint32 buttons;
    uint32 pad_state;
    uint32 phase;
    uint32 kind;
    uint32 idx;
    uint8 axes[4];
    FUNCTION_MARKER(0x80029C10, "SLUS_004.02");
    result = state->packet[0];
    state->kind = 0;
    state->buttons = 0;
    if (result)
        return result;
    port = state->port;
    high = state->packet[2];
    low = state->packet[3];
    buttons = ~(low | (high << 8)) & 0xF9FF;
    pad_state = PadGetState((sint32)port);
    if (pad_state < 2)
        state->align_phase = 0;
    result = PadInfoMode((sint32)state->port, 2, 0);
    if (result)
    {
        phase = state->align_phase;
        state->kind = 9;
        if (phase)
        {
            if (phase == 1)
                state->buttons = (uint16)buttons;
            return 1;
        }
        if (pad_state != 6)
            return 6;
        result = PadSetActAlign(state->port, (uint8 *)actuator_alignment);
        if (result)
        {
            result = state->align_phase + 1;
            state->align_phase = (uint8)result;
        }
        return result;
    }
    result = PadInfoMode((sint32)state->port, 1, 0);
    state->kind = (uint8)result;
    kind = state->kind;
    if (kind == 4)
    {
        state->buttons = (uint16)buttons;
        return 1;
    }
    if (kind >= 5)
    {
        if (kind == 7)
            state->buttons = (uint16)buttons;
        else
            state->kind = 0;
        return 7;
    }
    if (kind != 2)
    {
        state->kind = 0;
        return 2;
    }
    for (idx = 0; idx < 4; ++idx)
        axes[idx] = state->packet[idx + 4] >= 129;
    low = buttons & 0xF838;
    if (axes[1])
        low |= 0x40;
    if (axes[2])
        low |= 0x80;
    result = buttons & 8;
    if (axes[3])
    {
        low |= 4;
        if (result)
            low |= 0x100;
    }
    state->buttons = (uint16)low;
    return result;
}

uint16 *pad_init(void)
{
    uint32 side;
    PAD_STATE *rec;
    uint32 port;
    sint32 idx;
    FUNCTION_MARKER(0x800B0B9C, "SLUS_004.02");
    connected_mask = 0;
    for (side = 0; side < 2; ++side)
    {
        rec = &pad_state[side];
        port = pad_ports[side];
        rec->kind = 0;
        rec->buttons = 0;
        rec->align_phase = 0;
        rec->rumble_enabled = 0;
        rec->port = port;
        for (idx = 35; idx >= 2; --idx)
            rec->packet[idx - 2] = 0;
        rec->motors[1] = 0;
        rec->motors[0] = 0;
    }
    PadInitDirect(pad_state[0].packet, pad_state[1].packet);
    xport_input_init();
    port = pad_state[0].port;
    PadSetAct(port, pad_state[0].motors, 2);
    port = pad_state[1].port;
    PadSetAct(port, pad_state[1].motors, 2);
    PadStartCom();
    pad_input.held[1] = 0;
    pad_input.held[0] = 0;
    pad_input.pressed[1] = 0;
    pad_input.pressed[0] = 0;
    pad_input.repeated[1] = 0;
    pad_input.repeated[0] = 0;
    pad_input.mapped_held[1] = 0;
    pad_input.mapped_held[0] = 0;
    pad_input.mapped_pressed[1] = 0;
    pad_input.mapped_pressed[0] = 0;
    return pad_input.mapped_pressed;
}

PAD_STATE *pad_set_rumble_enabled(uint32 pad, uint32 enabled)
{
    PAD_STATE *state = &pad_state[pad];

    FUNCTION_MARKER(0x8002A16C, "SLUS_004.02");
    state->rumble_enabled = (uint8)enabled;
    return state;
}

static uint32 pad_set_rumble(uint32 pad, uint32 first, uint32 second)
{
    PAD_STATE *state = &pad_state[pad];
    FUNCTION_MARKER(0x8002A128, "SLUS_004.02");
    if (!state->rumble_enabled)
    {
        first = 0;
        second = 0;
    }
    state->motors[0] = (uint8)first;
    state->motors[1] = (uint8)second;
    return 0;
}

#if USE_NET
uint16 pad_sample_local(void)
{
    pad_update_device(&pad_state[0]);
    return pad_state[0].buttons;
}
#endif

uint32 pad_get_kind(uint32 pad)
{
    FUNCTION_MARKER(0x8002A0FC, "SLUS_004.02");
    return pad_state[pad].kind;
}

uint32 pad_is_connected(uint32 pad)
{
    FUNCTION_MARKER(0x8002A0E4, "SLUS_004.02");
    return (connected_mask >> (pad & 31)) & 1;
}

void pad_update(uint32 mode)
{
    uint32 idx;
    uint32 buttons;
    uint32 mapped;
    uint32 prev;
    uint32 edges;
    uint32 second_buttons;
    uint32 second_prev;
    uint32 repeated;
    FUNCTION_MARKER(0x80029DC0, "SLUS_004.02");
    pad_update_device(&pad_state[0]);
    pad_update_device(&pad_state[1]);
    if ((sint32)mode >= 2)
        return;
    buttons = pad_state[0].kind;
    connected_mask = 0;
    if (buttons)
        connected_mask = 1;
    if (pad_state[1].kind)
        connected_mask = (uint8)(connected_mask | 2);
    if (multiplayer_input(&pad_state[0].buttons, &pad_state[1].buttons))
        connected_mask = 3;
    buttons = pad_state[0].buttons;
    mapped = 0;
    for (idx = 0; idx < 16; ++idx)
    {
        uint32 mapping = pad_input.mapping[0][idx];
        if (buttons & 1)
            mapped |= mapping;
        buttons >>= 1;
    }
    if ((mapped & 0x5000) == 0x5000)
        mapped &= 0xAFFF;
    if ((mapped & 0xA000) == 0xA000)
        mapped &= 0x5FFF;
    mapped = multiplayer_mapped(0, mapped);
    prev = pad_input.mapped_held[0];
    pad_input.mapped_held[0] = (uint16)mapped;
    buttons = pad_state[1].buttons;
    pad_input.mapped_pressed[0] = (uint16)((mapped ^ prev) & mapped);
    mapped = 0;
    for (idx = 0; idx < 16; ++idx)
    {
        uint32 mapping = pad_input.mapping[1][idx];
        if (buttons & 1)
            mapped |= mapping;
        buttons >>= 1;
    }
    if ((mapped & 0x5000) == 0x5000)
        mapped &= 0xAFFF;
    if ((mapped & 0xA000) == 0xA000)
        mapped &= 0x5FFF;
    mapped = multiplayer_mapped(1, mapped);
    prev = pad_input.mapped_held[1];
    pad_input.mapped_held[1] = (uint16)mapped;
    pad_input.mapped_pressed[1] = (uint16)((mapped ^ prev) & mapped);
    if (mode)
        return;
    repeated = 0;
    buttons = pad_state[0].buttons;
    prev = pad_input.held[0];
    edges = (prev ^ buttons) & buttons;
    pad_input.held[0] = (uint16)buttons;
    pad_input.pressed[0] = (uint16)edges;
    for (idx = 0; idx < 16; ++idx)
    {
        uint8 *counter = &pad_input.repeat_ticks[0][idx];
        repeated <<= 1;
        if (!(buttons & 0x8000))
            *counter = 0;
        else if (edges & 0x8000)
        {
            *counter = 1;
            repeated |= 1;
        }
        else
        {
            uint32 old = *counter;
            uint32 next = old + 1;
            *counter = next;
            if ((next & 255) >= 20)
            {
                repeated |= (next & 3) == 0;
                *counter = (old - 3);
            }
        }
        buttons <<= 1;
        edges <<= 1;
    }
    second_buttons = pad_state[1].buttons;
    second_prev = pad_input.held[1];
    pad_input.repeated[0] = (uint16)repeated;
    edges = (second_prev ^ second_buttons) & second_buttons;
    pad_input.held[1] = (uint16)second_buttons;
    pad_input.pressed[1] = (uint16)edges;
    repeated = 0;
    for (idx = 0; idx < 16; ++idx)
    {
        uint8 *counter = &pad_input.repeat_ticks[1][idx];
        repeated <<= 1;
        if (!(second_buttons & 0x8000))
            *counter = 0;
        else if (edges & 0x8000)
        {
            *counter = 1;
            repeated |= 1;
        }
        else
        {
            uint32 old = *counter;
            uint32 next = old + 1;
            *counter = next;
            if ((next & 255) >= 20)
            {
                repeated |= (next & 3) == 0;
                *counter = (old - 3);
            }
        }
        second_buttons <<= 1;
        edges <<= 1;
    }
    pad_input.repeated[1] = (uint16)repeated;
}

static uint32 pad_queue_rumble_slot(uint32 side, uint32 val, uint32 idx)
{
    uint32 dst;
    FUNCTION_MARKER(0x80028E30, "SLUS_004.02");
    if ((sint32)side >= 2)
    {
        pad_queue_rumble_slot(0, val, idx);
        pad_queue_rumble_slot(1, val, idx);
        return 0;
    }
    if ((sint32)idx >= 4)
        return 0x800A0000;
    dst = 0x8009BA40 + side * 8 + idx * 2;
    pad_state[side].rumble.pending[idx] = (uint16)val;
    return dst;
}

uint32 pad_queue_rumble_event(uint32 side, uint32 val)
{
    uint32 idx;
    uint32 dst;
    FUNCTION_MARKER(0x80028EC0, "SLUS_004.02");
    idx = rumble_slots[val];
    if ((sint32)side >= 2)
    {
        pad_queue_rumble_slot(0, val, idx);
        pad_queue_rumble_slot(1, val, idx);
        return 0;
    }
    if (idx >= 4)
        return 0x800A0000;
    dst = 0x8009BA40 + side * 8 + idx * 2;
    pad_state[side].rumble.pending[idx] = (uint16)val;
    return dst;
}

uint32 pad_reset_rumble_events(void)
{
    uint32 pad;
    uint32 field;

    FUNCTION_MARKER(0x80028F5C, "SLUS_004.02");
    for (pad = 0; pad < 2; ++pad)
    {
        for (field = 0; field < 4; ++field)
            pad_state[pad].rumble.pending[field] = (uint16)0;
        pad_set_rumble_enabled(pad, 0);
    }
    rumble_initialized = (uint8)0;
    return 0x800A0000;
}

static uint32 pad_step_rumble_events(PAD_RUMBLE_STATE *state)
{
    uint32 idx;
    PAD_RUMBLE_CHANNEL *cursor;
    uint16 *commands = state->pending;
    uint32 offset;
    uint32 output;
    FUNCTION_MARKER(0x80028FD4, "SLUS_004.02");
    for (idx = 0; idx < 4; ++idx)
    {
        uint32 command = *commands;
        if (command)
        {
            const uint16 *sequence = rumble_events[command][0];
            PAD_RUMBLE_CHANNEL *rec = &state->channel[0][idx];
            if (*sequence & 0xF000)
            {
                rec->sequence = sequence;
                rec->ticks = (uint16)0;
            }
            sequence = rumble_events[command][1];
            if (*sequence & 0xF000)
            {
                state->channel[1][idx].sequence = sequence;
                state->channel[1][idx].ticks = (uint16)0;
            }
            *commands = 0;
        }
        ++commands;
    }
    cursor = state->channel[0];
    offset = 0;
    do
    {
        const uint16 *sequence = cursor->sequence;
        PAD_RUMBLE_CHANNEL *rec;
        cursor->active = (uint8)0;
        if (sequence)
        {
            uint32 command = *sequence;
            uint32 frame = game_settings.frame_count;
            uint32 pattern = rumble_patterns[(command & 0xF00) >> 8];
            uint32 count = cursor->ticks;
            cursor->active = (uint8)1;
            cursor->ticks = (uint16)(count + 1);
            count = cursor->ticks;
            cursor->level = (uint8)((pattern & (1 << (frame & 7))) != 0);
            if (count >= (command & 255))
            {
                cursor->ticks = (uint16)0;
                cursor->sequence = (command & 0xF000) == 0x1000 ? sequence + 1 : 0;
            }
        }
        rec = &state->channel[1][offset];
        sequence = rec->sequence;
        rec->active = (uint8)0;
        if (sequence)
        {
            uint32 command = *sequence;
            uint32 count = rec->ticks;
            rec->active = (uint8)1;
            rec->ticks = (uint16)(count + 1);
            count = rec->ticks;
            rec->level = (uint8)(((command & 0xF00) >> 4) + 15);
            if (count >= (command & 255))
            {
                rec->ticks = (uint16)0;
                rec->sequence = (command & 0xF000) == 0x1000 ? sequence + 1 : 0;
            }
        }
        ++cursor;
        ++offset;
    } while (cursor < state->channel[0] + 4);
    output = 0;
    for (idx = 0; idx < 4; ++idx)
    {
        PAD_RUMBLE_CHANNEL *rec = &state->channel[0][idx];
        if (rec->active)
            output = rec->level;
    }
    state->output[0] = (uint16)output;
    output = 0;
    for (idx = 0; idx < 4; ++idx)
    {
        PAD_RUMBLE_CHANNEL *rec = &state->channel[1][idx];
        if (rec->active)
            output = rec->level;
    }
    state->output[1] = (uint16)output;
    return 0;
}

void pad_update_rumble_events(void)
{
    uint32 grp;
    uint32 idx;
    uint32 first;
    uint32 second;
    FUNCTION_MARKER(0x800291D8, "SLUS_004.02");
    if (!rumble_initialized)
    {
        for (grp = 0; grp < 2; ++grp)
        {
            for (idx = 0; idx < 4; ++idx)
            {
                PAD_RUMBLE_CHANNEL *rec = &pad_state[0].rumble.channel[grp][idx];
                rec->sequence = 0;
                rec->ticks = (uint16)0;
                rec->active = (uint8)0;
                rec->level = (uint8)0;
            }
        }
        for (grp = 0; grp < 2; ++grp)
        {
            for (idx = 0; idx < 4; ++idx)
            {
                PAD_RUMBLE_CHANNEL *rec = &pad_state[1].rumble.channel[grp][idx];
                rec->sequence = 0;
                rec->ticks = (uint16)0;
                rec->active = (uint8)0;
                rec->level = (uint8)0;
            }
        }
        rumble_initialized = (uint8)1;
    }
    pad_step_rumble_events(&pad_state[0].rumble);
    pad_step_rumble_events(&pad_state[1].rumble);
    first = 0;
    second = 0;
    if (match_control.human_enabled[0])
    {
        first = (sint16)pad_state[0].rumble.output[0];
        second = (sint16)pad_state[0].rumble.output[1];
    }
    pad_set_rumble(0, first, second);
    first = 0;
    second = 0;
    if (match_control.human_enabled[1])
    {
        first = (sint16)pad_state[1].rumble.output[0];
        second = (sint16)pad_state[1].rumble.output[1];
    }
    pad_set_rumble(1, first, second);
}

static uint32 select_rumble_side(uint32 actor)
{
    uint32 side;
    uint32 pad;
    FUNCTION_MARKER(0x80075EF0, "SLUS_004.02");
    XASSERT(actor < 3);
    if (match_control.session.mode != 8)
        return (sint16)actor_identity[actor].side;
    side = actor;
    pad = force_player.human_pad;
    return side ? (pad + 1) & 1 : pad;
}

uint32 pad_collect_combat_rumble(void)
{
    uint32 flags[3] = {0, 0, 0};
    uint32 mode, count, idx, event, blocked, target, sel, bits;
    const ACTOR_IDENTITY *actor;
    FUNCTION_MARKER(0x800759D4, "SLUS_004.02");
    if (round_state.replay_state)
        return 0x800B0000;
    mode = match_control.session.mode;
    if (mode == 7 && match_control.session.variant.result.player[0].word)
        return 8;
    count = mode == 8 ? 3 : 2;
    for (idx = 0; idx < count; ++idx)
    {
        event = select_rumble_side(idx);
        actor = &actor_identity[idx];
        blocked = actor_combat[(uint32)(actor - actor_identity)].guarded;
        target = actor_routing[(uint32)(actor - actor_identity)].reaction_peer;
        sel = 0xFFFFFFFF;
        if (blocked)
        {
            pad_queue_rumble_event(event, 16);
            flags[target] |= 1;
        }
        if (actor_combat[(uint32)(actor - actor_identity)].hit)
        {
            bits = (sint16)actor_combat[(uint32)(actor - actor_identity)].damage_mag < 21 ? 2 : 4;
            sel = target;
            pad_queue_rumble_event(event, bits == 2 ? 17 : 18);
            flags[sel] |= bits;
            if (actor_combat[(uint32)(actor - actor_identity)].range_hit)
            {
                pad_queue_rumble_event(event, 20);
                flags[target] |= 8;
            }
            if (actor_combat[(uint32)(actor - actor_identity)].counter_hit)
            {
                pad_queue_rumble_event(event, 21);
                flags[target] |= 16;
            }
        }
        if ((sint16)actor_combat[(uint32)(actor - actor_identity)].event_damage > 0)
        {
            pad_queue_rumble_event(event, 19);
            sel = actor_routing[(uint32)(actor - actor_identity)].flagged_peer;
            flags[sel] |= 32;
        }
        if (actor_combat[(uint32)(actor - actor_identity)].hard_landing)
            pad_queue_rumble_event(event, 24);
        if (actor_combat[(uint32)(actor - actor_identity)].knocked_out)
        {
            pad_queue_rumble_event(event, 22);
            // Index -1 writes only an unread outgoing argument slot
            if (sel != 0xFFFFFFFF)
                flags[sel] |= 128;
        }
        if (((animation_record_field(actor_motion_animation_view(&actor_motion.playback[(uint32)(actor - actor_identity)].animation), flags)) & 0x10000) && actor_combat[(uint32)(actor - actor_identity)].animation_committed)
        {
            pad_queue_rumble_event(event, 14);
            target = ((uint32)actor->side + 1) & 1;
            flags[target] |= 64;
        }
    }
    for (idx = 0; idx < 2; ++idx)
    {
        event = select_rumble_side(idx);
        if (flags[idx] & 64)
            pad_queue_rumble_event(event, 26);
        if (flags[idx] & 1)
            pad_queue_rumble_event(event, 4);
        if (flags[idx] & 2)
            pad_queue_rumble_event(event, 5);
        if (flags[idx] & 4)
            pad_queue_rumble_event(event, 6);
        if (flags[idx] & 8)
            pad_queue_rumble_event(event, 8);
        if (flags[idx] & 16)
            pad_queue_rumble_event(event, 9);
        if (flags[idx] & 32)
            pad_queue_rumble_event(event, 7);
        if (flags[idx] & 128)
            pad_queue_rumble_event(event, 11);
    }
    return 0;
}

uint32 pad_queue_shake_rumble(uint32 idx)
{
    uint32 result;
    FUNCTION_MARKER(0x80075D90, "SLUS_004.02");
    result = round_state.replay_state;
    if (result)
        return result;
    if (match_control.session.mode == 7)
    {
        result = match_control.session.variant.result.player[0].word;
        if (result)
            return result;
    }
    return pad_queue_rumble_event(2, idx + 1);
}

uint32 pad_queue_animation_rumble(uint32 character, uint32 sound)
{
    uint32 val, actor;
    FUNCTION_MARKER(0x80075DEC, "SLUS_004.02");
    val = round_state.replay_state;
    if (val)
        return val;
    if (match_control.session.mode == 7)
    {
        val = match_control.session.variant.result.player[0].word;
        if (val)
            return val;
    }
    actor = select_rumble_side(character & 0xFF);
    switch (sound & 0xFF)
    {
        case 0:
            pad_queue_rumble_event(actor, 23);
            return pad_queue_rumble_event((actor + 1) & 1, 10);
        case 1:
            pad_queue_rumble_event(actor, 15);
            return pad_queue_rumble_event((actor + 1) & 1, 27);
        case 2:
            return pad_queue_rumble_event(actor, 25);
        case 3:
            return pad_queue_rumble_event(actor, 12);
        case 4:
            return pad_queue_rumble_event(actor, 13);
        case 5:
            return pad_queue_rumble_event(actor, 5);
        default:
            return 0x80020000;
    }
}

uint32 pad_draw_start_prompt(void)
{
    sint32 first, second, maximum, minimum;
    uint32 flags, selection, offset;
    const uint8 *text;
    FUNCTION_MARKER(0x8004EE14, "SLUS_004.02");
    first = pad_is_connected(0);
    second = pad_is_connected(1);
    flags = frame_clock.sampled_tick & 0x30;
    if (!flags)
        return flags;
    maximum = first >= second ? first : second;
    minimum = first >= second ? second : first;
    if (maximum < 1)
        selection = 0;
    else if (minimum < 1)
        selection = second < 1 ? 1 : 2;
    else
        selection = 3;
    offset = pad_start_prompts[selection].offset;
    text = pad_start_prompts[selection].text;
    return text_render_native_strings(pad_start_format, (uint32)(184 - offset), (uint32)364, (uint32)5, text);
}

uint32 pad_any_start_pressed(void)
{
    uint32 first;
    uint32 second;

    FUNCTION_MARKER(0x80050F38, "SLUS_004.02");
    first = pad_input.pressed[0];
    second = pad_input.pressed[1];
    return ((first | second) & 0x800) != 0;
}

#include "online.h"
#include "online_state.h"

#if USE_NET
    #include <stdio.h>
    #include <stdlib.h>
    #include <string.h>
    #include "game_functions.h"
    #include "net.h"

enum
{
    INPUT_PERIOD = FIELD_RATE / 30,
    INPUT_DELAY = INPUT_PERIOD,
    INPUT_MASK = 0x00F5F9FF,
    INPUT_WINDOW = 16,
    LINK_TIMEOUT = 600,
    ACCEPT = 0x840,
    BACK = 0x10,
    CHAT = 0x80
};

typedef struct DUEL_INPUT
{
    uint32 buttons[2];
    uint32 checksum[2], end;
} DUEL_INPUT;

enum
{
    DUEL_PROTOCOL = 12,
    COMMAND_RESUME = 0x7FFFFFFF,
    COMMAND_EXIT = 0x7FFFFFFE,
    COMMAND_EPOCH = 0x7FFFFFFD
};

typedef struct DUEL
{
    uint32 active, side, peer, epoch, connection, match;
    uint32 sampled, sent, received, frame, origin;
    uint32 checkpoint, loading, expected, muted, queued;
    uint32 solo, restoring, confirmed, owner, token, seed;
    uint32 handback, acknowledged;
    uint64 next_probe;
    NET_STATS route;
    uint64 next_stats;
    uint64 progress;
    DUEL_INPUT queue[INPUT_WINDOW];
    uint32 buttons[2];
    GAME_SETTINGS settings;
    PAD_INPUT_STATE pad;
    SCORE_RECORD scores[54];
} DUEL;

static DUEL duel;
static NET_SESSION *session;
static NET_SESSION *sources[2];

static struct
{
    uint32 count;
    const NET_SESSION_ROOM *list[NET_SESSION_ROOMS * 2];
    NET_SESSION *source[NET_SESSION_ROOMS * 2];
} rooms;

typedef struct MEMBERSHIP
{
    char id[37], name[17];
    uint32 token;
} MEMBERSHIP;

static MEMBERSHIP member;

    #if defined(AP_WEB)
        #include <emscripten.h>

EM_JS(void, web_membership, (uint8 * data, uint32 size, sint32 save), {
    try
    {
        const key = "t3.multiplayer";
        if (save)
            sessionStorage.setItem(key, JSON.stringify(Array.from(HEAPU8.subarray(data, data + size))));
        else
        {
            const bytes = JSON.parse(sessionStorage.getItem(key));
            if (Array.isArray(bytes) && bytes.length == size)
                HEAPU8.set(bytes, data);
        }
    }
    catch (e)
    {
    }
});
    #endif

static void membership(sint32 save)
{
    #if defined(AP_WEB)
    web_membership((uint8 *)&member, sizeof(member), save);
    if (member.id[36] || member.name[16])
        member = (MEMBERSHIP){0};
    #else
    const char *profile = getenv("APPDATA");
    char path[512];
    if (!profile || !*profile || snprintf(path, sizeof(path), "%s\\T3-multiplayer.dat", profile) >= (sint32)sizeof(path))
        return;
    FILE *file = xport_fopen(path, save ? "wb" : "rb");
    if (!file)
        return;
    if (save)
        fwrite(&member, sizeof(member), 1, file);
    else if (!xport_fread(&member, sizeof(member), 1, file) || member.id[36] || member.name[16])
        member = (MEMBERSHIP){0};
    fclose(file);
    #endif
}

static const char *failure;
// compact reliable commands carry exact spans and state checksums
static const NET_SESSION_CONFIG config = {"t3", "T3RM", "T3PK", "T3LN", DUEL_PROTOCOL, 1, 1, 0x54334C4E, 37823, xport_frame, 0, 1, NET_SESSION_SPARSE};

static struct
{
    uint64 syncing, request;
    uint32 open, creating, returning, cursor, ready, rounds, editing, serial, letter;
    char lines[7][23], name[17], room[17], password[17], draft[17];
    uint32 top;
} lobby;

static void receive_input(uint32 token, uint32 tick, uint32 input, uint32 checksum)
{
    if (token != duel.peer)
        return;
    if (tick == COMMAND_EXIT)
    {
        failure = "OPPONENT LEFT";
        return;
    }
    if (tick == COMMAND_EPOCH)
    {
        const NET_SESSION_VIEW *view = net_session_view(session);
        if (input == duel.frame && checksum == duel.expected)
            duel.acknowledged = view->room.directory.epoch;
        return;
    }
    if (tick == COMMAND_RESUME)
    {
        if (duel.restoring && input == duel.frame && checksum == duel.expected)
            duel.confirmed = 1;
        return;
    }
    if (duel.solo && !duel.confirmed)
        return;
    // consecutive endpoints on the ordered channel define the exact span
    uint32 peer = 1 - duel.side;
    uint32 held = duel.queue[duel.received % INPUT_WINDOW].buttons[peer];
    if (tick <= duel.received || tick - duel.received > INPUT_PERIOD || tick >= duel.frame + INPUT_WINDOW ||
        (input & ~INPUT_MASK) || (input == held && tick % INPUT_PERIOD) ||
        duel.received / INPUT_PERIOD != (tick - 1) / INPUT_PERIOD)
    {
        failure = "BAD INPUT";
        return;
    }
    // only the last step of a span can change the held buttons
    for (uint32 step = duel.received + 1; step <= tick; ++step)
    {
        DUEL_INPUT *entry = &duel.queue[step % INPUT_WINDOW];
        entry->buttons[peer] = step == tick ? input : held;
        entry->end = step == duel.received + 1 ? tick : 0;
        entry->checksum[peer] = checksum;
    }
    duel.received = tick;
}

// fold every completed state in the sender's exact span before consuming its first input
static uint32 span_checksum(uint32 first, uint32 last)
{
    uint32 value = first;
    for (uint32 tick = first; tick <= last; ++tick)
        value = (value ^ duel.queue[tick % INPUT_WINDOW].checksum[duel.side]) * 16777619u;
    return value;
}

static uint32 state_checksum(void)
{
    uint32 value = duel.frame * 16777619u + game_flow.scr;
    value = value * 16777619u + game_flow.phase;
    value = value * 16777619u + simulation_random_seed;
    if (game_flow.scr == 8 && game_flow.phase >= 8)
    {
        value = value * 16777619u + match_control.session.result;
        value = value * 16777619u + match_control.session.winner;
        value = value * 16777619u + round_state.time_left;
        value = value * 16777619u + round_state.phase;
    }
    for (uint32 idx = 0; idx < 2; ++idx)
    {
        value = value * 16777619u + match_control.sel_character[idx];
        value = value * 16777619u + match_control.sel_costume[idx];
        if (game_flow.scr == 8 && game_flow.phase >= 8)
        {
            value = value * 16777619u + actor_health[idx].cur;
            value = value * 16777619u + actor_combat[idx].win_count;
            for (uint32 axis = 0; axis < 3; ++axis)
            {
                value = value * 16777619u + actor_transform[idx].pos[axis];
            }
        }
    }
    return value;
}

static void start_duel(const NET_SESSION_VIEW *view)
{
    duel.active = 1;
    duel.route.relay = -1;
    duel.owner = view->room.directory.host;
    duel.token = view->token;
    duel.seed = view->seed;
    duel.progress = xport_frame();
    duel.settings = game_settings;
    duel.pad = pad_input;
    memcpy(duel.scores, score_recs, sizeof(score_recs));
    memcpy(score_recs, score_rec_defaults, sizeof(score_recs));
    game_settings = game_settings_defaults;
    game_settings.fight_count = (uint8)(view->room.settings.score_limit - 1);
    game_settings.scr_x = duel.settings.scr_x;
    game_settings.scr_y = duel.settings.scr_y;
    game_settings.speaker_output = duel.settings.speaker_output;
    pad_input = pad_input_defaults;
    key_config_apply_mapping(0);
    key_config_apply_mapping(1);
    simulation_random_seed = ai_random_seed = effect_random_seed = view->seed;
    srandPSX(view->seed);
    frame_clock.tick = frame_clock.sampled_tick = frame_clock.i = 0;
    lobby.open = 0;
    match_control.session.selection_flags = 255;
    frontend_configure_match(1, 3);
    match_control.session.options.data.pause_enabled = 0;
}

static void clear_duel(void)
{
    if (duel.loading)
        g_xport_audio_output_muted = duel.muted;
    duel = (DUEL){0};
    lobby.returning = 0;
}

void online_close(void)
{
    if (lobby.editing)
        xport_text_capture(0);
    lobby.top = lobby.editing = lobby.open = 0;
    if (session)
    {
        if (net_session_leave(session) == NET_OK)
            net_session_poll(session);
        session = NULL;
    }
    for (uint32 idx = 0; idx < 2; ++idx)
    {
        if (sources[idx])
            net_session_close(sources[idx]);
        sources[idx] = NULL;
    }
    lobby.creating = rooms.count = 0;
    clear_duel();
}

void online_end(void)
{
    if (!duel.active)
        return;
    game_settings = duel.settings;
    pad_input = duel.pad;
    memcpy(score_recs, duel.scores, sizeof(score_recs));
    online_close();
    if (failure)
        lobby.open = 1;
}

sint32 online_active(void)
{
    return duel.active;
}

// keep raw menu buttons and each player's own attack bindings
uint32 online_mapped(uint32 side, uint32 mapped)
{
    if (!duel.active)
        return mapped;
    return (mapped & 0xFF00) | (duel.buttons[side] >> 16);
}

static uint32 local_command(uint16 buttons)
{
    uint32 mapped = 0;
    for (uint32 idx = 0; idx < 8; ++idx)
    {
        if (buttons & (1u << idx))
            mapped |= duel.pad.mapping[0][idx];
    }
    return buttons | ((mapped & 0xF5) << 16);
}

sint32 online_input(uint16 *first, uint16 *second)
{
    if (!duel.active)
        return 0;
    *first = (uint16)duel.buttons[0];
    *second = (uint16)duel.buttons[1];
    return 1;
}

static void reset_window(void)
{
    duel.origin = duel.sampled = duel.sent = duel.received = duel.frame;
    memset(duel.queue, 0, sizeof(duel.queue));
    memset(duel.buttons, 0, sizeof(duel.buttons));
    duel.progress = xport_frame();
}

static DUEL_CHECKPOINT checkpoint_header(void)
{
    DUEL_CHECKPOINT header = {DUEL_PROTOCOL, duel.match, duel.epoch, duel.connection, duel.frame, state_checksum(), duel.seed, 1 - duel.side};
    return header;
}

static sint32 restore_checkpoint(const NET_SESSION_VIEW *view)
{
    NET_SESSION_STATE state;
    DUEL_CHECKPOINT header;
    if (net_session_state_read(session, duel.match, &state) != NET_OK || state.size <= sizeof(header))
        return 0;
    memcpy(&header, state.data, sizeof(header));
    if (header.version != DUEL_PROTOCOL || header.match != duel.match || header.epoch != duel.epoch || header.connection != net_session_connection(session, view->token) || header.seed != view->seed || !header.frame || header.frame != state.tick || header.side > 1 || !(view->loaded & (1u << header.side)) || !duel_snapshot_stage(state.data, state.size))
    {
        failure = "INVALID CHECKPOINT";
        return 0;
    }
    duel.side = header.side;
    duel.checkpoint = state.tick;
    duel.expected = header.checksum;
    duel.loading = 1;
    duel.muted = g_xport_audio_output_muted;
    g_xport_audio_output_muted = 1;
    return 1;
}

static void update_owner(const NET_SESSION_VIEW *view)
{
    NET_SESSION_STATE state;
    duel.epoch = view->room.directory.epoch;
    duel.owner = view->room.directory.host;
    duel.checkpoint = 0;
    if (duel.owner == duel.token && net_session_state_read(session, duel.match, &state) == NET_OK)
    {
        // the promoted client already holds the live simulation
        duel.checkpoint = state.tick;
        net_session_state_applied(session, state.tick);
    }
    // directory updates reach the two peers at different times
    duel.handback = duel.restoring;
    duel.next_probe = 0;
    if (!duel.restoring)
        reset_window();
    duel.progress = xport_frame();
    duel.solo = duel.restoring = duel.confirmed = 0;
}

static sint32 send_resume(void)
{
    return net_session_command_send(session, duel.peer, duel.match, COMMAND_RESUME, duel.frame, duel.expected) == NET_OK;
}

// only the original two participants may reclaim a live fighter
static void recover_peer(const NET_SESSION_VIEW *view, uint32 connection)
{
    if (!connection)
    {
        if (!duel.solo || duel.restoring)
            reset_window();
        duel.handback = 0;
        duel.solo = 1;
        duel.connection = duel.restoring = duel.confirmed = duel.queued = 0;
        return;
    }
    if (duel.connection && duel.connection != connection)
    {
        reset_window();
        duel.solo = 1;
        duel.connection = duel.restoring = duel.queued = duel.confirmed = 0;
    }
    if (!net_session_player_loaded(session, duel.peer))
        return;
    if (duel.connection != connection)
    {
        if (!duel_snapshot_available() || !duel.frame)
            return;
        net_session_resume_decision(session, duel.peer, 1);
        if (net_session_assign_slot(session, duel.peer, 1 - duel.side) != NET_OK)
            return;
        duel.connection = connection;
        reset_window();
        duel.solo = duel.restoring = 1;
        duel.queued = duel.confirmed = 0;
        duel.expected = state_checksum();
    }
    if (!duel.queued)
    {
        if (!(view->loaded & (1u << (1 - duel.side))))
            return;
        DUEL_CHECKPOINT header = checkpoint_header();
        uint32 size = 0;
        const uint8 *data = duel_snapshot_capture(&header, &size);
        sint32 result = data ? net_session_command_checkpoint(session, duel.peer, duel.match, duel.frame, data, size) : NET_ERROR_STATE;
        if (result == NET_ERROR_BACKPRESSURE)
            return;
        if (result != NET_OK)
        {
            failure = "SYNC FAILED";
            return;
        }
        duel.queued = 1;
        duel.checkpoint = duel.frame;
        duel_snapshot_clear_effects();
    }
    if (duel.confirmed && view->room.directory.founder != duel.peer && net_session_checkpoint_ack(session, duel.peer, duel.match) == duel.frame && send_resume())
    {
        duel.solo = duel.restoring = duel.confirmed = duel.queued = 0;
        duel.progress = xport_frame();
    }
}

static sint32 load_snapshot(void)
{
    if (duel.loading == 1)
    {
        sint32 result = duel_snapshot_load();
        if (!result)
            return 1;
        duel.frame = duel.checkpoint;
        if (result < 0 || state_checksum() != duel.expected)
        {
            failure = "SNAPSHOT MISMATCH";
            return 0;
        }
        reset_window();
        duel.loading = 2;
    }
    if (!send_resume())
        return 0;
    net_session_state_applied(session, duel.checkpoint);
    g_xport_audio_output_muted = duel.muted;
    duel.loading = 0;
    duel.restoring = 1;
    return 0;
}

// each field submits once, even when waiting for a delayed remote command
sint32 online_step(void)
{
    const NET_SESSION_VIEW *view;
    uint32 tick, due;
    DUEL_INPUT *entry;
    uint16 local;
    if (!duel.active)
        return 1;
    net_session_poll(session);
    view = net_session_view(session);
    local = pad_sample_local();
    if ((local & 0x900) == 0x900)
    {
        net_session_command_send(session, duel.peer, duel.match, COMMAND_EXIT, 0, 0);
        failure = "LEFT MATCH";
    }
    if (!view->admitted || view->match != duel.match || view->seed != duel.seed || view->token != duel.token)
        failure = "CONNECTION LOST";
    if (failure)
        goto leave;
    if (duel.loading)
    {
        if (duel.epoch != view->room.directory.epoch || net_session_connection(session, duel.peer) != duel.connection || xport_frame() - duel.progress > FIELD_RATE * 30)
        {
            failure = "RESTORE INTERRUPTED";
            goto leave;
        }
        return load_snapshot();
    }
    if (xport_frame() >= duel.next_stats)
    {
        net_session_peer_stats(session, duel.peer, &duel.route);
        duel.next_stats = xport_frame() + FIELD_RATE;
    }
    if (duel.epoch != view->room.directory.epoch)
        update_owner(view);
    uint32 connection = net_session_connection(session, duel.peer);
    if (duel.owner == duel.token && (duel.solo || connection != duel.connection))
        recover_peer(view, connection);
    if (duel.restoring)
    {
        if (duel.owner != duel.token && duel.confirmed)
        {
            duel.restoring = duel.confirmed = 0;
            duel.progress = xport_frame();
        }
        else
        {
            if (xport_frame() - duel.progress > FIELD_RATE * 30)
                failure = "RESTORE TIMEOUT";
            return 0;
        }
    }
    if (!duel.solo && (!connection || connection != duel.connection || xport_frame() - duel.progress > FIELD_RATE * 115))
    {
        failure = "CONNECTION LOST";
        goto leave;
    }
    if (duel.handback)
    {
        sint32 owner = duel.owner == duel.token;
        if (duel.acknowledged != duel.epoch)
        {
            if (owner && xport_frame() >= duel.next_probe)
            {
                net_session_command_send(session, duel.peer, duel.match, COMMAND_EPOCH, duel.frame, duel.expected);
                duel.next_probe = xport_frame() + 10;
            }
            return 0;
        }
        // ordered delivery puts the reply ahead of the first command
        if (!owner && net_session_command_send(session, duel.peer, duel.match, COMMAND_EPOCH, duel.frame, duel.expected) != NET_OK)
            return 0;
        duel.handback = 0;
    }
    tick = duel.frame + 1;
    if (duel.solo)
    {
        duel.buttons[duel.side] = local_command(local);
        duel.buttons[1 - duel.side] = 0;
        goto advance;
    }
    entry = &duel.queue[tick % INPUT_WINDOW];
    if (duel.sampled < tick)
    {
        entry->buttons[duel.side] = local_command(local);
        entry->checksum[duel.side] = state_checksum();
        duel.sampled = tick;
    }
    uint32 buttons = entry->buttons[duel.side];
    sint32 changed = buttons != duel.queue[(tick - 1) % INPUT_WINDOW].buttons[duel.side];
    if (duel.sent < tick && (changed || tick % INPUT_PERIOD == 0))
    {
        uint32 checksum = span_checksum(duel.sent + 1, tick);
        if (net_session_command_send(session, duel.peer, duel.match, tick, buttons, checksum) != NET_OK)
            return 0;
        duel.sent = tick;
    }
    if (tick - duel.origin > INPUT_DELAY)
    {
        due = tick - INPUT_DELAY;
        if (duel.received < due)
            return 0;
        entry = &duel.queue[due % INPUT_WINDOW];
        if (entry->end)
        {
            if (entry->end > duel.frame || span_checksum(due, entry->end) != entry->checksum[1 - duel.side])
            {
                failure = "MATCH OUT OF SYNC";
                goto leave;
            }
            uint32 completed = entry->end - 1;
            if (duel.owner != duel.token && completed && net_session_command_confirmed(session, duel.match, completed) == NET_OK)
                duel.checkpoint = completed;
        }
        memcpy(duel.buttons, entry->buttons, sizeof(duel.buttons));
    }
advance:
    duel.frame = tick;
    duel.progress = xport_frame();
    return 1;

leave:
    round_state.pause.menu_action = 3;
    game_flow_poll_frontend_reset();
    return 0;
}

static void browse(void)
{
    const char *endpoint = getenv("T3_NET_DIRECTORY");
    online_close();
    failure = NULL;
    lobby.syncing = 0;
    lobby.open = 1;
    lobby.cursor = lobby.ready = 0;
    #if defined(AP_WIN)
    sources[0] = net_session_open(&config, "lan");
    #endif
    if (!endpoint)
        endpoint = "https://xport-net.xproger.workers.dev";
    if (*endpoint)
        sources[1] = net_session_open(&config, endpoint);
    if (!sources[0] && !sources[1])
        failure = "NETWORK UNAVAILABLE";
}

static void select_source(NET_SESSION *source)
{
    session = source;
    net_session_command_receiver(session, receive_input);
}

static void collect_rooms(void)
{
    uint32 previous = rooms.count;
    rooms.count = 0;
    for (uint32 idx = 0; idx < 2; ++idx)
    {
        if (!sources[idx])
            continue;
        net_session_poll(sources[idx]);
        const NET_SESSION_VIEW *view = net_session_view(sources[idx]);
        for (uint32 i = 0; i < view->room_count; ++i)
        {
            const NET_SESSION_ROOM *room = &view->rooms[i];
            uint32 j = 0;
            while (j < rooms.count && strcmp(rooms.list[j]->directory.id, room->directory.id))
            {
                ++j;
            }
            if (j == rooms.count)
            {
                rooms.list[j] = room;
                rooms.source[j] = sources[idx];
                ++rooms.count;
            }
        }
    }
    // keep the current setting selected as rooms appear and disappear
    if (lobby.cursor >= previous + 2)
        lobby.cursor = lobby.cursor - previous + rooms.count;
    else if (lobby.cursor >= rooms.count + 2)
        lobby.cursor = rooms.count + 1;
}

static void create_room(NET_SESSION *source)
{
    NET_SESSION_SETTINGS settings;
    net_session_defaults(&settings);
    settings.maximum = 2;
    settings.score_limit = lobby.rounds;
    settings.fill_bots = settings.join_in_progress = settings.minutes = 0;
    select_source(source);
    net_session_select(session, 0, lobby.name, 0);
    lobby.creating = 1;
    lobby.request = xport_frame();
    if (net_session_create(session, lobby.room, lobby.password, &settings) != NET_OK)
    {
        lobby.creating = 0;
        if (source == sources[1] && sources[0])
            create_room(sources[0]);
        else
            failure = "CREATE FAILED";
    }
}

void online_open(void)
{
    memset(&lobby, 0, sizeof(lobby));
    membership(0);
    strcpy(lobby.name, "PLAYER");
    strcpy(lobby.room, "TEKKEN 3");
    lobby.rounds = 2;
    browse();
}

sint32 online_visible(void)
{
    return lobby.open;
}

// render only literal menu glyphs, never peer-supplied format codes
static void line(uint32 row, const char *text)
{
    char *dst = lobby.lines[row];
    for (uint32 idx = 0; idx < sizeof(lobby.lines[row]) - 1 && text[idx]; ++idx)
    {
        char ch = text[idx];
        if (ch >= 'a' && ch <= 'z')
            ch -= 'a' - 'A';
        dst[idx] = (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || strchr(" -./!:", ch) ? ch : ' ';
    }
}

enum
{
    NAME = 1,
    ROOM,
    PASSWORD,
    MESSAGE
};

static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ";
static const char *const titles[] = {"", "PLAYER NAME", "ROOM NAME", "PASSWORD", "CHAT"};

static void begin_edit(uint32 target)
{
    lobby.editing = target;
    lobby.letter = 0;
    lobby.serial = xport_text.serial;
    strcpy(lobby.draft, target == NAME ? lobby.name : target == ROOM ? lobby.room : "");
    xport_text_capture(1);
}

static void edit_text(uint32 keys, uint32 repeat)
{
    uint32 len = (uint32)strlen(lobby.draft);
    uint32 count = sizeof(alphabet) - 1;
    if (repeat & 0xF000)
    {
        if (repeat & 0x5000)
        {
            if (lobby.letter == 36)
                lobby.letter = repeat & 0x4000 ? 0 : 27;
            else if ((repeat & 0x4000) && lobby.letter >= 27)
                lobby.letter = 36;
            else if ((repeat & 0x1000) && lobby.letter < 9)
                lobby.letter = 36;
            else
                lobby.letter = repeat & 0x4000 ? lobby.letter + 9 : lobby.letter - 9;
        }
        else
            lobby.letter = (lobby.letter + (repeat & 0x2000 ? 1 : count - 1)) % count;
        sound_play_effect(0, 21612, 0);
    }
    if ((keys & CHAT) && len)
        --len;
    if ((keys & 0x40) && len < 16)
        lobby.draft[len++] = alphabet[lobby.letter];
    if (lobby.serial != xport_text.serial)
    {
        lobby.serial = xport_text.serial;
        for (uint32 idx = 0; idx <= XPORT_TEXT_LIMIT; ++idx)
        {
            uint32 erase = xport_text.erase[idx];
            len = len > erase ? len - erase : 0;
            if (!xport_text.text[idx])
                break;
            if (len < 16 && strchr("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 ", xport_text.text[idx]))
                lobby.draft[len++] = xport_text.text[idx];
        }
        if (xport_text.action == XPORT_TEXT_ACCEPT)
            keys |= 0x800;
        if (xport_text.action == XPORT_TEXT_CANCEL)
            keys |= BACK;
    }
    lobby.draft[len] = 0;
    if (keys & 0x800)
    {
        if (lobby.editing == PASSWORD)
            strcpy(lobby.password, lobby.draft);
        else if (!len)
            return;
        else if (lobby.editing == NAME)
            strcpy(lobby.name, lobby.draft);
        else if (lobby.editing == ROOM)
            strcpy(lobby.room, lobby.draft);
        else if (net_session_chat(session, lobby.draft) != NET_OK)
            return;
    }
    else if (!(keys & BACK))
        return;
    sound_play_effect(0, 19847, 0);
    lobby.editing = 0;
    xport_text_capture(0);
}

static void browser(uint32 keys, uint32 repeat)
{
    uint32 count = 6 + rooms.count;
    if (repeat & 0x5000)
    {
        lobby.cursor = (lobby.cursor + (repeat & 0x4000 ? 1 : count - 1)) % count;
        sound_play_effect(0, 21612, 0);
    }
    if (lobby.cursor >= count)
        lobby.cursor = 0;
    if (session && net_session_view(session)->busy)
        line(1, "CONNECTING");
    else if (session && *net_session_view(session)->error)
        line(1, net_session_view(session)->error);
    else
        snprintf(lobby.lines[1], 23, "%u ROOM%s", rooms.count, rooms.count == 1 ? "" : "S");
    if (lobby.cursor >= 2 && lobby.cursor < rooms.count + 2)
    {
        uint32 selected = lobby.cursor - 2;
        if (selected < lobby.top)
            lobby.top = selected;
        if (selected >= lobby.top + 5)
            lobby.top = selected - 4;
    }
    else if (lobby.cursor == count - 2)
    {
        if ((repeat & 0xA000) || (keys & ACCEPT))
        {
            lobby.rounds = (lobby.rounds + (repeat & 0x8000 ? 1 : 0)) % 3 + 1;
            sound_play_effect(0, 21612, 0);
        }
        return;
    }

    if ((session && net_session_view(session)->busy) || !(keys & ACCEPT))
        return;
    sound_play_effect(0, 19847, 0);
    if (lobby.cursor == 0)
    {
        NET_SESSION *source = sources[1];
        if (!source || (*net_session_view(source)->error && sources[0]))
            source = sources[0];
        create_room(source);
    }
    else if (lobby.cursor == 1)
    {
        session = NULL;
        for (uint32 idx = 0; idx < 2; ++idx)
        {
            if (sources[idx])
                net_session_refresh(sources[idx]);
        }
    }
    else if (lobby.cursor <= rooms.count + 1)
    {
        const NET_SESSION_ROOM *room = rooms.list[lobby.cursor - 2];
        uint32 token = !strcmp(member.id, room->directory.id) ? member.token : 0;
        if (!room->compatible || (room->directory.playing && !token) || room->directory.players >= 2)
            failure = !room->compatible ? "VERSION MISMATCH" : token ? "SLOT BUSY - REFRESH" : "ROOM FULL";
        else
        {
            select_source(rooms.source[lobby.cursor - 2]);
            if (token)
                strcpy(lobby.name, member.name);
            net_session_select(session, 0, lobby.name, 0);
            net_session_join(session, room->directory.id, room->directory.protected_room ? lobby.password : "", token);
        }
    }
    else
        begin_edit(lobby.cursor == count - 1 ? PASSWORD : lobby.cursor - rooms.count - 1);
}

static void waiting_room(const NET_SESSION_VIEW *view, uint32 keys)
{
    char text[64];
    uint32 host = view->token == view->room.directory.host;
    uint32 can_start = host && view->player_count == 2 && net_session_can_start(session);
    uint32 rounds = view->room.settings.score_limit;
    if (!rounds || rounds > 3 || view->room.settings.maximum != 2 || view->room.settings.join_in_progress || view->room.settings.fill_bots)
    {
        failure = "INVALID RULES";
        return;
    }
    snprintf(text, sizeof(text), "%.16s", view->room.directory.name);
    line(0, text);
    for (uint32 idx = 0; idx < view->player_count; ++idx)
    {
        const NET_SESSION_PLAYER *player = &view->players[idx];
        uint32 owner = player->token == view->room.directory.host;
        // keep guest consent separate from automatic owner readiness
        if (player->token == view->token && !view->room.directory.playing && !view->starting && player->ready != (sint32)(host || lobby.ready))
            net_session_select(session, 0, lobby.name, host || lobby.ready);
        snprintf(text, sizeof(text), "P%u  %.16s", owner ? 1 : 2, player->name);
        line(owner ? 1 : 2, text);
    }
    if (view->room.directory.playing || view->starting)
    {
        line(3, "SYNCING PLAYERS");
        if (!lobby.syncing)
            lobby.syncing = xport_frame();
        if (view->prepared && !duel.match)
            lobby.returning = 1;
        if (lobby.returning)
        {
            line(3, "RESTORING MATCH");
            net_session_select(session, 0, lobby.name, 1);
        }
        if (xport_frame() - lobby.syncing > (lobby.returning ? FIELD_RATE * 60 : LINK_TIMEOUT))
        {
            failure = "SYNC TIMEOUT";
            return;
        }
        if (view->match && view->seed && view->player_count == 2 && view->room.directory.playing)
        {
            if (!duel.match)
            {
                duel.side = !host;
                duel.match = view->match;
                duel.epoch = view->room.directory.epoch;
                duel.peer = view->players[view->players[0].token == view->token].token;
                duel.connection = net_session_connection(session, duel.peer);
            }
            if (net_session_loaded(session, duel.match) == NET_OK && view->prepared && duel.connection && (!lobby.returning || restore_checkpoint(view)))
                start_duel(view);
        }
        return;
    }
    lobby.syncing = 0;
    line(3, host ? "START GAME" : lobby.ready ? "CANCEL READY" : "READY");
    if (view->player_count == 2)
    {
        NET_STATS stats;
        uint32 other = view->players[view->players[0].token == view->token].token;
        if (net_session_peer_stats(session, other, &stats) == NET_OK)
            line(5, stats.relay == 0 ? "DIRECT" : stats.relay == 1 ? "RELAY" : "");
    }
    if (view->chat_count)
        line(4, view->chat[view->chat_count - 1].text);
    if (host && !can_start)
        line(6, "WAIT");
    if (keys & ACCEPT)
    {
        if (host)
        {
            if (!can_start || net_session_start(session) != NET_OK)
                return;
        }
        else if (net_session_select(session, 0, lobby.name, !lobby.ready) == NET_OK)
            lobby.ready = !lobby.ready;
        sound_play_effect(0, 19847, 0);
    }
    else if (keys & CHAT)
        begin_edit(MESSAGE);
}

// option mode uses a 36-column grid below the large title
static void menu_text(uint32 x, uint32 y, uint32 color, uint32 font, const char *text)
{
    uint8 literal[37];
    uint32 len = 0;
    while (*text && len < sizeof(literal) - 1)
    {
        uint8 ch = (uint8)*text++;
        if (ch >= 'a' && ch <= 'z')
            ch -= 'a' - 'A';
        literal[len++] = (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || strchr(" -./!:", ch) ? ch : ' ';
    }
    literal[len] = 0;
    if (len)
        text_render_native_strings((const uint8 *)"%c%f%H%V%s", color, font, x, y, literal);
}

static void title(const char *text)
{
    menu_text(184 - 13 * (uint32)strlen(text) / 2, 40, 5, 1, text);
}

static void hint(uint32 x, uint32 button, const char *text)
{
    frontend_draw_face_button(x, 420, button);
    menu_text(x + 18, 422, 6, 0, text);
}

static void menu_row(uint32 y, uint32 index, const char *name, const char *value)
{
    uint32 selected = index == lobby.cursor;
    if (selected)
    {
        line(3, name);
        frontend_menu_highlight(184, y - 3, 184, 22, 256);
    }
    menu_text(22, y, selected ? 5 : 6, 0, name);
    if (value)
        menu_text(346 - (uint32)strlen(value) * 9, y, 6, 0, value);
}

static void draw_browser(void)
{
    char count[12];
    uint32 base = rooms.count + 2;
    uint32 last = rooms.count > 5 ? rooms.count - 5 : 0;
    uint32 top = lobby.top > last ? last : lobby.top;
    line(0, "MULTIPLAYER");
    title(lobby.lines[0]);
    menu_row(87, 0, "CREATE SERVER", "VS MODE");
    menu_row(114, 1, "REFRESH", lobby.lines[1]);
    for (uint32 i = top; i < rooms.count && i < top + 5; ++i)
    {
        const NET_ROOM_INFO *room = &rooms.list[i]->directory;
        const char *status = !room->compatible ? "VERSION" : member.token && !strcmp(member.id, room->id) ? (room->players >= 2 ? "WAIT" : "REJOIN") : room->playing ? "PLAYING" : room->players >= 2 ? "FULL" : room->protected_room ? "LOCKED" : "OPEN";
        char name[17], value[17];
        snprintf(name, sizeof(name), "%.16s", room->name);
        snprintf(value, sizeof(value), "%u/2  %s", room->players, status);
        menu_row(153 + (i - top) * 26, i + 2, name, value);
    }
    if (!rooms.count)
        menu_text(121, 204, 6, 0, "NO ROOMS FOUND");
    snprintf(count, sizeof(count), "%u", lobby.rounds);
    menu_row(297, base, "PLAYER NAME", lobby.name);
    menu_row(324, base + 1, "ROOM NAME", lobby.room);
    menu_row(351, base + 2, "FIGHT COUNT", count);
    menu_row(378, base + 3, "PASSWORD", *lobby.password ? "SET" : "NONE");
    hint(274, BACK, "EXIT");
}

static void draw_editor(void)
{
    char key[2] = {0};
    uint32 len = (uint32)strlen(lobby.draft);
    line(0, titles[lobby.editing]);
    title(lobby.lines[0]);
    memset(lobby.lines[2], 0, sizeof(lobby.lines[2]));
    if (lobby.editing == PASSWORD)
        memset(lobby.lines[2], '-', len);
    else
        line(2, lobby.draft);
    menu_text(80, 105, 6, 1, lobby.lines[2]);
    if (len < 16 && (frame_clock.sampled_tick & 16))
        menu_text(80 + len * 13, 105, 5, 1, "-");
    for (uint32 i = 0; i < 36; ++i)
    {
        uint32 x = 36 + i % 9 * 36;
        uint32 y = 172 + i / 9 * 42;
        if (i == lobby.letter)
            frontend_menu_highlight(x + 4, y - 3, 18, 22, 256);
        key[0] = alphabet[i];
        menu_text(x, y, i == lobby.letter ? 5 : 6, 0, key);
    }
    if (lobby.letter == 36)
        frontend_menu_highlight(184, 337, 42, 22, 256);
    menu_text(161, 340, lobby.letter == 36 ? 5 : 6, 0, "SPACE");
    hint(22, CHAT, "ERASE");
    menu_text(130, 422, 6, 0, lobby.editing == MESSAGE ? "START SEND" : "START OK");
    hint(274, BACK, "CANCEL");
}

static void draw_lobby(const NET_SESSION_VIEW *view)
{
    char info[36];
    uint32 host = view->token == view->room.directory.host;
    uint32 syncing = view->room.directory.playing || view->starting;
    title(lobby.lines[0]);
    snprintf(info, sizeof(info), "FIGHT COUNT   %u", view->room.settings.score_limit);
    menu_text(22, 89, 6, 0, "VS MODE");
    menu_text(211, 89, 6, 0, info);
    menu_text(22, 135, host ? 5 : 6, 0, lobby.lines[1]);
    menu_text(310, 135, 6, 0, "HOST");
    menu_text(22, 162, host ? 6 : 5, 0, *lobby.lines[2] ? lobby.lines[2] : "P2  WAITING");
    for (uint32 i = 0; i < view->player_count; ++i)
    {
        const NET_SESSION_PLAYER *player = &view->players[i];
        if (player->token != view->room.directory.host)
            menu_text(301, 162, player->ready ? 6 : 0, 0, player->ready ? "READY" : " WAIT");
    }
    if (!syncing && !*lobby.lines[6])
        frontend_menu_highlight(184, 206, 184, 22, 256);
    menu_text(22, 209, syncing || *lobby.lines[6] ? 0 : 5, 0, lobby.lines[3]);
    menu_text(346 - (uint32)strlen(lobby.lines[5]) * 9, 209, 6, 0, lobby.lines[5]);
    if (!syncing)
    {
        uint32 first = view->chat_count > 5 ? view->chat_count - 5 : 0;
        for (uint32 i = first; i < view->chat_count; ++i)
        {
            const NET_SESSION_CHAT *msg = &view->chat[i];
            uint32 y = 265 + (i - first) * 27;
            snprintf(info, sizeof(info), "%.16s:", msg->name);
            menu_text(22, y, msg->author == view->token ? 5 : 6, 0, info);
            snprintf(info, sizeof(info), "%.16s", i + 1 == view->chat_count ? lobby.lines[4] : msg->text);
            menu_text(40 + (uint32)strlen(msg->name) * 9, y, 6, 0, info);
        }
        hint(22, CHAT, "CHAT");
    }
    hint(274, BACK, syncing ? "CANCEL" : "EXIT");
}

void online_draw(void)
{
    const NET_SESSION_VIEW *view = session ? net_session_view(session) : NULL;
    // two half blends leave the original title artwork at quarter brightness
    uint32 *ordering = graphics_ui_ordering_entry(0) + 1;
    uint32 cursor = work_memory.packet_cursor;
    cursor = graphics_append_native_three_word_packet(ordering, cursor, 0x62000000, 0, 0x01E00170);
    cursor = graphics_append_native_three_word_packet(ordering, cursor, 0x62000000, 0, 0x01E00170);
    work_memory.packet_cursor = graphics_append_native_draw_mode(ordering, cursor, 0);
    if (failure)
    {
        title("MULTIPLAYER");
        menu_text(184 - (uint32)strlen(failure) * 9 / 2, 222, 5, 0, failure);
        hint(274, BACK, "BACK");
    }
    else if (lobby.editing)
        draw_editor();
    else if (view && view->admitted)
        draw_lobby(view);
    else
        draw_browser();
    frontend_draw_background(5);
}

sint32 online_menu(uint32 keys, uint32 repeat)
{
    const NET_SESSION_VIEW *view;
    if (!lobby.open)
        return 0;
    SetDispMask(1);
    game_flow.timer = 0;
    memset(lobby.lines, 0, sizeof(lobby.lines));
    collect_rooms();
    if (session && lobby.creating && session == sources[1] && sources[0] && !net_session_view(session)->admitted && xport_frame() - lobby.request > FIELD_RATE * 4)
    {
        net_session_close(sources[1]);
        sources[1] = NULL;
        collect_rooms();
        create_room(sources[0]);
    }
    if (session && lobby.creating && !net_session_view(session)->busy)
    {
        lobby.creating = 0;
        if (!net_session_view(session)->admitted && session == sources[1] && sources[0])
            create_room(sources[0]);
    }
    if (failure)
    {
        line(3, failure);
        if (keys & (BACK | ACCEPT))
        {
            online_close();
            failure = NULL;
        }
        return 1;
    }
    view = session ? net_session_view(session) : NULL;
    if (!view || !view->admitted)
    {
        if (lobby.editing == MESSAGE)
        {
            xport_text_capture(0);
            lobby.editing = 0;
        }
        if (lobby.editing)
        {
            edit_text(keys, repeat);
            if (!lobby.editing)
                browser(0, 0);
        }
        else if (keys & BACK)
            online_close();
        else
            browser(keys, repeat);
        return 1;
    }
    if (member.token != view->token || strcmp(member.id, view->room.directory.id))
    {
        strcpy(member.id, view->room.directory.id);
        strcpy(member.name, lobby.name);
        member.token = view->token;
        membership(1);
    }
    if (lobby.editing && view->room.directory.playing)
    {
        xport_text_capture(0);
        lobby.editing = 0;
    }
    if (lobby.editing)
    {
        edit_text(keys, repeat);
        if (!lobby.editing)
        {
            memset(lobby.lines, 0, sizeof(lobby.lines));
            waiting_room(view, 0);
        }
    }
    else if (keys & BACK)
        browse();
    else
        waiting_room(view, keys);
    return 1;
}
#endif

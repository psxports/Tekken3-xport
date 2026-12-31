#include <string.h>

#include "game_functions.h"
#include "multiplayer.h"

static const uint8 game_save_notice[25] = "%c%f%H%VAUTO SAVE ERROR!";
static const uint8 game_store_error[] = "%c%f%H%VSAVE ERROR!";
static const uint8 game_load_error[] = "%c%f%H%VLOAD ERROR!";

typedef struct GAME_SAVE_STATE
{
    const uint8 *notice_text;
    uint8 dirty;
    uint8 notice_ticks;
} GAME_SAVE_STATE;

static GAME_SAVE_STATE game_save_state;

static uint32 game_save_error(const uint8 *message, uint32 result)
{
    game_save_state.notice_text = message;
    game_save_state.notice_ticks = 120;
    return result;
}

void game_save_reset(void)
{
    game_save_state = (GAME_SAVE_STATE){0};
}

void game_save_initialize(void)
{
    FUNCTION_MARKER(0x800B0954, "SLUS_004.02");
    VSync(0);
    game_save_reset();
}

uint32 game_save_mark_dirty(void)
{
    FUNCTION_MARKER(0x8004C390, "SLUS_004.02");
    if (multiplayer_active())
        return 1;
    game_settings_refresh_unlocks();
    game_save_state.dirty = (uint8)1;
    return 1;
}

void game_save_flush_autosave(void)
{
    FUNCTION_MARKER(0x8004C3B8, "SLUS_004.02");
    if (game_settings.auto_save && game_save_state.dirty)
    {
        if (game_save_store())
            game_save_state.notice_text = game_save_notice;
    }
    game_save_state.dirty = 0;
}

uint32 game_save_draw_notice(void)
{
    uint32 remaining;
    uint32 flags;
    uint32 color = 2;
    uint32 packet;
    uint32 *ordering_entry;
    FUNCTION_MARKER(0x8004C470, "SLUS_004.02");
    remaining = game_save_state.notice_ticks;
    if (!remaining)
        return 0;
    flags = frame_clock.sampled_tick;
    game_save_state.notice_ticks = (uint8)(remaining - 1);
    if (!(flags & 2))
        color = 10;
    text_render_native(game_save_state.notice_text, color, 1, 80, 240);
    packet = work_memory.packet_cursor;
    ordering_entry = graphics_ui_ordering_entry(28);
    work_memory.packet_cursor = scr_append_opaque_backdrop(ordering_entry, packet, 0);
    return 1;
}

uint32 game_save_load_boot(void)
{
    FUNCTION_MARKER(0x8004C370, "SLUS_004.02");
    return game_save_load();
}

uint32 game_save_load(void)
{
    uint8 data[512];
    sint32 read_bytes;
    uint32 prev;
    uint32 checksum;
    uint32 idx;
    FUNCTION_MARKER(0x8004C240, "SLUS_004.02");
    read_bytes = xport_load(data, sizeof(data));
    if (read_bytes == 0)
        return 0;
    if (read_bytes < 0)
        return game_save_error(game_load_error, 1);
    if (read_bytes != (sint32)sizeof(data))
        return game_save_error(game_load_error, 5);
    prev = data[0];
    checksum = prev;
    for (idx = 1; idx < 512; ++idx)
    {
        uint32 encoded = data[idx];
        uint32 decoded = encoded - (prev * 5 + 1);
        prev = encoded;
        checksum += decoded;
        data[idx] = decoded;
    }
    if (!(checksum & 255))
    {
        // reject saves missing the ten always-available fighters
        if (((data[1] | ((uint32)data[2] << 8)) & 0x3FF) != 0x3FF)
            return game_save_error(game_load_error, 5);
        // Reject names that cannot fit the original four-byte slots
        for (idx = 0; idx < 32; ++idx)
        {
            const uint8 *name = data + 73 + idx * 8 + 4;
            if (name[0] && name[1] && name[2] && name[3])
                return game_save_error(game_load_error, 5);
        }
        // reject survival labels outside the original portrait table
        for (idx = 22; idx < 32; ++idx)
        {
            uint32 character = (uint32)data[73 + idx * 8] | ((uint32)data[74 + idx * 8] << 8);
            if (character >= 24)
                return game_save_error(game_load_error, 5);
        }
        // reject intro settings outside the three original scenarios
        if (data[48] > 2 || data[49] > 2)
            return game_save_error(game_load_error, 5);
        // reject option indices outside their menu value tables
        if (data[21] >= 2 || data[22] >= 3 || data[23] >= 3 || data[24] >= 5 || data[25] >= 6 || data[26] >= 2 || data[27] >= 2 || data[33] >= 2 || data[34] >= 2 || data[42] >= 2)
            return game_save_error(game_load_error, 5);
        // reject costume bits without an original model variant
        if ((data[5] | ((uint32)data[6] << 8) | ((uint32)data[7] << 16) | ((uint32)data[8] << 24)) & ~0x50382u)
            return game_save_error(game_load_error, 5);
        memcpy(&game_settings, data + 1, sizeof(game_settings));
        memcpy(score_recs, data + 73, sizeof(score_recs));
    }
    else
        return game_save_error(game_load_error, 5);
    return 0;
}

uint32 game_save_store(void)
{
    uint8 data[512] = {0};
    uint32 idx;
    uint32 checksum = 0;
    uint32 prev;
    FUNCTION_MARKER(0x8004C138, "SLUS_004.02");
    memcpy(data + 1, &game_settings, sizeof(game_settings));
    memcpy(data + 73, score_recs, sizeof(score_recs));
    for (idx = 1; idx < 512; ++idx)
        checksum += data[idx];
    prev = 0 - checksum;
    data[0] = prev;
    for (idx = 1; idx < 512; ++idx)
    {
        prev = data[idx] + (prev & 255) * 5 + 1;
        data[idx] = prev;
    }
    if (xport_save(data, sizeof(data)) != 1)
        return game_save_error(game_store_error, 1);
    game_save_state.notice_ticks = 0;
    return 0;
}

#include "frame_clock.h"
#include "game_functions.h"
#include "hd.h"
#include "psx_gpu.h"
#include "psx_spu.h"

static void frame_clock_submit_ordering(const struct WORK_ORDERING_TABLE *environment, sint32 capture);

FRAME_CLOCK_STATE frame_clock;
const FRAME_CLOCK_STATE frame_clock_defaults = {0};

uint32 frame_clock_query(sint32 mode)
{
    uint32 prev;
    uint32 cur;

    FUNCTION_MARKER(0x80029924, "SLUS_004.02");
    if (mode == 1)
    {
        cur = frame_clock.tick;
        prev = frame_clock.sampled_tick;
        frame_clock.sampled_tick = cur;
        frame_clock.elapsed = cur - prev;
        return frame_clock.sampled_tick;
    }
    if (mode >= 2)
    {
        if (mode == 2)
        {
            cur = frame_clock.tick;
            return cur - frame_clock.sampled_tick;
        }
        if (mode == 3)
            return frame_clock.elapsed;
        return frame_clock.sampled_tick;
    }
    if (mode != 0)
        return frame_clock.sampled_tick;
    frame_clock.elapsed = 0;
    frame_clock.sampled_tick = frame_clock.tick;
    return 0;
}

uint32 frame_clock_is_manual(void)
{
    FUNCTION_MARKER(0x80029628, "SLUS_004.02");
    return frame_clock.auto_submit == 0;
}

uint32 frame_clock_adjust_draw_hold(uint32 inc)
{
    uint32 count;

    FUNCTION_MARKER(0x80029638, "SLUS_004.02");
    count = frame_clock.draw_hold;
    if (inc != 0)
        ++count;
    else
    {
        if (count == 0)
            return 0;
        count = frame_clock.draw_hold - 1;
    }
    frame_clock.draw_hold = count;
    return count;
}

uint32 frame_clock_set_manual(uint32 mode)
{
    FUNCTION_MARKER(0x8002960C, "SLUS_004.02");
    frame_clock.auto_submit = mode == 0;
    return 0x80090000;
}

void frame_clock_init(void)
{
    FUNCTION_MARKER(0x80029894, "SLUS_004.02");
    if (!gpu_bind_soft_reset(0x80098CB0, 0x80098CB4)) {
        game_exit(1);
        return;
    }
    frame_clock.catch_up_frame = 0;
    frame_clock.draw_hold = 0;
    frame_clock.auto_submit = 1;
}

static void frame_clock_dispatch(sint32 capture)
{
    FUNCTION_MARKER(0x80029784, "SLUS_004.02");
    ++frame_clock.tick;
    ResetGraph(1);
    if (!media_state.render_hold) {
        GsSwapDispBuff();
        image_transfer_submit();
    }
    frame_clock_submit_ordering(frame_clock.submitted_ordering, capture);
    SsSeqCalledTbyT();
    pad_update_rumble_events();
    pad_update(0);
    ++game_settings.frame_count;
}

static void frame_clock_compact_ordering(void)
{
    WORK_ORDERING_TABLE *table_header;
    uint32 *tags;
    uint32 base_link;
    uint32 link;
    uint32 first_middle;
    uint32 second_middle;
    uint32 first_link;
    uint32 second_link;
    sint32 cur;
    sint32 pending = -1;
    uint32 packet;
    uint32 expected;
    sint32 remaining;

    FUNCTION_MARKER(0x80029A28, "SLUS_004.02");
    table_header = work_memory.ordering_table;
    tags = graphics_game_ordering_entry(table_header, 0);
    base_link = gpu_packet_link((uintptr_t)tags);
    if (match_control.session.mode - 7 >= 2)
    {
        link = tags[873];
        first_middle = tags[512];
        second_middle = tags[512];
        first_link = tags[1];
        second_link = tags[1];
        tags[873] = (link & 0xFF000000) | (first_middle & 0xFFFFFF);
        tags[1] = (first_link & 0xFF000000) | (link & 0xFFFFFF);
        tags[512] = (second_middle & 0xFF000000) | (second_link & 0xFFFFFF);
    }
    table_header = work_memory.ordering_table;
    remaining = (1u << ((table_header->rank - 1) & 31));
    cur = 511;
    if (remaining > 0)
    {
        do
        {
            expected = (base_link + ((uint32)cur - 1) * 4) & 0xFFFFFF;
            packet = tags[cur];
            if ((packet & 0xFFFFFF) == expected)
            {
                if (pending < 0)
                    pending = cur;
            }
            else if (pending >= 0)
            {
                tags[pending] = packet;
                pending = -1;
            }
            --remaining;
            --cur;
        } while (remaining > 0);
    }
    table_header = work_memory.ordering_table;
    remaining = (1u << ((table_header->rank - 1) & 31));
    cur = 1023;
    pending = -1;
    if (remaining <= 0)
        return;
    do
    {
        expected = (base_link + ((uint32)cur - 1) * 4) & 0xFFFFFF;
        packet = tags[cur];
        if ((packet & 0xFFFFFF) == expected)
        {
            if (pending < 0)
                pending = cur;
        }
        else if (pending >= 0)
        {
            tags[pending] = packet;
            pending = -1;
        }
        --remaining;
        --cur;
    } while (remaining > 0);
}

void frame_clock_step(sint32 capture)
{
    FUNCTION_MARKER(0x800296C4, "SLUS_004.02");
    frame_clock.draw_hold = 0;
    frame_clock_query(1);
    if (frame_clock.auto_submit != 0)
    {
        frame_clock_compact_ordering();
        frame_clock.submitted_ordering = work_memory.ordering_table;
    }
    frame_clock_dispatch(capture);
    // advance the former wait-loop seeds once per completed field
    random_next_effect();
    simulation_random_seed = (simulation_random_seed + 1) * 69069;
}

static void frame_clock_submit_ordering(const struct WORK_ORDERING_TABLE *environment, sint32 capture)
{
    FUNCTION_MARKER(0x800817C8, "SLUS_004.02");
    sint32 automatic = frame_clock.auto_submit && !media_state.render_hold;
    uint32 rebuild_scene = automatic ? frame_clock.rebuild_scene : FRAME_REBUILD_NONE;

    hd_submit_ordering(graphics_game_ordering_tail(environment), capture, rebuild_scene,
        GsGetActiveBuff(), frame_clock.retained_ui_y);
}

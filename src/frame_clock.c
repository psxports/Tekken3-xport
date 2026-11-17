#include "frame_clock.h"
#include "game_functions.h"
#include "psx_gpu.h"
#include "psx_spu.h"

static sint32 frame_clock_timer(void);
static void frame_clock_submit_ordering(const struct WORK_ORDERING_TABLE *environment);

static const uint32 timer_targets[8] = {5031, 5296, 5561, 5826, 6091, 6356, 6620, 6885};

FRAME_CLOCK_STATE frame_clock;
const FRAME_CLOCK_STATE frame_clock_defaults = {0, 0, 0, 5031, 0, 0, 0, 0, 0};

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

static uint32 frame_clock_is_budget_expired(void)
{
    uint32 counter;
    uint32 deadline;

    FUNCTION_MARKER(0x80029674, "SLUS_004.02");
    if (frame_clock.timer_pending == 0)
        return 0;
    counter = GetRCnt(0xF2000002);
    deadline = frame_clock.timer_target - 264;
    return counter >= deadline;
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

uint32 frame_clock_has_late_frame(void)
{
    FUNCTION_MARKER(0x800295F4, "SLUS_004.02");
    return (sint32)frame_clock.completed >= 2;
}

static void frame_clock_vblank(void)
{
    FUNCTION_MARKER(0x800299E0, "SLUS_004.02");
    SetRCnt(0xF2000002, (uint16)frame_clock.timer_target, 0x1000);
    StartRCnt(0xF2000002);
    frame_clock.timer_pending = 1;
}

void frame_clock_init(void)
{
    uint32 event;
    FUNCTION_MARKER(0x80029894, "SLUS_004.02");
    if (!gpu_bind_soft_reset(0x80098CB0, 0x80098CB4)) {
        game_exit(1);
        return;
    }
    frame_clock.completed = 0;
    frame_clock.catch_up_frame = 0;
    frame_clock.draw_hold = 0;
    frame_clock.auto_submit = 1;
    EnterCriticalSectionPSX();
    event = OpenEvent(0xF2000002, 2, 0x1000, frame_clock_timer);
    frame_clock.timer_event = event;
    EnableEvent(event);
    psx_root_counter_stop(0xF2000002);
    ExitCriticalSection();
    psx_bios_vsync_callback(frame_clock_vblank);
}

static sint32 frame_clock_timer(void)
{
    uint32 frame;
    uint32 count;
    uint32 ticks;
    FUNCTION_MARKER(0x80029784, "SLUS_004.02");
    frame_clock.timer_pending = 0;
    ticks = frame_clock.tick;
    frame = frame_clock.completed;
    frame_clock.tick = ticks + 1;
    if (!frame) {
        ResetGraph(1);
        if (!media_state.render_hold) {
            GsSwapDispBuff();
            image_transfer_submit();
        }
        frame_clock_submit_ordering(frame_clock.submitted_ordering);
    }
    else if (!media_state.render_hold && !frame_clock.draw_hold) {
        ResetGraph(1);
        frame_clock_submit_ordering(frame_clock.submitted_ordering);
    }
    SsSeqCalledTbyT();
    pad_update_rumble_events();
    pad_update(frame_clock.completed ? 2 : 0);
    frame = frame_clock.completed;
    count = game_settings.frame_count;
    game_settings.frame_count = (count + 1);
    frame_clock.completed = frame + 1;
    return SetRCnt(0xF2000002, 0xFFFF, 0x2000);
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
            if (frame_clock_is_budget_expired() != 0)
                goto timed_out;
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
        if (frame_clock_is_budget_expired() != 0)
            goto timed_out;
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
    return;

timed_out:
    if (pending >= 0)
        tags[pending] = tags[cur + 1];
}

uint32 frame_clock_wait(void)
{
    uint32 seed;
    uint32 completed;

    FUNCTION_MARKER(0x800296C4, "SLUS_004.02");
    frame_clock.draw_hold = 0;
    frame_clock_query(1);
    if (frame_clock.auto_submit != 0)
    {
        frame_clock_compact_ordering();
        frame_clock.submitted_ordering = work_memory.ordering_table;
    }
    frame_clock.completed = 0;
    do
    {
        psx_native_poll_events();
        // Service timer events that became due while native presentation blocked
        psx_root_counter_poll();
        random_next_effect();
        seed = simulation_random_seed;
        completed = frame_clock.completed;
        simulation_random_seed = (seed + 1) * 69069;
    } while (completed == 0);
    frame_clock.catch_up_frame = 0;
    return 0x800B0000;
}

uint32 frame_clock_update_timer_target(void)
{
    uint32 y;
    uint32 sel;

    FUNCTION_MARKER(0x800295B8, "SLUS_004.02");
    y = (sint8)game_settings.scr_y;
    if (y >= 8)
        y = 7;
    sel = timer_targets[y];
    frame_clock.timer_target = sel;
    return 0x80090000;
}

static void frame_clock_submit_ordering(const struct WORK_ORDERING_TABLE *environment)
{
    FUNCTION_MARKER(0x800817C8, "SLUS_004.02");
    DrawOTag(graphics_game_ordering_tail(environment));
}

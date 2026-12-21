#include "resource_loading.h"
#include "game_functions.h"

typedef struct RESOURCE_LOAD
{
    uint16 file;
    RESOURCE_LOAD_REGION region;
} RESOURCE_LOAD;

typedef struct RESOURCE_LOADING_STATE
{
    uint32 cache_flush;
    RESOURCE_LOAD recs[8];
    uint8 remaining;
    uint8 idx;
    uint8 next_state;
    uint8 next_phase;
} RESOURCE_LOADING_STATE;

static RESOURCE_LOADING_STATE resource_loading;

static uint32 resource_schedule(RESOURCE_LOAD_REGION region, uint32 file);

uint32 resource_load_begin(RESOURCE_LOAD_REGION region, sint32 file)
{
    ACTOR_RESOURCE_INPUT dst = {0};
    FUNCTION_MARKER(0x800529CC, "SLUS_004.02");
    dst.address = region == RESOURCE_LOAD_MAIN ? 0x800B0548 : region == RESOURCE_LOAD_OVERLAY ? 0x800B8D58 : region == RESOURCE_LOAD_INTRO_ARCHIVE ? 0x8010BE40 : 0;
    if (file < 10)
        resource_loading.cache_flush = 1;
    resource_queue_clear();
    if ((uint32)file >= 10 && dst.address >= 0x800B0548u && dst.address < 0x80200000u)
    {
        dst.size = 0x80200000u - dst.address;
        ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
        uint8 *resource_bytes = storage.data;
        dst.data = resource_bytes + (dst.address - 0x800B0548u);
    }
    resource_queue_add_mapped(file, dst);
    resource_queue_start();
    return 0;
}

uint32 resource_load_poll(void)
{
    FUNCTION_MARKER(0x80052A70, "SLUS_004.02");
    if (resource_queue_is_busy() != 0)
        return 1;
    if (resource_loading.cache_flush != 0)
    {
        EnterCriticalSectionPSX();
        FlushCache();
        ExitCriticalSection();
        resource_loading.cache_flush = 0;
    }
    return 0;
}

uint32 resource_schedule_main(uint32 file)
{
    FUNCTION_MARKER(0x80052B88, "SLUS_004.02");
    return resource_schedule(RESOURCE_LOAD_MAIN, file);
}

static uint32 resource_schedule(RESOURCE_LOAD_REGION region, uint32 file)
{
    uint32 count;
    RESOURCE_LOAD *entry;

    FUNCTION_MARKER(0x80052BE0, "SLUS_004.02");
    count = resource_loading.remaining;
    if (count >= 8)
        return 0;
    count = resource_loading.remaining;
    entry = &resource_loading.recs[count];
    resource_loading.remaining = (uint8)(count + 1);
    entry->file = (uint16)file;
    entry->region = region;
    return 1;
}

uint32 resource_transition(uint32 state, uint32 substate)
{
    uint32 file;

    FUNCTION_MARKER(0x80052C30, "SLUS_004.02");
    if (resource_loading.remaining == 0)
    {
        game_flow.scr = ((uint16)state);
        game_flow.phase = ((uint16)substate);
        return 0;
    }
    file = resource_loading.recs[0].file;
    resource_loading.idx = 0;
    resource_prepare(file);
    frame_clock_set_manual(1);
    resource_loading.next_state = (uint8)state;
    resource_loading.next_phase = (uint8)substate;
    game_flow.scr = (uint16)1;
    game_flow.phase = (uint16)0;
    return 0x800B0000;
}

uint32 resource_prepare(uint32 file)
{
    FUNCTION_MARKER(0x80052A34, "SLUS_004.02");
    if (resource_queue_is_busy() == 0)
        music_is_stopped();
    return 0;
}

uint32 resource_schedule_overlay(uint32 file)
{
    FUNCTION_MARKER(0x80052BB4, "SLUS_004.02");
    return resource_schedule(RESOURCE_LOAD_OVERLAY, file);
}

void resource_transition_update(void)
{
    uint32 idx;
    RESOURCE_LOAD *rec;
    uint32 phase;
    uint32 remaining;
    FUNCTION_MARKER(0x80052CC4, "SLUS_004.02");
    idx = resource_loading.idx;
    phase = (sint16)game_flow.phase;
    rec = &resource_loading.recs[idx];
    switch (phase)
    {
        case 0:
            frame_clock_set_manual(0);
            game_flow.phase = (uint16)1;
            return;
        case 1:
        {
            RESOURCE_LOAD_REGION region = rec->region;
            uint32 file = rec->file;
            resource_load_begin(region, file);
            game_flow.phase = (uint16)2;
            goto phase_two;
        }
        case 2:
        phase_two:
            if (resource_load_poll())
                return;
            remaining = resource_loading.remaining - 1;
            resource_loading.remaining = (uint8)remaining;
            if (remaining & 255)
            {
                idx = resource_loading.idx + 1;
                resource_loading.idx = (uint8)idx;
                resource_prepare(rec[1].file);
            }
            game_flow.phase = (uint16)3;
            goto phase_three;
        case 3:
        phase_three:
            if (resource_loading.remaining)
            {
                game_flow.phase = (uint16)1;
                return;
            }
            goto phase_four;
        case 4:
        phase_four:
            game_flow.scr = (resource_loading.next_state);
            game_flow.phase = (resource_loading.next_phase);
            return;
        default:
            return;
    }
}

uint32 resource_load_wait_to(ACTOR_RESOURCE_INPUT dst, sint32 file, uint8 *bytes, uint32 capacity)
{
    if (file < 10)
        resource_loading.cache_flush = 1;
    resource_queue_clear();
    if (bytes)
        resource_queue_add(file, dst.address, bytes, capacity);
    else
        resource_queue_add_mapped(file, dst);
    resource_queue_start();
    while (resource_queue_is_busy())
    {
    }
    if (resource_loading.cache_flush)
    {
        EnterCriticalSectionPSX();
        FlushCache();
        ExitCriticalSection();
        resource_loading.cache_flush = 0;
    }
    return 0;
}

uint32 resource_load_wait(ACTOR_RESOURCE_INPUT dst, sint32 file)
{
    FUNCTION_MARKER(0x80052AD0, "SLUS_004.02");
    return resource_load_wait_to(dst, file, NULL, 0);
}

void resource_loading_initialize_state(void)
{
    resource_loading = (RESOURCE_LOADING_STATE){0};
}

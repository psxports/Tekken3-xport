#include "resource_cache.h"
#include "game_functions.h"

typedef struct RESOURCE_CACHE_KEYS
{
    uint16 model[2];
    uint16 stage;
} RESOURCE_CACHE_KEYS;

typedef struct RESOURCE_CACHE_STATE
{
    RESOURCE_CACHE_KEYS cur;
    RESOURCE_CACHE_KEYS requested;
} RESOURCE_CACHE_STATE;

static RESOURCE_CACHE_STATE resource_cache;

void resource_cache_invalidate_all(void)
{
    FUNCTION_MARKER(0x8006C568, "SLUS_004.02");
    resource_cache_invalidate(31);
}

void resource_cache_invalidate(uint32 flags)
{
    FUNCTION_MARKER(0x8006C588, "SLUS_004.02");
    if ((flags & 1) != 0)
        resource_cache.cur.model[0] = 0xFFFF;
    if ((flags & 2) != 0)
        resource_cache.cur.model[1] = 0xFFFF;
    if ((flags & 16) != 0)
        resource_cache.cur.stage = 0xFFFF;
    if ((flags & 12) != 0)
        actor_motion_invalidate(3);
}

void resource_cache_set_requested(uint32 stage, uint32 first_model, uint32 second_model)
{
    FUNCTION_MARKER(0x8006C618, "SLUS_004.02");
    resource_cache.requested.stage = (uint16)stage;
    resource_cache.requested.model[0] = (uint16)first_model;
    resource_cache.requested.model[1] = (uint16)second_model;
}

uint32 resource_cache_changed(uint32 component, uint32 update)
{
    uint16 *cur_key;
    const uint16 *requested_key;
    sint32 prev;
    sint32 cur;
    uint32 replacement;
    uint32 result;
    FUNCTION_MARKER(0x8006C63C, "SLUS_004.02");
    switch (component)
    {
        case 1:
            cur_key = &resource_cache.cur.model[0];
            requested_key = &resource_cache.requested.model[0];
            break;
        case 2:
            cur_key = &resource_cache.cur.model[1];
            requested_key = &resource_cache.requested.model[1];
            break;
        case 16:
            cur_key = &resource_cache.cur.stage;
            requested_key = &resource_cache.requested.stage;
            break;
        default:
            return 1;
    }
    prev = (sint16)*cur_key;
    cur = (sint16)*requested_key;
    replacement = *requested_key;
    result = prev != cur;
    if (update)
        *cur_key = replacement;
    return result;
}

void resource_cache_initialize_state(void)
{
    resource_cache = (RESOURCE_CACHE_STATE){0};
}

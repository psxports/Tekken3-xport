#include <string.h>

#include "work_memory.h"
#include "game_functions.h"
#include "psx_gpu.h"
#include "hd.h"

typedef union WORK_RESOURCE_STORAGE
{
    uint32 alignment;
    uint8 bytes[WORK_RESOURCE_STORAGE_BYTES];
} WORK_RESOURCE_STORAGE;

static WORK_RESOURCE_STORAGE resource_storage;

typedef char WORK_RESOURCE_STORAGE_LAYOUT[(sizeof(resource_storage) == WORK_RESOURCE_STORAGE_BYTES && WORK_RESOURCE_STORAGE_BYTES == PSX_DRAM_SIZE - 0xB0548u) ? 1 : -1];

typedef char WORK_SCENE_RESOURCE_LAYOUT[(WORK_SCENE_RESOURCE_OFFSET % sizeof(uint32) == 0 && WORK_SCENE_RESOURCE_OFFSET <= WORK_RESOURCE_STORAGE_BYTES && WORK_SCENE_RESOURCE_BYTES <= WORK_RESOURCE_STORAGE_BYTES - WORK_SCENE_RESOURCE_OFFSET && WORK_SELECTION_STATE_BYTES % sizeof(uint32) == 0 && WORK_SELECTION_PACKET_STRIDE % sizeof(uint32) == 0 && WORK_SELECTION_STATE_BYTES <= WORK_SCENE_RESOURCE_BYTES && WORK_SCENE_RESOURCE_OFFSET + WORK_SELECTION_STATE_BYTES + WORK_SELECTION_PACKET_STRIDE < WORK_RESOURCE_STORAGE_BYTES) ? 1 : -1];

WORK_MEMORY_STATE work_memory;
WORK_UNALLOCATED_CARRY work_unallocated_carry;

static uint32 draw_packet_storage_size(uint32 mode)
{
    FUNCTION_MARKER(0x80079964, "SLUS_004.02");
    return mode == 4 ? 0x28990 : 0x26900;
}

static uint32 configure_draw_packets(uint32 mode, uint32 work_base)
{
    uint32 buffer_idx;
    uint32 item;
    uint32 draw_words;
    uint32 auxiliary_words;

    FUNCTION_MARKER(0x800799A8, "SLUS_004.02");
    ACTOR_RESOURCE_INPUT glyph_storage = work_resource_storage_input();

    if (work_base >= glyph_storage.address && work_base - glyph_storage.address < glyph_storage.size)
    {
        uint32 glyph_offset = work_base - glyph_storage.address;
        uint32 glyph_bytes = draw_packet_storage_size(mode);

        XASSERT(glyph_bytes <= glyph_storage.size - glyph_offset);
        hd_ui_packet_write(glyph_storage.data + glyph_offset, glyph_bytes);
    }
    if (mode == 3)
    {
        for (buffer_idx = 0; buffer_idx < 2; ++buffer_idx)
        {
            for (item = 0; item < 2; ++item)
            {
                work_memory.draw_banks[buffer_idx].primary[item] = (ACTOR_RESOURCE_INPUT){NULL, work_base, 0};
                work_base += 0x7F48;
            }
            work_memory.draw_banks[buffer_idx].primary[2] = (ACTOR_RESOURCE_INPUT){NULL, work_base - 0x3FA4, 0};
            for (item = 0; item < 2; ++item)
            {
                work_memory.draw_banks[buffer_idx].auxiliary[item] = (ACTOR_RESOURCE_INPUT){NULL, work_base, 0};
                work_base += 0x5B8;
            }
            work_memory.draw_banks[buffer_idx].shared = (ACTOR_RESOURCE_INPUT){NULL, work_base, 0};
            work_memory.draw_banks[buffer_idx].auxiliary[2] = (ACTOR_RESOURCE_INPUT){NULL, work_base - 732, 0};
            work_base += 0x2A80;
        }
    }
    else
    {
        draw_words = mode == 4 ? 8669 : 8146;
        auxiliary_words = mode == 4 ? 364 : 366;
        for (buffer_idx = 0; buffer_idx < 2; ++buffer_idx)
        {
            for (item = 0; item < 2; ++item)
            {
                work_memory.draw_banks[buffer_idx].primary[item] = (ACTOR_RESOURCE_INPUT){NULL, work_base, 0};
                work_base += draw_words * 4;
            }
            work_memory.draw_banks[buffer_idx].primary[2] = (ACTOR_RESOURCE_INPUT){0};
            for (item = 0; item < 2; ++item)
            {
                work_memory.draw_banks[buffer_idx].auxiliary[item] = (ACTOR_RESOURCE_INPUT){NULL, work_base, 0};
                work_base += auxiliary_words * 4;
            }
            work_memory.draw_banks[buffer_idx].shared = (ACTOR_RESOURCE_INPUT){NULL, work_base, 0};
            work_memory.draw_banks[buffer_idx].auxiliary[2] = (ACTOR_RESOURCE_INPUT){0};
            work_base += 0x2A80;
        }
    }
    for (buffer_idx = 0; buffer_idx < 2; ++buffer_idx)
    {
        for (item = 0; item < 3; ++item)
        {
            uint32 kind;

            for (kind = 0; kind < 2; ++kind)
            {
                ACTOR_RESOURCE_INPUT *storage = kind ? &work_memory.draw_banks[buffer_idx].auxiliary[item] : &work_memory.draw_banks[buffer_idx].primary[item];

                if (storage->address >= 0x800B0548u && storage->address < 0x80200000u)
                {
                    storage->size = 0x80200000u - storage->address;
                    ACTOR_RESOURCE_INPUT root_storage = work_resource_storage_input();
                    uint8 *resource_bytes = root_storage.data;
                    storage->data = resource_bytes + (storage->address - 0x800B0548u);
                }
            }
        }
    }
    for (buffer_idx = 0; buffer_idx < 2; ++buffer_idx)
    {
        ACTOR_RESOURCE_INPUT *storage = &work_memory.draw_banks[buffer_idx].shared;

        if (storage->address >= 0x800B0548u && storage->address < 0x80200000u)
        {
            storage->size = 0x80200000u - storage->address;
            ACTOR_RESOURCE_INPUT root_storage = work_resource_storage_input();
            uint8 *resource_bytes = root_storage.data;
            storage->data = resource_bytes + (storage->address - 0x800B0548u);
        }
    }
    return 0;
}

static void allocate_work_block(uint32 *slot, uint32 size)
{
    if (size)
    {
        uint32 base = work_memory.next;
        *slot = base;
        work_memory.next = base + ((size + 3) & 0xFFFFFFFC);
    }
}

enum
{
    WORK_ACTOR_MODEL_BYTES = 0x73C0,
    WORK_ACTOR_EXTRA_BYTES = 0x4A0,
    WORK_ACTOR_PAIR_BYTES = WORK_ACTOR_MODEL_BYTES + WORK_ACTOR_EXTRA_BYTES,
    WORK_ACTOR_RESOURCE_BYTES = 2 * WORK_ACTOR_PAIR_BYTES,
    WORK_FORCE_MODEL_BYTES = WORK_ACTOR_MODEL_BYTES / 2,
    WORK_FORCE_EXTRA_BYTES = WORK_ACTOR_EXTRA_BYTES / 2,
    WORK_FORCE_THIRD_MODEL_OFFSET = WORK_ACTOR_RESOURCE_BYTES - WORK_FORCE_MODEL_BYTES,
    WORK_FORCE_THIRD_EXTRA_OFFSET = WORK_ACTOR_RESOURCE_BYTES - WORK_FORCE_EXTRA_BYTES
};

static uint32 actor_buffer_storage_size(uint32 mode)
{
    FUNCTION_MARKER(0x80079AF4, "SLUS_004.02");
    return mode == 4 ? 0 : WORK_ACTOR_RESOURCE_BYTES;
}

static void configure_actor_buffers(uint32 mode, uint32 buffer)
{
    ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
    uint32 idx;
    FUNCTION_MARKER(0x80079B30, "SLUS_004.02");
    for (idx = 0; idx < 2; ++idx)
    {
        uint32 model = buffer + idx * WORK_ACTOR_PAIR_BYTES;
        work_memory.model_buffers[idx].encoded_base = model;
        work_memory.extra_buffers[idx].encoded_base = model + WORK_ACTOR_MODEL_BYTES;
    }
    if (mode == 3)
    {
        work_memory.model_buffers[2].encoded_base = buffer + WORK_FORCE_THIRD_MODEL_OFFSET;
        work_memory.extra_buffers[2].encoded_base = buffer + WORK_FORCE_THIRD_EXTRA_OFFSET;
    }
    else
    {
        work_memory.model_buffers[2].encoded_base = 0;
        work_memory.extra_buffers[2].encoded_base = 0;
    }
    for (idx = 0; idx < 3; ++idx)
    {
        work_memory.model_buffers[idx].recs = work_memory.model_buffers[idx].encoded_base ? model_resource_recs((ACTOR_RESOURCE_INPUT){storage.data + (work_memory.model_buffers[idx].encoded_base - storage.address), work_memory.model_buffers[idx].encoded_base, storage.size - (work_memory.model_buffers[idx].encoded_base - storage.address)}, ACTOR_MODEL_RECORD_COUNT * sizeof(ACTOR_MODEL_RECORD_WIRE)) : NULL;
        work_memory.extra_buffers[idx].resource = work_memory.extra_buffers[idx].encoded_base ? auxiliary_resource_rec((ACTOR_RESOURCE_INPUT){storage.data + (work_memory.extra_buffers[idx].encoded_base - storage.address), work_memory.extra_buffers[idx].encoded_base, storage.size - (work_memory.extra_buffers[idx].encoded_base - storage.address)}, sizeof(ACTOR_AUX_RESOURCE_WIRE)) : NULL;
    }
}

static ACTOR_MODEL_RESOURCE_SOURCE work_memory_actor_model_buffer(uint32 idx)
{
    FUNCTION_MARKER(0x80079C38, "SLUS_004.02");
    return work_memory.model_buffers[idx];
}

ACTOR_AUX_RESOURCE_SOURCE work_memory_actor_extra_buffer(uint32 idx)
{
    FUNCTION_MARKER(0x80079C54, "SLUS_004.02");
    return work_memory.extra_buffers[idx];
}

uint32 work_memory_configure(uint32 mode)
{
    uint32 grid_carry_address = 0;
    FUNCTION_MARKER(0x80055884, "SLUS_004.02");
    work_memory.draw_packets = 0;
    work_memory.replay = (ACTOR_RESOURCE_INPUT){0};
    work_memory.attack_history = (ACTOR_RESOURCE_INPUT){0};
    work_memory.effects = (ACTOR_RESOURCE_INPUT){0};
    work_memory.mode_render = 0;
    work_memory.actor_render = 0;
    work_memory.animation_banks = (ACTOR_MOTION_RESOURCE_SOURCE){0};
    work_memory.mode_state = (ACTOR_RESOURCE_INPUT){0};
    work_memory.mode_state_kind = WORK_MODE_STORAGE_NONE;
    work_memory.base = (ACTOR_RESOURCE_INPUT){0};
    work_memory.base = (ACTOR_RESOURCE_INPUT){NULL, 0x800B8D58, 0};
    work_memory.next = 0x800B8D58;
    switch (mode)
    {
        case 1:
        case 2:
        case 3:
            allocate_work_block(&work_memory.draw_packets, draw_packet_storage_size(mode));
            {
                uint32 bytes = replay_reserved_storage_size();

                allocate_work_block(&work_memory.replay.address, bytes);
                work_memory.replay.size = bytes;
                if (work_memory.base.address >= 0x800B0548u && work_memory.base.address < 0x80200000u)
                {
                    work_memory.base.size = 0x80200000u - work_memory.base.address;
                    ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
                    uint32 offset = work_memory.base.address - storage.address;

                    work_memory.base.data = storage.data + offset;
                }
                ACTOR_RESOURCE_INPUT resource_storage = work_resource_storage_input();
                uint8 *resource_bytes = resource_storage.data;
                work_memory.replay.data = resource_bytes + (work_memory.replay.address - 0x800B0548u);
            }
            {
                uint32 bytes = attack_history_storage_size();

                allocate_work_block(&work_memory.attack_history.address, bytes);
                work_memory.attack_history.size = bytes;
                ACTOR_RESOURCE_INPUT resource_storage = work_resource_storage_input();
                uint8 *resource_bytes = resource_storage.data;
                work_memory.attack_history.data = resource_bytes + (work_memory.attack_history.address - 0x800B0548u);
            }
            {
                uint32 bytes = effects_reserved_storage_size();

                allocate_work_block(&work_memory.effects.address, bytes);
                work_memory.effects.size = bytes;
                ACTOR_RESOURCE_INPUT resource_storage = work_resource_storage_input();
                uint8 *resource_bytes = resource_storage.data;
                work_memory.effects.data = resource_bytes + (work_memory.effects.address - 0x800B0548u);
            }
            allocate_work_block(&grid_carry_address, stage_scene_storage_size());
            if (mode == 1)
            {
                allocate_work_block(&work_memory.mode_render, stage_render_reserved_storage_size());
                work_memory.next += stage_cfg_storage_size();
            }
            else if (mode == 2)
            {
                // preserve the original Ball packet and map reservation for later guest allocations
                work_memory.next += 0x1A40 + 0x404;
            }
            else
            {
                // Logical 02 size getters B4574 and B457C
                allocate_work_block(&work_memory.mode_render, 0x930);
                work_memory.next += 0x14C;
            }
            // preserve the following guest allocation addresses
            work_memory.next += stage_archive_storage_size();
            if (mode == 2)
            {
                // Logical 03 size getter B07A0
                allocate_work_block(&work_memory.mode_state.address, 0x1464);
                work_memory.mode_state.size = 0x1464;
                if (work_memory.mode_state.address >= 0x800B0548u && work_memory.mode_state.address < 0x80200000u && work_memory.mode_state.size <= 0x80200000u - work_memory.mode_state.address)
                {
                    ACTOR_RESOURCE_INPUT resource_storage = work_resource_storage_input();
                    uint8 *resource_bytes = resource_storage.data;
                    work_memory.mode_state.data = resource_bytes + (work_memory.mode_state.address - 0x800B0548u);
                }
                work_memory.mode_state_kind = WORK_MODE_STORAGE_BALL;
            }
            allocate_work_block(&work_memory.animation_banks.encoded_base, actor_motion_reserved_storage_size(0));
            if (mode == 3)
            {
                // Logical 02 size getter B101C
                allocate_work_block(&work_memory.mode_state.address, 0xA00);
                work_memory.mode_state.size = 0xA00;
                if (work_memory.mode_state.address >= 0x800B0548u && work_memory.mode_state.address < 0x80200000u && work_memory.mode_state.size <= 0x80200000u - work_memory.mode_state.address)
                {
                    ACTOR_RESOURCE_INPUT resource_storage = work_resource_storage_input();
                    uint8 *resource_bytes = resource_storage.data;
                    work_memory.mode_state.data = resource_bytes + (work_memory.mode_state.address - 0x800B0548u);
                }
                work_memory.mode_state_kind = WORK_MODE_STORAGE_FORCE_SCRIPT;
            }
            allocate_work_block(&work_memory.actor_render, actor_buffer_storage_size(mode));
            configure_actor_buffers(mode, work_memory.actor_render);
            break;
        case 4:
            work_memory.next = 0x801BFED4;
            work_memory.base = (ACTOR_RESOURCE_INPUT){NULL, 0x801BFED4, 0};
            allocate_work_block(&work_memory.draw_packets, draw_packet_storage_size(mode));
            // Logical 07 size getter D4218
            allocate_work_block(&grid_carry_address, 0x32E4);
            allocate_work_block(&work_memory.mode_render, stage_render_reserved_storage_size());
            work_memory.animation_banks.encoded_base = 0x800DD818;
            break;
        case 5:
            work_memory.next = 0x800D3144;
            work_memory.base = (ACTOR_RESOURCE_INPUT){NULL, 0x800D3144, 0};
            allocate_work_block(&work_memory.draw_packets, draw_packet_storage_size(mode));
            allocate_work_block(&grid_carry_address, stage_scene_storage_size());
            allocate_work_block(&work_memory.mode_render, stage_render_reserved_storage_size());
            work_memory.next += stage_cfg_storage_size();
            // preserve the following guest allocation addresses
            work_memory.next += stage_archive_storage_size();
            break;
        default:
            allocate_work_block(&work_memory.draw_packets, draw_packet_storage_size(mode));
            break;
    }
    if (!work_memory.base.data && work_memory.base.address >= 0x800B0548u && work_memory.base.address < 0x80200000u)
    {
        work_memory.base.size = 0x80200000u - work_memory.base.address;
        ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
        uint32 offset = work_memory.base.address - storage.address;

        work_memory.base.data = storage.data + offset;
    }
    if (work_memory.animation_banks.encoded_base)
    {
        ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
        uint8 *resource_bytes = storage.data;
        uint32 origin = work_memory.animation_banks.encoded_base;

        work_memory.animation_banks.header = motion_resource_header((ACTOR_MOTION_RESOURCE_HEADER_WIRE *)(resource_bytes + (origin - 0x800B0548u)));
    }
    else
    {
        work_memory.animation_banks.header = NULL;
    }
    {
        ACTOR_RESOURCE_INPUT resource_storage = work_resource_storage_input();
        uint8 *resource_bytes = resource_storage.data;
        work_memory.grid_carry = grid_carry_address ? resource_bytes + (grid_carry_address - 0x800B0548u) : work_unallocated_carry.bytes;
    }
    return configure_draw_packets(mode, work_memory.draw_packets);
}

ACTOR_RESOURCE_INPUT work_memory_get_base(void)
{
    FUNCTION_MARKER(0x800561A0, "SLUS_004.02");
    return work_memory.base;
}

uint32 draw_packets_reset_actor(uint32 idx)
{
    uint32 i;
    FUNCTION_MARKER(0x80034DB4, "SLUS_004.02");
    for (i = 0; i < 2; ++i)
    {
        work_memory.actor_primary[idx][i] = (ACTOR_PACKET_CURSOR){work_memory.draw_banks[i].primary[idx], 0};
        work_memory.actor_auxiliary[idx][i] = work_memory.draw_banks[i].auxiliary[idx];
    }
    return 0;
}

uint32 draw_packets_copy_actor_cursors(uint32 actor, ACTOR_PACKET_CURSOR *first_output, ACTOR_PACKET_CURSOR *second_output)
{
    ACTOR_PACKET_CURSOR val;
    FUNCTION_MARKER(0x80034E14, "SLUS_004.02");
    val = work_memory.actor_primary[actor][0];
    *first_output = val;
    val = work_memory.actor_primary[actor][1];
    *second_output = val;
    return val.storage.address + val.offset;
}

uint32 draw_packets_set_actor_cursors(uint32 actor, ACTOR_PACKET_CURSOR first, ACTOR_PACKET_CURSOR second)
{
    FUNCTION_MARKER(0x80034E3C, "SLUS_004.02");
    work_memory.actor_primary[actor][0] = first;
    work_memory.actor_primary[actor][1] = second;
    return 0x8009BCF8;
}

ACTOR_MODEL_RESOURCE_SOURCE work_memory_get_actor_model(uint32 idx)
{
    FUNCTION_MARKER(0x80035ED0, "SLUS_004.02");
    return work_memory.sel_models[idx];
}

uint32 work_memory_select_actor_model(uint32 side, uint32 resource)
{
    ACTOR_MODEL_RESOURCE_SOURCE val;
    FUNCTION_MARKER(0x80035E5C, "SLUS_004.02");
    side = ((sint32)side % 3);
    resource = ((sint32)resource % 3);
    val = work_memory.model_buffers[resource];
    work_memory.sel_models[side] = val;
    return val.encoded_base;
}

uint32 work_memory_bind_actor_models(void)
{
    ACTOR_MODEL_RESOURCE_SOURCE result;
    FUNCTION_MARKER(0x80035DEC, "SLUS_004.02");
    result = work_memory_actor_model_buffer(0);
    work_memory.sel_models[0] = result;
    result = work_memory_actor_model_buffer(1);
    work_memory.sel_models[1] = result;
    result = work_memory_actor_model_buffer(2);
    work_memory.sel_models[2] = result;
    return result.encoded_base;
}

void draw_packets_set_work_base(ACTOR_RESOURCE_INPUT work_base)
{
    FUNCTION_MARKER(0x80081C38, "SLUS_004.02");
    GsSetWorkBase((uint32 *)work_base.data);
}

WORK_SCENE_RESOURCE_VIEWS work_resource_scene_views(void)
{
    uint8 *bytes = resource_storage.bytes + WORK_SCENE_RESOURCE_OFFSET;
    WORK_SCENE_RESOURCE_VIEWS views;
    uint32 bank;

    views.transition = (struct UI_TRANSITION_STATE *)bytes;
    views.selection = (struct SELECTION_SCENE_STATE *)bytes;
    for (bank = 0; bank < 2; ++bank)
    {
        uint32 offset = WORK_SCENE_RESOURCE_OFFSET + WORK_SELECTION_STATE_BYTES + bank * WORK_SELECTION_PACKET_STRIDE;

        views.selection_packets[bank].words = (uint32 *)(resource_storage.bytes + offset);
        views.selection_packets[bank].size = WORK_RESOURCE_STORAGE_BYTES - offset;
    }
    return views;
}

ACTOR_RESOURCE_INPUT work_resource_storage_input(void)
{
    ACTOR_RESOURCE_INPUT input = {resource_storage.bytes, 0x800B0548u, (uint32)sizeof(resource_storage.bytes)};
    return input;
}

struct EXTRAS_BACKGROUND_STATE *work_resource_results_background(void)
{
    return (struct EXTRAS_BACKGROUND_STATE *)(resource_storage.bytes + WORK_RESULTS_BACKGROUND_OFFSET);
}

sint32 work_resource_register_packets(void)
{
    return gpu_register_packet_range_at(resource_storage.bytes, (uint32)sizeof(resource_storage.bytes), 0x000B0548u);
}

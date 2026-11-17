#include <string.h>
#include <stdlib.h>

#include "animation_resource.h"
#include "psx.h"
#include "work_memory.h"

typedef struct ANIMATION_RECORD_NODE
{
    struct ANIMATION_RECORD_NODE *next;
    ACTOR_ANIMATION_RECORD rec;
} ANIMATION_RECORD_NODE;

enum { ANIMATION_RECORD_BUCKETS = 1024 };

typedef struct MOTION_HEADER_NODE
{
    struct MOTION_HEADER_NODE *next;
    ACTOR_MOTION_RESOURCE_HEADER header;
} MOTION_HEADER_NODE;

static uint8 *animation_resource_member_address(ACTOR_ANIMATION_RECORD_WIRE *wire, uint32 offset);
static void animation_resource_bind_fields(ACTOR_ANIMATION_RECORD *record);

static MOTION_HEADER_NODE *motion_header_nodes;
static ANIMATION_RECORD_NODE *animation_rec_buckets[ANIMATION_RECORD_BUCKETS];
static uint8 animation_rec_cleanup_registered;

static void animation_resource_release(void)
{
    uint32 bucket;

    for (bucket = 0; bucket < ANIMATION_RECORD_BUCKETS; ++bucket) {
        while (animation_rec_buckets[bucket]) {
            ANIMATION_RECORD_NODE *node = animation_rec_buckets[bucket];

            animation_rec_buckets[bucket] = node->next;
            free(node);
        }
    }
    while (motion_header_nodes) {
        MOTION_HEADER_NODE *node = motion_header_nodes;

        motion_header_nodes = node->next;
        free(node);
    }
}

ACTOR_ANIMATION_RECORD *animation_resource_rec(ACTOR_RESOURCE_INPUT input)
{
    ACTOR_ANIMATION_RECORD_WIRE *wire;
    uint32 bucket;
    ANIMATION_RECORD_NODE *node;

    XASSERT(input.data != NULL && input.size >= sizeof(*wire));
    wire = (ACTOR_ANIMATION_RECORD_WIRE *)input.data;
    bucket = (uint32)(((uintptr_t)wire >> 3) & (ANIMATION_RECORD_BUCKETS - 1u));
    node = animation_rec_buckets[bucket];

    while (node && node->rec.wire != wire)
        node = node->next;
    if (node)
        return &node->rec;
    if (!animation_rec_cleanup_registered) {
        if (atexit(animation_resource_release) != 0)
            abort();
        animation_rec_cleanup_registered = 1;
    }
    node = malloc(sizeof(*node));
    if (!node)
        abort();
    node->rec.wire = wire;
    animation_resource_bind_fields(&node->rec);
    node->next = animation_rec_buckets[bucket];
    animation_rec_buckets[bucket] = node;
    return &node->rec;
}

ACTOR_MOTION_RESOURCE_HEADER *motion_resource_header(ACTOR_MOTION_RESOURCE_HEADER_WIRE *wire)
{
    MOTION_HEADER_NODE *node = motion_header_nodes;

    while (node && node->header.wire != wire)
        node = node->next;
    if (node)
        return &node->header;
    if (!animation_rec_cleanup_registered) {
        if (atexit(animation_resource_release) != 0)
            abort();
        animation_rec_cleanup_registered = 1;
    }
    node = malloc(sizeof(*node));
    if (!node)
        abort();
    node->header.wire = wire;
    node->next = motion_header_nodes;
    motion_header_nodes = node;
    return &node->header;
}

ACTOR_RESOURCE_INPUT motion_resource_section_input(ACTOR_MOTION_RESOURCE_SOURCE src, enum ACTOR_MOTION_RESOURCE_SECTION section)
{
    const uint32 wire_begin = 0x800B0548u;
    const uint32 wire_end = 0x80000000u + PSX_DRAM_SIZE;
    uint32 address = src.header->wire->sections[section];
    ACTOR_RESOURCE_INPUT input = {NULL, address, 0};

    if (src.encoded_base >= wire_begin &&
        src.encoded_base <= wire_end - sizeof(*src.header->wire) &&
        address >= wire_begin && address <= wire_end) {
        uint8 *shared = (uint8 *)src.header->wire - (src.encoded_base - wire_begin);

        input.data = shared + (address - wire_begin);
        input.size = wire_end - address;
    } else {
        ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
        uint8 *resource_bytes = storage.data;
        uint32 physical = address & 0x1FFFFFFFu;
        uint32 seg = address >> 29;
        uint32 pos = address & (PSX_DRAM_SIZE - 1u);

        if (resource_bytes && physical < 0x00800000u &&
            (seg == 4 || seg == 5 || (seg == 0 && physical < PSX_DRAM_SIZE)) &&
            pos >= 0xB0548u) {
            input.data = resource_bytes + (pos - 0xB0548u);
            input.size = PSX_DRAM_SIZE - pos;
        }
    }
    {
        uint32 physical = address & 0x1FFFFFFFu;
        uint32 seg = address >> 29;
        uint32 pos = address & (PSX_DRAM_SIZE - 1u);

        if ((physical < PSX_DRAM_SIZE || ((seg == 4 || seg == 5) && physical < 0x00800000u)) &&
            pos < sizeof(work_unallocated_carry)) {
            input.data = work_unallocated_carry.bytes + pos;
            input.size = (uint32)sizeof(work_unallocated_carry) - pos;
        }
    }
    return input;
}

ACTOR_RESOURCE_INPUT animation_resource_payload_input(const ACTOR_ANIMATION_REFERENCE *src, uint32 payload_address)
{
    const uint32 wire_begin = 0x800B0548u;
    const uint32 wire_end = 0x80000000u + PSX_DRAM_SIZE;
    ACTOR_RESOURCE_INPUT input = {NULL, payload_address, 0};
    uint32 payload_physical = payload_address & 0x1FFFFFFFu;
    uint32 payload_seg = payload_address >> 29;
    uint32 payload_pos = payload_address & (PSX_DRAM_SIZE - 1u);

    if (src->val.rec && src->val.encoded >= wire_begin &&
        src->val.encoded <= wire_end - sizeof(*src->val.rec->wire) &&
        payload_address >= wire_begin && payload_address <= wire_end) {
        uint8 *shared = (uint8 *)src->val.rec->wire - (src->val.encoded - wire_begin);

        input.data = shared + (payload_address - wire_begin);
        input.size = wire_end - payload_address;
    } else if ((payload_physical < PSX_DRAM_SIZE ||
        ((payload_seg == 4 || payload_seg == 5) && payload_physical < 0x00800000u)) &&
        payload_pos >= (wire_begin & (PSX_DRAM_SIZE - 1u))) {
        ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();

        if (storage.data && storage.address >= wire_begin && storage.address < wire_end &&
            storage.size >= wire_end - storage.address) {
            uint8 *shared = storage.data - (storage.address - wire_begin);

            input.data = shared + (payload_pos - (wire_begin & (PSX_DRAM_SIZE - 1u)));
            input.size = PSX_DRAM_SIZE - payload_pos;
        }
    }
    {
        uint32 physical = payload_address & 0x1FFFFFFFu;
        uint32 seg = payload_address >> 29;
        uint32 pos = payload_address & (PSX_DRAM_SIZE - 1u);

        if ((physical < PSX_DRAM_SIZE || ((seg == 4 || seg == 5) && physical < 0x00800000u)) &&
            pos < sizeof(work_unallocated_carry)) {
            input.data = work_unallocated_carry.bytes + pos;
            input.size = (uint32)sizeof(work_unallocated_carry) - pos;
        }
    }
    return input;
}

const ACTOR_ANIMATION_RECORD_WIRE *animation_resource_rec_view(ACTOR_RESOURCE_INPUT input)
{
    if (input.data && ((uintptr_t)input.data & 3u) == 0 &&
        input.size >= sizeof(ACTOR_ANIMATION_RECORD_WIRE))
        return (const ACTOR_ANIMATION_RECORD_WIRE *)input.data;
    return NULL;
}

ACTOR_MOTION_SECTION_VIEW motion_animation_section_view(ACTOR_RESOURCE_INPUT input, uint32 required_bytes)
{
    XASSERT(input.data != NULL && input.size >= required_bytes);
    return (ACTOR_MOTION_SECTION_VIEW){input};
}

uint32 motion_animation_table_entry(ACTOR_MOTION_SECTION_VIEW view, uint32 idx)
{
    size_t offset = (size_t)idx * sizeof(uint32);
    uint32 val;

    XASSERT(view.input.data != NULL && offset <= view.input.size && sizeof(val) <= view.input.size - offset);
    memcpy(&val, view.input.data + offset, sizeof(val));
    return val;
}

void motion_animation_table_store(ACTOR_MOTION_SECTION_VIEW view, uint32 idx, uint32 val)
{
    size_t offset = (size_t)idx * sizeof(val);

    XASSERT(view.input.data != NULL && offset <= view.input.size && sizeof(val) <= view.input.size - offset);
    memcpy(view.input.data + offset, &val, sizeof(val));
}

uint16 motion_animation_missing_mask(ACTOR_MOTION_SECTION_VIEW view, uint32 idx)
{
    size_t offset = (size_t)idx * sizeof(uint16);
    uint16 val;

    XASSERT(view.input.data != NULL && offset <= view.input.size && sizeof(val) <= view.input.size - offset);
    memcpy(&val, view.input.data + offset, sizeof(val));
    return val;
}

static uint32 motion_animation_relocation_layout(enum ACTOR_MOTION_RELOCATION_FIELD field, uint32 *width)
{
    switch (field) {
    case MOTION_RELOC_POSE:
        *width = sizeof(uint32); return offsetof(ACTOR_ANIMATION_RECORD_WIRE, pose);
    case MOTION_RELOC_COMMANDS:
        *width = sizeof(uint32); return offsetof(ACTOR_ANIMATION_RECORD_WIRE, commands);
    case MOTION_RELOC_POSE_FRAMES:
        *width = sizeof(uint8); return offsetof(ACTOR_ANIMATION_RECORD_WIRE, pose_frames);
    case MOTION_RELOC_SPECIAL_SCRIPT:
        *width = sizeof(uint32); return offsetof(ACTOR_ANIMATION_RECORD_WIRE, special_script);
    case MOTION_RELOC_FRAME_EVENTS:
        *width = sizeof(uint32); return offsetof(ACTOR_ANIMATION_RECORD_WIRE, frame_events);
    case MOTION_RELOC_HALFWORD_EVENTS:
        *width = sizeof(uint32); return offsetof(ACTOR_ANIMATION_RECORD_WIRE, halfword_events);
    case MOTION_RELOC_COMMAND_DELAY:
        *width = sizeof(sint16); return offsetof(ACTOR_ANIMATION_RECORD_WIRE, command_delay);
    default:
        abort();
    }
}

uint32 motion_animation_relocation_field(ACTOR_MOTION_SECTION_VIEW view, enum ACTOR_MOTION_RELOCATION_FIELD field)
{
    uint32 width;
    uint32 offset = motion_animation_relocation_layout(field, &width);
    uint32 val = 0;

    XASSERT(view.input.data != NULL && offset <= view.input.size && width <= view.input.size - offset);
    memcpy(&val, view.input.data + offset, width);
    return field == MOTION_RELOC_COMMAND_DELAY ? (uint32)(sint32)(sint16)val : val;
}

void motion_animation_relocation_store(ACTOR_MOTION_SECTION_VIEW view, enum ACTOR_MOTION_RELOCATION_FIELD field, uint32 val)
{
    uint32 width;
    uint32 offset = motion_animation_relocation_layout(field, &width);

    XASSERT(view.input.data != NULL && offset <= view.input.size && width <= view.input.size - offset);
    memcpy(view.input.data + offset, &val, width);
}

uint8 motion_animation_pose_frame(ACTOR_RESOURCE_INPUT input, uint32 pointer)
{
    uint32 offset = pointer - input.address;

    XASSERT(input.data != NULL && offset < input.size);
    return input.data[offset];
}

static uint8 *animation_resource_member_address(ACTOR_ANIMATION_RECORD_WIRE *wire, uint32 offset)
{
    return (uint8 *)wire + offset;
}

static void animation_resource_bind_fields(ACTOR_ANIMATION_RECORD *rec)
{
    rec->fields.pose = (uint32 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, pose));
    rec->fields.action_flags = (uint32 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, action_flags));
    rec->fields.action_attributes = (uint32 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, action_attributes));
    rec->fields.commands = (uint32 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, commands));
    rec->fields.action_id = (uint16 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, action_id));
    rec->fields.turn_delta = (uint16 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, turn_delta));
    rec->fields.command_delay = (sint16 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, command_delay));
    rec->fields.airborne_step = (uint16 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, airborne_step));
    rec->fields.pose_frames = (uint8 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, pose_frames));
    rec->fields.secondary_kind = (uint8 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, secondary_kind));
    rec->fields.airborne_last_frame = (uint8 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, airborne_last_frame));
    rec->fields.reaction_frames = (uint8 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, reaction_frames));
    rec->fields.halfword_events = (uint32 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, halfword_events));
    rec->fields.frame_events = (uint32 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, frame_events));
    rec->fields.flags = (uint32 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, flags));
    rec->fields.special_script = (uint32 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, special_script));
    rec->fields.metadata_type = (uint8 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, metadata_type));
    rec->fields.attack_first_frame = (uint8 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, attack_first_frame));
    rec->fields.attack_last_frame = (uint8 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, attack_last_frame));
    rec->fields.metadata_flags = (uint8 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, metadata_flags));
    rec->fields.contact_shape_flags = (uint16 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, contact_shape_flags));
    rec->fields.partner_motion_key = (uint16 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, partner_motion_key));
    rec->fields.contact_limit_idx = (uint16 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, contact_limit_idx));
    rec->fields.contact_limit_aux = (uint16 *)animation_resource_member_address(
        rec->wire, offsetof(ACTOR_ANIMATION_RECORD_WIRE, contact_limit_aux));
}

#include <string.h>
#include <stdlib.h>

#include "model_resource.h"
#include "psx.h"
#include "work_memory.h"

typedef struct ACTOR_MODEL_RESOURCE
{
    struct ACTOR_MODEL_RESOURCE *next;
    uint8 *wire;
    uint32 address;
    uint32 bytes;
    ACTOR_MODEL_RECORD recs[ACTOR_MODEL_RECORD_COUNT];
} ACTOR_MODEL_RESOURCE;

typedef struct ACTOR_AUX_STORAGE
{
    struct ACTOR_AUX_STORAGE *next;
    uint8 *wire;
    uint32 address;
    uint32 bytes;
    ACTOR_AUX_RESOURCE rec;
} ACTOR_AUX_STORAGE;

static uint8 *model_resource_member_address(uint8 *wire, uint32 offset);
static void model_resource_bind_fields(ACTOR_MODEL_RECORD *record);
static void auxiliary_resource_bind_fields(ACTOR_AUX_RESOURCE *record);

static ACTOR_AUX_STORAGE *auxiliary_rec_blocks;
static ACTOR_MODEL_RESOURCE *model_rec_blocks;
static uint8 model_rec_cleanup_registered;

static void model_resource_release(void)
{
    while (model_rec_blocks) {
        ACTOR_MODEL_RESOURCE *block = model_rec_blocks;
        model_rec_blocks = block->next;
        free(block);
    }
    while (auxiliary_rec_blocks) {
        ACTOR_AUX_STORAGE *block = auxiliary_rec_blocks;

        auxiliary_rec_blocks = block->next;
        free(block);
    }
}

ACTOR_MODEL_RECORD *model_resource_recs(ACTOR_RESOURCE_INPUT input, uint32 bytes)
{
    uint32 address = input.address;
    uint8 *wire_recs = input.data;
    ACTOR_MODEL_RESOURCE *block = model_rec_blocks;
    uint32 created = 0;
    uint32 idx;

    XASSERT(input.data != NULL && input.size >= ACTOR_MODEL_RECORD_COUNT * sizeof(ACTOR_MODEL_RECORD_WIRE));

    while (block && block->wire != wire_recs)
        block = block->next;
    if (!block) {
        if (!model_rec_cleanup_registered) {
            if (atexit(model_resource_release) != 0)
                abort();
            model_rec_cleanup_registered = 1;
        }
        block = malloc(sizeof(*block));
        if (!block)
            abort();
        block->wire = wire_recs;
        for (idx = 0; idx < ACTOR_MODEL_RECORD_COUNT; ++idx) {
            block->recs[idx].resource = block;
            block->recs[idx].wire = (ACTOR_MODEL_RECORD_WIRE *)(block->wire +
                idx * sizeof(ACTOR_MODEL_RECORD_WIRE));
            model_resource_bind_fields(&block->recs[idx]);
        }
        created = 1;
    }
    block->address = address;
    block->bytes = bytes;
    if (created) {
        block->next = model_rec_blocks;
        model_rec_blocks = block;
    }
    return block->recs;
}

uint8 *model_resource_load_bytes(ACTOR_MODEL_RESOURCE_SOURCE src, uint32 bytes)
{
    const uint32 dram_begin = 0x80000000u;
    const uint32 dram_end = dram_begin + PSX_DRAM_SIZE;

    if (!src.recs || src.encoded_base < dram_begin ||
        src.encoded_base >= dram_end || bytes > dram_end - src.encoded_base)
        return NULL;
    src.recs[0].resource->address = src.encoded_base;
    src.recs[0].resource->bytes = bytes;
    if (src.encoded_base < 0x800B0548u && bytes > 0x800B0548u - src.encoded_base)
        return NULL;
    return src.recs[0].resource->wire;
}

ACTOR_RESOURCE_INPUT model_resource_stream_input(const ACTOR_MODEL_RECORD *rec, ACTOR_MODEL_STREAM stream)
{
    if (!rec)
        return (ACTOR_RESOURCE_INPUT){work_unallocated_carry.bytes, 0, sizeof(work_unallocated_carry)};
    const ACTOR_MODEL_RESOURCE *resource = rec->resource;
    uint32 address = model_resource_field(rec, streams.word[stream]);
    uint32 offset = address - resource->address;
    ACTOR_RESOURCE_INPUT result = {NULL, address, 0};

    ACTOR_RESOURCE_INPUT common = work_resource_storage_input();
    uint8 *shared = common.data;

    if (shared && resource->address >= 0x800B0548u &&
        resource->address <= 0x80200000u - (ACTOR_MODEL_RECORD_COUNT * sizeof(ACTOR_MODEL_RECORD_WIRE)) &&
        resource->wire == shared + (resource->address - 0x800B0548u) &&
        address >= 0x800B0548u && address < 0x80200000u) {
        result.data = shared + (address - 0x800B0548u);
        result.size = 0x80200000u - address;
    } else if (resource->address >= 0x80000000u &&
        resource->address < 0x80000000u + PSX_DRAM_SIZE &&
        resource->bytes <= 0x80000000u + PSX_DRAM_SIZE - resource->address &&
        offset <= resource->bytes) {
        result.data = resource->wire + offset;
        result.size = resource->bytes - offset;
    }
    return result;
}

ACTOR_AUX_RESOURCE *auxiliary_resource_rec(ACTOR_RESOURCE_INPUT input, uint32 bytes)
{
    uint32 address = input.address;
    uint8 *wire = input.data;
    ACTOR_AUX_STORAGE *block = auxiliary_rec_blocks;
    uint32 created = 0;

    XASSERT(input.data != NULL && input.size >= sizeof(ACTOR_AUX_RESOURCE_WIRE));

    while (block && block->wire != wire)
        block = block->next;
    if (!block) {
        if (!model_rec_cleanup_registered) {
            if (atexit(model_resource_release) != 0)
                abort();
            model_rec_cleanup_registered = 1;
        }
        block = malloc(sizeof(*block));
        if (!block)
            abort();
        block->wire = wire;
        block->rec.wire = (ACTOR_AUX_RESOURCE_WIRE *)wire;
        block->rec.storage = block;
        auxiliary_resource_bind_fields(&block->rec);
        created = 1;
    }
    block->address = address;
    block->bytes = bytes;
    if (created) {
        block->next = auxiliary_rec_blocks;
        auxiliary_rec_blocks = block;
    }
    return &block->rec;
}

static uint8 *auxiliary_resource_load_bytes(ACTOR_AUX_RESOURCE_SOURCE src, uint32 bytes)
{
    const uint32 dram_begin = 0x80000000u;
    const uint32 dram_end = dram_begin + PSX_DRAM_SIZE;

    if (!src.resource || src.encoded_base < dram_begin ||
        src.encoded_base >= dram_end || bytes > dram_end - src.encoded_base)
        return NULL;
    src.resource->storage->address = src.encoded_base;
    src.resource->storage->bytes = bytes;
    return src.resource->storage->wire;
}

ACTOR_RESOURCE_INPUT auxiliary_resource_input(const ACTOR_AUX_RESOURCE *resource, ACTOR_AUX_STREAM_KIND kind, uint32 idx)
{
    const ACTOR_AUX_STORAGE *storage = resource->storage;
    uint32 address = kind == ACTOR_AUX_TOPOLOGY ? auxiliary_resource_field(resource, topology) :
        kind == ACTOR_AUX_PACKETS ? auxiliary_resource_field(resource, packet_banks[idx]) : auxiliary_resource_field(resource, vertex_streams[idx]);
    uint32 offset = address - storage->address;
    ACTOR_RESOURCE_INPUT result = {NULL, address, 0};

    if (kind == ACTOR_AUX_PACKETS) {
        const uint32 pool_begin = 0x800B0548u;
        const uint32 pool_end = 0x80200000u;

        if (storage->address >= pool_begin &&
            storage->address <= pool_end - sizeof(ACTOR_AUX_RESOURCE_WIRE) &&
            address >= pool_begin && address < pool_end) {
            result.data = storage->wire - (storage->address - pool_begin) + (address - pool_begin);
            result.size = pool_end - address;
        }
        return result;
    }
    ACTOR_RESOURCE_INPUT common = work_resource_storage_input();
    uint8 *shared = common.data;

    if (shared && storage->address >= 0x800B0548u &&
        storage->address <= 0x80200000u - (sizeof(ACTOR_AUX_RESOURCE_WIRE)) &&
        storage->wire == shared + (storage->address - 0x800B0548u) &&
        address >= 0x800B0548u && address < 0x80200000u) {
        result.data = shared + (address - 0x800B0548u);
        result.size = 0x80200000u - address;
    } else if (storage->address >= 0x80000000u &&
        storage->address < 0x80000000u + PSX_DRAM_SIZE &&
        storage->bytes <= 0x80000000u + PSX_DRAM_SIZE - storage->address &&
        offset <= storage->bytes) {
        result.data = storage->wire + offset;
        result.size = storage->bytes - offset;
    }
    return result;
}

static uint8 *model_resource_member_address(uint8 *wire, uint32 offset)
{
    return wire + offset;
}

static void model_resource_bind_fields(ACTOR_MODEL_RECORD *rec)
{
    uint32 idx;

    for (idx = 0; idx < 4; ++idx)
        rec->fields.metadata[idx] = (uint32 *)model_resource_member_address(
            (uint8 *)rec->wire, offsetof(ACTOR_MODEL_RECORD_WIRE, metadata) + idx * sizeof(uint32));
    for (idx = 0; idx < 5; ++idx)
        rec->fields.streams.word[idx] = (uint32 *)model_resource_member_address(
            (uint8 *)rec->wire, offsetof(ACTOR_MODEL_RECORD_WIRE, streams) + idx * sizeof(uint32));
    for (idx = 0; idx < 3; ++idx)
        rec->fields.bind_translation[idx] = (uint32 *)model_resource_member_address(
            (uint8 *)rec->wire, offsetof(ACTOR_MODEL_RECORD_WIRE, bind_translation) + idx * sizeof(uint32));
    rec->fields.parent = (sint32 *)model_resource_member_address(
        (uint8 *)rec->wire, offsetof(ACTOR_MODEL_RECORD_WIRE, parent));
    rec->fields.metadata_tail = (uint32 *)model_resource_member_address(
        (uint8 *)rec->wire, offsetof(ACTOR_MODEL_RECORD_WIRE, metadata_tail));
}

static void auxiliary_resource_bind_fields(ACTOR_AUX_RESOURCE *rec)
{
    uint32 idx;

    for (idx = 0; idx < 2; ++idx)
        rec->fields.packet_banks[idx] = (uint32 *)model_resource_member_address(
            (uint8 *)rec->wire, offsetof(ACTOR_AUX_RESOURCE_WIRE, packet_banks) + idx * sizeof(uint32));
    rec->fields.topology = (uint32 *)model_resource_member_address(
        (uint8 *)rec->wire, offsetof(ACTOR_AUX_RESOURCE_WIRE, topology));
    rec->fields.triangle_count = (uint32 *)model_resource_member_address(
        (uint8 *)rec->wire, offsetof(ACTOR_AUX_RESOURCE_WIRE, triangle_count));
    rec->fields.quad_count = (uint32 *)model_resource_member_address(
        (uint8 *)rec->wire, offsetof(ACTOR_AUX_RESOURCE_WIRE, quad_count));
    for (idx = 0; idx < 18; ++idx)
        rec->fields.vertex_streams[idx] = (uint32 *)model_resource_member_address(
            (uint8 *)rec->wire, offsetof(ACTOR_AUX_RESOURCE_WIRE, vertex_streams) + idx * sizeof(uint32));
}

ACTOR_MODEL_STREAM_VIEWS model_resource_stream_view(const ACTOR_MODEL_RECORD *rec)
{
    ACTOR_MODEL_STREAM_VIEWS view;
    uint32 *words;
    uint32 idx;

    if (rec)
        return rec->fields.streams;
    words = work_unallocated_carry.model_stream_words;
    for (idx = 0; idx < 5; ++idx)
        view.word[idx] = words + idx;
    return view;
}

void auxiliary_resource_copy_payload(ACTOR_AUX_RESOURCE_SOURCE output, const uint8 *src, uint32 bytes)
{
    uint8 *dst = auxiliary_resource_load_bytes(output, bytes);
    uint32 offset;

    XASSERT(dst != NULL);
    for (offset = 0; offset < bytes; offset += sizeof(uint32)) {
        uint32 val;

        memcpy(&val, src + offset, sizeof(val));
        memcpy(dst + offset, &val, sizeof(val));
    }
}

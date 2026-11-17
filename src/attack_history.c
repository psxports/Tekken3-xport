#include "attack_history.h"
#include "game_functions.h"

typedef struct ATTACK_HISTORY_RECORD
{
    uint32 pos[3];
    uint32 reserved;
    uint16 parameter[3];
    uint16 type;
    uint16 mode;
    uint16 kind;
} ATTACK_HISTORY_RECORD;

typedef struct ATTACK_HISTORY_FRAME
{
    uint32 first_rec_link;
    uint32 count;
} ATTACK_HISTORY_FRAME;

typedef char ATTACK_HISTORY_RECORD_LAYOUT[
    (sizeof(ATTACK_HISTORY_RECORD) == 28 && offsetof(ATTACK_HISTORY_RECORD, parameter) == 16 &&
     offsetof(ATTACK_HISTORY_RECORD, type) == 22 && offsetof(ATTACK_HISTORY_RECORD, kind) == 26) ? 1 : -1];

enum {
    ATTACK_HISTORY_FRAME_COUNT = 300,
    ATTACK_HISTORY_RECORD_COUNT = 64,
    ATTACK_HISTORY_WIRE_FRAME_BYTES = 8
};

typedef struct ATTACK_HISTORY_ARENA
{
    ATTACK_HISTORY_FRAME frames[ATTACK_HISTORY_FRAME_COUNT];
    ATTACK_HISTORY_RECORD recs[ATTACK_HISTORY_RECORD_COUNT];
} ATTACK_HISTORY_ARENA;

typedef char ATTACK_HISTORY_WIRE_ARENA_LAYOUT[
    ATTACK_HISTORY_FRAME_COUNT * ATTACK_HISTORY_WIRE_FRAME_BYTES +
    ATTACK_HISTORY_RECORD_COUNT * sizeof(ATTACK_HISTORY_RECORD) == ATTACK_HISTORY_ARENA_BYTES ? 1 : -1];

typedef char ATTACK_HISTORY_LIVE_STORAGE_LAYOUT[
    (sizeof(ATTACK_HISTORY_FRAME) == ATTACK_HISTORY_WIRE_FRAME_BYTES &&
     offsetof(ATTACK_HISTORY_FRAME, count) == 4 &&
     offsetof(ATTACK_HISTORY_ARENA, recs) == ATTACK_HISTORY_FRAME_COUNT * ATTACK_HISTORY_WIRE_FRAME_BYTES &&
     sizeof(ATTACK_HISTORY_ARENA) == ATTACK_HISTORY_ARENA_BYTES) ? 1 : -1];

ATTACK_HISTORY_STATE attack_history;

static ATTACK_HISTORY_RECORD *attack_history_first_rec(const ATTACK_HISTORY_FRAME *frame)
{
    uint32 origin = work_memory.attack_history.address + ATTACK_HISTORY_FRAME_COUNT * ATTACK_HISTORY_WIRE_FRAME_BYTES;
    uint32 relative = frame->first_rec_link - origin;

    if (work_memory.attack_history.address &&
        relative < ATTACK_HISTORY_RECORD_COUNT * sizeof(ATTACK_HISTORY_RECORD) &&
        relative % sizeof(ATTACK_HISTORY_RECORD) == 0)
        return &((ATTACK_HISTORY_ARENA *)work_memory.attack_history.data)->recs[relative / sizeof(ATTACK_HISTORY_RECORD)];
    return NULL;
}

static ATTACK_HISTORY_FRAME *attack_history_frame_at(uint32 idx)
{
    return &((ATTACK_HISTORY_ARENA *)work_memory.attack_history.data)->frames[idx];
}

static ATTACK_HISTORY_RECORD *attack_history_rec_at(uint32 idx)
{
    return &((ATTACK_HISTORY_ARENA *)work_memory.attack_history.data)->recs[idx];
}

uint32 attack_history_storage_size(void)
{
    FUNCTION_MARKER(0x8004A404, "SLUS_004.02");
    return ATTACK_HISTORY_ARENA_BYTES;
}

void attack_history_reset(void)
{
    ATTACK_HISTORY_FRAME *frame;
    FUNCTION_MARKER(0x8004A40C, "SLUS_004.02");
    attack_history.recording = 1;
    attack_history.next_frame = 0;
    attack_history.next_rec = 0;
    attack_history.attempt_count = 0;
    frame = attack_history_frame_at(0);
    frame->count = 0;
    frame->first_rec_link = work_memory.attack_history.address + ATTACK_HISTORY_FRAME_COUNT * ATTACK_HISTORY_WIRE_FRAME_BYTES;
}

static void attack_history_append(uint32 mode, uint32 kind, const uint32 *payload, uint32 rec_type)
{
    uint32 result;
    uint32 count;
    ATTACK_HISTORY_FRAME *frame;
    ATTACK_HISTORY_RECORD *node;
    uint32 next;
    FUNCTION_MARKER(0x8004A468, "SLUS_004.02");
    result = attack_history.recording;
    if (!result)
        return;
    count = attack_history.attempt_count + 1;
    attack_history.attempt_count = count;
    if ((sint32)count >= 65)
        return;
    frame = attack_history_frame_at(attack_history.next_frame);
    count = frame->count;
    node = attack_history_rec_at(attack_history.next_rec);
    frame->count = count + 1;
    node->type = (uint16)rec_type;
    if (rec_type == 0) {
        uint32 tail;
        if (!payload && (uint16)kind == 0x82) {
            /* This replay operation consumes only the actor slot */
            node->mode = (uint16)mode;
            node->kind = (uint16)kind;
        } else {
            node->pos[0] = payload[0];
            node->pos[1] = payload[1];
            node->pos[2] = payload[2];
            node->parameter[0] = ((const uint16 *)payload)[8];
            node->parameter[1] = ((const uint16 *)payload)[9];
            tail = ((const uint16 *)payload)[10];
            node->mode = (uint16)mode;
            node->kind = (uint16)kind;
            node->parameter[2] = (uint16)tail;
        }
    }
    else if (rec_type == 1) {
        node->pos[0] = payload[0];
        node->pos[1] = payload[1];
        node->pos[2] = payload[2];
    }
    next = attack_history.next_rec + 1;
    result = next < ATTACK_HISTORY_RECORD_COUNT;
    attack_history.next_rec = result ? next : 0;
}

void attack_history_rec_event(uint32 mode, uint32 kind, const uint32 *payload)
{
    FUNCTION_MARKER(0x8004A5A8, "SLUS_004.02");
    attack_history_append(mode, kind, payload, 0);
}

void attack_history_rec_type1(const uint32 *src)
{
    uint32 snapshot[3];
    FUNCTION_MARKER(0x8004A5C8, "SLUS_004.02");
    snapshot[0] = src[0];
    snapshot[1] = src[1];
    snapshot[2] = src[2];
    attack_history_append(0, 0, snapshot, 1);
}

void attack_history_advance(void)
{
    uint32 val;
    ATTACK_HISTORY_FRAME *frame;
    FUNCTION_MARKER(0x8004A614, "SLUS_004.02");
    val = attack_history.recording;
    if (!val)
        return;
    ++attack_history.next_frame;
    if (attack_history.next_frame == ATTACK_HISTORY_FRAME_COUNT) {
        attack_history.next_frame = 0;
        attack_history.attempt_count = 0;
    }
    frame = attack_history_frame_at(attack_history.next_frame);
    frame->count = 0;
    frame->first_rec_link = work_memory.attack_history.address + ATTACK_HISTORY_FRAME_COUNT * ATTACK_HISTORY_WIRE_FRAME_BYTES
        + attack_history.next_rec * sizeof(ATTACK_HISTORY_RECORD);
}

void attack_history_stop(void)
{
    FUNCTION_MARKER(0x8004A678, "SLUS_004.02");
    attack_history.recording = 0;
}

void attack_history_seek(uint32 frames)
{
    uint32 offset, cursor_offset;
    FUNCTION_MARKER(0x8004A684, "SLUS_004.02");
    offset = (attack_history.next_frame - frames) << 3;
    cursor_offset = offset;
    if ((sint32)offset < 0)
        cursor_offset += ATTACK_HISTORY_FRAME_COUNT * ATTACK_HISTORY_WIRE_FRAME_BYTES;
    attack_history.read_frame = cursor_offset / ATTACK_HISTORY_WIRE_FRAME_BYTES;
}

void attack_history_update(uint32 update)
{
    union { uint32 words[6]; uint16 halves[12]; } payload;
    uint32 next, remaining;
    sint32 count;
    const ATTACK_HISTORY_RECORD *node;
    FUNCTION_MARKER(0x8004A6BC, "SLUS_004.02");
    if (update)
    {
        const ATTACK_HISTORY_FRAME *frame = attack_history_frame_at(attack_history.read_frame);
        count = (sint16)(uint16)frame->count;
        node = attack_history_first_rec(frame);
        if (count > 0)
        {
            // resource overwrites are not recorded history
            XASSERT(node != NULL);
            if (node)
            {
                remaining = count;
                do
                {
                    sint32 type = (sint16)node->type;
                    if (type == 0)
                    {
                        if ((node->kind & 0xFF) == 0x82)
                        {
                            particles_spawn(node->mode, node->kind, NULL, 0);
                        }
                        else
                        {
                            uint32 mode, kind;
                            payload.words[0] = node->pos[0];
                            payload.words[1] = node->pos[1];
                            payload.words[2] = node->pos[2];
                            payload.halves[8] = node->parameter[0];
                            payload.halves[9] = node->parameter[1];
                            payload.halves[10] = node->parameter[2];
                            mode = node->mode;
                            kind = node->kind;
                            particles_spawn(mode, kind, payload.words, 0);
                        }
                    }
                    else if (type == 1)
                    {
                        ground_effects_spawn(node->pos);
                    }
                    ++node;
                    remaining -= 1;
                    if (node == attack_history_rec_at(ATTACK_HISTORY_RECORD_COUNT))
                        node = attack_history_rec_at(0);
                } while ((sint32)(remaining << 16) > 0);
            }
        }
        next = attack_history.read_frame + 1;
        if (next == ATTACK_HISTORY_FRAME_COUNT)
            next = 0;
        attack_history.read_frame = next;
    }
    ground_effects_tick(((sint32)(sint16)update));
    particles_tick(update);
}

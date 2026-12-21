#ifndef ATTACK_HISTORY_H
#define ATTACK_HISTORY_H

#include "xport.h"
#include "psx.h"

typedef struct ATTACK_HISTORY_STATE
{
    uint32 next_frame;
    uint32 read_frame;
    uint32 attempt_count;
    uint32 next_rec;
    uint8 recording;
} ATTACK_HISTORY_STATE;

extern ATTACK_HISTORY_STATE attack_history;

enum
{
    ATTACK_HISTORY_ARENA_BYTES = 0x1060
};

uint32 attack_history_storage_size(void);
void attack_history_reset(void);
void attack_history_rec_event(uint32 mode, uint32 kind, const uint32 *payload);
void attack_history_rec_type1(const uint32 *src);
void attack_history_advance(void);
void attack_history_stop(void);
void attack_history_seek(uint32 frames);
void attack_history_update(uint32 update);

#endif

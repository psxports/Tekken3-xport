#ifndef MULTIPLAYER_STATE_H
#define MULTIPLAYER_STATE_H

#include "xport.h"

#if USE_NET
typedef struct DUEL_CHECKPOINT
{
    uint32 version, match, epoch, connection;
    uint32 frame, checksum, seed, side;
} DUEL_CHECKPOINT;

sint32 duel_snapshot_available(void);
const uint8 *duel_snapshot_capture(const DUEL_CHECKPOINT *header, uint32 *size);
sint32 duel_snapshot_stage(const uint8 *data, uint32 size);
sint32 duel_snapshot_load(void);
void duel_snapshot_clear_effects(void);
#endif

#endif

#ifndef MOTION_TABLES_H
#define MOTION_TABLES_H

#include "xport.h"

typedef struct MOTION_CONTACT_PROFILE
{
    uint16 selector;
    sint16 limit;
} MOTION_CONTACT_PROFILE;

const uint16 *motion_reaction_row(uint16 selector);
#if USE_NET
const uint16 *motion_reaction_snapshot_row(uint32 index);
uint32 motion_reaction_snapshot_index(const uint16 *row);
#endif
MOTION_CONTACT_PROFILE motion_contact_profile(uint16 idx);

#endif

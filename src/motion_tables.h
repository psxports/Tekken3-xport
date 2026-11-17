#ifndef MOTION_TABLES_H
#define MOTION_TABLES_H

#include "xport.h"

typedef struct MOTION_CONTACT_PROFILE
{
    uint16 selector;
    sint16 limit;
} MOTION_CONTACT_PROFILE;

const uint16 *motion_reaction_row(uint16 selector);
MOTION_CONTACT_PROFILE motion_contact_profile(uint16 idx);

#endif

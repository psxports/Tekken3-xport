#ifndef ACTOR_RESOURCE_H
#define ACTOR_RESOURCE_H

#include "xport.h"

typedef struct ACTOR_RESOURCE_INPUT
{
    uint8 *data;
    uint32 address;
    uint32 size;
} ACTOR_RESOURCE_INPUT;

typedef struct ACTOR_PACKET_CURSOR
{
    ACTOR_RESOURCE_INPUT storage;
    uint32 offset;
} ACTOR_PACKET_CURSOR;

#endif

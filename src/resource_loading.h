#ifndef RESOURCE_LOADING_H
#define RESOURCE_LOADING_H

#include "xport.h"
#include "actor_resource.h"

typedef enum RESOURCE_LOAD_REGION
{
    RESOURCE_LOAD_NONE,
    RESOURCE_LOAD_MAIN,
    RESOURCE_LOAD_OVERLAY,
    RESOURCE_LOAD_INTRO_ARCHIVE
} RESOURCE_LOAD_REGION;

void resource_loading_initialize_state(void);

uint32 resource_schedule_main(uint32 file);
uint32 resource_schedule_overlay(uint32 file);
uint32 resource_transition(uint32 state, uint32 substate);
void resource_transition_update(void);
uint32 resource_load_begin(RESOURCE_LOAD_REGION region, sint32 file);
uint32 resource_load_wait(ACTOR_RESOURCE_INPUT dst, sint32 file);
uint32 resource_load_wait_to(ACTOR_RESOURCE_INPUT dst, sint32 file, uint8 *bytes, uint32 capacity);
uint32 resource_load_poll(void);
uint32 resource_prepare(uint32 file);

#endif

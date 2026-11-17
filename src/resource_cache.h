#ifndef RESOURCE_CACHE_H
#define RESOURCE_CACHE_H

#include "xport.h"

void resource_cache_initialize_state(void);

void resource_cache_invalidate_all(void);
void resource_cache_invalidate(uint32 flags);
void resource_cache_set_requested(uint32 stage, uint32 first_model, uint32 second_model);
uint32 resource_cache_changed(uint32 component, uint32 update);

#endif

#ifndef GROUND_EFFECTS_H
#define GROUND_EFFECTS_H

#include "xport.h"
#include "particles.h"

void ground_effects_initialize_state(void);
sint32 ground_effects_register_packets(void);

uint32 ground_effects_reset(void);
uint32 ground_effects_spawn(const uint32 *pos);
uint32 ground_effects_tick(uint32 update);
uint32 ground_effects_init(void);
void ground_effects_emit(const uint32 *pos);

uint32 ground_effects_update_active(void);

#endif

#ifndef RANDOM_H
#define RANDOM_H

#include "xport.h"

extern uint32 effect_random_seed;
extern uint32 ai_random_seed;
extern uint32 simulation_random_seed;

uint32 random_next_effect(void);
uint32 random_seed_simulation(uint32 seed);

#endif

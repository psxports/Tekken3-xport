#ifndef EXTRAS_RESULTS_H
#define EXTRAS_RESULTS_H

#include "xport.h"

void extras_results_initialize_background(void);
void extras_results_restore_component_background(uint32 component);
void team_results_update(void);
void time_results_update(void);
void survival_results_update(void);
void force_results_update(void);

#endif

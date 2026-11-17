#ifndef TEAM_H
#define TEAM_H

#include "match.h"

uint32 team_init(MATCH_SESSION *state);
uint32 team_prepare_match(MATCH_SESSION *state);
void team_finish_match(MATCH_SESSION *state);
uint32 team_draw_round_markers(void);

#endif

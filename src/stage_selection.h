#ifndef STAGE_SELECTION_H
#define STAGE_SELECTION_H

#include "xport.h"
#include "match.h"

typedef struct STAGE_SELECTION_STATE
{
    uint16 stage;
    uint16 music;
} STAGE_SELECTION_STATE;

extern STAGE_SELECTION_STATE stage_selection;

void stage_select_for_match(MATCH_SESSION *context);

#endif

#ifndef SELECTION_NAVIGATION_H
#define SELECTION_NAVIGATION_H

#include "xport.h"

typedef struct SELECTION_NAV_ROW
{
    uint8 idx;
    uint8 neighbor[4];
    uint8 visible;
    sint16 character;
    sint16 x;
    sint16 y;
} SELECTION_NAV_ROW;

extern SELECTION_NAV_ROW selection_navigation[23];

uint32 selection_navigation_build(void);

#endif

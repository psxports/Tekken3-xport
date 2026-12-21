#ifndef OPTION_MENU_H
#define OPTION_MENU_H

#include "xport.h"

enum
{
    OPTION_MENU_RESOURCE_RANK = 10,
    FRONTEND_TIM_DECODED_BYTES = 2260
};

typedef struct OPTION_MENU_ENTRY
{
    uint8 *output;
    const uint8 *label;
    const uint8 *const *values;
    uint8 horizontal_kind;
    uint8 val_count;
    uint8 action_kind;
    uint8 action_val;
    uint16 render_kind;
    uint16 help_id;
} OPTION_MENU_ENTRY;

typedef struct OPTION_MENU_PAGE
{
    uint32 sel;
    uint32 phase;
    uint32 title_x;
    uint32 title_y;
    uint32 x;
    uint32 y;
    uint32 row_spacing;
    uint32 val_width;
    const OPTION_MENU_ENTRY *entries;
    const uint8 *title;
    uint32 count;
    uint8 *exit_output;
    uint8 exit_kind;
    uint8 exit_val;
} OPTION_MENU_PAGE;

void option_menu_reset_state(void);

uint32 option_menu_update(void);

#endif

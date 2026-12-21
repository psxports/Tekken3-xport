#ifndef CREDITS_H
#define CREDITS_H

#include "xport.h"

enum
{
    CREDITS_RESOURCE_RANK = 301,
    CREDITS_PROGRESS_FILE_OFFSET = 0x5600C,
    CREDITS_PROGRESS_FILE_BYTES = 12
};

void credits_reset_progress(void);

uint32 credits_update(uint32 initialize, sint32 incoming_style);

#endif

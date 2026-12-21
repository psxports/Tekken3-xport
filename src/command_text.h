#ifndef COMMAND_TEXT_H
#define COMMAND_TEXT_H

#include <stddef.h>

#include "xport.h"

extern const uint8 command_text_panel_format[5];
extern const uint8 command_text_pos_format[5];
extern const uint8 command_text_footer_format[8];
extern const uint8 command_small_widths[32];
void command_text_initialize_state(void);

typedef union
{
    uint16 half[2];
    uint32 word;
} COMMAND_TEXT_PAIR;

typedef struct
{
    COMMAND_TEXT_PAIR cursor, size;
    uint16 tex_page, reserved;
    uint32 color;
    uint16 step[2], origin[2];
} COMMAND_TEXT_SCRATCH;

typedef char COMMAND_TEXT_SCRATCH_LAYOUT[(sizeof(COMMAND_TEXT_PAIR) == 4 && offsetof(COMMAND_TEXT_PAIR, half) == 0 && offsetof(COMMAND_TEXT_PAIR, word) == 0 && sizeof(COMMAND_TEXT_SCRATCH) == 24 && offsetof(COMMAND_TEXT_SCRATCH, size) == 4 && offsetof(COMMAND_TEXT_SCRATCH, tex_page) == 8 && offsetof(COMMAND_TEXT_SCRATCH, color) == 12 && offsetof(COMMAND_TEXT_SCRATCH, step) == 16 && offsetof(COMMAND_TEXT_SCRATCH, origin) == 20) ? 1 : -1];

/* command s takes a native NUL-terminated byte string */
const uint8 *command_text_print(const uint8 *text, ...);

#endif

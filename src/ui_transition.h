#ifndef UI_TRANSITION_H
#define UI_TRANSITION_H

#include "xport.h"
#include "psx.h"

enum { UI_TRANSITION_CAPACITY = 64 };

typedef struct UI_TRANSITION_FORMAT
{
    const uint8 *text;
    uint32 legacy_address;
} UI_TRANSITION_FORMAT;

typedef struct UI_TRANSITION_SLOT
{
    uint16 kind;
    uint16 reserved_first;
    PSX_RECT rect;
    uint16 u;
    uint16 v;
    uint16 pal_or_page;
    uint16 font_or_clut;
    uint32 color;
    uint32 text_code;
    uint32 val;
    uint32 style_flags;
    uint16 flip;
    uint16 reserved_last;
} UI_TRANSITION_SLOT;

typedef struct UI_TRANSITION_STATE
{
    uint16 background_file;
    uint8 portrait_variant[2];
    uint32 slide_ticks;
    UI_TRANSITION_SLOT slots[UI_TRANSITION_CAPACITY];
} UI_TRANSITION_STATE;

typedef char UI_TRANSITION_LAYOUT_CHECK[
    (sizeof(UI_TRANSITION_SLOT) == 40 &&
     offsetof(UI_TRANSITION_SLOT, kind) == 0 &&
     offsetof(UI_TRANSITION_SLOT, reserved_first) == 2 &&
     offsetof(UI_TRANSITION_SLOT, rect) == 4 &&
     offsetof(UI_TRANSITION_SLOT, u) == 12 &&
     offsetof(UI_TRANSITION_SLOT, v) == 14 &&
     offsetof(UI_TRANSITION_SLOT, pal_or_page) == 16 &&
     offsetof(UI_TRANSITION_SLOT, font_or_clut) == 18 &&
     offsetof(UI_TRANSITION_SLOT, color) == 20 &&
     offsetof(UI_TRANSITION_SLOT, text_code) == 24 &&
     offsetof(UI_TRANSITION_SLOT, val) == 28 &&
     offsetof(UI_TRANSITION_SLOT, style_flags) == 32 &&
     offsetof(UI_TRANSITION_SLOT, flip) == 36 &&
     offsetof(UI_TRANSITION_SLOT, reserved_last) == 38 &&
     offsetof(UI_TRANSITION_STATE, slots) == 8 &&
     sizeof(UI_TRANSITION_STATE) == 2568) ? 1 : -1];

typedef struct UI_IMAGE_CACHE
{
    uint16 background_file;
    uint8 portrait_variant[2];
} UI_IMAGE_CACHE;

extern UI_IMAGE_CACHE ui_image_cache;
extern const UI_IMAGE_CACHE ui_image_cache_defaults;
extern const PSX_RECT ui_portrait_pos[2];
extern const PSX_RECT ui_name_pos[2];
extern const PSX_RECT ui_team_portrait_pos[2];
extern const PSX_RECT ui_team_name_pos[2];

uint32 ui_portrait_style(sint32 character, sint32 variant);

uint32 ui_transition_cache_portrait(uint32 side, uint32 portrait);

extern const UI_TRANSITION_FORMAT ui_format_character_name;
extern const UI_TRANSITION_FORMAT ui_format_force_name;

void ui_transition_reset_text_bindings(void);

uint32 ui_transition_update(void);

#endif

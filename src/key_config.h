#ifndef KEY_CONFIG_H
#define KEY_CONFIG_H

#include "xport.h"

typedef struct KEY_CONFIG_BINDING
{
    uint32 phase;
    uint32 binding_idx;
    uint32 button_mask;
    uint32 expansion;
    uint32 depth;
    uint32 ox;
    uint32 oy;
    uint32 expanded_x;
    uint32 expanded_y;
    uint32 label_x;
    uint32 label_y;
    uint32 expanded_label_x;
    uint32 expanded_label_y;
    uint32 color;
} KEY_CONFIG_BINDING;

typedef struct KEY_CONFIG_PLAYER
{
    uint32 pad;
    uint32 menu_row;
    uint32 input_activated;
    uint32 busy;
    uint32 device_kind;
    uint32 x;
    uint32 y;
    uint32 held;
    uint32 repeated;
    uint32 used_bindings;
    KEY_CONFIG_BINDING bindings[8];
} KEY_CONFIG_PLAYER;

extern KEY_CONFIG_PLAYER key_config_players[2];
extern const uint16 key_config_saved_button_masks[256];
extern const uint8 key_config_default_bindings[8];

uint32 key_config_initialize(void);
uint32 key_config_apply_mapping(uint32 pad);
uint32 key_config_update(void);

#endif

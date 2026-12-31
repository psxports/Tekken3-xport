#ifndef GAME_FLOW_H
#define GAME_FLOW_H

#include "xport.h"
#include "resource_loading.h"

typedef struct FRONTEND_MENU_ENTRY
{
    const uint8 *text;
    uint8 mode;
    uint8 requires_two_pads;
    uint8 color;
    uint8 newly_unlocked;
} FRONTEND_MENU_ENTRY;

typedef struct FRONTEND_MENU_STATE
{
    uint32 locked;
    uint32 count;
    uint32 scroll;
    uint32 highlight;
    uint32 input_mask;
    uint8 sel;
    uint8 select_options;
    FRONTEND_MENU_ENTRY entries[11];
} FRONTEND_MENU_STATE;

enum
{
    FRONTEND_MENU_PACKET_BYTES = 15360
};

void frontend_menu_highlight(uint32 center, uint32 top, uint32 radius, uint32 height, uint32 intensity);
extern FRONTEND_MENU_STATE frontend_menu;
extern uint32 frontend_menu_packets[2][FRONTEND_MENU_PACKET_BYTES / sizeof(uint32)];
void frontend_draw_copyright(void);

typedef struct GAME_FLOW_STATE
{
    uint16 scr;
    uint16 phase;
    uint32 timer;
    uint8 request;
    uint8 prev_scr;
    uint8 intro_sel;
    uint8 prev_intro_sel;
    uint8 frontend_phase;
    uint8 save_load_attempted;
    uint8 frontend_cycle;

} GAME_FLOW_STATE;

extern GAME_FLOW_STATE game_flow;
extern const GAME_FLOW_STATE game_flow_defaults;

void game_flow_run(void);
uint32 game_flow_start_frontend(uint32 mode);
uint32 game_flow_open_extra(uint32 state);

uint32 game_flow_advance_cycle(void);
uint32 game_flow_skip_cycle(void);
uint32 game_flow_is_cycle_active(void);

uint32 game_flow_open_transition(void);

uint32 game_flow_open_score_scr(void);

uint32 game_flow_poll_frontend_reset(void);

#endif

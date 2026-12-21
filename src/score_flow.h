#ifndef SCORE_FLOW_H
#define SCORE_FLOW_H

#include <stddef.h>

#include "xport.h"
#include "camera.h"

typedef union SCORE_RECORD
{
    uint32 word[2];

    struct
    {
        uint32 frames;
        char name[4];
    } time;

    struct
    {
        uint16 character;
        uint16 wins;
        char name[4];
    } survival;

    struct
    {
        uint16 played;
        uint16 wins;
        uint16 losses;
        uint16 draws;
    } usage;
} SCORE_RECORD;

typedef char SCORE_RECORD_LAYOUT[(sizeof(SCORE_RECORD) == 8 && offsetof(SCORE_RECORD, time.name) == 4 && offsetof(SCORE_RECORD, survival.name) == 4) ? 1 : -1];

extern SCORE_RECORD score_recs[54];
extern const SCORE_RECORD score_rec_defaults[54];

typedef struct SCORE_RANK_PAGE
{
    uint32 scroll;
    uint32 count;
    uint8 label[22];
} SCORE_RANK_PAGE;

typedef struct SCORE_NAME_EDITOR
{
    char name[4];
    uint16 pos;
    uint8 button_event;
    uint8 move_event;
    uint16 symbol;
    uint16 character;
    uint16 pad;
} SCORE_NAME_EDITOR;

typedef struct SCORE_PRESENTATION
{
    uint16 mode;
    uint16 y;
    uint16 target_y;
    uint16 timer;
    uint16 hold_ticks;
    uint16 reveal_a;
    uint16 count;
    uint16 label[22];
    uint32 scroll_start;
    uint32 revealed_count;
    uint16 ratio[22];
    uint16 top_ratio;
    uint16 name_row;
    uint16 sel_rank;
} SCORE_PRESENTATION;

typedef struct SCORE_FLOW_STATE
{
    SCORE_NAME_EDITOR name_editor;
    SCORE_PRESENTATION presentation;
    SCORE_RANK_PAGE rank[4];
    uint32 rank_page;
    uint32 rank_mask;
    uint32 rank_total;
    sint32 time_name_row;
    sint32 survival_name_row;
    uint8 mode;
    uint8 stage_cursor;
    uint8 pending_names;
    uint8 pad;
    uint8 character;
    CAMERA_TRANSFORM showcase_camera;
    uint16 showcase_orbit_angle;
} SCORE_FLOW_STATE;

extern SCORE_FLOW_STATE score_flow;
extern const SCORE_FLOW_STATE score_flow_defaults;

uint32 score_flow_show_usage(void);
uint32 score_flow_has_time_name(void);

uint32 score_rank_update(void);
void score_rank_init(void);

uint32 score_usage_total(uint32 selection);
uint32 score_rec_played(uint32 character);
uint32 score_rec_win(uint32 winner, uint32 loser);
uint32 score_rec_draw(uint32 first, uint32 second);
uint32 score_rec_time(void);
uint32 score_rec_survival(uint32 side, uint32 character, uint32 score);
uint32 score_survival_pos(uint32 score);
uint32 score_survival_draw_rank(sint32 rank, uint32 y);

void score_prepare_scr(void);
void score_scr_update(void);

#endif

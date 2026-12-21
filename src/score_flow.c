#include <stdlib.h>
#include <string.h>

#include "render_scratch.h"
#include "score_flow.h"
#include "frontend_assets.h"
#include "game_functions.h"
#include "psx_gpu.h"

static uint32 score_draw_time_entry(uint32 index, uint32 label, const SCORE_RECORD *entry, uint32 x, uint32 y, uint32 blink);
static uint32 score_draw_survival_entry(uint32 index, const SCORE_RECORD *entry, uint32 x, uint32 y, uint32 blink);
static uint32 score_name_update(uint32 mode);
static uint32 score_prepare_usage_list(SCORE_PRESENTATION *control);
static uint32 score_draw_reveal_rows(uint32 mode);
static uint32 score_draw_focused_rows(uint32 mode);
static uint32 score_draw_usage_entry(uint32 index, uint32 label, uint32 ratio, uint32 top_ratio, uint32 flags, uint32 x, uint32 y, uint32 blink);
static uint32 score_draw_usage_bar(uint32 label, uint32 level, uint32 x, uint32 y);
static uint32 score_draw_background(uint32 unused_mode);
static uint32 score_rank_draw_wins(uint32 wins, uint32 x, uint32 y);

static const uint8 rank_mode_text_800b9094[3] = {83, 84, 0};
static const uint8 rank_mode_text_800b9090[3] = {78, 68, 0};
static const uint8 rank_mode_text_800b908c[3] = {82, 68, 0};
static const uint8 rank_mode_text_800b9088[3] = {84, 72, 0};
static const uint8 *const score_survival_suffixes[4] = {rank_mode_text_800b9094, rank_mode_text_800b9090, rank_mode_text_800b908c, rank_mode_text_800b9088};
static const uint8 rank_mode_text_800b90a0[14] = "YOU ARE THE%c";
static const uint8 rank_mode_text_800b90b0[19] = "GREATEST SURVIVOR!";
static const uint8 rank_mode_text_800b90c4[24] = "YOU NEED MORE PRACTICE!";

static const uint8 score_rank_text_800b9630[4] = "%1d";
static const uint8 score_rank_text_800b962c[4] = "%2d";
static const uint8 score_rank_text_800b9628[4] = "%3d";
static const uint8 score_rank_text_800b9624[4] = "%4d";
static const uint8 score_rank_text_800b9620[4] = "%5d";
static const uint8 *const score_rank_decimal[5] = {score_rank_text_800b9630, score_rank_text_800b962c, score_rank_text_800b9628, score_rank_text_800b9624, score_rank_text_800b9620};
static const uint8 score_rank_text_800b9674[3] = {83, 84, 0};
static const uint8 score_rank_text_800b9670[3] = {78, 68, 0};
static const uint8 score_rank_text_800b966c[3] = {82, 68, 0};
static const uint8 score_rank_text_800b9668[3] = {84, 72, 0};
static const uint8 *const score_rank_suffixes[4] = {score_rank_text_800b9674, score_rank_text_800b9670, score_rank_text_800b966c, score_rank_text_800b9668};
static const uint8 score_rank_text_800b96fc[27] = "CHARACTER TIME ATTACK DATA";
static const uint8 score_rank_text_800b96e4[24] = "GREATEST SURVIVORS DATA";
static const uint8 score_rank_text_800b96cc[21] = "CHARACTER USAGE DATA";
static const uint8 score_rank_text_800b96b8[17] = "WIN AVERAGE DATA";
static const uint8 *const score_rank_titles[4] = {score_rank_text_800b96fc, score_rank_text_800b96e4, score_rank_text_800b96cc, score_rank_text_800b96b8};
static const uint8 score_rank_text_800b9784[33] = "%c%f%H%V      W.AVE    WIN  LOSE";
static const uint8 score_rank_text_800b9678[14] = "%c%f%H%V%2d%s";
static const uint8 score_rank_text_800b964c[7] = "   0%%";
static const uint8 score_rank_text_800b9654[7] = " 100%%";
static const uint8 score_rank_text_800b965c[10] = "%2d.%1x%%";
static const uint8 score_rank_text_800b9634[9] = "%c%f%H%V";
static const uint8 score_rank_text_800b9640[9] = "        ";
static const uint8 score_rank_text_800b9760[33] = "%c%f%H%V             RATE  TOTAL";
static const uint8 score_rank_text_800b973c[33] = "%c%f%H%V             WINS   NAME";
static const uint8 score_rank_text_800b96ac[11] = "%c%f%H%V%s";
static const uint8 score_rank_text_800b9718[33] = "%c%f%H%V             TIME   NAME";
static const uint8 score_rank_text_800b9688[23] = "%c%f%H%V%02d'%02d\"%02d";
static const uint8 score_rank_text_800b97a8[16] = "%c%f%H%VRECORDS";
static const uint8 score_rank_text_800b97b8[35] = "%c%f%h%v                  PAGE:%1x";
static const uint8 score_rank_text_800b97dc[30] = "%f%H%V%cNEXT%c: LEFT OR RIGHT";
static const uint8 score_rank_text_800b97fc[30] = "%f%H%V%cEXIT%c: PUSH       OR";
static const uint8 score_rank_text_800b96a0[4] = "WIN";
static const uint8 score_rank_text_800b96a4[5] = "WINS";

static const uint8 score_rank_format[15] = "%p%c%f%H%V%d%s";

static const uint8 score_text_format[13] = "%p%c%f%H%V%s";

static const uint8 score_time_separator_format[15] = "%p%c%f%V%H'%H\"";

static const uint8 score_time_fields_format[27] = "%p%c%f%V%H%02d%H%02d%H%02d";

static const uint8 score_full_percent_format[22] = "%p%c%f%H%V100%f%H%V%%";

static const uint8 score_zero_percent_format[22] = "%p%c%f%H%V  0%f%H%V%%";

static const uint8 score_percent_fields_format[29] = "%p%c%f%H%V%02d%f%H%V.%H%1x%%";

static const uint8 score_wins_val_format[14] = "%p%c%f%H%V%3d";

static const uint8 score_single_win_format[14] = "%p%c%f%H%VWIN";

static const uint8 score_multiple_wins_format[15] = "%p%c%f%H%VWINS";

static const uint8 score_countdown_format[14] = "%p%c%f%H%V%2d";

SCORE_RECORD score_recs[54];

const SCORE_RECORD score_rec_defaults[54] = {
    {.word = {0x00031380, 0x00554150}}, {.word = {0x0002E950, 0x0057414C}}, {.word = {0x00032FA0, 0x0049454C}}, {.word = {0x00032190, 0x004E494B}}, {.word = {0x0002CD30, 0x00534F59}}, {.word = {0x0002DB40, 0x004E494E}}, {.word = {0x0002F760, 0x004F5748}}, {.word = {0x0002BF20, 0x00414958}}, {.word = {0x00030570, 0x00444445}}, {.word = {0x00033DB0, 0x004E494A}}, {.word = {0x00057E3F, 0x004C554A}}, {.word = {0x00057E3F, 0x004D554B}}, {.word = {0x00057E3F, 0x00595242}}, {.word = {0x00057E3F, 0x00494548}}, {.word = {0x00057E3F, 0x0052474F}}, {.word = {0x00057E3F, 0x004B4F4D}}, {.word = {0x00057E3F, 0x004E5547}}, {.word = {0x00057E3F, 0x004E4F47}}, {.word = {0x00057E3F, 0x004E4E41}}, {.word = {0x00057E3F, 0x00474954}}, {.word = {0x00057E3F, 0x0052474F}}, {.word = {0x00057E3F, 0x00524F46}}, {.word = {0x00050007, 0x00414958}}, {.word = {0x00050004, 0x00534F59}}, {.word = {0x00040005, 0x004E494E}}, {.word = {0x00040001, 0x0057414C}}, {.word = {0x00030006, 0x004F5748}},
    {.word = {0x00030008, 0x00444445}}, {.word = {0x00020000, 0x00554150}}, {.word = {0x00020003, 0x004E494B}}, {.word = {0x00010002, 0x0049454C}}, {.word = {0x00010009, 0x004E494A}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}}, {.word = {0x00000000, 0x00000000}},
};

static const char score_blank_name[] = "   ";
static const uint8 score_name_alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789<=. ";
static const char score_name_rejected[5][4] = {"   ", "AAA", "SEX", "SOB", "AUM"};

typedef struct SCORE_BAR_COLORS
{
    uint32 edge;
    uint32 fill_left;
    uint32 fill_right;
    uint32 cap_left;
    uint32 cap_right;
} SCORE_BAR_COLORS;

static const uint8 score_rank_suffix[4][3] = {"ST", "ND", "RD", "TH"};
static const uint8 score_time_pal[2][5] = {
    {8, 6, 9, 6, 0},
    {6, 6, 6, 5, 0},
};
static const uint8 score_survival_pal[2][4] = {
    {7, 6, 5, 6},
    {6, 6, 6, 5},
};
static const uint8 score_usage_pal[2][3] = {
    {2, 6, 6},
    {6, 6, 5},
};

static const SCORE_BAR_COLORS score_bar_colors[22] = {
    {0x000A14E7, 0x000000C7, 0x00229FE7, 0x000004D7, 0x0032AFF7},
    {0x0004D1FC, 0x0000B1DC, 0x000E0E0E, 0x0000C1EC, 0x001E1E1E},
    {0x006D6D0F, 0x004D4D00, 0x009E0FB7, 0x005D5D00, 0x00AE1FC7},
    {0x00FC3222, 0x00DC1202, 0x0000BBED, 0x00EC2212, 0x0001CBFD},
    {0x00898C56, 0x00696C36, 0x001C1C3B, 0x00797C46, 0x002C2C4B},
    {0x00FCACB0, 0x00DC8C90, 0x00913D30, 0x00EC9CA0, 0x00A14D40},
    {0x00FFFFFF, 0x00DFDFDF, 0x00C45019, 0x00EFEFEF, 0x00D46029},
    {0x00B97DFC, 0x00995DDC, 0x00229FE7, 0x00A96DEC, 0x0032AFF7},
    {0x002CC075, 0x000CA055, 0x000FADE1, 0x001CB065, 0x001FBDF1},
    {0x000A43FB, 0x000023DB, 0x009B1190, 0x000033EB, 0x00AB21A0},
    {0x00016CFE, 0x00004CDE, 0x005EC5EB, 0x00005CEE, 0x006ED5FB},
    {0x00055790, 0x00003770, 0x00000080, 0x00004780, 0x00000090},
    {0x00B39779, 0x00937759, 0x00CECECF, 0x00A38769, 0x00DEDEDF},
    {0x00C2BDAA, 0x00A29D8A, 0x0029639E, 0x00B2AD9A, 0x003973AE},
    {0x00DF2A83, 0x00BF0A63, 0x00295100, 0x00CF1A73, 0x00396105},
    {0x000356F0, 0x000036D0, 0x00228661, 0x000046E0, 0x00329671},
    {0x003B03CB, 0x001B00AB, 0x001C1C3B, 0x002B00BB, 0x002C2C4B},
    {0x00005CDE, 0x00003CBE, 0x000EDCED, 0x00004CCE, 0x001EECFD},
    {0x000000E0, 0x000000C0, 0x009A9AEF, 0x000000D0, 0x00AAAAFF},
    {0x00937D9E, 0x00735D7E, 0x00A8C0C0, 0x00836D8E, 0x00B8D0D0},
    {0x00DF2A83, 0x00BF0A63, 0x00004780, 0x00CF1A73, 0x00055790},
    {0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000},
};

SCORE_FLOW_STATE score_flow;

enum
{
    SCORE_PACKET_BANK_BYTES = 15360
};

static uint32 score_packets[2][SCORE_PACKET_BANK_BYTES / sizeof(uint32)];

const SCORE_FLOW_STATE score_flow_defaults = {.time_name_row = -1, .survival_name_row = -1};

uint32 score_flow_has_time_name(void)
{
    FUNCTION_MARKER(0x800F2368, "SLUS_004.02-BNS-logical-09");
    return score_flow.pending_names & 1;
}

uint32 score_flow_show_usage(void)
{
    FUNCTION_MARKER(0x800516BC, "SLUS_004.02");
    score_flow.mode = (uint8)(2);
    return 2;
}

static uint32 score_rank_draw_win_rate(const SCORE_RANK_PAGE *rec)
{
    sint32 count;
    uint32 rank;
    uint32 result;
    uint32 row;
    uint32 y;
    uint32 character;
    const SCORE_RECORD *entry;
    uint32 wins;
    uint32 losses;
    uint32 rate;
    uint32 digits;
    sint32 suffix;
    uint32 pos;
    const uint8 *rank_suffix;
    const uint8 *number_format;
    uint8 *tail;
    uint8 *text_buffer = render_workspace.text_buffer;
    const ACTOR_CHARACTER_RECORD *name_rec;
    uint32 width;

    FUNCTION_MARKER(0x800E0358, "SLUS_004.02-BNS-logical-05");
    count = rec->count;
    rank = rec->scroll;
    if (count >= 11)
        count = 10;
    result = text_render_native(score_rank_text_800b9784, 6, 0, 117, 126);
    y = 146;
    for (row = 0; (sint32)row < count; ++row)
    {
        suffix = (sint32)rank % 10;
        character = rec->label[rank];
        entry = &score_recs[32 + character];
        if (suffix >= 4 || rank - 10 < 10)
            suffix = 3;
        pos = rank + 1;
        if ((sint32)pos >= 101)
            pos = 99;
        rank_suffix = score_rank_suffixes[suffix];
        text_render_native_strings(score_rank_text_800b9678, 6, 0, 18, y, pos, rank_suffix);
        tail = text_copy_to_buffer(text_buffer, text_format_prefix);
        name_rec = actor_get_character_rec_by_key((character % 22) << 2);
        text_copy_to_buffer(tail, name_rec->name.native);
        width = (uint32)strlen((const char *)tail) * 9;
        text_render_native(text_buffer, 6, 0, 126 - (uint32)((sint32)width >> 1), y);
        wins = entry->usage.wins;
        losses = entry->usage.losses;
        tail = text_copy_to_buffer(text_buffer, text_format_prefix);
        rate = game_ratio_per_thousand(wins, wins + losses);
        if (rate == 0)
        {
            text_copy_to_buffer(tail, score_rank_text_800b964c);
            text_render_native(text_buffer, 6, 0, 171, y);
        }
        else if (rate == 1000)
        {
            text_copy_to_buffer(tail, score_rank_text_800b9654);
            text_render_native(text_buffer, 1, 0, 171, y);
        }
        else
        {
            text_copy_to_buffer(tail, score_rank_text_800b965c);
            text_render_native(text_buffer, 6, 0, 171, y, rate / 10, rate % 10);
        }
        wins = entry->usage.wins;
        if (wins < 10)
            digits = 1;
        else if (wins < 100)
            digits = 2;
        else if (wins < 1000)
            digits = 3;
        else if (wins < 10000)
            digits = 4;
        else
            digits = 5;
        tail = text_copy_to_buffer(text_buffer, score_rank_text_800b9634);
        text_copy_to_buffer(tail, score_rank_text_800b9640);
        number_format = score_rank_decimal[digits - 1];
        text_copy_to_buffer(tail + 5 - digits, number_format);
        text_render_native(text_buffer, 6, 0, 234, y, wins);
        losses = entry->usage.losses;
        if (losses < 10)
            digits = 1;
        else if (losses < 100)
            digits = 2;
        else if (losses < 1000)
            digits = 3;
        else if (losses < 10000)
            digits = 4;
        else
            digits = 5;
        tail = text_copy_to_buffer(text_buffer, score_rank_text_800b9634);
        text_copy_to_buffer(tail, score_rank_text_800b9640);
        number_format = score_rank_decimal[digits - 1];
        ++rank;
        text_copy_to_buffer(tail + 5 - digits, number_format);
        text_render_native(text_buffer, 6, 0, 288, y, losses);
        y += 20;
        result = 0;
    }
    return result;
}

static uint32 score_rank_draw_usage(const SCORE_RANK_PAGE *rec)
{
    sint32 count;
    uint32 rank;
    uint32 result;
    uint32 row;
    uint32 y;
    uint32 character;
    uint32 total;
    uint32 all_total;
    sint32 suffix;
    uint32 pos;
    const uint8 *rank_suffix;
    const uint8 *number_format;
    uint8 *tail;
    uint8 *text_buffer = render_workspace.text_buffer;
    const ACTOR_CHARACTER_RECORD *name_rec;
    uint32 width;
    uint32 rate;
    uint32 digits;

    FUNCTION_MARKER(0x800DFE3C, "SLUS_004.02-BNS-logical-05");
    count = rec->count;
    rank = rec->scroll;
    if (count >= 11)
        count = 10;
    result = text_render_native(score_rank_text_800b9760, 6, 0, 117, 126);
    y = 146;
    for (row = 0; (sint32)row < count; ++row)
    {
        character = rec->label[rank];
        total = score_usage_total(character);
        suffix = (sint32)rank % 10;
        if (suffix >= 4 || rank - 10 < 10)
            suffix = 3;
        pos = rank + 1;
        if ((sint32)pos >= 101)
            pos = 99;
        rank_suffix = score_rank_suffixes[suffix];
        text_render_native_strings(score_rank_text_800b9678, 6, 0, 18, y, pos, rank_suffix);
        tail = text_copy_to_buffer(text_buffer, text_format_prefix);
        name_rec = actor_get_character_rec_by_key((character % 22) << 2);
        text_copy_to_buffer(tail, name_rec->name.native);
        width = (uint32)strlen((const char *)tail) * 9;
        text_render_native(text_buffer, 6, 0, 126 - (uint32)((sint32)width >> 1), y);
        all_total = score_flow.rank_total;
        tail = text_copy_to_buffer(text_buffer, text_format_prefix);
        rate = game_ratio_per_thousand(total, all_total);
        if (rate == 0)
        {
            text_copy_to_buffer(tail, score_rank_text_800b964c);
            text_render_native(text_buffer, 6, 0, 225, y);
        }
        else if (rate == 1000)
        {
            text_copy_to_buffer(tail, score_rank_text_800b9654);
            text_render_native(text_buffer, 1, 0, 225, y);
        }
        else
        {
            text_copy_to_buffer(tail, score_rank_text_800b965c);
            text_render_native(text_buffer, 6, 0, 225, y, rate / 10, rate % 10);
        }
        if ((sint32)total < 10)
            digits = 1;
        else if ((sint32)total < 100)
            digits = 2;
        else if ((sint32)total < 1000)
            digits = 3;
        else if ((sint32)total < 10000)
            digits = 4;
        else
            digits = 5;
        if ((sint32)total > 99999999)
            total = 99999999;
        tail = text_copy_to_buffer(text_buffer, score_rank_text_800b9634);
        text_copy_to_buffer(tail, score_rank_text_800b9640);
        number_format = score_rank_decimal[digits - 1];
        ++rank;
        text_copy_to_buffer(tail + 5 - digits, number_format);
        text_render_native(text_buffer, 6, 0, 288, y, total);
        y += 20;
        result = 0;
    }
    return result;
}

static uint32 score_rank_draw_survival(const SCORE_RANK_PAGE *rec)
{
    sint32 count;
    uint32 rank;
    uint32 result;
    uint32 row;
    uint32 y;
    const SCORE_RECORD *entry;
    uint32 wins;
    uint32 character;
    sint32 suffix;
    uint32 pos;
    const uint8 *suffix_text;
    uint8 *tail;
    uint8 *text_buffer = render_workspace.text_buffer;
    const ACTOR_CHARACTER_RECORD *name_rec;
    uint32 width;

    FUNCTION_MARKER(0x800DFB38, "SLUS_004.02-BNS-logical-05");
    count = rec->count;
    rank = rec->scroll;
    if (count >= 11)
        count = 10;
    result = text_render_native(score_rank_text_800b973c, 6, 0, 117, 126);
    y = 146;
    for (row = 0; (sint32)row < count; ++row)
    {
        suffix = (sint32)rank % 10;
        entry = &score_recs[22 + rec->label[rank]];
        if (suffix >= 4 || rank - 10 < 10)
            suffix = 3;
        pos = rank + 1;
        if ((sint32)pos >= 101)
            pos = 99;
        suffix_text = score_rank_suffixes[suffix];
        text_render_native_strings(score_rank_text_800b9678, 6, 0, 18, y, pos, suffix_text);
        character = entry->survival.character;
        tail = text_copy_to_buffer(text_buffer, text_format_prefix);
        ++rank;
        name_rec = actor_get_character_rec_by_key((character % 22) << 2);
        text_copy_to_buffer(tail, name_rec->name.native);
        width = (uint32)strlen((const char *)tail) * 9;
        text_render_native(text_buffer, 6, 0, 126 - (uint32)((sint32)width >> 1), y);
        wins = entry->survival.wins;
        score_rank_draw_wins(wins, 198, y);
        text_render_native_strings(score_rank_text_800b96ac, (uint32)6, (uint32)0, (uint32)306, y, (const uint8 *)entry->survival.name);
        y += 20;
        result = 0;
    }
    return result;
}

static uint32 score_rank_draw_time(const SCORE_RANK_PAGE *rec)
{
    sint32 count;
    uint32 rank;
    uint32 result;
    uint32 row;
    uint32 y;
    uint32 character;
    sint32 suffix;
    uint32 pos;
    const uint8 *suffix_text;
    const SCORE_RECORD *time_rec;
    uint8 *tail;
    uint8 *text_buffer = render_workspace.text_buffer;
    const ACTOR_CHARACTER_RECORD *name_rec;
    uint32 width;
    sint32 frames;
    sint32 seconds;
    sint32 minutes;
    sint32 fraction;

    FUNCTION_MARKER(0x800DF824, "SLUS_004.02-BNS-logical-05");
    count = rec->count;
    rank = rec->scroll;
    if (count >= 11)
        count = 10;
    result = text_render_native(score_rank_text_800b9718, 6, 0, 117, 126);
    y = 146;
    for (row = 0; (sint32)row < count; ++row)
    {
        suffix = (sint32)rank % 10;
        character = rec->label[rank];
        time_rec = &score_recs[character];
        if (suffix >= 4 || rank - 10 < 10)
            suffix = 3;
        pos = rank + 1;
        if ((sint32)pos >= 101)
            pos = 99;
        suffix_text = score_rank_suffixes[suffix];
        text_render_native_strings(score_rank_text_800b9678, 6, 0, 18, y, pos, suffix_text);
        tail = text_copy_to_buffer(text_buffer, text_format_prefix);
        name_rec = actor_get_character_rec_by_key((character % 22) << 2);
        text_copy_to_buffer(tail, name_rec->name.native);
        width = (uint32)strlen((const char *)tail) * 9;
        text_render_native(text_buffer, 6, 0, 126 - (uint32)((sint32)width >> 1), y);
        frames = time_rec->time.frames;
        if (frames > 359999)
            frames = 359999;
        seconds = frames / 60;
        minutes = seconds / 60;
        fraction = ((frames % 60) * 100) / 60;
        ++rank;
        text_render_native(score_rank_text_800b9688, 6, 0, 198, y, minutes, seconds % 60, fraction);
        text_render_native_strings(score_rank_text_800b96ac, (uint32)6, (uint32)0, (uint32)306, y, (const uint8 *)time_rec->time.name);
        y += 20;
        result = 0;
    }
    return result;
}

uint32 score_rank_update(void)
{
    uint32 buttons;
    uint32 other_buttons;
    uint32 page;
    uint32 delta;
    SCORE_RANK_PAGE *rec;
    uint32 count;
    uint32 scroll;
    uint32 candidate;
    uint8 *tail;
    uint8 *text_buffer = render_workspace.text_buffer;
    const uint8 *label;
    uint32 width;

    FUNCTION_MARKER(0x800E0B1C, "SLUS_004.02-BNS-logical-05");
    buttons = pad_input.pressed[0];
    other_buttons = pad_input.pressed[1];
    if (((buttons | other_buttons) & 0x1F0) != 0)
    {
        sound_play_effect(0, 0x4CEB, 0);
        return 1;
    }
    buttons = pad_input.repeated[0];
    other_buttons = pad_input.repeated[1];
    page = score_flow.rank_page;
    buttons |= other_buttons;
    delta = ((buttons >> 13) & 1) - (buttons >> 15);
    page += delta;
    score_flow.rank_page = page;
    page = game_wrap_val(0, page, 3);
    score_flow.rank_page = page;
    if (delta != 0)
        sound_play_effect(0, 0x546C, 0);
    page = score_flow.rank_page;
    rec = &score_flow.rank[page];
    count = rec->count;
    scroll = rec->scroll;
    if ((sint32)count < 11)
        scroll = 0;
    else
    {
        buttons = pad_input.repeated[0];
        other_buttons = pad_input.repeated[1];
        buttons |= other_buttons;
        delta = ((buttons >> 14) & 1) - ((buttons >> 12) & 1);
        candidate = scroll + delta;
        if (candidate < count - 9)
            scroll = candidate;
        if (scroll != rec->scroll)
            sound_play_effect(0, 0x546C, 0);
    }
    page = score_flow.rank_page;
    rec->scroll = scroll;
    switch (page)
    {
        case 0:
            score_rank_draw_time(rec);
            break;
        case 1:
            score_rank_draw_survival(rec);
            break;
        case 2:
            score_rank_draw_usage(rec);
            break;
        case 3:
            score_rank_draw_win_rate(rec);
            break;
    }
    text_render_native(score_rank_text_800b97a8, 6, 1, 139, 40);
    page = score_flow.rank_page;
    tail = text_copy_to_buffer(text_buffer, text_format_prefix);
    label = score_rank_titles[page];
    text_copy_to_buffer(tail, label);
    width = (uint32)strlen((const char *)tail) * 9;
    text_render_native(text_buffer, 6, 0, 184 - (uint32)((sint32)width >> 1), 90);
    page = score_flow.rank_page;
    text_render_native(score_rank_text_800b97b8, 6, 0, 14, 2, page + 1);
    text_render_native(score_rank_text_800b97dc, 0, 63, 380, 7, 6);
    text_render_native(score_rank_text_800b97fc, 0, 63, 420, 2, 6);
    frontend_draw_face_button_icons(161, 418);
    return 0;
}

static uint32 score_rank_prepare_win_rate(SCORE_RANK_PAGE *rec)
{
    uint32 mask;
    uint32 count;
    uint32 idx;
    uint32 filled;
    GAME_VALUE_PAIR pairs[22];
    const SCORE_RECORD *src;
    uint32 wins;
    uint32 losses;
    uint32 rate;
    uint32 result;

    FUNCTION_MARKER(0x800E0218, "SLUS_004.02-BNS-logical-05");
    mask = score_flow.rank_mask & 0x003FFFFF;
    count = game_count_set_bits(mask);
    rec->count = count;
    filled = 0;
    for (idx = 0; idx < 22; ++idx)
    {
        if ((mask & ((uint32)1 << idx)) != 0)
        {
            pairs[filled].key = idx;
            src = &score_recs[32 + idx];
            wins = src->usage.wins;
            losses = src->usage.losses;
            rate = game_ratio_per_thousand(wins, wins + losses);
            wins = src->usage.wins;
            losses = src->usage.losses;
            pairs[filled].val = (rate << 20) + wins + losses;
            ++filled;
        }
    }
    result = game_sort_val_pairs(pairs, count, 0);
    for (idx = 0; (sint32)idx < (sint32)count; ++idx)
    {
        rec->label[idx] = (uint8)(pairs[idx].key & 255);
        result = (sint32)(idx + 1) < (sint32)count;
    }
    return result;
}

void score_rank_init(void)
{
    uint32 idx;
    uint32 total;
    uint32 page;
    SCORE_RANK_PAGE *rec;
    uint32 mask;
    uint32 count;
    uint32 filled;
    GAME_VALUE_PAIR pairs[22];
    sint32 reverse;

    FUNCTION_MARKER(0x800E0860, "SLUS_004.02-BNS-logical-05");
    score_flow.rank_mask = game_settings.character_unlocks & 0xFFDFFFFF;
    total = 0;
    for (idx = 0; idx < 22; ++idx)
        total += score_usage_total(idx);
    score_flow.rank_total = total;
    for (page = 0; page < 4; ++page)
    {
        rec = &score_flow.rank[page];
        rec->scroll = 0;
        rec->count = 0;
        if (page == 0)
        {
            mask = 0x3FF;
            for (idx = 0; idx < 22; ++idx)
            {
                if (score_recs[idx].time.frames <= 359998)
                    mask |= (uint32)1 << idx;
            }
            mask &= 0xFFDFFFFF;
            count = game_count_set_bits(mask);
            rec->count = count;
            filled = 0;
            for (idx = 0; idx < 22; ++idx)
            {
                if ((mask & ((uint32)1 << idx)) != 0)
                {
                    pairs[filled].key = idx;
                    pairs[filled].val = score_recs[idx].time.frames;
                    ++filled;
                }
            }
            game_sort_val_pairs(pairs, count, 1);
            for (idx = 0; idx < count; ++idx)
                rec->label[idx] = (uint8)(pairs[idx].key & 255);
        }
        else if (page == 1)
        {
            rec->count = 10;
            for (reverse = 9; reverse >= 0; --reverse)
                rec->label[reverse] = (uint8)reverse;
        }
        else if (page == 2)
        {
            mask = score_flow.rank_mask & 0x003FFFFF;
            count = game_count_set_bits(mask);
            rec->count = count;
            filled = 0;
            for (idx = 0; idx < 22; ++idx)
            {
                if ((mask & ((uint32)1 << idx)) != 0)
                {
                    pairs[filled].key = idx;
                    pairs[filled].val = score_usage_total(idx);
                    ++filled;
                }
            }
            game_sort_val_pairs(pairs, count, 0);
            for (idx = 0; (sint32)idx < (sint32)count; ++idx)
                rec->label[idx] = (uint8)(pairs[idx].key & 255);
        }
        else
            score_rank_prepare_win_rate(rec);
    }
    score_flow.rank_page = 0;
    return;
}

uint32 score_usage_total(uint32 selection)
{
    const SCORE_RECORD *entry;
    uint32 first, second, third;
    sint32 remainder;
    FUNCTION_MARKER(0x80051660, "SLUS_004.02");
    remainder = (sint32)selection % 22;
    entry = &score_recs[32 + remainder];
    first = entry->usage.played;
    second = entry->usage.losses;
    third = entry->usage.draws;
    return first + second + third;
}

uint32 score_rec_played(uint32 character)
{
    uint16 *entry;
    uint32 count;

    FUNCTION_MARKER(0x800513B4, "SLUS_004.02");
    entry = &score_recs[32 + (sint32)character % 22].usage.played;
    count = *entry + 1;
    if (count > 65535)
        count = 65535;
    *entry = count;
    count = game_settings.unlock_counter + 1;
    if (count > 65535)
        count = 65535;
    game_settings.unlock_counter = (uint16)(count);
    return game_save_mark_dirty();
}

uint32 score_rec_win(uint32 winner, uint32 loser)
{
    uint16 *entry;
    uint32 count;

    FUNCTION_MARKER(0x80051458, "SLUS_004.02");
    entry = &score_recs[32 + (sint32)winner % 22].usage.wins;
    count = *entry + 1;
    if (count > 65535)
        count = 65535;
    *entry = count;
    entry = &score_recs[32 + (sint32)loser % 22].usage.losses;
    count = *entry + 1;
    if (count > 65535)
        count = 65535;
    *entry = count;
    count = game_settings.unlock_counter + 1;
    if (count > 65535)
        count = 65535;
    game_settings.unlock_counter = (uint16)(count);
    return game_save_mark_dirty();
}

uint32 score_rec_draw(uint32 first, uint32 second)
{
    uint16 *entry;
    uint32 count;

    FUNCTION_MARKER(0x80051550, "SLUS_004.02");
    entry = &score_recs[32 + (sint32)first % 22].usage.draws;
    count = *entry + 1;
    if (count > 65535)
        count = 65535;
    *entry = count;
    count = game_settings.unlock_counter + 1;
    if (count > 65535)
        count = 65535;
    game_settings.unlock_counter = (uint16)(count);
    entry = &score_recs[32 + (sint32)second % 22].usage.draws;
    count = *entry + 1;
    if (count > 65535)
        count = 65535;
    *entry = count;
    count = game_settings.unlock_counter + 1;
    if (count > 65535)
        count = 65535;
    game_settings.unlock_counter = (uint16)(count);
    return game_save_mark_dirty();
}

static uint32 score_prepare_time_list(SCORE_PRESENTATION *control)
{
    GAME_VALUE_PAIR pairs[22];
    uint32 mask = 0x3FF;
    uint32 count;
    uint32 idx;
    uint32 pos = 0;
    uint32 sel;
    uint32 label;

    FUNCTION_MARKER(0x800C172C, "SLUS_004.02-BNS-logical-06");
    control->hold_ticks = (uint16)(150);
    for (idx = 0; idx < 22; ++idx)
    {
        if (score_recs[idx].time.frames <= 0x57E3E)
            mask |= (uint32)1 << idx;
    }
    mask &= 0x1FFFFF;
    count = game_count_set_bits(mask);
    control->count = (uint16)(count);
    for (idx = 0; idx < 22; ++idx)
    {
        if (mask & ((uint32)1 << idx))
        {
            pairs[pos].key = idx;
            pairs[pos].val = score_recs[idx].time.frames;
            ++pos;
        }
    }
    game_sort_val_pairs(pairs, count, 1);
    for (idx = 0; idx < count; ++idx)
        control->label[idx] = (uint16)(pairs[idx].key);
    if (count)
    {
        sel = (uint32)score_flow.time_name_row;
        for (idx = 0; idx < count; ++idx)
        {
            label = control->label[idx];
            if (label == sel)
                return idx;
        }
    }
    return 0xFFFFFFFF;
}

static uint32 score_sort_survival(sint32 sel_row)
{
    GAME_VALUE_PAIR pairs[10];
    uint16 first[10];
    uint16 second[10];
    uint8 names[10][4];
    uint32 found = 0xFFFFFFFF;
    uint32 idx;
    SCORE_RECORD *rec;
    uint32 label;

    FUNCTION_MARKER(0x800C189C, "SLUS_004.02-BNS-logical-06");
    for (idx = 0; idx < 10; ++idx)
    {
        rec = &score_recs[22 + idx];
        first[idx] = (uint16)rec->survival.character;
        second[idx] = (uint16)rec->survival.wins;
        strcpy((char *)names[idx], rec->survival.name);
        if ((sint32)idx == sel_row)
            found = idx;
        pairs[idx].key = idx;
        pairs[idx].val = second[idx];
    }
    game_sort_val_pairs(pairs, 10, 0);
    for (idx = 0; idx < 10; ++idx)
    {
        rec = &score_recs[22 + idx];
        label = pairs[idx].key;
        rec->survival.character = first[label];
        rec->survival.wins = second[label];
        strcpy(rec->survival.name, (const char *)names[label]);
    }
    return found;
}

static uint32 score_draw_time_list(SCORE_PRESENTATION *control)
{
    uint32 idx;
    uint32 label;
    uint32 sel;
    uint32 blink;
    uint32 y;
    uint32 *ordering;
    uint32 pos;
    uint32 packet;
    uint32 row;
    uint32 xy;

    FUNCTION_MARKER(0x800C2034, "SLUS_004.02-BNS-logical-06");
    if (control->count)
    {
        idx = 0;
        do
        {
            label = control->label[idx];
            sel = control->sel_rank;
            blink = 0;
            if (sel == idx)
                blink = (frame_clock.sampled_tick & 3) != 0;
            y = (uint32)(sint16)control->y + idx * 72;
            score_draw_time_entry(idx, label, &score_recs[label], 0, y, blink);
            ++idx;
        } while (idx < control->count);
    }
    ordering = graphics_ui_ordering_entry(8);
    pos = score_flow.name_editor.pos;
    if (pos >= 3)
        return 0x40000;
    packet = work_memory.packet_cursor;
    row = control->name_row;
    xy = ((pos * 13 + 0x129) & 0xFFFF) | ((row * 72 + 0xA0) << 16);
    packet = graphics_append_native_three_word_packet(ordering, packet, 0x600000FF, xy, 0x00040012);
    work_memory.packet_cursor = packet;
    return packet;
}

static uint32 score_draw_survival_list(SCORE_PRESENTATION *control)
{
    uint32 idx;
    uint32 label;
    uint32 sel;
    uint32 blink;
    uint32 y;
    uint32 *ordering;
    uint32 pos;
    uint32 packet;
    uint32 row;
    uint32 xy;

    FUNCTION_MARKER(0x800C2170, "SLUS_004.02-BNS-logical-06");
    if (control->count)
    {
        idx = 0;
        do
        {
            label = control->label[idx];
            sel = control->sel_rank;
            blink = 0;
            if (sel == idx)
                blink = (frame_clock.sampled_tick & 3) != 0;
            y = (uint32)(sint16)control->y + idx * 72;
            score_draw_survival_entry(idx, &score_recs[22 + label], 0, y, blink);
            ++idx;
        } while (idx < control->count);
    }
    ordering = graphics_ui_ordering_entry(8);
    pos = score_flow.name_editor.pos;
    if (pos >= 3)
        return 0x40000;
    packet = work_memory.packet_cursor;
    row = control->name_row;
    xy = ((pos * 13 + 0x129) & 0xFFFF) | ((row * 72 + 0xA0) << 16);
    packet = graphics_append_native_three_word_packet(ordering, packet, 0x600000FF, xy, 0x00040012);
    work_memory.packet_cursor = packet;
    return packet;
}

static uint32 score_draw_time_entry(uint32 idx, uint32 label, const SCORE_RECORD *entry, uint32 x, uint32 y, uint32 blink)
{
    const uint8 *pal;
    const uint8 *suffix_text;
    uint32 color;
    uint32 suffix;
    uint32 number;
    uint32 *ordering;
    uint32 packet;
    const uint8 *name;
    uint32 start;
    uint32 xy;
    sint32 frames;
    sint32 seconds;
    sint32 minutes;
    sint32 hundredths;

    FUNCTION_MARKER(0x800C0D1C, "SLUS_004.02-BNS-logical-06");
    if (y >= 552)
        return 0;
    pal = score_time_pal[blink];
    color = *pal++;
    suffix = ((sint32)idx % 10);
    if ((sint32)suffix >= 4 || idx - 10 < 10)
        suffix = 3;
    number = idx + 1;
    if ((sint32)number >= 101)
        number = 99;
    suffix_text = score_rank_suffix[suffix];
    text_render_native_strings(score_rank_format, (uint32)1, color, (uint32)1, x + 12, y - 34, number, suffix_text);
    ordering = graphics_ui_ordering_entry(4);
    packet = work_memory.packet_cursor;
    packet = spr_draw_portrait(ordering, packet, x + 76, y - 58, label << 2, 8);
    work_memory.packet_cursor = packet;
    color = *pal++;
    name = actor_get_character_rec(label, 0)->name.native;
    text_render_native_strings(score_text_format, (uint32)1, color, (uint32)0, x + 111, y - 56, name);
    color = *pal++;
    frames = (sint32)entry->time.frames;
    if (frames > 359999)
        frames = 359999;
    seconds = frames / 60;
    hundredths = (frames % 60) * 100 / 60;
    minutes = seconds / 60;
    seconds %= 60;
    text_render_native(score_time_separator_format, 1, color, 1, y - 38, x + 182, x + 217);
    text_render_native(score_time_fields_format, 1, color, 1, y - 34, x + 158, (uint32)minutes, x + 191, (uint32)seconds, x + 227, (uint32)hundredths);
    color = *pal;
    text_render_native_strings(score_text_format, (uint32)1, color, (uint32)1, x + 299, y - 34, (const uint8 *)entry->time.name);
    start = x + 8;
    xy = (start & 0xFFFF) | ((y - 14) << 16);
    ordering = graphics_ui_ordering_entry(4);
    packet = work_memory.packet_cursor;
    packet = graphics_append_native_three_word_packet(ordering, packet, 0x60909090, xy, 0x0008003E);
    xy = ((x + 70) & 0xFFFF) | ((y - 8) << 16);
    packet = graphics_append_native_three_word_packet(ordering, packet, 0x60909090, xy, ((306 - start) & 0xFFFF) | 0x00020000);
    work_memory.packet_cursor = packet;
    return packet;
}

static uint32 score_draw_survival_entry(uint32 idx, const SCORE_RECORD *entry, uint32 x, uint32 y, uint32 blink)
{
    uint32 wins;
    const uint8 *pal;
    const uint8 *suffix_text;
    uint32 color;
    uint32 suffix;
    uint32 number;
    uint32 label;
    uint32 *ordering;
    uint32 packet;
    const uint8 *name;
    uint32 start;
    uint32 xy;

    FUNCTION_MARKER(0x800C10B4, "SLUS_004.02-BNS-logical-06");
    if (y >= 552)
        return 0;
    wins = entry->survival.wins;
    if (wins >= 1000)
        wins = 999;
    pal = score_survival_pal[blink];
    color = *pal++;
    suffix = ((sint32)idx % 10);
    if ((sint32)suffix >= 4 || idx - 10 < 10)
        suffix = 3;
    number = idx + 1;
    if ((sint32)number >= 101)
        number = 99;
    suffix_text = score_rank_suffix[suffix];
    text_render_native_strings(score_rank_format, (uint32)1, color, (uint32)1, x + 12, y - 34, number, suffix_text);
    label = entry->survival.character;
    ordering = graphics_ui_ordering_entry(4);
    packet = work_memory.packet_cursor;
    packet = spr_draw_portrait(ordering, packet, x + 76, y - 58, label << 2, 8);
    work_memory.packet_cursor = packet;
    color = *pal++;
    // character 23 selects a controller mapping word instead of a character record
    name = label == 23 ? (const uint8 *)"" : actor_get_character_rec(label, 0)->name.native;
    text_render_native_strings(score_text_format, (uint32)1, color, (uint32)0, x + 111, y - 56, name);
    color = *pal++;
    if (wins < 2)
    {
        text_render_native(score_wins_val_format, 1, color, 1, x + 171, y - 34, wins);
        text_render_native(score_single_win_format, 1, color, 1, x + 217, y - 34);
    }
    else
    {
        text_render_native(score_wins_val_format, 1, color, 1, x + 158, y - 34, wins);
        text_render_native(score_multiple_wins_format, 1, color, 1, x + 204, y - 34);
    }
    color = *pal;
    text_render_native_strings(score_text_format, (uint32)1, color, (uint32)1, x + 299, y - 34, (const uint8 *)entry->survival.name);
    start = x + 8;
    xy = (start & 0xFFFF) | ((y - 14) << 16);
    ordering = graphics_ui_ordering_entry(4);
    packet = work_memory.packet_cursor;
    packet = graphics_append_native_three_word_packet(ordering, packet, 0x60909090, xy, 0x0008003E);
    xy = ((x + 70) & 0xFFFF) | ((y - 8) << 16);
    packet = graphics_append_native_three_word_packet(ordering, packet, 0x60909090, xy, ((306 - start) & 0xFFFF) | 0x00020000);
    work_memory.packet_cursor = packet;
    return packet;
}

uint32 score_rec_time(void)
{
    uint32 side;
    uint32 character;
    MATCH_STAGE_RESULT *rec;
    uint32 idx;
    uint32 total;
    SCORE_RECORD *dst;
    uint32 flags;
    FUNCTION_MARKER(0x800B46B8, "SLUS_004.02-BNS-logical-00");
    total = 0;
    side = match_control.session.variant.stage_result.row[9].side;
    character = match_control.session.variant.stage_result.row[9].character;
    score_flow.mode = (uint8)0;
    for (idx = 0; idx < 10; ++idx)
    {
        rec = &match_control.session.variant.stage_result.row[idx];
        if (rec->side != side)
            return 0;
        if (rec->character != character)
            return 0;
        total += rec->ticks;
    }
    XASSERT(character < 22);
    if (character >= 22)
        return 0;
    dst = &score_recs[character];
    if (total >= dst->time.frames)
        return 0;
    flags = score_flow.pending_names;
    score_flow.pending_names = (uint8)(flags | 1);
    score_flow.time_name_row = character;
    score_flow.character = (uint8)character;
    score_flow.pad = (uint8)side;
    dst->time.frames = total;
    memcpy(dst->time.name, score_blank_name, sizeof(score_blank_name));
    return 1;
}

uint32 score_rec_survival(uint32 side, uint32 character, uint32 score)
{
    GAME_VALUE_PAIR pairs[11];
    uint16 characters[11];
    uint16 scores[11];
    uint8 names[11][4];
    uint32 idx;
    SCORE_RECORD *rec;
    uint32 label;
    uint32 flags;
    FUNCTION_MARKER(0x800B47CC, "SLUS_004.02-BNS-logical-00");
    score_flow.mode = (uint8)1;
    for (idx = 0; idx < 10; ++idx)
    {
        if ((sint32)score_recs[22 + idx].survival.wins < (sint32)score)
            break;
    }
    if (idx == 10)
        return 0;
    score_flow.pad = (uint8)side;
    score_flow.character = (uint8)character;
    for (idx = 0; idx < 10; ++idx)
    {
        rec = &score_recs[22 + idx];
        characters[idx] = rec->survival.character;
        scores[idx] = rec->survival.wins;
        strcpy((char *)names[idx], rec->survival.name);
        pairs[idx].key = idx;
        pairs[idx].val = scores[idx];
    }
    scores[10] = score;
    characters[10] = character;
    memcpy(names[10], score_blank_name, sizeof(score_blank_name));
    pairs[10].key = 10;
    pairs[10].val = score;
    game_sort_val_pairs(pairs, 11, 0);
    for (idx = 0; idx < 10; ++idx)
    {
        label = pairs[idx].key;
        rec = &score_recs[22 + idx];
        if (label == 10)
            score_flow.survival_name_row = idx;
        rec->survival.character = characters[label];
        rec->survival.wins = scores[label];
        strcpy(rec->survival.name, (const char *)names[label]);
    }
    flags = score_flow.pending_names;
    score_flow.pending_names = (uint8)(flags | 2);
    return 1;
}

uint32 score_survival_pos(uint32 score)
{
    uint32 idx;
    FUNCTION_MARKER(0x800B467C, "SLUS_004.02-BNS-logical-00");
    for (idx = 0; idx < 10; ++idx)
    {
        if ((sint32)score_recs[22 + idx].survival.wins < (sint32)score)
            return idx + 1;
    }
    return 0;
}

static void score_name_begin(uint32 pad, uint32 character)
{
    SCORE_NAME_EDITOR *output = &score_flow.name_editor;

    FUNCTION_MARKER(0x800C2E48, "SLUS_004.02-BNS-logical-06");
    output->pad = (uint16)pad;
    output->character = (uint16)character;
    memcpy(output->name, score_blank_name, sizeof(score_blank_name));
    output->pos = (uint16)(0);
    output->symbol = (uint16)(0);
    output->button_event = (uint8)(0);
    output->move_event = (uint8)(0);
    return;
}

static const uint32 score_showcase_excluded_stages[4] = {5, 7, 6, 12};

static uint32 score_showcase_stage_allowed(uint32 candidate)
{
    uint32 idx;

    FUNCTION_MARKER(0x800C35B0, "SLUS_004.02-BNS-logical-06");
    for (idx = 0; idx < 4; ++idx)
    {
        if (score_showcase_excluded_stages[idx] == candidate)
            return 0;
    }
    return 1;
}

static uint32 score_showcase_select_stage(void)
{
    uint32 candidate;
    sint32 x;
    sint32 z;
    sint32 sample;

    FUNCTION_MARKER(0x800C331C, "SLUS_004.02-BNS-logical-06");
    match_control.session.mode = (uint32)(6);
    match_control.session.selection_status = (uint8)(0);
    match_control.demo_active = (uint16)(1);
    for (;;)
    {
        candidate = score_flow.stage_cursor % 13;
        score_flow.stage_cursor = (uint8)(candidate);
        if (score_showcase_stage_allowed(score_flow.stage_cursor))
            break;
        score_flow.stage_cursor = (uint8)(score_flow.stage_cursor + 1);
    }
    candidate = score_flow.stage_cursor;
    score_flow.stage_cursor = (uint8)(candidate + 1);
    stage_selection.stage = (uint16)candidate;
    stage_scene_load_cached_resources();
    sample = rsin(4096);
    score_flow.showcase_orbit_angle = 3072;
    x = sample * 5000 / 4096;
    sample = rsin(3072);
    z = sample * 5000 / 4096;
    actor_pose_root[0].word[5] = (uint32)(0 - 1000);
    actor_pose_root[1].word[5] = (uint32)(1000);
    actor_pose_root[0].word[7] = (uint32)(0);
    actor_pose_root[1].word[7] = (uint32)(0);
    score_flow.showcase_camera.data.pos.x = (sint16)x;
    score_flow.showcase_camera.data.pos.y = -1400;
    score_flow.showcase_camera.data.pos.z = (sint16)z;
    score_flow.showcase_camera.data.pitch = 0;
    score_flow.showcase_camera.data.yaw = 0;
    score_flow.showcase_camera.data.roll = 0;
    return 0 - 1400;
}

static uint32 score_showcase_start(void)
{
    FUNCTION_MARKER(0x800C2DBC, "SLUS_004.02-BNS-logical-06");
    frame_clock_adjust_draw_hold(1);
    score_showcase_select_stage();
    return frame_clock_adjust_draw_hold(0);
}

void score_prepare_scr(void)
{
    uint32 *ordering;
    uint32 packet;

    FUNCTION_MARKER(0x800501C0, "SLUS_004.02");
    switch ((sint16)game_flow.phase)
    {
        case 0:
            work_memory_configure(5);
            frame_clock_set_manual(0);
            resource_cache_invalidate(16);
            game_flow.phase = (uint16)1;
            return;
        case 1:
            sound_stop_music_and_voices(0);
            pad_reset_rumble_events();
            if (!score_flow.pending_names)
                game_save_flush_autosave();
            resource_schedule_overlay(6);
            resource_transition(16, 2);
            return;
        case 2:
        case 3:
            game_flow.phase = (uint16)(game_flow.phase + 1);
            break;
        case 4:
            score_showcase_start();
            game_flow.phase = (uint16)(game_flow.phase + 1);
            goto wait_for_card;
        case 5:
        wait_for_card:
            if (game_save_draw_notice())
                return;
            game_flow.scr = (uint16)17;
            game_flow.phase = (uint16)0;
            break;
        default:
            return;
    }
    ordering = graphics_ui_ordering_entry(0);
    packet = work_memory.packet_cursor;
    packet = scr_append_opaque_backdrop(ordering, packet, 0);
    work_memory.packet_cursor = packet;
}

static uint32 score_showcase_draw(void)
{
    CAMERA_TRANSFORM transform;
    uint32 yaw;
    uint32 angle;
    sint32 sample;
    sint32 x;
    sint32 z;

    FUNCTION_MARKER(0x800C34BC, "SLUS_004.02-BNS-logical-06");
    yaw = (uint32)score_flow.showcase_camera.data.yaw;
    angle = (score_flow.showcase_orbit_angle - 3) & 0xFFF;
    score_flow.showcase_camera.data.yaw = (sint32)(yaw - 3);
    sample = rcos(angle);
    score_flow.showcase_orbit_angle = (uint16)angle;
    x = sample * 5000 / 4096;
    sample = rsin(angle);
    z = sample * 5000 / 4096;
    score_flow.showcase_camera.data.pos.x = (sint16)x;
    score_flow.showcase_camera.data.pos.z = (sint16)z;
    transform = score_flow.showcase_camera;
    camera_publish_transform(&transform);
    stage_scene_draw_frame(&actor_identity[0], &actor_identity[1]);
    return stage_scene_draw_objects();
}

void score_scr_update(void)
{
    SCORE_PRESENTATION *control = &score_flow.presentation;
    uint32 flags;
    uint32 mode;
    uint32 val;
    uint32 count;
    uint32 result;
    uint32 idx;
    uint32 packet;
    uint32 *ordering;
    uint32 saved_packet;
    const UI_PACKET_BANK *saved_bank;
    UI_PACKET_BANK packet_bank;
    uint32 bank;
    uint32 target_word;
    sint32 sel_row;
    sint32 target;
    sint32 step;

    FUNCTION_MARKER(0x800C2434, "SLUS_004.02-BNS-logical-06");
    if ((sint16)game_flow.phase >= 2 && pad_any_start_pressed())
    {
        if (score_flow.pending_names)
        {
            score_name_update(2);
            if (score_flow.pending_names & 1)
                strcpy(score_recs[score_flow.time_name_row].time.name, score_flow.name_editor.name);
            if (score_flow.pending_names & 2)
                strcpy(score_recs[22 + score_flow.survival_name_row].survival.name, score_flow.name_editor.name);
            score_flow.pending_names = (uint8)(0);
            game_save_mark_dirty();
        }
        sound_stop_music_and_voices(1);
        sound_play_transition_effect();
        game_flow_start_frontend(4);
        return;
    }
    switch ((sint16)game_flow.phase)
    {
        case 0:
            if (!score_flow.pending_names)
            {
                val = pad_input.held[1];
                mode = score_flow.mode;
                if (val & 0x2000)
                    mode = 0;
                else if (val & 0x8000)
                    mode = 1;
                else if (val & 0x1000)
                    mode = 2;
                score_flow.mode = (uint8)(mode);
            }
            mode = score_flow.mode;
            {
                const FRONTEND_RESOURCE *tex = mode < sizeof(score_tex_assets) / sizeof(score_tex_assets[0]) ? &score_tex_assets[mode] : NULL;
                tim_load_archive_entry(tex ? tex->data : NULL, tex ? tex->bytes : 0);
            }
            game_flow.phase = (uint16)(1);
            goto phase_one;
        case 1:
        phase_one:
            if (!score_flow.pending_names)
            {
                mode = score_flow.mode;
                if (mode == 0)
                    score_prepare_time_list(control);
                else if (mode == 1)
                {
                    result = score_sort_survival(score_flow.survival_name_row);
                    if (result != 0xFFFFFFFF)
                        score_flow.survival_name_row = (sint32)result;
                    control->count = (uint16)(10);
                    for (idx = 0; idx < 10; ++idx)
                        control->label[9 - idx] = (uint16)(9 - idx);
                    control->hold_ticks = (uint16)(150);
                }
                else if (mode == 2)
                    score_prepare_usage_list(control);
                control->sel_rank = (uint16)(0xFFFF);
            }
            else
            {
                music_play(2, 0);
                flags = score_flow.pending_names;
                if (flags & 1)
                {
                    score_flow.mode = (uint8)(0);
                    result = score_prepare_time_list(control);
                    control->sel_rank = (uint16)(result);
                }
                else if (flags & 2)
                {
                    sel_row = score_flow.survival_name_row;
                    score_flow.mode = (uint8)(1);
                    result = score_sort_survival(sel_row);
                    if (result != 0xFFFFFFFF)
                        score_flow.survival_name_row = (sint32)result;
                    control->count = (uint16)(10);
                    for (idx = 0; idx < 10; ++idx)
                        control->label[9 - idx] = (uint16)(9 - idx);
                    control->hold_ticks = (uint16)(150);
                    control->sel_rank = (uint16)(result);
                }
                else
                {
                    score_flow.mode = (uint8)(2);
                    score_flow.pending_names = (uint8)(0);
                    break;
                }
                val = score_flow.pad;
                count = score_flow.character;
                score_name_begin(val, count);
            }
            control->timer = (uint16)(0);
            control->mode = (uint16)(0);
            game_flow.phase = (uint16)(2);
            break;
        case 2:
            control->mode = (uint16)(1);
            game_flow.timer = (uint32)(0);
            game_flow.phase = (uint16)(3);
            goto phase_three;
        case 3:
        phase_three:
            packet = work_memory.packet_cursor;
            ordering = graphics_ui_ordering_entry(0);
            val = game_flow.timer;
            packet = scr_append_fade(ordering + 7, packet, (sint32)val);
            val = game_flow.timer;
            work_memory.packet_cursor = packet;
            val += 8;
            game_flow.timer = (uint32)(val);
            if ((sint32)val >= 256)
                game_flow.phase = (uint16)(score_flow.pending_names ? 10 : 4);
            break;
        case 4:
            count = control->count;
            val = count % 5;
            control->revealed_count = (uint32)(count);
            if (!val)
                val = 5;
            control->scroll_start = (uint32)(count - val);
            control->mode = (uint16)(2);
            val = control->revealed_count;
            game_flow.phase = (uint16)(5);
            control->y = (uint16)(168 - val * 72);
            break;
        case 5:
            val = control->scroll_start;
            count = control->y;
            control->target_y = (uint16)(168 - val * 72);
            target = (sint16)control->target_y;
            val = count + 12;
            control->y = (uint16)(val);
            target_word = control->target_y;
            if ((sint16)val >= target)
            {
                val = control->scroll_start;
                control->y = (uint16)(target_word);
                control->timer = (uint16)(0);
                control->reveal_a = (uint16)(0);
                game_flow.phase = (uint16)(6);
                control->revealed_count = (uint32)(val);
            }
            break;
        case 6:
            val = control->timer;
            control->reveal_a = (uint16)(val < 64 ? val : 64);
            val = control->timer;
            count = control->hold_ticks;
            val += 1;
            control->timer = (uint16)(val);
            if ((val & 0xFFFF) < count)
                break;
            val = control->scroll_start;
            if ((sint32)val > 0)
            {
                control->scroll_start = (uint32)(val - 5);
                game_flow.phase = (uint16)(5);
            }
            else
            {
                game_flow.timer = (uint32)(0);
                game_flow.phase = (uint16)(7);
            }
            break;
        case 7:
            val = game_flow.timer + 1;
            game_flow.timer = (uint32)(val);
            if ((sint32)val >= 60)
                game_flow.phase = (uint16)(8);
            break;
        case 8:
            game_flow.timer = (uint32)(256);
            game_flow.phase = (uint16)(9);
            goto phase_nine;
        case 9:
        phase_nine:
            packet = work_memory.packet_cursor;
            ordering = graphics_ui_ordering_entry(0);
            val = game_flow.timer;
            packet = scr_append_fade(ordering + 7, packet, (sint32)val);
            val = game_flow.timer;
            work_memory.packet_cursor = packet;
            val -= 8;
            game_flow.timer = (uint32)(val);
            if ((sint32)val <= 0)
            {
                control->mode = (uint16)(0);
                game_flow.phase = (uint16)(14);
            }
            break;
        case 10:
            val = control->sel_rank;
            count = control->count;
            if (val < 2)
            {
                control->scroll_start = (uint32)(0);
                control->name_row = (uint16)(val);
            }
            else if ((sint32)(count - 3) < (sint32)val)
            {
                control->scroll_start = (uint32)(count - 5);
                control->name_row = (uint16)(5 - (count - val));
            }
            else
            {
                control->scroll_start = (uint32)(val - 2);
                control->name_row = (uint16)(2);
            }
            control->mode = (uint16)(2);
            count = control->count;
            control->reveal_a = (uint16)(64);
            game_flow.phase = (uint16)(11);
            control->revealed_count = (uint32)(0);
            control->y = (uint16)(168 - count * 72);
            break;
        case 11:
            val = control->scroll_start;
            target = (sint16)control->y;
            val = 168 - val * 72;
            step = ((sint32)(sint16)val - target + 15) >> 4;
            control->target_y = (uint16)(val);
            if (!step)
                step = 1;
            else if (step >= 17)
                step = 16;
            val = control->y;
            target = (sint16)control->target_y;
            val += (uint32)step;
            control->y = (uint16)(val);
            target_word = control->target_y;
            if ((sint16)val >= target)
            {
                control->timer = (uint16)(3000);
                control->y = (uint16)(target_word);
                control->mode = (uint16)(3);
                game_flow.phase = (uint16)(12);
            }
            break;
        case 12:
            val = control->timer - 1;
            control->timer = (uint16)(val);
            result = score_name_update((val & 0xFFFF) == 0);
            if (score_flow.pending_names & 1)
                strcpy(score_recs[score_flow.time_name_row].time.name, score_flow.name_editor.name);
            if (score_flow.pending_names & 2)
                strcpy(score_recs[22 + score_flow.survival_name_row].survival.name, score_flow.name_editor.name);
            if (score_flow.name_editor.button_event)
                sound_play_effect(0, 0x50F4, 0);
            if (score_flow.name_editor.move_event)
                sound_play_effect(0, 0x55F5, 0);
            if (result)
            {
                score_flow.pending_names = (uint8)(0);
                game_save_mark_dirty();
                control->mode = (uint16)(4);
                game_flow.timer = (uint32)(0);
                game_flow.phase = (uint16)(13);
            }
            break;
        case 13:
            val = game_flow.timer + 1;
            game_flow.timer = (uint32)(val);
            if ((sint32)val >= 120)
            {
                music_volume_fade(0, 60);
                game_flow.phase = (uint16)(8);
            }
            break;
        case 14:
            val = (score_flow.mode + 1) % 3;
            control->mode = (uint16)(0);
            score_flow.mode = (uint8)(val);
            game_flow_start_frontend(3);
            break;
        default:
            break;
    }
    bank = frame_clock.draw_bank;
    saved_packet = work_memory.packet_cursor;
    mode = control->mode;
    saved_bank = work_memory.ui_packet_bank;
    if (!gpu_register_packet_range(score_packets, sizeof(score_packets)))
        abort();
    packet_bank.words = score_packets[bank];
    packet_bank.size = sizeof(score_packets[bank]);
    work_memory.ui_packet_bank = &packet_bank;
    work_memory.packet_cursor = 0;
    switch (mode)
    {
        case 0:
            ordering = graphics_ui_ordering_entry(0);
            packet = work_memory.packet_cursor;
            packet = scr_append_opaque_backdrop(ordering, packet, 0);
            work_memory.packet_cursor = packet;
            break;
        case 1:
            score_draw_background(score_flow.mode);
            goto draw_scene;
        case 2:
            score_draw_background(score_flow.mode);
            score_draw_reveal_rows(score_flow.mode);
            goto draw_scene;
        case 3:
            ordering = graphics_ui_ordering_entry(0);
            packet = work_memory.packet_cursor;
            val = (control->name_row * 72 + 104) << 16;
            packet = graphics_append_native_three_word_packet(ordering, packet, 0x62100000, val, 0x00480170);
            packet = graphics_append_native_draw_mode(ordering, packet, 0);
            work_memory.packet_cursor = packet;
            goto countdown_text;
        case 4:
        countdown_text:
            val = control->timer;
            if (val)
                val = (val + 59) / 60;
            text_render_native(score_countdown_format, 1, 6, 1, 316, 48, val);
            score_draw_background(score_flow.mode);
            score_draw_focused_rows(score_flow.mode);
        draw_scene:
            stage_scene_request_overlay();
            score_showcase_draw();
            break;
        default:
            break;
    }
    work_memory.ui_packet_bank = saved_bank;
    work_memory.packet_cursor = saved_packet;
}

static uint32 score_name_update(uint32 mode)
{
    SCORE_NAME_EDITOR *output = &score_flow.name_editor;
    uint8 candidate[4];
    uint32 pad;
    uint32 sel;
    uint32 held;
    uint32 pressed;
    uint32 pos;
    uint32 character;
    uint32 val;
    const uint8 *src;
    uint32 idx;
    sint32 dir;

    FUNCTION_MARKER(0x800C2E90, "SLUS_004.02-BNS-logical-06");
    output->button_event = (uint8)(0);
    output->move_event = (uint8)(0);
    if (mode == 1)
        goto complete_name;
    if (mode == 2)
        goto restore_name;
    if (mode != 0)
        return 0;
    pad = output->pad;
    sel = output->symbol;
    held = pad_input.repeated[(pad * 2) >> 1];
    pressed = pad_input.pressed[(pad * 2) >> 1];
    dir = (sint32)((held >> 13) & 1) - (sint32)(held >> 15);
    if (dir)
        output->move_event = (uint8)(1);
    sel = game_wrap_val(0, sel + (uint32)dir, 39);
    pos = output->pos;
    output->symbol = (uint16)(sel);
    character = 0;
    if (pos < 3)
        character = score_name_alphabet[output->symbol];
    pos = output->pos;
    output->name[pos] = (char)(uint8)(character);
    if (!(pressed & 0xF0))
        return 0;
    output->button_event = (uint8)(1);
    if (character == '<')
    {
        pos = output->pos;
        if (pos)
        {
            output->name[pos] = (char)(uint8)(' ');
            pos = output->pos;
            output->pos = (uint16)(pos - 1);
        }
        return 0;
    }
    if (character == '=')
        goto complete_name;
    pos = output->pos;
    output->name[pos] = (char)(uint8)(character);
    pos = output->pos + 1;
    output->pos = (uint16)(pos);
    if ((pos & 0xFFFF) < 3)
        return 0;
    if (!(game_settings.character_unlocks & 0x20000))
    {
        for (idx = 0; idx < 4; ++idx)
            candidate[idx] = (uint8)output->name[idx];
        pos = output->pos;
        while (pos < 3)
            candidate[pos++] = ' ';
        candidate[3] = 0;
        if (strcmp("GON", (const char *)candidate) == 0)
            game_settings_unlock_character(17);
    }
complete_name:
    pos = output->pos;
    while (pos < 3)
    {
        output->name[pos] = (char)(uint8)(' ');
        ++pos;
    }
    output->name[3] = (char)(uint8)(0);
    output->pos = (uint16)(3);
    for (idx = 0; idx < 5; ++idx)
    {
        if (strcmp(score_name_rejected[idx], output->name) == 0)
            goto restore_name;
    }
    return 1;
restore_name:
    src = actor_get_character_rec(output->character, 0)->name.native;
    for (idx = 0; idx < 3; ++idx)
    {
        val = src[idx];
        output->name[idx] = (char)(uint8)(val);
    }
    output->name[3] = (char)(uint8)(0);
    if (mode == 2)
        output->pos = (uint16)(3);
    return 1;
}

static uint32 score_prepare_usage_list(SCORE_PRESENTATION *control)
{
    GAME_VALUE_PAIR pairs[22];
    uint32 mask = 0x3FF;
    uint32 total = 0;
    uint32 count;
    uint32 idx;
    uint32 pos = 0;
    uint32 val;

    FUNCTION_MARKER(0x800C19B8, "SLUS_004.02-BNS-logical-06");
    for (idx = 0; idx < 22; ++idx)
    {
        val = score_usage_total(idx);
        if (val)
        {
            mask |= (uint32)1 << idx;
            total += val;
        }
    }
    mask &= 0x1FFFFF;
    count = game_count_set_bits(mask);
    control->count = (uint16)(count);
    for (idx = 0; idx < 22; ++idx)
    {
        if (mask & ((uint32)1 << idx))
        {
            pairs[pos].key = idx;
            val = score_usage_total(idx);
            pairs[pos].val = val;
            ++pos;
            val = game_ratio_per_thousand(val, total);
            control->ratio[idx] = (uint16)(val);
        }
    }
    game_sort_val_pairs(pairs, count, 0);
    for (idx = 0; idx < count; ++idx)
        control->label[idx] = (uint16)(pairs[idx].key);
    control->hold_ticks = (uint16)(150);
    val = control->ratio[pairs[0].key];
    control->top_ratio = (uint16)(val);
    return val;
}

static uint32 score_draw_reveal_rows(uint32 mode)
{
    SCORE_PRESENTATION *control = &score_flow.presentation;
    uint32 *ordering;
    uint32 packet;
    uint32 idx;
    uint32 label;
    uint32 ratio;
    uint32 top_ratio;
    uint32 flags;
    uint32 y;
    sint32 revealed;
    PSX_RECT rect;

    FUNCTION_MARKER(0x800C1DE8, "SLUS_004.02-BNS-logical-06");
    ordering = graphics_ui_ordering_entry(4);
    packet = work_memory.packet_cursor;
    packet = graphics_append_native_draw_area(ordering, packet, &render_viewport);
    work_memory.packet_cursor = packet;
    if (mode == 0)
    {
        if (control->count)
        {
            idx = 0;
            do
            {
                label = control->label[idx];
                y = (uint32)(sint16)control->y + idx * 72;
                score_draw_time_entry(idx, label, &score_recs[label], 0, y, 0);
                ++idx;
            } while (idx < control->count);
        }
    }
    else if (mode == 1)
    {
        if (control->count)
        {
            idx = 0;
            do
            {
                label = control->label[idx];
                y = (uint32)(sint16)control->y + idx * 72;
                score_draw_survival_entry(idx, &score_recs[22 + label], 0, y, 0);
                ++idx;
            } while (idx < control->count);
        }
    }
    else if (mode == 2)
    {
        if (control->count)
        {
            idx = 0;
            do
            {
                label = control->label[idx];
                revealed = (sint32)control->revealed_count;
                ratio = control->ratio[label];
                flags = 0;
                if ((sint32)idx >= revealed)
                    flags = control->reveal_a;
                y = (uint32)(sint16)control->y + idx * 72;
                top_ratio = control->top_ratio;
                score_draw_usage_entry(idx, label, ratio, top_ratio, flags, 0, y, 0);
                ++idx;
            } while (idx < control->count);
        }
    }
    packet = work_memory.packet_cursor;
    rect.x = 0;
    rect.y = 96;
    rect.w = 368;
    rect.h = 360;
    packet = graphics_append_native_draw_area(ordering, packet, &rect);
    work_memory.packet_cursor = packet;
    return packet;
}

static uint32 score_draw_focused_rows(uint32 mode)
{
    SCORE_PRESENTATION *control = &score_flow.presentation;
    uint32 *ordering;
    uint32 packet;
    uint32 idx;
    uint32 label;
    uint32 ratio;
    uint32 top_ratio;
    uint32 flags;
    uint32 y;
    sint32 revealed;
    PSX_RECT rect;

    FUNCTION_MARKER(0x800C22A8, "SLUS_004.02-BNS-logical-06");
    ordering = graphics_ui_ordering_entry(4);
    packet = work_memory.packet_cursor;
    packet = graphics_append_native_draw_area(ordering, packet, &render_viewport);
    work_memory.packet_cursor = packet;
    if (mode == 0)
        score_draw_time_list(control);
    else if (mode == 1)
        score_draw_survival_list(control);
    else if (mode == 2)
    {
        if (control->count)
        {
            idx = 0;
            do
            {
                label = control->label[idx];
                revealed = (sint32)control->revealed_count;
                ratio = control->ratio[label];
                flags = 0;
                if ((sint32)idx >= revealed)
                    flags = control->reveal_a;
                y = (uint32)(sint16)control->y + idx * 72;
                top_ratio = control->top_ratio;
                score_draw_usage_entry(idx, label, ratio, top_ratio, flags, 0, y, 0);
                ++idx;
            } while (idx < control->count);
        }
    }
    packet = work_memory.packet_cursor;
    rect.x = 0;
    rect.y = 96;
    rect.w = 368;
    rect.h = 368;
    packet = graphics_append_native_draw_area(ordering, packet, &rect);
    work_memory.packet_cursor = packet;
    return packet;
}

static uint32 score_draw_usage_entry(uint32 idx, uint32 label, uint32 ratio, uint32 top_ratio, uint32 flags, uint32 x, uint32 y, uint32 blink)
{
    uint32 product;
    uint32 scaled;
    uint32 quotient;
    uint32 bar;
    uint32 disp;
    const uint8 *pal;
    const uint8 *suffix_text;
    uint32 color;
    uint32 suffix;
    uint32 number;
    uint32 *ordering;
    uint32 packet;
    const uint8 *name;
    uint32 tens;
    uint32 units;
    uint32 start;
    uint32 xy;

    FUNCTION_MARKER(0x800C13C4, "SLUS_004.02-BNS-logical-06");
    if (y >= 552)
        return 0;
    if (top_ratio)
    {
        product = ratio * flags;
        scaled = product * 1000;
        if (scaled == 0x80000000 && top_ratio == 0xFFFFFFFF)
            quotient = 0x80000000;
        else
            quotient = ((sint32)scaled / (sint32)top_ratio);
        disp = ((sint32)product >> 6);
        bar = ((sint32)quotient >> 6);
    }
    else
    {
        bar = 0;
        disp = 0;
    }
    pal = score_usage_pal[blink];
    color = *pal++;
    suffix = ((sint32)idx % 10);
    if ((sint32)suffix >= 4 || idx - 10 < 10)
        suffix = 3;
    number = idx + 1;
    if ((sint32)number >= 101)
        number = 99;
    suffix_text = score_rank_suffix[suffix];
    text_render_native_strings(score_rank_format, (uint32)1, color, (uint32)1, x + 12, y - 34, number, suffix_text);
    ordering = graphics_ui_ordering_entry(4);
    packet = work_memory.packet_cursor;
    packet = spr_draw_portrait(ordering, packet, x + 76, y - 58, label << 2, 8);
    work_memory.packet_cursor = packet;
    color = *pal++;
    name = actor_get_character_rec(label, 0)->name.native;
    text_render_native_strings(score_text_format, (uint32)1, color, (uint32)0, x + 111, y - 56, name);
    color = *pal;
    if ((sint32)disp > 1000)
        disp = 1000;
    if (disp == 1000 || disp == 0)
    {
        text_render_native(disp ? score_full_percent_format : score_zero_percent_format, 1, color, 1, x + 283, y - 34, 0, x + 325, y - 30);
    }
    else
    {
        tens = ((sint32)disp / 10);
        units = disp - tens * 10;
        text_render_native(score_percent_fields_format, 1, color, 1, x + 281, y - 34, tens, 0, x + 308, y - 30, x + 315, units);
    }
    score_draw_usage_bar(label, bar, x + 273, y - 34);
    start = x + 8;
    xy = (start & 0xFFFF) | ((y - 14) << 16);
    ordering = graphics_ui_ordering_entry(4);
    packet = work_memory.packet_cursor;
    packet = graphics_append_native_three_word_packet(ordering, packet, 0x60909090, xy, 0x0008003E);
    xy = ((x + 70) & 0xFFFF) | ((y - 8) << 16);
    packet = graphics_append_native_three_word_packet(ordering, packet, 0x60909090, xy, ((306 - start) & 0xFFFF) | 0x00020000);
    work_memory.packet_cursor = packet;
    return packet;
}

static uint32 score_draw_usage_bar(uint32 label, uint32 level, uint32 x, uint32 y)
{
    uint32 *ordering;
    uint32 packet;
    const SCORE_BAR_COLORS *colors;
    uint32 width;
    uint32 left;
    uint32 left_top;
    uint32 right_top;
    uint32 left_bottom;
    uint32 right_bottom;
    uint32 outer_top;
    uint32 outer_bottom;
    uint32 first;
    uint32 second;
    uint32 product;

    FUNCTION_MARKER(0x800C0B34, "SLUS_004.02-BNS-logical-06");
    ordering = graphics_ui_ordering_entry(4);
    packet = work_memory.packet_cursor;
    if ((sint32)level >= 1001)
        level = 1000;
    product = level * 129;
    width = (sint32)(sint16)((sint32)product / 1000);
    if (!width)
        return 0;
    colors = &score_bar_colors[label];
    first = colors->fill_left;
    second = colors->fill_right;
    left = x - width;
    left_top = (left & 0xFFFF) | (y << 16);
    right_top = (x & 0xFFFF) | (y << 16);
    left_bottom = (left & 0xFFFF) | ((y + 24) << 16);
    right_bottom = (x & 0xFFFF) | ((y + 24) << 16);
    packet = graphics_append_native_gouraud_quad(ordering, packet, first | 0x38000000, second, first, second, left_top, right_top, left_bottom, right_bottom);
    first = colors->edge;
    outer_top = ((left - 6) & 0xFFFF) | ((y - 8) << 16);
    outer_bottom = ((left - 6) & 0xFFFF) | ((y + 16) << 16);
    packet = graphics_append_flat_quad(ordering, packet, first | 0x28000000, outer_top, left_top, outer_bottom, left_bottom);
    first = colors->cap_left;
    second = colors->cap_right;
    packet = graphics_append_native_gouraud_quad(ordering, packet, first | 0x38000000, second, first, second, outer_top, ((x - 8) & 0xFFFF) | ((y - 8) << 16), left_top, right_top);
    packet = graphics_append_native_draw_mode(ordering, packet, 0);
    work_memory.packet_cursor = packet;
    return packet;
}

static uint32 score_draw_background(uint32 unused_mode)
{
    uint32 *ordering;
    uint32 packet;

    FUNCTION_MARKER(0x800C1B18, "SLUS_004.02-BNS-logical-06");
    ordering = graphics_ui_ordering_entry(4);
    packet = work_memory.packet_cursor;
    packet = spr_draw_tex_rect(ordering, packet, 0, 36, 128, 48, 384, 0, 0x7F50, 128);
    packet = spr_draw_tex_rect(ordering, packet, 128, 36, 112, 48, 384, 48, 0x7F50, 128);
    packet = graphics_append_gouraud_textured_quad(ordering, packet, 0x3E808080, 0x00606060, 0x00808080, 0x00606060, 0x002400F0, 0x00240100, 0x005400F0, 0x00540100, 0x7F503070, 0x00A63080, 0x60806070);
    packet = graphics_append_gouraud_textured_quad(ordering, packet, 0x3E808080, 0x00606060, 0x00808080, 0x00606060, 0x002400F0, 0x00240100, 0x005400F0, 0x00540100, 0x7FD03070, 0x00C63080, 0x60806070);
    packet = graphics_append_gouraud_textured_quad(ordering, packet, 0x3E606060, 0x00101010, 0x00606060, 0x00101010, 0x00240100, 0x00240170, 0x00540100, 0x00540170, 0x7F506000, 0x00A66070, 0x90709000);
    packet = graphics_append_gouraud_textured_quad(ordering, packet, 0x3E606060, 0x00101010, 0x00606060, 0x00101010, 0x00240100, 0x00240170, 0x00540100, 0x00540170, 0x7FD06000, 0x00C66070, 0x90709000);
    work_memory.packet_cursor = packet;
    return packet;
}

static uint32 score_rank_draw_wins(uint32 wins, uint32 x, uint32 y)
{
    const uint8 *label;
    uint32 digits;
    uint8 *tail;
    uint8 *text_buffer = render_workspace.text_buffer;
    const uint8 *format;

    FUNCTION_MARKER(0x800DF558, "SLUS_004.02-BNS-logical-05");
    label = (sint32)wins < 2 ? score_rank_text_800b96a0 : score_rank_text_800b96a4;
    if ((sint32)wins < 10)
        digits = 1;
    else if ((sint32)wins < 100)
        digits = 2;
    else
        digits = 3;
    if ((sint32)wins > 99999999)
        wins = 99999999;
    tail = text_copy_to_buffer(text_buffer, score_rank_text_800b9634);
    text_copy_to_buffer(tail, score_rank_text_800b9640);
    format = score_rank_decimal[digits - 1];
    text_copy_to_buffer(tail + 3 - digits, format);
    text_render_native(text_buffer, 6, 0, x, y, wins);
    return text_render_native_strings(score_rank_text_800b96ac, 6, 0, x + 36, y, label);
}

uint32 score_survival_draw_rank(sint32 rank, uint32 y)
{
    uint8 *tail;
    uint8 *text_buffer = render_workspace.text_buffer;
    sint32 suffix;
    uint32 style;
    FUNCTION_MARKER(0x800F006C, "SLUS_004.02-BNS-logical-09");
    tail = text_copy_to_buffer(text_buffer, text_format_prefix);
    suffix = rank;
    if (rank >= 5)
        suffix = 4;
    if (rank != 0)
    {
        sint32 displayed;
        sint32 tens;
        uint32 ones;
        const uint8 *text;
        tail = text_copy_to_buffer(tail, rank_mode_text_800b90a0);
        displayed = rank;
        if (displayed >= 101)
            displayed = 99;
        tens = displayed / 10;
        ones = (uint32)displayed - (uint32)tens * 10;
        tail[0] = (tens != 0 ? (uint32)tens + 48 : 32);
        tail[1] = (ones + 48);
        text = score_survival_suffixes[(uint32)suffix - 1];
        text_copy_to_buffer(tail + 2, text);
        style = (frame_clock.sampled_tick & 2) != 0 ? 6 : 2;
        text_render_native(text_buffer, 5, 1, 86, y, style);
        tail = text_copy_to_buffer(text_buffer, text_format_prefix);
        text_copy_to_buffer(tail, rank_mode_text_800b90b0);
        return text_render_native(text_buffer, 5, 1, 67, y + 28);
    }
    style = (frame_clock.sampled_tick & 16) != 0 ? 5 : 2;
    tail = text_copy_to_buffer(text_buffer, text_format_prefix);
    text_copy_to_buffer(tail, rank_mode_text_800b90c4);
    return text_render_native(text_buffer, style, 1, 34, y + 26);
}

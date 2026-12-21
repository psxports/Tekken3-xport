#include <stdlib.h>
#include <string.h>

#include "render_scratch.h"
#include "game_functions.h"
#include "frontend_assets.h"
#include "resource_files.h"

typedef struct EXTRAS_BACKGROUND_STATE
{
    uint32 scroll;
    uint32 ticker;
} EXTRAS_BACKGROUND_STATE;

typedef char EXTRAS_BACKGROUND_STATE_LAYOUT[(sizeof(EXTRAS_BACKGROUND_STATE) == 8 && offsetof(EXTRAS_BACKGROUND_STATE, ticker) == 4) ? 1 : -1];

void extras_results_initialize_background(void)
{
    EXTRAS_BACKGROUND_STATE *background = work_resource_results_background();

    // retain original entry carry before overlay and archive writes
    background->scroll = 0x30DF322Eu;
    background->ticker = 0xE3F30F01u;
}

void extras_results_restore_component_background(uint32 component)
{
    EXTRAS_BACKGROUND_STATE *background = work_resource_results_background();

    switch (component)
    {
        case 4:
            background->scroll = 0x0280A702u;
            background->ticker = 0x03E702C7u;
            break;
        case 7:
            background->scroll = 0xF9A3FA23u;
            background->ticker = 0xF784FE03u;
            break;
        case 8:
            background->scroll = 0x3C02800Cu;
            background->ticker = 0x08040821u;
            break;
        default:
            break;
    }
}

enum
{
    EXTRAS_BACKGROUND_MAX_BYTES = 1708
};

typedef struct TEAM_RESULT_STATE
{
    uint32 sel_history;
    uint32 consumed[2];
    uint32 remaining[2];
    uint32 summary_visible;
    uint32 summary_delay;
    uint32 history_progress;
    uint32 history_consumed[2][16];
} TEAM_RESULT_STATE;

typedef struct EXTRAS_TEAM_RESULT_TEXT
{
    const uint8 *text;
    uint32 color;
} EXTRAS_TEAM_RESULT_TEXT;

static const uint8 extras_presentation_text_800b8e68[9] = "YOU WIN!";
static const uint8 extras_presentation_text_800b8e5c[10] = "YOU LOSE!";
static const uint8 extras_presentation_text_800b8e50[10] = "DRAW GAME";
static const uint8 extras_presentation_text_800b8e40[15] = "PLAYER-1 WINS!";
static const uint8 extras_presentation_text_800b8e30[15] = "PLAYER-2 WINS!";
static const EXTRAS_TEAM_RESULT_TEXT extras_team_results[5] = {
    {extras_presentation_text_800b8e68, 7},
    {extras_presentation_text_800b8e5c, 3},
    {extras_presentation_text_800b8e50, 6},
    {extras_presentation_text_800b8e40, 7},
    {extras_presentation_text_800b8e30, 7},
};

static const uint8 team_result_matchup_format[17] = "%c%f%H%V%2d.  VS";

static const uint8 team_result_title[28] = "%c%f%H%VTEAM BATTLE RESULTS";

static const uint8 time_result_separator_format[16] = "%c%f%H%V'%H'%H'";

static const uint8 time_result_digits_format[25] = "%c%f%H%V%02d%H%02d%H%02d";

static const uint8 time_result_total_label[18] = "%c%f%H%VYOUR TIME";

static const uint8 time_result_rec_label[19] = "%c%f%H%VNEW RECORD";

static const uint8 time_result_title[27] = "%c%f%H%VTIME ATTACK CLEAR!";

static const uint8 survival_result_total_label[14] = "%c%f%H%VTOTAL";

static const uint8 survival_result_title[25] = "%c%f%H%VSURVIVAL RESULTS";

static const uint8 extras_result_ticker_format[13] = "%p%c%f%H%V%s";

static const uint8 force_result_title[21] = "%c%f%H%VTEKKEN FORCE";

static const uint8 force_result_score_label[20] = "%f%c%H%VYOUR SCORE:";

static const uint8 force_result_score_format[12] = "%f%c%H%V%8D";

static const uint8 force_result_high_score_label[20] = "%f%c%H%VHIGH SCORE:";

static const uint8 force_result_rec_label[21] = "%f%c%H%VNEW RECORD!!";

static const uint8 force_result_saved_doctor_format[37] = "%f%c%H%VYOU SAVED %cDR.BOSKONOVITCH!";

static const uint8 force_result_keys_label[14] = "%f%c%H%VKEYS:";

static const uint8 force_result_copper_label[15] = "%f%c%H%VCOPPER";

static const uint8 force_result_silver_label[15] = "%f%c%H%VSILVER";

static const uint8 force_result_gold_label[13] = "%f%c%H%VGOLD";

static const uint8 force_result_continued_label[27] = "%f%c%H%VTO BE CONTINUED...";

static const uint8 force_result_boss_label[14] = "%f%c%H%VBOSS:";

static const uint8 force_result_force_label[15] = "%f%c%H%VFORCE:";

static const uint8 force_result_force_format[12] = "%f%c%H%V%4D";

static const uint16 force_result_portrait_pos[2][4] = {
    {769, 256, 32144, 156},
    {833, 256, 32208, 157},
};

static const uint16 force_result_portrait_borders[4][4] = {
    {0,   0,   130, 6  },
    {0,   218, 130, 6  },
    {0,   6,   2,   212},
    {128, 6,   2,   212},
};

static const uint8 survival_result_digit_styles[4] = {
    6,
    5,
    8,
    9,
};

static const uint32 extras_result_background_tiles[7] = {
    2124042312,
    2124021856,
    2124032048,
    2124032048,
    2124021856,
    2124032120,
    2124062720,
};

static const uint8 extras_result_ticker_message[38] = "   THE KING OF IRON FIST TOURNAMENT 3";

static TEAM_RESULT_STATE team_result;

typedef struct TIME_RESULT_STATE
{
    uint32 completed_rows;
    uint32 row_progress;
    uint32 name_available;
    uint32 player_word;
    uint32 opponent_word;
    uint32 total_frames;
    uint32 total_visible;
    uint32 total_delay;
    uint32 ticks;
} TIME_RESULT_STATE;

static TIME_RESULT_STATE time_result;

static const uint16 time_result_pos[10][2] = {
    {34,  64 },
    {34,  116},
    {34,  168},
    {34,  220},
    {34,  272},
    {182, 90 },
    {182, 142},
    {182, 194},
    {182, 246},
    {182, 298},
};

typedef struct SURVIVAL_RESULT_STATE
{
    uint32 character_count;
    uint32 revealed_characters;
    uint32 player_word;
    uint32 rank_word;
    uint32 opponent_word;
    uint32 rank_state;
    uint32 rank_delay;
    uint32 total_defeats;
    uint32 ticks;
    uint32 revealed_defeats;
    uint8 characters[21];
} SURVIVAL_RESULT_STATE;

static SURVIVAL_RESULT_STATE survival_result;

static const uint16 survival_result_pos[21][2] = {
    {23,  60 },
    {69,  60 },
    {115, 60 },
    {161, 60 },
    {207, 60 },
    {253, 60 },
    {299, 60 },
    {23,  148},
    {69,  148},
    {115, 148},
    {161, 148},
    {207, 148},
    {253, 148},
    {299, 148},
    {23,  236},
    {69,  236},
    {115, 236},
    {161, 236},
    {207, 236},
    {253, 236},
    {299, 236},
};

typedef struct EXTRAS_RESULT_STATE
{
    uint16 tex_x;
    uint16 tex_y;
    uint16 clut;
    uint16 tex_page;
    uint32 portrait_color;
    uint16 mirrored;
    uint32 ticks;
    uint32 reveal_ticks;
    uint32 unlock_ticks;
    uint32 bonus_phase;
    uint32 bonus_count;
    uint32 fade;
} EXTRAS_RESULT_STATE;

static EXTRAS_RESULT_STATE extras_result;

typedef struct EXTRAS_TEAM_LABEL
{
    const uint8 *text;
    uint16 x, y;
    uint32 color;
    uint16 left, top, middle, right, bottom;
    uint32 shade[3];
} EXTRAS_TEAM_LABEL;

static const uint8 extras_presentation_text_800b8dfc[11] = "%fPLAYER 1";
static const uint8 extras_presentation_text_800b8df0[11] = "%fPLAYER 2";
static const uint8 extras_presentation_text_800b8de8[6] = "%fCPU";
static const EXTRAS_TEAM_LABEL extras_team_labels[4] = {
    {extras_presentation_text_800b8dfc, 20,  76,  6, 16,  84,  108, 168, 98,  {255, 255, 0}    },
    {extras_presentation_text_800b8df0, 244, 260, 6, 200, 268, 256, 352, 282, {0, 49407, 49407}},
    {extras_presentation_text_800b8de8, 20,  76,  6, 16,  84,  108, 168, 98,  {255, 255, 0}    },
    {extras_presentation_text_800b8de8, 318, 260, 6, 200, 268, 256, 352, 282, {0, 49407, 49407}},
};

static const uint8 extras_text_800b8efc[18] = "%c%f%H%VSTAGE %1x";
static const uint8 extras_text_800b8f10[18] = "%c%f%H%VSTAGE %2d";
static const uint8 extras_text_800b8f24[13] = "%c%f%V%H'%H\"";
static const uint8 extras_text_800b8f34[25] = "%c%f%V%H%02d%H%02d%H%02d";
static const uint8 extras_text_800b9060[9] = "        ";
static const uint8 extras_text_800b906c[12] = "%c%f%H%VWIN";
static const uint8 extras_text_800b9078[13] = "%c%f%H%VWINS";
static const uint8 extras_text_800b905c[4] = "%1d";
static const uint8 extras_text_800b9058[4] = "%2d";
static const uint8 extras_text_800b9054[4] = "%3d";
static const uint8 *const extras_decimal_formats[3] = {extras_text_800b905c, extras_text_800b9058, extras_text_800b9054};

static const struct
{
    uint32 tex;
    uint16 page;
} extras_result_portraits[] = {
    {0x78101880, 0x8E},
    {0x785018A0, 0x8E},
    {0x789018C0, 0x8E},
    {0x78D018E0, 0x8E},
    {0x79105280, 0x8E},
    {0x795052A0, 0x8E},
    {0x799052C0, 0x8E},
    {0x79D052E0, 0x8E},
    {0x7A108C80, 0x8E},
    {0x7A508CA0, 0x8E},
    {0x7A908CC0, 0x8E},
    {0x7AD08CE0, 0x8E},
    {0x7B10C680, 0x8E},
    {0x7B50C6A0, 0x8E},
    {0x7B90C6C0, 0x8E},
    {0x7BD0C6E0, 0x8E},
    {0x7C101860, 0x8E},
    {0x7C505260, 0x8E},
    {0x7C908C60, 0x8E},
    {0x7CD0C660, 0x8E},
    {0x7D100080, 0x8E},
    {0x7D100080, 0x8E},
    {0x7F1B0EA0, 0x0F},
    {0x7F1A0EA0, 0x0F},
};

static uint32 force_results_draw_portrait(uint32 x, uint32 y)
{
    uint32 tex_y;
    uint32 packet;
    uint32 *ordering;
    uint32 tex_x;
    uint32 left;
    uint32 right;
    uint32 page;
    uint32 clut;
    uint32 scr_y = y + 6;
    uint32 remaining = 212;
    uint32 consumed = 20;
    uint32 boundary = 64;
    uint32 row;
    uint32 color;
    uint32 top;
    uint32 middle;
    uint32 bottom;
    FUNCTION_MARKER(0x800F15E0, "SLUS_004.02-BNS-logical-09");
    tex_y = (extras_result.tex_y + 20) & 0xFF;
    packet = work_memory.packet_cursor;
    ordering = graphics_ui_ordering_entry(4);
    tex_x = (extras_result.tex_x << 1) & 0x7F;
    if (extras_result.mirrored != 0)
    {
        left = (x + 128) & 0xFFFF;
        right = (x + 2) & 0xFFFF;
    }
    else
    {
        left = (x + 2) & 0xFFFF;
        right = (x + 128) & 0xFFFF;
    }
    page = extras_result.tex_page;
    clut = extras_result.clut;
    do
    {
        uint32 height;
        uint32 start_v;
        uint32 end_v;
        uint32 strip_top;
        uint32 strip_bottom;
        if (boundary < consumed + remaining)
        {
            height = boundary - consumed;
            boundary += 64;
        }
        else
            height = remaining;
        strip_top = scr_y << 16;
        scr_y += height;
        strip_bottom = scr_y << 16;
        start_v = (tex_y & 0xFF) << 8;
        tex_y += height;
        end_v = (tex_y & 0xFF) << 8;
        packet = graphics_append_native_textured_quad(ordering, packet, 0x2D000000, left | strip_top, right | strip_top, left | strip_bottom, right | strip_bottom, tex_x | start_v | (clut << 16), (tex_x + 125) | start_v | (page << 16), tex_x | end_v | (((tex_x + 125) | end_v) << 16));
        clut += 4;
        remaining -= height;
        consumed += height;
    } while (remaining != 0);
    for (row = 0; row < 4; ++row)
    {
        uint32 border_x = (sint16)force_result_portrait_borders[row][0];
        uint32 border_y = (sint16)force_result_portrait_borders[row][1];
        uint32 height = (sint16)force_result_portrait_borders[row][3];
        uint32 width = force_result_portrait_borders[row][2];
        packet = graphics_append_native_three_word_packet(ordering, packet, 0x60F0F0F0, ((border_x + x) & 0xFFFF) | ((border_y + y) << 16), width | (height << 16));
    }
    left = (x + 2) & 0xFFFF;
    right = (x + 128) & 0xFFFF;
    top = (y + 6) << 16;
    middle = (y + 112) << 16;
    color = extras_result.portrait_color;
    packet = graphics_append_native_gouraud_quad(ordering, packet, 0x3A000000, 0, color, color, left | top, right | top, left | middle, right | middle);
    bottom = (y + 218) << 16;
    packet = graphics_append_native_gouraud_quad(ordering, packet, color | 0x3A000000, color, 0xC0C0C0, 0xC0C0C0, left | middle, right | middle, left | bottom, right | bottom);
    packet = graphics_append_native_draw_mode(ordering, packet, 32);
    work_memory.packet_cursor = packet;
    return packet;
}

static uint32 extras_results_draw_backdrop(uint32 *ordering, uint32 packet)
{
    FUNCTION_MARKER(0x800F0B30, "SLUS_004.02-BNS-logical-09");
    packet = spr_draw_tex_rect(ordering, packet, 0, 0, 128, 256, 512, 0, 0x7FE0, 128);
    packet = spr_draw_tex_rect(ordering, packet, 128, 0, 128, 256, 576, 0, 0x7FE0, 128);
    packet = spr_draw_tex_rect(ordering, packet, 256, 0, 112, 256, 640, 0, 0x7FE0, 128);
    packet = spr_draw_tex_rect(ordering, packet, 0, 256, 128, 224, 512, 256, 0x7FE0, 128);
    packet = spr_draw_tex_rect(ordering, packet, 128, 256, 128, 224, 576, 256, 0x7FE0, 128);
    return spr_draw_tex_rect(ordering, packet, 256, 256, 112, 224, 640, 256, 0x7FE0, 128);
}

static uint32 force_results_load_texs(void)
{
    FUNCTION_MARKER(0x800F0AEC, "SLUS_004.02-BNS-logical-09");
    frame_clock_adjust_draw_hold(1);
    tim_load_archive(force_result_texs.data, force_result_texs.bytes, NULL);
    return frame_clock_adjust_draw_hold(0);
}

static uint32 force_results_step(void)
{
    UI_PACKET_BANK packet_bank;
    const UI_PACKET_BANK *saved_bank;
    uint32 side;
    uint32 phase;
    uint32 val;
    uint32 style;
    const uint16 *portrait_pos;
    uint32 character;
    uint32 costume;
    uint32 *ordering;
    uint32 packet;
    uint32 level;
    uint32 buffer;
    uint32 saved_packet;
    uint32 y = 120;
    uint32 flags;
    uint32 color;
    uint32 result;
    FUNCTION_MARKER(0x800F18E8, "SLUS_004.02-BNS-logical-09");
    extras_result.ticks = (extras_result.ticks + 1);
    side = match_control.session.variant.result.player[1].byte[2];
    if ((pad_input.pressed[(side * 2) >> 1] & 0x800) != 0)
    {
        if ((sint16)game_flow.phase == 2)
            game_flow.phase = (uint16)3;
    }
    phase = (sint16)game_flow.phase;
    switch (phase)
    {
        case 0:
            force_results_load_texs();
            game_flow_skip_cycle();
            music_play(6, 0);
            side &= 1;
            portrait_pos = force_result_portrait_pos[side];
            extras_result.ticks = (0);
            extras_result.fade = (0);
            extras_result.tex_x = (portrait_pos[0]);
            extras_result.tex_y = (portrait_pos[1]);
            extras_result.clut = (portrait_pos[2]);
            extras_result.tex_page = (portrait_pos[3]);
            character = match_control.sel_character[(side * 2) >> 1];
            costume = match_control.sel_costume[(side * 2) >> 1];
            style = ui_portrait_style(character, (sint32)costume);
            extras_result.portrait_color = (style >> 8);
            val = (uint8)style;
            extras_result.reveal_ticks = (0);
            extras_result.unlock_ticks = (0);
            extras_result.bonus_phase = (0);
            extras_result.bonus_count = (0);
            game_flow.phase = (uint16)1;
            extras_result.mirrored = (uint16)((val >> 5) & 1);
            sound_result_cue_reset();
            sound_stop_unreserved_voices(1);
            break;
        case 1:
            val = extras_result.fade + 8;
            extras_result.fade = (val);
            if ((sint32)val >= 256)
            {
                extras_result.fade = (256);
                game_flow.phase = (uint16)2;
            }
            break;
        case 2:
            if ((sint32)extras_result.ticks >= 4681)
                game_flow.phase = (uint16)3;
            break;
        case 3:
            music_begin_fade(60);
            extras_result.fade = (256);
            game_flow.phase = (uint16)4;
            break;
        case 4:
            val = extras_result.fade - 4;
            extras_result.fade = (val);
            if ((sint32)val <= 0)
            {
                extras_result.fade = (0);
                game_flow.phase = (uint16)5;
            }
            break;
        case 5:
            game_flow.scr = (uint16)16;
            game_flow.phase = (uint16)0;
            break;
    }
    if ((sint16)game_flow.phase >= 2)
        extras_result.reveal_ticks = (extras_result.reveal_ticks + 1);
    ordering = graphics_ui_ordering_entry(28);
    level = extras_result.fade;
    buffer = frame_clock.draw_bank;
    saved_packet = work_memory.packet_cursor;
    saved_bank = work_memory.ui_packet_bank;
    packet = 0x800FA860 + buffer * 15360;
    packet_bank.size = PSX_DRAM_SIZE - (packet & (PSX_DRAM_SIZE - 1u));
    {
        ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
        const uint8 *resource_bytes = storage.data;
        uint32 wire_address = packet;

        XASSERT(resource_bytes != NULL && wire_address >= storage.address && wire_address - storage.address <= storage.size && packet_bank.size <= storage.size - (wire_address - storage.address));
        packet_bank.words = (uint32 *)(resource_bytes + (wire_address - storage.address));
    }
    work_memory.ui_packet_bank = &packet_bank;
    packet = 0;
    work_memory.packet_cursor = 0;
    packet = scr_append_fade(ordering, packet, level);
    work_memory.packet_cursor = packet;
    text_render_native(force_result_title, 0, 2, 52, 28);
    if ((sint32)extras_result.reveal_ticks >= 30)
    {
        text_render_native(force_result_score_label, 1, 5, 158, y);
        val = match_control.session.variant.result.player[0].word;
        y = 198;
        text_render_native(force_result_score_format, 1, 6, 249, 146, val);
        if (extras_result.reveal_ticks == 30)
            sound_play_effect(0, 0x4C6C, 0);
    }
    if ((sint32)extras_result.reveal_ticks >= 60)
    {
        text_render_native(force_result_high_score_label, 1, 5, 158, y);
        y += 26;
        val = force_get_rec_score();
        text_render_native(force_result_score_format, 1, 6, 249, y, val);
        val = match_control.session.variant.result.player[1].byte[3];
        y += 26;
        if (val != 0)
        {
            color = (extras_result.ticks & 2) != 0 ? 6 : 2;
            text_render_native(force_result_rec_label, 1, color, 197, y);
        }
        if (extras_result.reveal_ticks == 60)
            sound_play_effect(0, 0x4C6C, 0);
    }
    flags = match_control.session.variant.result.totals.byte[0];
    y += 78;
    if ((flags & 0x10) != 0)
    {
        val = ((sint32)extras_result.reveal_ticks >= 90);
        if (val != 0)
            extras_result.unlock_ticks = (extras_result.unlock_ticks + 1);
        y += 26;
        if (val != 0)
        {
            text_render_native(force_result_boss_label, 1, 5, 39, y);
            ordering = graphics_ui_ordering_entry(0);
            packet = work_memory.packet_cursor;
            val = match_control.session.variant.result.totals.byte[1];
            packet = spr_draw_portrait(ordering, packet, 52, y + 26, val, 0);
            val = extras_result.reveal_ticks;
            work_memory.packet_cursor = packet;
            if (val == 90)
                sound_play_effect(0, 0x4C6C, 0);
        }
        if ((sint32)extras_result.unlock_ticks >= 20)
        {
            ordering = graphics_ui_ordering_entry(0);
            packet = work_memory.packet_cursor;
            val = match_control.session.variant.result.totals.byte[2];
            packet = spr_draw_portrait(ordering, packet, 88, y + 26, val, 0);
            val = extras_result.unlock_ticks;
            work_memory.packet_cursor = packet;
            if (val == 20)
                sound_play_effect(0, 0x4C6C, 0);
        }
        if ((sint32)extras_result.unlock_ticks >= 40)
        {
            ordering = graphics_ui_ordering_entry(0);
            packet = work_memory.packet_cursor;
            val = match_control.session.variant.result.totals.byte[3];
            packet = spr_draw_portrait(ordering, packet, 124, y + 26, val, 0);
            val = extras_result.unlock_ticks;
            work_memory.packet_cursor = packet;
            if (val == 40)
                sound_play_effect(0, 0x4C6C, 0);
        }
        if ((sint32)extras_result.unlock_ticks >= 60)
        {
            ordering = graphics_ui_ordering_entry(0);
            packet = work_memory.packet_cursor;
            val = match_control.session.variant.result.stage_key.byte[0];
            packet = spr_draw_portrait(ordering, packet, 160, y + 26, val, 0);
            val = extras_result.unlock_ticks;
            work_memory.packet_cursor = packet;
            if (val == 60)
                sound_play_effect(0, 0x4C6C, 0);
        }
        val = extras_result.bonus_phase;
        if (val == 1)
        {
            text_render_native(force_result_force_label, 1, 5, 223, y);
            val = extras_result.bonus_count;
            text_render_native(force_result_force_format, 1, 6, 301, y + 26, val);
            if ((extras_result.reveal_ticks & 1) == 0)
            {
                extras_result.bonus_count = (extras_result.bonus_count + 1);
                sound_play_effect(0, 0x55F5, 0);
            }
            val = match_control.session.variant.result.player[1].half[0];
            character = extras_result.bonus_count;
            if ((sint32)val < (sint32)character)
                extras_result.bonus_phase = (2);
            else if ((sint16)game_flow.phase >= 3)
                extras_result.bonus_phase = (2);
        }
        else if (val == 0)
        {
            if ((sint32)extras_result.unlock_ticks >= 80)
            {
                extras_result.bonus_phase = (1);
                extras_result.bonus_count = (0);
            }
        }
        else if (val == 2)
        {
            text_render_native(force_result_force_label, 1, 5, 223, y);
            val = match_control.session.variant.result.player[1].half[0];
            text_render_native(force_result_force_format, 1, 6, 301, y + 26, val);
        }
    }
    else if ((flags & 8) != 0)
    {
        if ((sint32)extras_result.reveal_ticks >= 90)
        {
            color = (extras_result.ticks & 2) != 0 ? 6 : 2;
            text_render_native(force_result_saved_doctor_format, 1, 8, 15, y + 104, color);
            if (extras_result.reveal_ticks == 90)
                sound_play_effect(0, 0x50F4, 0);
        }
    }
    else
    {
        if ((sint32)extras_result.reveal_ticks >= 90)
            text_render_native(force_result_keys_label, 1, 5, 158, y);
        if ((match_control.session.variant.result.totals.byte[0] & 1) != 0 && (sint32)extras_result.reveal_ticks >= 90)
        {
            text_render_native(force_result_copper_label, 1, 2, 223, y);
            if (extras_result.reveal_ticks == 90)
                sound_play_effect(0, 0x4C6C, 0);
        }
        if ((match_control.session.variant.result.totals.byte[0] & 2) != 0 && (sint32)extras_result.reveal_ticks >= 120)
        {
            text_render_native(force_result_silver_label, 1, 6, 223, y + 26);
            if (extras_result.reveal_ticks == 120)
                sound_play_effect(0, 0x4C6C, 0);
        }
        if ((match_control.session.variant.result.totals.byte[0] & 4) != 0 && (sint32)extras_result.reveal_ticks >= 150)
        {
            text_render_native(force_result_gold_label, 1, 5, 223, y + 52);
            if (extras_result.reveal_ticks == 150)
                sound_play_effect(0, 0x4C6C, 0);
        }
        val = extras_result.reveal_ticks;
        if ((sint32)val >= 180 && (val & 0x30) != 0)
            text_render_native(force_result_continued_label, 1, 8, 67, y + 104);
    }
    ordering = graphics_ui_ordering_entry(0);
    packet = work_memory.packet_cursor;
    packet = extras_results_draw_backdrop(ordering, packet);
    work_memory.packet_cursor = packet;
    result = force_results_draw_portrait(16, 100);
    work_memory.ui_packet_bank = saved_bank;
    work_memory.packet_cursor = saved_packet;
    return result;
}

void force_results_update(void)
{
    force_results_step();
}

static uint32 extras_results_draw_background(uint32 color)
{
    EXTRAS_BACKGROUND_STATE *background = work_resource_results_background();
    uint32 scroll;
    uint32 packet;
    uint32 *ordering;
    uint32 row;
    uint32 start_x;
    uint32 ticker;
    uint32 top_left;
    uint32 top_right;
    uint32 bottom_left;
    uint32 bottom_right;
    sint32 edge;
    sint32 width;
    FUNCTION_MARKER(0x800F12DC, "SLUS_004.02-BNS-logical-09");
    scroll = background->scroll + 383;
    packet = work_memory.packet_cursor;
    ordering = graphics_ui_ordering_entry(0);
    scroll = ((sint32)scroll % 384);
    start_x = scroll - 384;
    background->scroll = scroll;
    for (row = 0; row < 7; ++row)
    {
        uint32 desc = extras_result_background_tiles[row];
        uint32 v = ((extras_result_background_tiles[row] >> 8) & 0xFF);
        uint32 u = desc & 0xFF;
        uint32 right_u = (u + 24) & 0xFF;
        uint32 bottom_v = ((v + 40) & 0xFF) << 8;
        uint32 x = start_x;
        while ((sint32)x < 368)
        {
            if ((sint32)x >= -47)
            {
                uint32 left = x & 0xFFFF;
                uint32 right = (x + 48) & 0xFFFF;
                packet = graphics_append_native_textured_quad(ordering, packet, 0x2C606060, left | 0x005F0000, right | 0x005F0000, left | 0x00AF0000, right | 0x00AF0000, u | (v << 8) | (desc & 0xFFFF0000), right_u | (v << 8) | 0x006E0000, u | bottom_v | ((right_u | bottom_v) << 16));
            }
            x += 384;
        }
        start_x += 48;
    }
    edge = render_viewport.x;
    ticker = background->ticker;
    width = render_viewport.w;
    top_left = ((uint32)edge & 0xFFFF) | 0x00CB0000;
    top_right = ((uint32)(edge + width) & 0xFFFF) | 0x00CB0000;
    ticker += 834;
    bottom_left = ((uint16)render_viewport.x) | 0x00F50000;
    edge = render_viewport.x;
    width = render_viewport.w;
    bottom_right = ((uint32)(edge + width) & 0xFFFF) | 0x00F50000;
    ticker %= 836;
    background->ticker = ticker;
    packet = graphics_append_flat_quad(ordering, packet, 0x2A606060, top_left, top_right, bottom_left, bottom_right);
    packet = graphics_append_native_draw_mode(ordering, packet, 64);
    work_memory.packet_cursor = packet;
    start_x = ticker - 836;
    while ((sint32)start_x < 368)
    {
        text_render_native_strings(extras_result_ticker_format, 0, 6, 2, start_x, 203, extras_result_ticker_message);
        start_x += 836;
    }
    packet = work_memory.packet_cursor;
    packet = selection_scr_draw_border(ordering, packet, 0, color);
    packet = scr_append_opaque_backdrop(ordering, packet, 0);
    work_memory.packet_cursor = packet;
    return packet;
}

static uint32 survival_results_draw_character(sint32 val, uint32 code, uint32 flags, uint32 x, uint32 y)
{
    uint32 *ordering;
    uint32 packet;
    FUNCTION_MARKER(0x800F0238, "SLUS_004.02-BNS-logical-09");
    ordering = graphics_ui_ordering_entry(28);
    if (survival_result.rank_state != 0)
    {
        sint32 quotient = val / 100;
        sint32 remainder = val % 100;
        uint32 style = survival_result_digit_styles[(uint32)quotient & 3];
        uint32 digits = remainder < 10 ? 1 : 2;
        uint8 *tail;
        uint8 *text_buffer = render_workspace.text_buffer;
        const uint8 *format;
        /* The signed remainder is bounded to -99 through 99 */
        tail = text_copy_to_buffer(text_buffer, text_format_prefix);
        text_copy_to_buffer(tail, extras_text_800b9060);
        format = extras_decimal_formats[digits - 1];
        text_copy_to_buffer(tail + 2 - digits, format);
        text_render_native(text_buffer, style, 0, x + 20, y + 68, (uint32)remainder);
    }
    packet = work_memory.packet_cursor;
    packet = spr_draw_portrait(ordering, packet, x + 2, y + 2, code, flags);
    work_memory.packet_cursor = packet;
    return packet;
}

static uint32 survival_results_draw_wins(sint32 wins, uint32 x, uint32 y)
{
    uint32 digits;
    uint32 displayed = wins;
    uint8 *tail;
    uint8 *text_buffer = render_workspace.text_buffer;
    const uint8 *format;
    const uint8 *label;
    FUNCTION_MARKER(0x800EFEA4, "SLUS_004.02-BNS-logical-09");
    if (wins < 10)
        digits = 1;
    else if (wins < 100)
        digits = 2;
    else if (wins < 1000)
        digits = 3;
    else if (wins < 10000)
        digits = 4;
    else if (wins <= 99999)
        digits = 5;
    else if (wins <= 999999)
        digits = 6;
    else if (wins <= 9999999)
        digits = 7;
    else
    {
        digits = 8;
        if (wins > 99999999)
            displayed = 99999999;
    }
    if (digits > 3)
        digits = 3;
    tail = text_copy_to_buffer(text_buffer, text_format_prefix);
    text_copy_to_buffer(tail, extras_text_800b9060);
    format = extras_decimal_formats[digits - 1];
    text_copy_to_buffer(tail + 3 - digits, format);
    text_render_native(text_buffer, 0, 2, x + 26, y, displayed);
    label = wins < 2 ? extras_text_800b906c : extras_text_800b9078;
    return text_render_native(label, 6, 1, x + 96, y + 14, displayed);
}

static uint32 survival_results_step(void)
{
    UI_PACKET_BANK packet_bank;
    const UI_PACKET_BANK *saved_bank;
    uint32 phase;
    uint32 val;
    uint32 first;
    uint32 second;
    uint32 row;
    uint32 packet;
    uint32 saved_packet;
    uint32 *ordering;
    uint32 level;
    uint32 buffer;
    uint32 completed;
    FUNCTION_MARKER(0x800F0458, "SLUS_004.02-BNS-logical-09");
    survival_result.ticks = (survival_result.ticks + 1);
    first = pad_input.pressed[0];
    second = pad_input.pressed[1];
    if (((first | second) & 0x800) != 0)
    {
        phase = game_flow.phase;
        if (phase - 2 < 6)
            game_flow.phase = (uint16)8;
    }
    phase = (sint16)game_flow.phase;
    switch (phase)
    {
        case 0:
        {
            GAME_VALUE_PAIR pairs[22];
            uint32 filled = 0;
            uint32 mask = 0;
            uint32 count;
            game_flow_skip_cycle();
            music_play(6, 0);
            sound_stop_unreserved_voices(1);
            sound_result_cue_reset();
            survival_result.ticks = (0);
            extras_result.fade = (0);
            for (row = 0; row < 22; ++row)
            {
                if (((0x001FFFFFu >> row) & 1) != 0)
                {
                    val = match_control.session.variant.result.defeat_count[row];
                    if (val != 0)
                    {
                        pairs[filled].key = row;
                        pairs[filled].val = val;
                        ++filled;
                        mask |= 1u << row;
                    }
                }
            }
            count = game_count_set_bits(mask);
            survival_result.character_count = (count);
            game_sort_val_pairs(pairs, count, 0);
            row = 0;
            val = survival_result.character_count;
            if ((sint32)val > 0)
            {
                do
                {
                    survival_result.characters[row] = (uint8)(pairs[row].key & 0xFF);
                    val = survival_result.character_count;
                    ++row;
                } while ((sint32)row < (sint32)val);
            }
            game_flow.timer = (0);
            survival_result.revealed_characters = (0);
            survival_result.rank_state = (2);
            survival_result.rank_delay = (30);
            survival_result.total_defeats = (0);
            game_flow.phase = (uint16)1;
            survival_result.player_word = (match_control.session.variant.result.player[0].word);
            survival_result.opponent_word = (match_control.session.variant.result.player[1].word);
            survival_result.rank_word = (match_control.session.variant.result.totals.word);
            break;
        }
        case 1:
            val = extras_result.fade + 8;
            extras_result.fade = (val);
            if ((sint32)val >= 256)
            {
                extras_result.fade = (256);
                game_flow.phase = (uint16)2;
                first = survival_result.character_count;
                survival_result.revealed_characters = (0);
                survival_result.revealed_defeats = (0);
                if ((sint32)first <= 0)
                {
                    game_flow.phase = (uint16)4;
                    survival_result.revealed_characters = (first);
                }
            }
            break;
        case 2:
            survival_result.revealed_defeats = (1);
            game_flow.timer = (4);
            val = survival_result.total_defeats;
            game_flow.phase = (uint16)3;
            survival_result.total_defeats = (val + 1);
            /* Fall through to decrement the new counter */
        case 3:
            val = game_flow.timer - 1;
            game_flow.timer = (val);
            if ((sint32)val <= 0)
            {
                sound_play_effect(0, 0x55F5, 0);
                first = survival_result.revealed_characters;
                val = survival_result.characters[first];
                second = survival_result.revealed_defeats;
                val = match_control.session.variant.result.defeat_count[val];
                if (second < val)
                {
                    game_flow.timer = (4);
                    val = survival_result.total_defeats;
                    survival_result.revealed_defeats = (second + 1);
                    survival_result.total_defeats = (val + 1);
                }
                else
                {
                    val = survival_result.character_count;
                    ++first;
                    game_flow.timer = (0);
                    survival_result.revealed_characters = (first);
                    if ((sint32)first < (sint32)val)
                        game_flow.phase = (uint16)2;
                    else
                    {
                        game_flow.phase = (uint16)4;
                        survival_result.revealed_characters = (val);
                    }
                }
            }
            break;
        case 4:
            game_flow.timer = (4);
            game_flow.phase = (uint16)5;
            break;
        case 5:
            survival_result.rank_state = (2);
            survival_result.rank_delay = (30);
            game_flow.phase = (uint16)6;
            /* Fall through to decrement the new countdown */
        case 6:
            val = survival_result.rank_delay - 1;
            survival_result.rank_delay = (val);
            if (val == 0)
            {
                survival_result.rank_delay = (0);
                sound_play_effect(0, 0x50F4, 0);
                if (survival_result.rank_word != 0)
                {
                    actor_get_character_rec_by_key(survival_result.opponent_word);
                    val = round_play_character_cue(&actor_identity[survival_result.player_word]);
                    if (val != 0)
                        sound_play_effect(survival_result.player_word, 0x86CA, 0);
                    else
                        sound_result_cue_request();
                }
                game_flow.phase = (uint16)7;
            }
            break;
        case 7:
            if ((sint32)survival_result.ticks < 4680)
                break;
            game_flow.phase = (uint16)8;
            /* Fall through to start the fade */
        case 8:
            survival_result.rank_state = (0);
            music_begin_fade(60);
            extras_result.fade = (256);
            game_flow.phase = (uint16)9;
            break;
        case 9:
            val = extras_result.fade - 4;
            extras_result.fade = (val);
            if ((sint32)val <= 0)
            {
                extras_result.fade = (0);
                game_flow.phase = (uint16)10;
            }
            break;
        case 10:
            game_flow.scr = (uint16)16;
            game_flow.phase = (uint16)0;
            break;
        case 11:
            game_flow.scr = (uint16)8;
            game_flow.phase = (uint16)0;
            break;
    }
    sound_result_cue_update();
    ordering = graphics_ui_ordering_entry(28);
    level = extras_result.fade;
    buffer = frame_clock.draw_bank;
    saved_packet = work_memory.packet_cursor;
    saved_bank = work_memory.ui_packet_bank;
    packet = 0x800FA860 + buffer * 15360;
    packet_bank.size = PSX_DRAM_SIZE - (packet & (PSX_DRAM_SIZE - 1u));
    {
        ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
        const uint8 *resource_bytes = storage.data;
        uint32 wire_address = packet;

        XASSERT(resource_bytes != NULL && wire_address >= storage.address && wire_address - storage.address <= storage.size && packet_bank.size <= storage.size - (wire_address - storage.address));
        packet_bank.words = (uint32 *)(resource_bytes + (wire_address - storage.address));
    }
    work_memory.ui_packet_bank = &packet_bank;
    packet = 0;
    work_memory.packet_cursor = 0;
    packet = scr_append_fade(ordering, packet, level);
    work_memory.packet_cursor = packet;
    text_render_native(survival_result_title, 6, 1, 82, 28);
    if ((sint32)survival_result.rank_state >= 2)
    {
        val = survival_result.total_defeats;
        survival_results_draw_wins(val, 120, 352);
        text_render_native(survival_result_total_label, 6, 1, 84, 328);
        if (survival_result.rank_delay == 0)
            score_survival_draw_rank(survival_result.rank_word, 400);
    }
    completed = survival_result.revealed_characters;
    for (row = 0; (sint32)row < (sint32)completed; ++row)
    {
        uint32 x = survival_result_pos[row][0];
        uint32 y = survival_result_pos[row][1];
        uint32 character = survival_result.characters[row];
        if ((sint32)row < (sint32)(completed - 1))
            val = match_control.session.variant.result.defeat_count[character];
        else
            val = survival_result.revealed_defeats;
        survival_results_draw_character(val, character << 2, 64, x, y);
    }
    extras_results_draw_background(0xA0C000);
    work_memory.ui_packet_bank = saved_bank;
    work_memory.packet_cursor = saved_packet;
    return 0x800B0000;
}

void survival_results_update(void)
{
    survival_results_step();
}

static uint32 team_results_draw_history_links(MATCH_SESSION *state, uint32 sel, sint32 progress, uint32 color)
{
    uint32 count;
    uint32 result;
    uint32 row;
    FUNCTION_MARKER(0x800EEAB8, "SLUS_004.02-BNS-logical-09");
    count = state->variant.team.history_count;
    result = (sint32)count < (sint32)sel;
    if (result != 0)
        sel = count;
    if (progress != 0)
    {
        uint32 first = state->variant.team.team[0].total;
        uint32 second = state->variant.team.team[1].total;
        uint32 first_x = team_result.history_consumed[0][sel] * 36 + 57;
        uint32 second_x = team_result.history_consumed[1][sel] * 36 + 57;
        uint32 delta = (5u - (first + second + 1) / 3) * 30;
        uint32 first_y = 164;
        uint32 second_y = delta + 192;
        uint32 kind = state->variant.team.history[sel];
        uint32 step = progress < 9 ? (uint32)progress : 8;
        uint32 packet;
        uint32 *ordering;
        if (kind == 1)
        {
            second_x = first_x + (uint32)((sint32)((second_x - first_x) * step) >> 3);
            second_y = 164 + (uint32)((sint32)((delta + 28) * step) >> 3);
            color = 0xF8;
        }
        else if (kind == 2)
        {
            first_x = second_x + (uint32)((sint32)((first_x - second_x) * step) >> 3);
            first_y = second_y + (uint32)((sint32)((164u - second_y) * step) >> 3);
            color = 0xE0F8;
        }
        else if (kind == 3)
        {
            uint32 middle_x = first_x + (uint32)((sint32)(second_x - first_x) >> 1);
            uint32 middle_y = 164 + (uint32)((sint32)(delta + 28) >> 1);
            first_x = middle_x + (uint32)((sint32)((first_x - middle_x) * step) >> 3);
            second_x = middle_x + (uint32)((sint32)((second_x - middle_x) * step) >> 3);
            first_y = middle_y + (uint32)((sint32)((164u - middle_y) * step) >> 3);
            second_y = middle_y + (uint32)((sint32)((second_y - middle_y) * step) >> 3);
            color = 0xE0E0E0;
        }
        packet = work_memory.packet_cursor;
        ordering = graphics_ui_ordering_entry(0);
        result = graphics_append_flat_quad(ordering + 7, packet, color | 0x28000000, (first_x & 0xFFFF) | (first_y << 16), ((first_x + 3) & 0xFFFF) | (first_y << 16), (second_x & 0xFFFF) | (second_y << 16), ((second_x + 3) & 0xFFFF) | (second_y << 16));
        work_memory.packet_cursor = result;
    }
    row = sel - 1;
    while ((sint32)row >= 0)
    {
        uint32 first = state->variant.team.team[0].total;
        uint32 second = state->variant.team.team[1].total;
        uint32 first_x = team_result.history_consumed[0][row] * 36 + 57;
        uint32 second_x = team_result.history_consumed[1][row] * 36 + 57;
        uint32 second_y = ((5u - (first + second + 1) / 3) * 30 + 192) << 16;
        uint32 kind = state->variant.team.history[row];
        uint32 packet;
        uint32 *ordering;
        color = kind == 1 ? 0xF8 : kind == 2 ? 0xE0F8 : 0xE0E0E0;
        --row;
        packet = work_memory.packet_cursor;
        ordering = graphics_ui_ordering_entry(0);
        result = graphics_append_flat_quad(ordering + 7, packet, color | 0x28000000, (first_x & 0xFFFF) | 0x00A40000, ((first_x + 3) & 0xFFFF) | 0x00A40000, (second_x & 0xFFFF) | second_y, ((second_x + 3) & 0xFFFF) | second_y);
        work_memory.packet_cursor = result;
    }
    return result;
}

static uint32 team_results_draw_labels(MATCH_SESSION *state)
{
    uint8 *tail;
    uint8 *text_buffer = render_workspace.text_buffer;
    uint32 row;
    FUNCTION_MARKER(0x800EDAE0, "SLUS_004.02-BNS-logical-09");
    tail = text_copy_to_buffer(text_buffer, text_format_prefix);
    for (row = 0; row < 2; ++row)
    {
        uint32 kind = row;
        const EXTRAS_TEAM_LABEL *desc;
        uint32 text_y;
        uint32 text_x;
        const uint8 *text;
        uint32 color;
        uint32 top;
        uint32 bottom;
        uint32 left;
        uint32 middle;
        uint32 right;
        uint32 *ordering;
        uint32 packet;
        uint32 color0;
        uint32 color1;
        uint32 color2;
        if (state->human_count == 1)
        {
            if (row == state->cpu_side)
                kind = row + 2;
        }
        desc = &extras_team_labels[kind];
        text_y = desc->y;
        text_x = desc->x;
        if (row == 1)
        {
            uint32 first = state->variant.team.team[0].total;
            uint32 second = state->variant.team.team[1].total;
            text_y += (5u - (first + second + 1) / 3) * 30;
        }
        text = desc->text;
        color = desc->color;
        text_copy_to_buffer(tail, text);
        text_render_native(text_buffer, color, 1, text_x, text_y, 1);
        top = desc->top;
        bottom = desc->bottom;
        left = desc->left;
        middle = desc->middle;
        right = desc->right;
        if (row == 1)
        {
            uint32 first = state->variant.team.team[0].total;
            uint32 second = state->variant.team.team[1].total;
            uint32 delta = (5u - (first + second + 1) / 3) * 30;
            top += delta;
            bottom += delta;
        }
        ordering = graphics_ui_ordering_entry(0);
        top <<= 16;
        bottom <<= 16;
        packet = work_memory.packet_cursor;
        color0 = desc->shade[0] | 0x38000000;
        color1 = desc->shade[1] | 0x38000000;
        color2 = desc->shade[2] | 0x38000000;
        packet = graphics_append_native_gouraud_quad(ordering, packet, color0 | 0x3A000000, color1, color0, color1, left | top, middle | top, left | bottom, middle | bottom);
        ordering = graphics_ui_ordering_entry(0);
        work_memory.packet_cursor = packet;
        packet = graphics_append_native_gouraud_quad(ordering, packet, color1 | 0x3A000000, color2, color1, color2, middle | top, right | top, middle | bottom, right | bottom);
        ordering = graphics_ui_ordering_entry(0);
        work_memory.packet_cursor = packet;
        packet = graphics_append_native_draw_mode(ordering, packet, 32);
        work_memory.packet_cursor = packet;
    }
    return 0;
}

static uint32 team_results_draw_summary(MATCH_SESSION *state)
{
    uint32 result;
    uint32 style;
    uint32 dir;
    uint32 first;
    uint32 second;
    uint32 first_idx;
    uint32 second_idx;
    uint8 *text;
    uint8 *text_buffer = render_workspace.text_buffer;
    uint32 len;
    uint32 timer;
    uint32 x;
    uint32 y;
    uint32 color;
    uint32 packet;
    uint32 *ordering;
    uint32 first_offset;
    uint32 second_offset;

    FUNCTION_MARKER(0x800EDDA0, "SLUS_004.02-BNS-logical-09");
    result = team_result.summary_visible;
    if (result == 0)
        return result;
    if (state->human_count == 1)
    {
        first = team_result.remaining[0];
        second = team_result.remaining[1];
        style = 2;
        if (first != second)
        {
            first_idx = state->human_side;
            second_idx = state->cpu_side;
            first = team_result.remaining[first_idx];
            second = team_result.remaining[second_idx];
            style = (sint32)second >= (sint32)first;
        }
        dir = state->human_side != 0 ? 1 : 0xFFFFFFFF;
    }
    else
    {
        first = team_result.remaining[0];
        second = team_result.remaining[1];
        if (first == second)
        {
            style = 2;
            dir = 0xFFFFFFFF;
        }
        else if ((sint32)second < (sint32)first)
        {
            style = 3;
            dir = 0xFFFFFFFF;
        }
        else
        {
            style = 4;
            dir = 1;
        }
    }
    text = text_copy_to_buffer(text_buffer, text_format_prefix);
    text_copy_to_buffer(text, extras_team_results[style].text);
    len = (uint32)strlen((const char *)text);
    timer = team_result.summary_delay;
    x = timer != 0 ? (uint32)((sint32)(timer * 368) / 30) * dir + 184 : 184;
    first_offset = state->variant.team.team[0].total;
    second_offset = state->variant.team.team[1].total;
    x -= (uint32)((sint32)(len * 22) >> 1);
    color = extras_team_results[style].color;
    y = (5 - (first_offset + second_offset + 1) / 3) * 15 + 158;
    text_render_native(text_buffer, color, 2, x, y);
    first = team_result.remaining[0];
    second = team_result.remaining[1];
    color = first == second ? 0xC0C0C0 : (sint32)second < (sint32)first ? 0xFF : 0xC0FF;
    result = team_result.summary_delay;
    if (result == 0)
    {
        packet = work_memory.packet_cursor;
        ordering = graphics_ui_ordering_entry(0);
        packet = graphics_append_native_three_word_packet(ordering + 7, packet, color | 0x62000000, ((x - 8) & 0xFFFF) | ((y - 2) << 16), ((len * 22 + 16) & 0xFFFF) | 0x002E0000);
        ordering = graphics_ui_ordering_entry(0);
        work_memory.packet_cursor = packet;
        result = graphics_append_native_draw_mode(ordering + 7, packet, 0);
        work_memory.packet_cursor = result;
    }
    return result;
}

static uint32 team_results_draw_roster(MATCH_TEAM *entries, sint32 sel, uint32 x, uint32 y, uint32 alternate)
{
    uint32 packet;
    uint32 *ordering;
    uint32 count;
    uint32 idx;
    uint32 code;
    uint32 flags;
    uint32 left;
    uint32 right;
    uint32 top;
    uint32 bottom;

    FUNCTION_MARKER(0x800EE074, "SLUS_004.02-BNS-logical-09");
    packet = work_memory.packet_cursor;
    count = entries->total;
    ordering = graphics_ui_ordering_entry(0);
    if (count >= 8)
        count = 8;
    for (idx = 0; idx < 8; ++idx)
    {
        code = entries->fighter[idx];
        if (code >= 88)
            code = 88;
        flags = 0;
        if ((sint32)idx < sel)
            flags = 96;
        else if ((sint32)idx == sel && idx < count)
            flags = alternate ? 1 : 2;
        if (idx < entries->total)
        {
            packet = spr_draw_portrait(ordering, packet, x, y, code, flags);
        }
        else
        {
            left = (x + 1) & 0xFFFF;
            right = (x + 35) & 0xFFFF;
            top = (y + 2) << 16;
            bottom = (y + 62) << 16;
            packet = graphics_append_native_gouraud_quad(ordering, packet, 0x38000000, 0, 0x0C0C0C, 0x0C0C0C, left | top, right | top, left | bottom, right | bottom);
            left = x & 0xFFFF;
            right = (x + 36) & 0xFFFF;
            top = y << 16;
            bottom = (y + 64) << 16;
            packet = graphics_append_flat_quad(ordering, packet, 0x28303030, left | top, right | top, left | bottom, right | bottom);
        }
        x += 36;
    }
    work_memory.packet_cursor = packet;
    return 0x800B0000;
}

static uint32 extras_results_draw_small_portrait(uint32 *ordering, uint32 packet, uint32 x, uint32 y, uint32 character, uint32 flags)
{
    uint32 left = x & 0xFFFF;
    uint32 right = (x + 15) & 0xFFFF;
    sint32 idx;
    uint32 tex;
    uint32 page;
    uint32 pieces;
    uint32 piece;
    FUNCTION_MARKER(0x800F0CFC, "SLUS_004.02-BNS-logical-09");
    if ((flags & 0x40) != 0)
    {
        uint32 top = y << 16;
        uint32 bottom = (y + 15) << 16;
        packet = graphics_append_native_textured_quad(ordering, packet, 0x2D000000, left | top, right | top, left | bottom, right | bottom, 0x7F1DE000, 0x001FE01F, 0xFF1FFF00);
        top = (y + 16) << 16;
        bottom = (y + 31) << 16;
        packet = graphics_append_native_textured_quad(ordering, packet, 0x2D000000, left | top, right | top, left | bottom, right | bottom, 0x7F1DE020, 0x001FE03F, 0xFF3FFF20);
    }
    if ((flags & 0x80) != 0)
        return packet;
    idx = (sint32)character >> 2;
    if (character == 89)
        ++idx;
    tex = extras_result_portraits[idx].tex;
    page = (uint32)extras_result_portraits[idx].page << 16;
    if ((flags & 0x20) != 0)
        tex = (tex & 0xFFFF) | 0x7D500000;
    pieces = idx == 20 || idx >= 22 ? 3 : 1;
    for (piece = 0; piece < pieces; ++piece)
    {
        uint32 piece_tex = tex;
        uint32 top_offset;
        uint32 bottom_offset;
        uint32 tex_height;
        uint32 top;
        uint32 bottom;
        uint32 u;
        uint32 v;
        uint32 right_u;
        uint32 bottom_v;
        uint32 uv0;
        uint32 uv1;
        uint32 uv_bottom;
        if (idx == 20)
        {
            piece_tex += piece * 32;
            top_offset = piece * 12;
            bottom_offset = piece == 2 ? 28 : top_offset + 11;
            tex_height = piece == 2 ? 9 : 23;
        }
        else if (idx < 22)
        {
            top_offset = 0;
            bottom_offset = 28;
            tex_height = 57;
        }
        else if (piece == 0)
        {
            top_offset = 0;
            bottom_offset = 4;
            tex_height = 9;
        }
        else
        {
            piece_tex = (tex & 0xFFFF00FF) + piece * 32;
            top_offset = piece == 1 ? 5 : 17;
            bottom_offset = piece == 1 ? 16 : 28;
            tex_height = 23;
        }
        top = (y + top_offset) << 16;
        bottom = (y + bottom_offset) << 16;
        u = piece_tex & 0xFF;
        v = (piece_tex >> 8) & 0xFF;
        right_u = (u + 31) & 0xFF;
        bottom_v = ((v + tex_height) & 0xFF) << 8;
        uv0 = u | (v << 8) | (piece_tex & 0xFFFF0000);
        uv1 = right_u | (v << 8) | page;
        uv_bottom = u | bottom_v | ((right_u | bottom_v) << 16);
        packet = graphics_append_native_textured_quad(ordering, packet, 0x2D000000, left | top, right | top, left | bottom, right | bottom, uv0, uv1, uv_bottom);
    }
    return packet;
}

static uint32 team_results_draw_history(MATCH_SESSION *state, uint32 sel, MATCH_TEAM *entries)
{
    uint32 history;
    uint32 *ordering;
    uint32 first_consumed = 0;
    uint32 second_consumed = 0;
    uint32 first_style = 0;
    uint32 second_style = 0;
    uint32 background = 0x404040;
    uint32 row = 0;
    uint32 kind;
    uint32 first;
    uint32 second;
    uint32 x;
    uint32 y;
    uint32 packet;
    uint32 total;
    uint32 top;
    uint32 xy[4];
    uint32 corner;
    uint32 result;
    sint32 quotient;
    FUNCTION_MARKER(0x800EE250, "SLUS_004.02-BNS-logical-09");
    history = state->variant.team.history_count;
    ordering = graphics_ui_ordering_entry(0);
    if ((sint32)history < (sint32)sel)
        sel = history;
    while ((sint32)row < (sint32)sel)
    {
        kind = state->variant.team.history[row];
        if (kind == 1)
        {
            background = 0xFF;
            first_style = 2;
            second_style = 0x60;
        }
        else if (kind == 2)
        {
            background = 0xC0FF;
            first_style = 0x60;
            second_style = 1;
        }
        else if (kind == 3)
        {
            background = 0xC0C0C0;
            first_style = 0;
            second_style = 0;
        }
        first = entries[0].fighter[first_consumed];
        second = entries[1].fighter[second_consumed];
        if (first >= 88)
            first = 88;
        if (second >= 88)
            second = 88;
        kind = state->variant.team.history[row];
        if (kind == 2 || kind == 3)
            ++first_consumed;
        if (kind == 1 || kind == 3)
            ++second_consumed;
        quotient = (sint32)row / 3;
        x = (row - (uint32)quotient * 3) * 96;
        y = (uint32)quotient * 30;
        packet = work_memory.packet_cursor;
        total = state->variant.team.team[0].total;
        total += state->variant.team.team[1].total;
        top = (5u - (total + 1) / 3) * 30;
        packet = extras_results_draw_small_portrait(ordering, packet, x + 71, y + top + 294, first, first_style);
        work_memory.packet_cursor = packet;
        total = state->variant.team.team[0].total;
        total += state->variant.team.team[1].total;
        top = (5u - (total + 1) / 3) * 30;
        packet = extras_results_draw_small_portrait(ordering, packet, x + 111, y + top + 294, second, second_style);
        work_memory.packet_cursor = packet;
        total = state->variant.team.team[0].total;
        total += state->variant.team.team[1].total;
        top = (5u - (total + 1) / 3) * 30;
        ++row;
        text_render_native(team_result_matchup_format, 6, 0, x + 44, y + top + 306, row);
        for (corner = 0; corner < 4; ++corner)
        {
            total = state->variant.team.team[0].total;
            total += state->variant.team.team[1].total;
            top = (5u - (total + 1) / 3) * 30;
            xy[corner] = ((x + ((corner & 1) ? 135 : 40)) & 0xFFFF) | ((y + top + (corner < 2 ? 309 : 323)) << 16);
        }
        packet = work_memory.packet_cursor;
        packet = graphics_append_native_gouraud_quad(ordering, packet, 0x38000000, 0, background, background, xy[0], xy[1], xy[2], xy[3]);
        work_memory.packet_cursor = packet;
        total = state->variant.team.team[0].total;
        total += state->variant.team.team[1].total;
        top = (5u - (total + 1) / 3) * 30;
        packet = graphics_append_native_three_word_packet(ordering, packet, 0x60000000, ((x + 40) & 0xFFFF) | ((y + top + 294) << 16), 0x1D005F);
        work_memory.packet_cursor = packet;
    }
    first = state->variant.team.team[0].total;
    second = state->variant.team.team[1].total;
    row = sel;
    result = (sint32)row < (sint32)(first + second - 1);
    while (result != 0)
    {
        quotient = (sint32)row / 3;
        x = (row - (uint32)quotient * 3) * 96;
        y = (uint32)quotient * 30;
        packet = work_memory.packet_cursor;
        top = (5u - (first + second + 1) / 3) * 30;
        packet = graphics_append_native_three_word_packet(ordering, packet, 0x60201010, ((x + 71) & 0xFFFF) | ((y + top + 294) << 16), 0x1D0010);
        work_memory.packet_cursor = packet;
        total = state->variant.team.team[0].total;
        total += state->variant.team.team[1].total;
        top = (5u - (total + 1) / 3) * 30;
        packet = graphics_append_native_three_word_packet(ordering, packet, 0x60201010, ((x + 111) & 0xFFFF) | ((y + top + 294) << 16), 0x1D0010);
        work_memory.packet_cursor = packet;
        total = state->variant.team.team[0].total;
        total += state->variant.team.team[1].total;
        top = (5u - (total + 1) / 3) * 30;
        ++row;
        text_render_native(team_result_matchup_format, 26, 0, x + 44, y + top + 306, row);
        for (corner = 0; corner < 4; ++corner)
        {
            total = state->variant.team.team[0].total;
            total += state->variant.team.team[1].total;
            top = (5u - (total + 1) / 3) * 30;
            xy[corner] = ((x + ((corner & 1) ? 135 : 40)) & 0xFFFF) | ((y + top + (corner < 2 ? 309 : 323)) << 16);
        }
        packet = work_memory.packet_cursor;
        packet = graphics_append_native_gouraud_quad(ordering, packet, 0x38000000, 0, 0x404040, 0x404040, xy[0], xy[1], xy[2], xy[3]);
        work_memory.packet_cursor = packet;
        total = state->variant.team.team[0].total;
        total += state->variant.team.team[1].total;
        top = (5u - (total + 1) / 3) * 30;
        packet = graphics_append_native_three_word_packet(ordering, packet, 0x60000000, ((x + 40) & 0xFFFF) | ((y + top + 294) << 16), 0x1D005F);
        work_memory.packet_cursor = packet;
        first = state->variant.team.team[0].total;
        second = state->variant.team.team[1].total;
        result = (sint32)row < (sint32)(first + second - 1);
    }
    return result;
}

static uint32 team_results_step(void)
{
    UI_PACKET_BANK packet_bank;
    const UI_PACKET_BANK *saved_bank;
    uint32 phase;
    uint32 val;
    uint32 first;
    uint32 second;
    uint32 row;
    uint32 *ordering;
    uint32 buffer;
    uint32 level;
    uint32 packet;
    uint32 saved_packet;
    FUNCTION_MARKER(0x800EEE8C, "SLUS_004.02-BNS-logical-09");
    if (game_flow_poll_frontend_reset() != 0)
        return 1;
    if ((sint16)game_flow.phase >= 2)
    {
        for (row = 0; row < 2; ++row)
        {
            if ((pad_input.pressed[(row * 2) >> 1] & 0x800) != 0)
            {
                match_control.human_enabled[(row * 2) >> 1] = (uint16)1;
                match_select_primary(row);
                game_flow.phase = (uint16)10;
            }
        }
    }
    phase = (sint16)game_flow.phase;
    switch (phase)
    {
        case 0:
            music_play(6, 0);
            sound_stop_unreserved_voices(1);
            first = 0;
            second = 0;
            val = match_control.session.variant.team.history_count;
            for (row = 0; row < val; ++row)
            {
                uint32 kind;
                team_result.history_consumed[0][row] = (first);
                team_result.history_consumed[1][row] = (second);
                kind = match_control.session.variant.team.history[row];
                if (kind == 2 || kind == 3)
                    ++first;
                if (kind == 1 || kind == 3)
                    ++second;
            }
            team_result.sel_history = (0);
            extras_result.fade = (0);
            team_result.consumed[0] = (0);
            team_result.consumed[1] = (0);
            team_result.history_progress = (0);
            team_result.summary_visible = (0);
            team_result.summary_delay = (0);
            game_flow.phase = (uint16)1;
            team_result.remaining[0] = (match_control.session.variant.team.team[0].total);
            team_result.remaining[1] = (match_control.session.variant.team.team[1].total);
            break;
        case 1:
            val = extras_result.fade + 8;
            extras_result.fade = (val);
            if ((sint32)val >= 256)
            {
                extras_result.fade = (256);
                game_flow.phase = (uint16)2;
            }
            break;
        case 2:
            val = team_result.history_progress + 1;
            team_result.history_progress = (val);
            if ((sint32)val < 9)
                break;
            val = team_result.sel_history;
            team_result.history_progress = (8);
            val = match_control.session.variant.team.history[val];
            if (val == 2 || val == 3)
            {
                first = team_result.consumed[0];
                second = team_result.remaining[0];
                team_result.consumed[0] = (first + 1);
                team_result.remaining[0] = (second - 1);
            }
            if (val == 1 || val == 3)
            {
                first = team_result.consumed[1];
                second = team_result.remaining[1];
                team_result.consumed[1] = (first + 1);
                team_result.remaining[1] = (second - 1);
            }
            game_flow.timer = (0);
            game_flow.phase = (uint16)3;
            break;
        case 3:
            val = game_flow.timer + 1;
            game_flow.timer = (val);
            if ((sint32)val >= 2)
            {
                sound_play_effect(0, 0x55F5, 0);
                team_result.history_progress = (0);
                val = team_result.sel_history;
                first = match_control.session.variant.team.history_count;
                ++val;
                team_result.sel_history = (val);
                game_flow.phase = (uint16)((sint32)val < (sint32)first ? 2 : 4);
            }
            break;
        case 4:
            team_result.summary_visible = (1);
            team_result.summary_delay = (30);
            game_flow.phase = (uint16)5;
            /* Fall through to decrement the new countdown */
        case 5:
            val = team_result.summary_delay - 1;
            team_result.summary_delay = (val);
            if ((sint32)val <= 0)
            {
                team_result.summary_delay = (0);
                sound_play_effect(0, 0x50F4, 0);
                game_flow.phase = (uint16)6;
            }
            break;
        case 6:
            game_flow.timer = (0);
            game_flow.phase = (uint16)7;
            /* Fall through to handle the result screen input */
        case 7:
            first = pad_input.pressed[0];
            second = pad_input.pressed[1];
            val = first | second;
            if (val == 0x100)
            {
                game_flow.phase = (uint16)0;
                break;
            }
            if ((val & 0xF0) != 0)
                team_result.summary_visible = ((team_result.summary_visible + 1) & 1);
            val = game_flow.timer + 1;
            game_flow.timer = (val);
            if ((sint32)val >= 1800)
            {
                team_result.summary_visible = (0);
                extras_result.fade = (256);
                game_flow.phase = (uint16)8;
            }
            break;
        case 8:
            val = extras_result.fade - 4;
            extras_result.fade = (val);
            if ((sint32)val <= 0)
            {
                extras_result.fade = (0);
                game_flow.phase = (uint16)9;
            }
            break;
        case 9:
            game_flow.scr = (uint16)16;
            game_flow.phase = (uint16)0;
            break;
        case 10:
            game_flow.scr = (uint16)8;
            game_flow.phase = (uint16)0;
            break;
    }
    ordering = graphics_ui_ordering_entry(28);
    buffer = frame_clock.draw_bank;
    level = extras_result.fade;
    packet = 0x800FA860 + buffer * 15360;
    saved_packet = work_memory.packet_cursor;
    saved_bank = work_memory.ui_packet_bank;
    packet_bank.size = PSX_DRAM_SIZE - (packet & (PSX_DRAM_SIZE - 1u));
    {
        ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
        const uint8 *resource_bytes = storage.data;
        uint32 wire_address = packet;

        XASSERT(resource_bytes != NULL && wire_address >= storage.address && wire_address - storage.address <= storage.size && packet_bank.size <= storage.size - (wire_address - storage.address));
        packet_bank.words = (uint32 *)(resource_bytes + (wire_address - storage.address));
    }
    work_memory.ui_packet_bank = &packet_bank;
    packet = 0;
    work_memory.packet_cursor = 0;
    packet = scr_append_fade(ordering, packet, level);
    work_memory.packet_cursor = packet;
    text_render_native(team_result_title, 6, 1, 63, 28);
    team_results_draw_summary(&match_control.session);
    team_results_draw_labels(&match_control.session);
    first = team_result.sel_history;
    second = team_result.history_progress;
    /* The final page32 call leaves A3 unchanged through its SDK callees */
    team_results_draw_history_links(&match_control.session, first, second, 32);
    first = team_result.consumed[0];
    team_results_draw_roster(&match_control.session.variant.team.team[0], first, 40, 100, 0);
    first = match_control.session.variant.team.team[0].total;
    second = match_control.session.variant.team.team[1].total;
    val = team_result.consumed[1];
    team_results_draw_roster(&match_control.session.variant.team.team[1], val, 40, (5u - (first + second + 1) / 3) * 30 + 192, 1);
    val = team_result.sel_history;
    team_results_draw_history(&match_control.session, val, &match_control.session.variant.team.team[0]);
    val = extras_results_draw_background(0x1830F0);
    work_memory.ui_packet_bank = saved_bank;
    work_memory.packet_cursor = saved_packet;
    return val;
}

void team_results_update(void)
{
    team_results_step();
}

static uint32 time_results_draw_total(void)
{
    uint32 result;
    sint32 frames;
    sint32 total_seconds;
    sint32 minutes;
    sint32 seconds;
    sint32 hundredths;
    uint32 packet;
    uint32 *ordering;
    uint32 code;
    uint32 phase;
    uint32 style;
    FUNCTION_MARKER(0x800EF6F4, "SLUS_004.02-BNS-logical-09");
    result = time_result.total_visible;
    if (result == 0)
        return result;
    (void)time_result.total_delay;
    text_render_native(time_result_total_label, 2, 1, 37, 352);
    frames = time_result.total_frames;
    if (frames > 359999)
        frames = 359999;
    total_seconds = frames / 60;
    minutes = total_seconds / 60;
    seconds = total_seconds % 60;
    hundredths = (frames % 60) * 100 / 60;
    text_render_native(time_result_separator_format, 7, 2, 128, 380, 189, 200);
    text_render_native(time_result_digits_format, 7, 2, 94, 380, (uint32)minutes, 151, (uint32)seconds, 215, (uint32)hundredths);
    packet = work_memory.packet_cursor;
    ordering = graphics_ui_ordering_entry(0);
    code = time_result.opponent_word;
    packet = spr_draw_portrait(ordering + 7, packet, 289, 368, code, 0);
    phase = time_result.total_delay;
    work_memory.packet_cursor = packet;
    if (phase != 0)
        return packet;
    result = time_result.name_available;
    if (result == 0)
        return 0x800B0000;
    style = (frame_clock.sampled_tick & 3) != 0 ? 5 : 6;
    return text_render_native(time_result_rec_label, style, 1, 98, 424);
}

static uint32 time_results_draw_stage(uint32 stage, sint32 frames, uint32 character, uint32 flags, uint32 x, uint32 y)
{
    uint32 *ordering;
    uint32 displayed_stage;
    const uint8 *format;
    sint32 total_seconds;
    sint32 minutes;
    sint32 seconds;
    sint32 hundredths;
    uint32 packet;
    uint32 left;
    uint32 right;
    uint32 top;
    uint32 bottom;
    FUNCTION_MARKER(0x800EF47C, "SLUS_004.02-BNS-logical-09");
    ordering = graphics_ui_ordering_entry(28);
    displayed_stage = stage + 1;
    format = (sint32)displayed_stage < 10 ? extras_text_800b8efc : extras_text_800b8f10;
    text_render_native(format, 6, 0, x + 34, y + 16, displayed_stage);
    if (frames > 359999)
        frames = 359999;
    total_seconds = frames / 60;
    minutes = total_seconds / 60;
    seconds = total_seconds % 60;
    hundredths = (frames % 60) * 100 / 60;
    text_render_native(extras_text_800b8f24, 6, 1, y + 32, x + 57, x + 92);
    text_render_native(extras_text_800b8f34, 6, 1, y + 36, x + 34, (uint32)minutes, x + 66, (uint32)seconds, x + 102, (uint32)hundredths);
    packet = work_memory.packet_cursor;
    packet = extras_results_draw_small_portrait(ordering, packet, x + 15, y + 30, character, flags);
    left = (x + 13) & 0xFFFF;
    right = (x + 141) & 0xFFFF;
    top = (y + 24) << 16;
    bottom = (y + 64) << 16;
    work_memory.packet_cursor = packet;
    packet = graphics_append_native_gouraud_quad(ordering, packet, 0x3ADEDEDE, 0, 0x00DEDEDE, 0, left | top, right | top, left | bottom, right | bottom);
    work_memory.packet_cursor = packet;
    packet = graphics_append_native_draw_mode(ordering, packet, 64);
    work_memory.packet_cursor = packet;
    return packet;
}

static uint32 time_results_load_texs(void)
{
    FUNCTION_MARKER(0x800F0AA8, "SLUS_004.02-BNS-logical-09");
    frame_clock_adjust_draw_hold(1);
    tim_load_archive(time_result_texs.data, time_result_texs.bytes, NULL);
    return frame_clock_adjust_draw_hold(0);
}

static uint32 time_results_total_frames(void)
{
    uint32 total = 0;
    uint32 idx;

    FUNCTION_MARKER(0x800F22C8, "SLUS_004.02-BNS-logical-09");
    for (idx = 0; idx < 10; ++idx)
        total += match_control.session.variant.stage_result.row[idx].ticks;
    return (sint32)total > 359999 ? 359999 : total;
}

static uint32 time_results_copy_stage(uint8 *dst, sint32 idx)
{
    MATCH_STAGE_RESULT *src;
    uint32 word;
    uint32 half;

    FUNCTION_MARKER(0x800F2310, "SLUS_004.02-BNS-logical-09");
    if (idx >= 10)
        return 1;
    src = &match_control.session.variant.stage_result.row[(uint32)idx];
    dst[4] = src->character;
    dst[5] = src->costume;
    word = src->ticks;
    dst[0] = word;
    dst[1] = (word >> 8);
    dst[2] = (word >> 16);
    dst[3] = (word >> 24);
    half = src->side;
    dst[6] = half;
    dst[7] = (half >> 8);
    return 0;
}

static uint32 time_results_step(void)
{
    UI_PACKET_BANK packet_bank;
    const UI_PACKET_BANK *saved_bank;
    uint32 val;
    uint32 first;
    uint32 second;
    uint32 phase;
    uint32 *ordering;
    uint32 packet;
    uint32 saved_packet;
    uint32 level;
    uint32 buffer;
    uint32 completed;
    uint32 progress;
    uint32 row;
    uint8 entry[8];
    FUNCTION_MARKER(0x800EF92C, "SLUS_004.02-BNS-logical-09");
    time_result.ticks = (time_result.ticks + 1);
    first = pad_input.pressed[0];
    second = pad_input.pressed[1];
    if (((first | second) & 0x800) != 0)
    {
        phase = game_flow.phase;
        if (phase - 2 < 5)
            game_flow.phase = (uint16)7;
    }
    phase = (sint16)game_flow.phase;
    switch (phase)
    {
        case 0:
            time_results_load_texs();
            game_flow_skip_cycle();
            music_play(6, 0);
            time_result.ticks = (0);
            time_result.completed_rows = (0);
            time_result.row_progress = (0);
            time_result.total_visible = (0);
            extras_result.fade = (0);
            time_result.total_delay = (0);
            val = time_results_total_frames();
            time_result.total_frames = (val);
            val = score_flow_has_time_name();
            time_result.name_available = (val);
            game_flow.phase = (uint16)1;
            time_result.player_word = (match_control.session.variant.result.player[0].word);
            time_result.opponent_word = (match_control.session.variant.result.player[1].word);
            sound_result_cue_reset();
            sound_stop_unreserved_voices(1);
            break;
        case 1:
            val = extras_result.fade + 8;
            extras_result.fade = (val);
            if ((sint32)val >= 256)
            {
                extras_result.fade = (256);
                game_flow.phase = (uint16)2;
            }
            break;
        case 2:
            val = time_result.row_progress + 1;
            time_result.row_progress = (val);
            if ((sint32)val >= 17)
            {
                sound_play_effect(0, 0x55F5, 0);
                game_flow.timer = (0);
                val = time_result.completed_rows;
                time_result.row_progress = (0);
                game_flow.phase = (uint16)3;
                time_result.completed_rows = (val + 1);
            }
            break;
        case 3:
            val = game_flow.timer + 1;
            game_flow.timer = (val);
            if ((sint32)val >= 6)
                game_flow.phase = (uint16)((sint32)time_result.completed_rows < 10 ? 2 : 4);
            break;
        case 4:
            time_result.total_visible = (1);
            time_result.total_delay = (30);
            game_flow.phase = (uint16)5;
            /* Fall through to decrement the new countdown */
        case 5:
            val = time_result.total_delay - 1;
            time_result.total_delay = (val);
            if ((sint32)val <= 0)
            {
                time_result.total_delay = (0);
                sound_play_effect(0, 0x55F5, 0);
                actor_get_character_rec_by_key(time_result.opponent_word);
                val = round_play_character_cue(&actor_identity[time_result.player_word]);
                if (val != 0)
                    sound_play_effect(time_result.player_word, 0x86CA, 0);
                else
                    sound_result_cue_request();
                game_flow.phase = (uint16)6;
            }
            break;
        case 6:
            val = time_result.player_word;
            if ((pad_input.pressed[(val * 2) >> 1] & 0xF0) != 0)
                time_result.total_visible = ((time_result.total_visible + 1) & 1);
            if ((sint32)time_result.ticks < 4680)
                break;
            game_flow.phase = (uint16)7;
            /* Fall through to start the fade */
        case 7:
            time_result.total_visible = (0);
            extras_result.fade = (256);
            game_flow.phase = (uint16)8;
            break;
        case 8:
            val = extras_result.fade - 4;
            extras_result.fade = (val);
            if ((sint32)val <= 0)
            {
                extras_result.fade = (0);
                game_flow.phase = (uint16)9;
            }
            break;
        case 9:
            game_flow.scr = (uint16)16;
            game_flow.phase = (uint16)0;
            break;
    }
    sound_result_cue_update();
    ordering = graphics_ui_ordering_entry(28);
    level = extras_result.fade;
    buffer = frame_clock.draw_bank;
    saved_packet = work_memory.packet_cursor;
    saved_bank = work_memory.ui_packet_bank;
    packet = 0x800FA860 + buffer * 15360;
    packet_bank.size = PSX_DRAM_SIZE - (packet & (PSX_DRAM_SIZE - 1u));
    {
        ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
        const uint8 *resource_bytes = storage.data;
        uint32 wire_address = packet;

        XASSERT(resource_bytes != NULL && wire_address >= storage.address && wire_address - storage.address <= storage.size && packet_bank.size <= storage.size - (wire_address - storage.address));
        packet_bank.words = (uint32 *)(resource_bytes + (wire_address - storage.address));
    }
    work_memory.ui_packet_bank = &packet_bank;
    packet = 0;
    work_memory.packet_cursor = 0;
    packet = scr_append_fade(ordering, packet, level);
    work_memory.packet_cursor = packet;
    text_render_native(time_result_title, 6, 1, 67, 32);
    time_results_draw_total();
    completed = time_result.completed_rows;
    progress = time_result.row_progress;
    row = 0;
    while ((sint32)row < (sint32)completed)
    {
        uint32 x = time_result_pos[row][0];
        uint32 y = time_result_pos[row][1];
        uint32 frames;
        uint32 character;
        uint32 costume;
        time_results_copy_stage(entry, row);
        frames = (uint32)entry[0] | ((uint32)entry[1] << 8) | ((uint32)entry[2] << 16) | ((uint32)entry[3] << 24);
        character = match_control.session.variant.arcade.roster[row].character;
        costume = match_control.session.variant.arcade.roster[row].costume;
        time_results_draw_stage(row, frames, (character << 2) | costume, 64, x, y);
        ++row;
    }
    if (progress != 0)
    {
        uint32 x = time_result_pos[row][0];
        uint32 y = time_result_pos[row][1];
        uint32 frames;
        uint32 character;
        uint32 costume;
        time_results_copy_stage(entry, row);
        frames = (uint32)entry[0] | ((uint32)entry[1] << 8) | ((uint32)entry[2] << 16) | ((uint32)entry[3] << 24);
        frames *= progress;
        if ((sint32)frames < 0)
            frames += 15;
        frames = ((sint32)frames >> 4);
        character = match_control.session.variant.arcade.roster[row].character;
        costume = match_control.session.variant.arcade.roster[row].costume;
        time_results_draw_stage(row, frames, (character << 2) | costume, 0, x, y);
    }
    ordering = graphics_ui_ordering_entry(0);
    packet = work_memory.packet_cursor;
    packet = extras_results_draw_backdrop(ordering, packet);
    val = scr_append_opaque_backdrop(ordering, packet, 0x2030A0);
    work_memory.ui_packet_bank = saved_bank;
    work_memory.packet_cursor = saved_packet;
    return val;
}

void time_results_update(void)
{
    time_results_step();
}

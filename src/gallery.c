#include <stdlib.h>
#include <string.h>

#include "gallery.h"
#include "gallery_assets.h"
#include "gallery_caption_bitmap.h"
#include "game_functions.h"
#include "hd.h"
#include "resource_files.h"
#include "media.h"

static uint32 gallery_draw(uint32 presentation);
static uint32 gallery_movie_prepare(uint32 selection);
static uint32 gallery_movie_poll(void);
static void gallery_caption_reset(void);
static void gallery_caption_timeline(sint32 ordinal);
static void gallery_caption_frame(sint32 frame);
static void gallery_caption_compose_strip(uint32 strip, uint8 *destination);
static sint32 gallery_movie_finish_frame(void *context, uint32 step);
static uint32 gallery_draw_framed_label(uint32 color, uint32 border_x, uint32 border_y, uint32 x, uint32 y, const uint8 *text, uint32 selected);
static uint32 gallery_draw_spr_strip(uint32 x, uint32 y);

static uint32 *gallery_ordering_entry(uint32 byte_offset);
#include "movie_profiles.h"
#include "psx_gpu.h"

enum
{
    GALLERY_BLACK_TILE_OFFSET = 2 * (GALLERY_PANEL_BANK_BYTES + CREDITS_GLYPH_BANK_BYTES)
};

const uint8 gallery_label_format[] = "%f%c%H%V%s";
static const uint8 gallery_disc_label[] = "DISC";
static const uint8 gallery_music_label[] = "MUSIC";
static const uint8 gallery_exit_label[] = "EXIT";
static const uint8 gallery_unknown_format[] = "%f%c%H%V???";
static const uint8 gallery_track_line_format[] = "%f%c%H%V%2d:%s";
static const uint8 gallery_theater_label[] = "THEATER";
static const uint8 gallery_bgm_label[] = "BGM SELECT";
static const uint8 gallery_remixed_format[] = "%f%c%H%VREMIXED";
static const uint8 gallery_arcade_format[] = "%f%c%H%VARCADE";
static const uint8 gallery_cancel_format[] = "%f%h%v%cCANCEL%c: PUSH       OR";

static const uint8 gallery_presentation_text_800bb8dc[27] = "  %cTEKKEN 1 MOVIE THEATER";
static const uint8 gallery_presentation_text_800bb8c0[27] = "  %cTEKKEN 1 REMIXED MUSIC";
static const uint8 gallery_presentation_text_800bb8a4[26] = "  %cTEKKEN 1 ARCADE MUSIC";
static const uint8 gallery_presentation_text_800bb888[27] = "  %cTEKKEN 2 MOVIE THEATER";
static const uint8 gallery_presentation_text_800bb86c[27] = "  %cTEKKEN 2 REMIXED MUSIC";
static const uint8 gallery_presentation_text_800bb850[26] = "  %cTEKKEN 2 ARCADE MUSIC";
static const uint8 gallery_presentation_text_800bb834[27] = "  %cTEKKEN 3 MOVIE THEATER";
static const uint8 gallery_presentation_text_800bb818[27] = "  %cTEKKEN 3 REMIXED MUSIC";
static const uint8 gallery_presentation_text_800bb7fc[26] = "  %cTEKKEN 3 ARCADE MUSIC";
static const uint8 gallery_presentation_text_800bb8f8[31] = "      PUSH %cSTART %cTO %cPLAY";
static const uint8 *const gallery_idle_titles[3][3] = {
    {gallery_presentation_text_800bb8dc, gallery_presentation_text_800bb8c0, gallery_presentation_text_800bb8a4},
    {gallery_presentation_text_800bb888, gallery_presentation_text_800bb86c, gallery_presentation_text_800bb850},
    {gallery_presentation_text_800bb834, gallery_presentation_text_800bb818, gallery_presentation_text_800bb7fc},
};

typedef struct GALLERY_PANEL_STYLE
{
    uint16 x, y, width, height, flags;
    uint8 border_width, border_height;
    uint32 fill_color[4];
    uint32 border_color;
} GALLERY_PANEL_STYLE;

static const GALLERY_PANEL_STYLE gallery_panel_styles[3] = {
    {0,  0,   368, 480, 1, 0, 0, {2097152, 2097152, 8388608, 8388608}, 16777215},
    {18, 374, 332, 82,  3, 3, 4, {8388608, 8388608, 2097152, 2097152}, 16777215},
    {0,  0,   52,  70,  2, 3, 4, {0, 0, 0, 0},                         255     },
};

typedef struct GALLERY_TEXTURE_PLACEMENT
{
    uint16 clut_x, clut_y, tex_x, tex_y, width, height, mode;
} GALLERY_TEXTURE_PLACEMENT;

static const GALLERY_TEXTURE_PLACEMENT gallery_tex_placements[8] = {
    {512, 511, 384, 0,   108, 256, 1},
    {512, 511, 384, 256, 108, 13,  1},
    {512, 511, 384, 0,   108, 256, 1},
    {512, 511, 384, 256, 108, 13,  1},
    {512, 511, 384, 0,   108, 256, 1},
    {512, 511, 384, 256, 108, 14,  1},
    {512, 510, 384, 272, 128, 66,  2},
    {640, 510, 676, 320, 20,  32,  0},
};

typedef struct GALLERY_CAPTION_COLOR
{
    uint8 rgb[3];
    uint8 blend;
} GALLERY_CAPTION_COLOR;

static const GALLERY_CAPTION_COLOR gallery_caption_colors[3][16] = {
    {
     {{0, 0, 0}, 0},
     {{0, 0, 0}, 1},
     {{8, 8, 8}, 1},
     {{16, 16, 16}, 1},
     {{32, 32, 32}, 1},
     {{40, 40, 40}, 0},
     {{56, 56, 56}, 0},
     {{72, 72, 72}, 0},
     {{88, 88, 88}, 0},
     {{104, 104, 104}, 0},
     {{128, 128, 128}, 0},
     {{144, 144, 144}, 0},
     {{152, 152, 152}, 0},
     {{176, 176, 176}, 0},
     {{184, 184, 184}, 0},
     {{192, 192, 192}, 0},
     },
    {
     {{0, 0, 0}, 0},
     {{8, 8, 8}, 0},
     {{8, 8, 8}, 0},
     {{16, 8, 8}, 0},
     {{8, 8, 8}, 0},
     {{8, 16, 8}, 0},
     {{8, 16, 8}, 0},
     {{16, 24, 8}, 0},
     {{16, 24, 8}, 0},
     {{24, 32, 8}, 0},
     {{24, 32, 8}, 0},
     {{24, 40, 16}, 0},
     {{32, 48, 16}, 0},
     {{40, 80, 16}, 0},
     {{48, 112, 24}, 0},
     {{64, 152, 32}, 0},
     },
    {
     {{0, 0, 0}, 0},
     {{16, 16, 16}, 0},
     {{32, 32, 32}, 0},
     {{48, 48, 48}, 0},
     {{64, 64, 64}, 0},
     {{80, 80, 80}, 0},
     {{96, 96, 96}, 0},
     {{112, 112, 112}, 0},
     {{128, 128, 128}, 0},
     {{136, 136, 136}, 0},
     {{160, 160, 160}, 0},
     {{184, 184, 184}, 0},
     {{200, 200, 200}, 0},
     {{216, 216, 216}, 0},
     {{232, 232, 232}, 0},
     {{248, 248, 248}, 0},
     },
};

static const uint16 gallery_movie_upload_y[2] = {240, 0};

enum
{
    GALLERY_MOVIE_PIXEL_WORDS = 115200,
    GALLERY_MOVIE_SNAPSHOT_WORDS = 57600,
    GALLERY_MOVIE_STRIP_WORDS = 3840,
    GALLERY_MOVIE_CAPTION_OFFSET = 65536
};

static uint32 gallery_movie_pix[GALLERY_MOVIE_PIXEL_WORDS];

typedef struct GALLERY_SPRITE_COORDINATES
{
    uint16 clut_x, clut_y, tex_x, tex_y;
} GALLERY_SPRITE_COORDINATES;

static const GALLERY_SPRITE_COORDINATES gallery_portraits[60] = {
    {512, 448, 512, 0  },
    {512, 449, 536, 0  },
    {512, 450, 560, 0  },
    {512, 451, 584, 0  },
    {512, 452, 608, 0  },
    {512, 453, 512, 64 },
    {512, 454, 536, 64 },
    {512, 455, 560, 64 },
    {512, 456, 584, 64 },
    {512, 457, 608, 64 },
    {512, 458, 512, 128},
    {512, 459, 536, 128},
    {512, 460, 560, 128},
    {512, 461, 584, 128},
    {512, 462, 608, 128},
    {512, 463, 512, 192},
    {512, 464, 536, 192},
    {512, 465, 560, 192},
    {512, 466, 584, 192},
    {512, 467, 608, 192},
    {512, 468, 512, 256},
    {512, 469, 536, 256},
    {512, 470, 560, 256},
    {512, 471, 584, 256},
    {512, 472, 608, 256},
    {512, 473, 512, 320},
    {512, 474, 536, 320},
    {512, 475, 560, 320},
    {512, 476, 584, 320},
    {512, 477, 608, 320},
    {512, 478, 512, 384},
    {512, 479, 536, 384},
    {512, 480, 560, 384},
    {512, 481, 584, 384},
    {512, 482, 608, 384},
    {512, 483, 640, 0  },
    {512, 484, 664, 0  },
    {512, 485, 688, 0  },
    {512, 486, 712, 0  },
    {512, 487, 736, 0  },
    {512, 488, 640, 64 },
    {512, 489, 664, 64 },
    {512, 490, 688, 64 },
    {512, 491, 712, 64 },
    {512, 492, 736, 64 },
    {512, 493, 640, 128},
    {512, 494, 664, 128},
    {512, 495, 688, 128},
    {512, 496, 712, 128},
    {512, 497, 736, 128},
    {512, 498, 640, 192},
    {512, 499, 664, 192},
    {512, 500, 688, 192},
    {512, 501, 712, 192},
    {512, 502, 736, 192},
    {512, 503, 640, 256},
    {512, 504, 664, 256},
    {512, 505, 688, 256},
    {512, 506, 712, 256},
    {512, 507, 736, 256},
};

static const GALLERY_SPRITE_COORDINATES gallery_portrait_border[1] = {
    {512, 509, 664, 320},
};

static const uint8 *const gallery_messages[8] = {
    (const uint8 *)"TEKKEN SERIES MOVIE THEATER",
    (const uint8 *)"TEKKEN SERIES MUSIC PLAYER",
    (const uint8 *)"INSERT TEKKEN 1, 2, OR 3 DISC",
    (const uint8 *)"INSERT TEKKEN 3 DISC",
    (const uint8 *)"RETURN TO THEATER MODE SCREEN",
    (const uint8 *)"MUSIC PLAYER",
    (const uint8 *)"SELECT MUSIC MODE",
    (const uint8 *)"RETURN TO TITLE SCREEN",
};

static const GALLERY_MUSIC_ENTRY gallery_music_tekken1[14] = {
    {0,  (const uint8 *)"SELECT"            },
    {2,  (const uint8 *)"STADIUM"           },
    {4,  (const uint8 *)"KYOTO"             },
    {6,  (const uint8 *)"ANGKOR VAT"        },
    {8,  (const uint8 *)"SZECHWAN"          },
    {10, (const uint8 *)"AKROPOLIS"         },
    {12, (const uint8 *)"VENEZIA"           },
    {14, (const uint8 *)"WINDERMERE"        },
    {16, (const uint8 *)"KING GEORGE ISLAND"},
    {18, (const uint8 *)"CHICAGO"           },
    {20, (const uint8 *)"MONUMENT VALLEY"   },
    {22, (const uint8 *)"FIJI"              },
    {24, (const uint8 *)"STAFF ROLL"        },
    {26, (const uint8 *)"NAME ENTRY"        },
};

static const GALLERY_MUSIC_ENTRY gallery_music_tekken2[28] = {
    {0,  (const uint8 *)"HEIHACHI"          },
    {2,  (const uint8 *)"PAUL"              },
    {4,  (const uint8 *)"LAW"               },
    {6,  (const uint8 *)"JACK2"             },
    {8,  (const uint8 *)"NINA"              },
    {10, (const uint8 *)"KING"              },
    {12, (const uint8 *)"YOSHIMITSU"        },
    {14, (const uint8 *)"MICHELLE"          },
    {16, (const uint8 *)"JUN"               },
    {18, (const uint8 *)"LEI"               },
    {20, (const uint8 *)"MIDDLE BOSS"       },
    {22, (const uint8 *)"KAZUYA"            },
    {24, (const uint8 *)"DEVIL"             },
    {26, (const uint8 *)"ROGER"             },
    {28, (const uint8 *)"BAEK"              },
    {30, (const uint8 *)"SELECT"            },
    {32, (const uint8 *)"STAFF ROLL"        },
    {34, (const uint8 *)"MEDLEY"            },
    {36, (const uint8 *)"NAME ENTRY"        },
    {38, (const uint8 *)"ANGKOR VAT"        },
    {40, (const uint8 *)"KING GEORGE ISLAND"},
    {42, (const uint8 *)"CHICAGO"           },
    {44, (const uint8 *)"SZECHWAN"          },
    {46, (const uint8 *)"MONUMENT VALLEY"   },
    {48, (const uint8 *)"AKROPOLIS"         },
    {50, (const uint8 *)"KYOTO"             },
    {52, (const uint8 *)"STADIUM"           },
    {54, (const uint8 *)"ENGLAND"           },
};

static const GALLERY_MUSIC_ENTRY gallery_music_tekken3[29] = {
    {0,  (const uint8 *)"EMBU"      },
    {2,  (const uint8 *)"SELECT"    },
    {4,  (const uint8 *)"CONTINUE?" },
    {6,  (const uint8 *)"GAME OVER" },
    {8,  (const uint8 *)"STAFF ROLL"},
    {10, (const uint8 *)"OGRE DEMO" },
    {12, (const uint8 *)"RESULT"    },
    {14, (const uint8 *)"PAUL"      },
    {16, (const uint8 *)"LAW"       },
    {18, (const uint8 *)"LEI"       },
    {20, (const uint8 *)"KING"      },
    {22, (const uint8 *)"YOSHIMITSU"},
    {24, (const uint8 *)"NINA"      },
    {26, (const uint8 *)"HWOARANG"  },
    {28, (const uint8 *)"XIAOYU"    },
    {30, (const uint8 *)"EDDY"      },
    {32, (const uint8 *)"JIN"       },
    {34, (const uint8 *)"JULIA"     },
    {36, (const uint8 *)"KUMA"      },
    {38, (const uint8 *)"BRYAN"     },
    {40, (const uint8 *)"HEIHACHI"  },
    {42, (const uint8 *)"OGRE"      },
    {44, (const uint8 *)"MOKUJIN"   },
    {46, (const uint8 *)"GUN JACK"  },
    {48, (const uint8 *)"ANNA"      },
    {50, (const uint8 *)"DOCTOR B." },
    {52, (const uint8 *)"GON"       },
    {54, (const uint8 *)"TRUE OGRE" },
    {56, (const uint8 *)"TIGER"     },
};

static const GALLERY_MOVIE_ENTRY gallery_movies_tekken1[12] = {
    {2,  2,  1,  0, 0, (const uint8 *)"OPENING",        (const uint8 *)"THE KING OF",     (const uint8 *)"IRON FIST TOURNAMENT"},
    {3,  3,  2,  0, 0, (const uint8 *)"ARCADE OPENING", (const uint8 *)"IRON FIST",       NULL                                 },
    {4,  4,  3,  0, 0, (const uint8 *)"KAZUYA MISHIMA", (const uint8 *)"A FATHER'S FALL", NULL                                 },
    {11, 11, 4,  0, 0, (const uint8 *)"PAUL PHOENIX",   (const uint8 *)"BURNING HEART",   NULL                                 },
    {7,  7,  7,  0, 0, (const uint8 *)"MARSHALL LAW",   (const uint8 *)"THE MASTER",      NULL                                 },
    {6,  6,  6,  0, 0, (const uint8 *)"KING",           (const uint8 *)"CHURCH",          NULL                                 },
    {-2, -2, 0,  0, 0, (const uint8 *)"",               (const uint8 *)"",                NULL                                 },
    {10, 10, 10, 0, 0, (const uint8 *)"YOSHIMITSU",     (const uint8 *)"ROBIN HOOD",      NULL                                 },
    {9,  9,  9,  0, 0, (const uint8 *)"NINA WILLIAMS",  (const uint8 *)"HIGH HEELS",      NULL                                 },
    {8,  8,  8,  0, 0, (const uint8 *)"MICHELLE CHANG", (const uint8 *)"MOTHER",          NULL                                 },
    {5,  5,  5,  0, 0, (const uint8 *)"JACK",           (const uint8 *)"MASS-PRODUCTION", NULL                                 },
    {-2, -2, 0,  0, 0, (const uint8 *)"",               (const uint8 *)"",                NULL                                 },
};

static const GALLERY_MOVIE_ENTRY gallery_movies_tekken2[30] = {
    {2,  2,  11, 0, 0, (const uint8 *)"OPENING",          (const uint8 *)"THE KING OF",      (const uint8 *)"IRON FIST TOURNAMENT 2"},
    {1,  1,  12, 0, 0, (const uint8 *)"ARCADE",           (const uint8 *)"REVENGE",          NULL                                   },
    {12, 12, 22, 0, 0, (const uint8 *)"HEIHACHI MISHIMA", (const uint8 *)"A SON'S FALL",     NULL                                   },
    {4,  4,  14, 0, 0, (const uint8 *)"PAUL PHOENIX",     (const uint8 *)"HAMMER FIST",      NULL                                   },
    {5,  5,  15, 0, 0, (const uint8 *)"MARSHALL LAW",     (const uint8 *)"OOPS!",            NULL                                   },
    {8,  8,  18, 0, 0, (const uint8 *)"KING",             (const uint8 *)"CHILDREN",         NULL                                   },
    {9,  9,  19, 0, 0, (const uint8 *)"YOSHIMITSU",       (const uint8 *)"THE RESCUE",       NULL                                   },
    {7,  7,  17, 0, 0, (const uint8 *)"NINA WILLIAMS",    (const uint8 *)"CEMETERY",         NULL                                   },
    {10, 10, 20, 0, 0, (const uint8 *)"MICHELLE CHAN",    (const uint8 *)"PENDANT",          NULL                                   },
    {6,  6,  16, 0, 0, (const uint8 *)"JACK-2",           (const uint8 *)"SHUT DOWN",        NULL                                   },
    {22, 22, 32, 0, 0, (const uint8 *)"LEI WULONG",       (const uint8 *)"SURE SHOT",        NULL                                   },
    {23, 23, 33, 0, 0, (const uint8 *)"JUN KAZAMA",       (const uint8 *)"PURITY",           NULL                                   },
    {13, 13, 23, 0, 0, (const uint8 *)"LEE CHAOLAN",      (const uint8 *)"TREACHERY",        NULL                                   },
    {18, 18, 28, 0, 0, (const uint8 *)"KUMA",             (const uint8 *)"PAUL KILLER",      NULL                                   },
    {11, 11, 21, 0, 0, (const uint8 *)"WANG JINREI",      (const uint8 *)"CELEBRATION",      NULL                                   },
    {15, 15, 25, 0, 0, (const uint8 *)"ARMOR-KING",       (const uint8 *)"LOCKER ROOM",      NULL                                   },
    {19, 19, 29, 0, 0, (const uint8 *)"KUNIMITSU",        (const uint8 *)"THE SWORD",        NULL                                   },
    {16, 16, 26, 0, 0, (const uint8 *)"ANNA WILLIAMS",    (const uint8 *)"SHOWER",           NULL                                   },
    {17, 17, 27, 0, 0, (const uint8 *)"GANRYU",           (const uint8 *)"SUMO",             NULL                                   },
    {14, 14, 24, 0, 0, (const uint8 *)"P-JACK",           (const uint8 *)"LOOSE SCREW",      NULL                                   },
    {24, 24, 34, 0, 0, (const uint8 *)"BRUCE IRVIN",      (const uint8 *)"THE KICK",         NULL                                   },
    {25, 25, 35, 0, 0, (const uint8 *)"BAEK DOO SAN",     (const uint8 *)"MEMORIES",         NULL                                   },
    {26, 26, 36, 0, 0, (const uint8 *)"ROGER",            (const uint8 *)"WILD ROGER",       NULL                                   },
    {27, 27, 37, 0, 0, (const uint8 *)"ALEX",             (const uint8 *)"LEAPIN' ALEX",     NULL                                   },
    {-2, -2, 0,  0, 0, (const uint8 *)"",                 (const uint8 *)"",                 NULL                                   },
    {3,  3,  13, 0, 0, (const uint8 *)"KAZUYA MISHIMA",   (const uint8 *)"EVIL SMILE",       NULL                                   },
    {20, 20, 30, 0, 0, (const uint8 *)"DEVIL",            (const uint8 *)"DESTRUCTION",      NULL                                   },
    {21, 21, 31, 0, 0, (const uint8 *)"ANGEL",            (const uint8 *)"THE FALLEN ANGEL", NULL                                   },
    {-2, -2, 0,  0, 0, (const uint8 *)"",                 (const uint8 *)"",                 NULL                                   },
    {-2, -2, 0,  0, 0, (const uint8 *)"",                 (const uint8 *)"",                 NULL                                   },
};

static const GALLERY_MOVIE_ENTRY gallery_movies_tekken3[26] = {
    {0,  0,  39, 0,       0, (const uint8 *)"OPENING",          (const uint8 *)"THE KING OF",         (const uint8 *)"IRON FIST TOURNAMENT 3"},
    {1,  1,  38, 0,       0, (const uint8 *)"ARCADE",           (const uint8 *)"THE BEGINNING",       NULL                                   },
    {12, 12, 49, 512,     0, (const uint8 *)"JIN KAZAMA",       (const uint8 *)"DIRTY BLOOD",         NULL                                   },
    {3,  3,  40, 1,       0, (const uint8 *)"PAUL PHOENIX",     (const uint8 *)"WINNING RUN",         NULL                                   },
    {4,  4,  41, 2,       0, (const uint8 *)"FOREST LAW",       (const uint8 *)"MIDDLE AGE",          NULL                                   },
    {6,  6,  43, 8,       0, (const uint8 *)"KING",             (const uint8 *)"DESTINY",             NULL                                   },
    {7,  7,  44, 524304,  0, (const uint8 *)"0",                (const uint8 *)"OGRE'S BLOOD",        NULL                                   },
    {8,  8,  45, 32,      0, (const uint8 *)"NINA WILLIAMS",    (const uint8 *)"WAR BETWEEN SISTERS", NULL                                   },
    {5,  5,  42, 4,       0, (const uint8 *)"LEI WULONG",       (const uint8 *)"AFTERNOON NAP",       NULL                                   },
    {11, 11, 48, 256,     0, (const uint8 *)"EDDY GORDO",       (const uint8 *)"FIXER",               NULL                                   },
    {9,  9,  46, 64,      0, (const uint8 *)"HWOARANG",         (const uint8 *)"RIVAL",               NULL                                   },
    {10, 10, 47, 128,     0, (const uint8 *)"LING XIAOYU",      (const uint8 *)"DREAMLAND?",          NULL                                   },
    {14, 23, 51, 2048,    1, (const uint8 *)"1",                (const uint8 *)"HONEY...",            NULL                                   },
    {13, 13, 50, 1024,    0, (const uint8 *)"JULIA CHANG",      (const uint8 *)"HOMECOMING",          NULL                                   },
    {19, 24, 57, 65536,   2, (const uint8 *)"2",                (const uint8 *)"COMPLETE?",           NULL                                   },
    {18, 18, 56, 32768,   0, (const uint8 *)"MOKUJIN",          (const uint8 *)"UPPERCUT",            NULL                                   },
    {21, 21, 59, 262144,  0, (const uint8 *)"ANNA WILLIAMS",    (const uint8 *)"POOL-SIDE",           NULL                                   },
    {15, 15, 53, 4096,    0, (const uint8 *)"BRYAN FURY",       (const uint8 *)"LAST LAUGH",          NULL                                   },
    {-2, -2, 0,  0,       0, (const uint8 *)"",                 (const uint8 *)"",                    NULL                                   },
    {16, 16, 54, 8192,    0, (const uint8 *)"HEIHACHI MISHIMA", (const uint8 *)"A GRANDSON'S FALL",   NULL                                   },
    {17, 17, 55, 1064960, 0, (const uint8 *)"3",                (const uint8 *)"AWAKENING",           NULL                                   },
    {22, 22, 52, 256,     3, (const uint8 *)"TIGER",            (const uint8 *)"SUPA FLY!",           NULL                                   },
    {20, 20, 58, 131072,  0, (const uint8 *)"GON",              (const uint8 *)"LOOP",                NULL                                   },
    {-2, -2, 0,  0,       0, (const uint8 *)"",                 (const uint8 *)"",                    NULL                                   },
    {-2, -2, 0,  0,       0, (const uint8 *)"",                 (const uint8 *)"",                    NULL                                   },
    {-2, -2, 0,  0,       0, (const uint8 *)"",                 (const uint8 *)"",                    NULL                                   },
};

static const uint8 gallery_ending_movies[21][4] = {
    {3,  3,  3,  255},
    {4,  4,  4,  255},
    {5,  5,  5,  255},
    {6,  6,  6,  255},
    {7,  7,  7,  255},
    {8,  8,  8,  255},
    {9,  9,  9,  255},
    {10, 10, 10, 255},
    {11, 11, 22, 255},
    {12, 12, 12, 255},
    {13, 13, 13, 255},
    {14, 23, 14, 255},
    {15, 15, 15, 255},
    {16, 16, 16, 255},
    {17, 17, 17, 255},
    {18, 18, 18, 255},
    {19, 19, 19, 255},
    {20, 20, 20, 255},
    {21, 21, 21, 255},
    {7,  7,  7,  255},
    {17, 17, 17, 255},
};

typedef struct GALLERY_CAPTION_EVENT
{
    uint16 frame;
    sint16 caption;
} GALLERY_CAPTION_EVENT;

static const GALLERY_CAPTION_EVENT gallery_caption_events[30] = {
    {0,     -1},
    {6,     0 },
    {44,    -1},
    {278,   0 },
    {309,   -1},
    {442,   1 },
    {460,   -1},
    {65535, -1},
    {0,     -1},
    {2,     2 },
    {51,    -1},
    {61,    3 },
    {137,   -1},
    {65535, -1},
    {0,     -1},
    {3,     4 },
    {37,    -1},
    {211,   5 },
    {270,   -1},
    {362,   6 },
    {431,   -1},
    {65535, -1},
    {0,     -1},
    {641,   7 },
    {666,   -1},
    {65535, -1},
    {0,     -1},
    {31,    8 },
    {77,    -1},
    {65535, -1},
};

typedef struct GALLERY_CAPTION_LAYOUT
{
    uint32 bitmap_offset;
    uint16 ox, row_y, left_x, width, height, pitch, pal_mode;
} GALLERY_CAPTION_LAYOUT;

static const GALLERY_CAPTION_LAYOUT gallery_caption_layouts[9] = {
    {0,     0, 170, 0, 256, 44, 128, 0},
    {5632,  0, 170, 0, 256, 44, 128, 0},
    {11264, 0, 170, 0, 256, 44, 128, 0},
    {16896, 0, 170, 0, 256, 44, 128, 0},
    {22528, 0, 176, 0, 256, 32, 128, 2},
    {28160, 0, 176, 0, 256, 32, 128, 2},
    {33792, 0, 176, 0, 256, 32, 128, 2},
    {39424, 0, 170, 0, 256, 44, 128, 3},
    {45056, 0, 170, 0, 256, 44, 128, 3},
};

static const MOVIE_PROFILE gallery_legacy_ff_profiles[3] = {
    {17741, 20291, 0,     78,  16777217,   9830640},
    {0,     42168, 32779, 172, 152048,     155047 },
    {0,     512,   0,     0,   2148241096, 279228 },
};

GALLERY_STATE gallery_state;

static void gallery_movie_invert(uint32 *pix)
{
    // Preserve the original inclusive counter and final read
    uint32 count = 57601;
    uint32 val;

    FUNCTION_MARKER(0x80105444, "SLUS_004.02-BNS-logical-08");
    val = *pix;
    do
    {
        *pix = 0xFFFFFFFF - val;
        ++pix;
        val = *pix;
    } while (--count);
}

static void gallery_movie_clear(uint32 white)
{
    uint32 *pix;
    uint32 row;
    uint32 column;
    uint32 color;
    PSX_RECT rect = {0, 0, 480, 480};
    DISPENV disp;

    FUNCTION_MARKER(0x800FDA2C, "SLUS_004.02-BNS-logical-08");
    pix = gallery_movie_pix;
    for (row = 0; row < 480; ++row)
    {
        color = white ? 0xFFFFFFFF : 0;
        for (column = 0; column < 240; ++column)
        {
            *pix = color;
            ++pix;
        }
    }
    pad_update(0);
    VSync(0);
    LoadImagePSX(&rect, gallery_movie_pix);
    DrawSync(0);
    SetDefDispEnv(&disp, 0, 0, 384, 480);
    disp.isinter = 1;
    disp.screen.x = (sint8)game_settings.scr_x;
    disp.screen.y = (sint8)game_settings.scr_y;
    disp.screen.w = 258;
    disp.screen.h = 240;
    pad_update(0);
    VSync(0);
    PutDispEnv(&disp);
    pix = gallery_movie_pix;
    for (row = 0; row < 480; ++row)
    {
        color = 0;
        if (white)
        {
            sint32 top = render_viewport.y;
            if ((sint32)row >= top && (sint32)row <= top + render_viewport.h - 1)
                color = 0xFFFFFFFF;
        }
        for (column = 0; column < 240; ++column)
        {
            *pix = color;
            ++pix;
        }
    }
    pad_update(0);
    VSync(0);
    LoadImagePSX(&rect, gallery_movie_pix);
    DrawSync(0);
    SetDefDispEnv(&disp, 0, 0, 384, 480);
    disp.isinter = 1;
    disp.screen.x = (sint8)game_settings.scr_x;
    disp.screen.y = (sint8)game_settings.scr_y;
    disp.screen.w = 258;
    disp.screen.h = 240;
    pad_update(0);
    VSync(0);
    PutDispEnv(&disp);
}

static sint32 gallery_movie_caption_strip(void *context, uint32 word_x, uint8 *rgb, uint32 rows)
{
    uint32 bytes;
    uint8 *scratch;

    if (!rows || rows > 256)
        return 0;
    if (((sint32)(sint16)gallery_state.captions.sel) < 0)
        return 1;
    bytes = rows * 48;
    scratch = (uint8 *)gallery_movie_pix + GALLERY_MOVIE_CAPTION_OFFSET;
    memcpy(scratch, rgb, bytes);
    gallery_caption_compose_strip(word_x, scratch);
    memcpy(rgb, scratch, bytes);
    return 1;
}

static uint32 gallery_caption_blend(const uint8 *src, uint8 *dst, sint32 height, sint32 mode)
{
    const GALLERY_CAPTION_COLOR *pal;
    uint32 row;
    uint32 grp;
    uint32 pixel;
    uint32 channel;
    uint32 packed;
    uint32 idxs[4];
    const GALLERY_CAPTION_COLOR *color;
    uint8 *target;
    uint32 val;

    FUNCTION_MARKER(0x800FF964, "SLUS_004.02-BNS-logical-08");
    switch (mode)
    {
        case 0:
            pal = gallery_caption_colors[0];
            break;
        case 2:
            pal = gallery_caption_colors[1];
            break;
        case 3:
            pal = gallery_caption_colors[2];
            break;
        default:
            // The immutable presentation table supplies only modes 0, 2 and 3
            abort();
    }
    if (height <= 0)
        return 0x800C0000;
    row = 0;
    do
    {
        for (grp = 0; grp < 4; ++grp)
        {
            packed = (uint32)src[0] | ((uint32)src[1] << 8);
            idxs[3] = (packed >> 12) & 15;
            idxs[2] = (packed >> 8) & 15;
            idxs[1] = (packed >> 4) & 15;
            idxs[0] = packed & 15;
            src += 2;
            for (pixel = 0; pixel < 4; ++pixel)
            {
                if (!idxs[pixel])
                    continue;
                color = &pal[idxs[pixel]];
                target = dst + pixel * 3;
                if (!color->blend)
                {
                    if (!(pixel & 1))
                    {
                        memcpy(target, color->rgb, 2);
                        val = color->rgb[2];
                        target[2] = val;
                    }
                    else
                    {
                        for (channel = 0; channel < 3; ++channel)
                        {
                            val = color->rgb[channel];
                            target[channel] = val;
                        }
                    }
                }
                else
                {
                    for (channel = 0; channel < 3; ++channel)
                    {
                        val = target[channel];
                        val = ((val >> 1) + color->rgb[channel]) >> 1;
                        target[channel] = val;
                    }
                }
            }
            dst += 12;
        }
        ++row;
        if ((sint32)row < height)
            src += 120;
    } while ((sint32)row < height);
    return 0;
}

static uint32 gallery_draw_tex(uint32 x, uint32 y, uint32 idx)
{
    const GALLERY_TEXTURE_PLACEMENT *placement;
    uint32 packet;
    uint32 *ordering;
    uint32 tex_x;
    uint32 tex_y;
    uint32 flags;
    uint32 height;
    uint32 page;
    uint32 result;
    sint32 clut_x;
    sint32 clut_y;

    SPRT *spr;

    FUNCTION_MARKER(0x80100350, "SLUS_004.02-BNS-logical-08");
    packet = work_memory.packet_cursor;
    ordering = gallery_ordering_entry(0);
    placement = &gallery_tex_placements[idx];
    clut_x = (sint16)placement->clut_x;
    clut_y = (sint16)placement->clut_y;
    tex_x = (sint16)placement->tex_x;
    tex_y = (sint16)placement->tex_y;
    ordering += 7;
    spr = (SPRT *)ui_packet_view(packet, sizeof(*spr));
    setSprt(spr);
    spr->p[0].xy.x = (sint16)x;
    spr->p[0].xy.y = (sint16)y;
    flags = placement->mode;
    spr->p[0].uv.u = (uint8)((tex_x & 63) << ((flags & 1) != 0 ? 1 : 2));
    spr->p[0].uv.v = (uint8)tex_y;
    spr->w = (placement->width);
    height = placement->height;
    spr->p[0].attr = (uint16)(((uint32)clut_y << 6) | ((uint32)(clut_x >> 4) & 63));
    spr->rgbc.b = (uint8)128;
    spr->rgbc.g = (uint8)128;
    spr->rgbc.r = (uint8)128;
    spr->h = (sint16)height;
    hd_capture_ui_rectangle(spr, sizeof(*spr), spr->rgbc.rgbc, spr->p[0].xy.xy, (uint16)spr->w | ((uint32)(uint16)spr->h << 16), spr->p[0].uv_attr, 0, 1);
    graphics_link_ui_packet(ordering, spr);
    flags = placement->mode;
    page = ((flags & 1) << 7) | ((tex_y & 0x100) >> 4) | ((tex_x & 0x380) >> 6);
    result = graphics_append_native_draw_mode(ordering, packet + 20, page);
    work_memory.packet_cursor = result;
    return result;
}

static uint32 gallery_upload_tex(uint32 idx)
{
    const GALLERY_TEXTURE_PLACEMENT *placement;
    uint32 y;
    sint32 kind;
    sint32 width;
    GpuTimImage decoded;
    const GALLERY_RESOURCE *asset = &gallery_tex_assets[idx];
    uint32 size = asset->bytes;
    const uint8 *data = asset->data;

    FUNCTION_MARKER(0x80102AE4, "SLUS_004.02-BNS-logical-08");
    placement = &gallery_tex_placements[idx];
    frame_clock_adjust_draw_hold(1);
    if (data[0] != 16 || data[1] || data[2] || data[3] || !gpu_read_tim_body(data + 4, size - 4, &decoded) || !decoded.clut_data)
    {
        abort();
    }
    kind = (sint16)placement->mode;
    if (kind == 0 || kind == 1 || kind == 2)
    {
        gallery_state.clut_upload.x = ((uint16)(placement->clut_x));
        y = placement->clut_y;
        gallery_state.clut_upload.w = ((uint16)(kind == 1 ? 256 : 64));
        gallery_state.clut_upload.h = ((uint16)(1));
        gallery_state.clut_upload.y = ((uint16)(y));
        gallery_state.image_upload.x = ((uint16)(placement->tex_x));
        gallery_state.image_upload.y = ((uint16)(placement->tex_y));
        width = (sint16)placement->width;
        gallery_state.image_upload.w = ((uint16)((uint32)(width / (kind == 1 ? 2 : 4))));
        gallery_state.image_upload.h = ((uint16)(placement->height));
    }
    {
        uint32 clut_bytes = (uint32)gallery_state.clut_upload.w * (uint32)gallery_state.clut_upload.h * 2;
        uint32 pixel_bytes = (uint32)gallery_state.image_upload.w * (uint32)gallery_state.image_upload.h * 2;
        if (clut_bytes > size - (uint32)(decoded.clut_data - data) || pixel_bytes > size - (uint32)(decoded.pixel_data - data))
        {
            abort();
        }
    }
    LoadImagePSX(&gallery_state.clut_upload, (uint32 *)decoded.clut_data);
    DrawSync(0);
    LoadImagePSX(&gallery_state.image_upload, (uint32 *)decoded.pixel_data);
    DrawSync(0);
    return frame_clock_adjust_draw_hold(0);
}

static uint32 gallery_draw_border(uint32 packet, uint32 *ordering, uint32 idx, uint32 x, uint32 y)
{
    const GALLERY_PANEL_STYLE *style;
    uint32 tile;
    uint32 first;
    uint32 second;
    uint32 edge;

    TILE *rect;

    FUNCTION_MARKER(0x8010063C, "SLUS_004.02-BNS-logical-08");
    style = &gallery_panel_styles[idx];
    rect = (TILE *)ui_packet_view(packet, sizeof(*rect));
    setTile(rect);
    rect->rgbc.rgbc = (rect->rgbc.rgbc & 0xFF000000) | style->border_color;
    rect->p[0].x = (sint16)(style->x + x);
    rect->w = (style->width);
    rect->p[0].y = (sint16)(style->y + y);
    rect->h = (style->border_height);
    hd_capture_ui_rectangle(rect, sizeof(*rect), rect->rgbc.rgbc, ((uint16)rect->p[0].x | ((uint32)(uint16)rect->p[0].y << 16)), (uint16)rect->w | ((uint32)(uint16)rect->h << 16), 0, 0, 0);
    graphics_link_ui_packet(ordering, rect);
    tile = packet + 16;
    rect = (TILE *)ui_packet_view(tile, sizeof(*rect));
    setTile(rect);
    rect->rgbc.rgbc = (rect->rgbc.rgbc & 0xFF000000) | style->border_color;
    rect->p[0].x = (sint16)(style->x + x);
    rect->w = (style->border_width);
    rect->p[0].y = (sint16)(style->y + y);
    rect->h = (style->height);
    hd_capture_ui_rectangle(rect, sizeof(*rect), rect->rgbc.rgbc, ((uint16)rect->p[0].x | ((uint32)(uint16)rect->p[0].y << 16)), (uint16)rect->w | ((uint32)(uint16)rect->h << 16), 0, 0, 0);
    graphics_link_ui_packet(ordering, rect);
    tile = packet + 32;
    rect = (TILE *)ui_packet_view(tile, sizeof(*rect));
    setTile(rect);
    rect->rgbc.rgbc = (rect->rgbc.rgbc & 0xFF000000) | style->border_color;
    rect->p[0].x = (sint16)(style->x + x);
    rect->w = (style->width);
    first = style->y;
    second = style->height;
    edge = style->border_height;
    rect->p[0].y = (sint16)(second + first + y - edge);
    rect->h = (style->border_height);
    hd_capture_ui_rectangle(rect, sizeof(*rect), rect->rgbc.rgbc, ((uint16)rect->p[0].x | ((uint32)(uint16)rect->p[0].y << 16)), (uint16)rect->w | ((uint32)(uint16)rect->h << 16), 0, 0, 0);
    graphics_link_ui_packet(ordering, rect);
    tile = packet + 48;
    rect = (TILE *)ui_packet_view(tile, sizeof(*rect));
    setTile(rect);
    rect->rgbc.rgbc = (rect->rgbc.rgbc & 0xFF000000) | style->border_color;
    first = style->x;
    second = style->width;
    edge = style->border_width;
    rect->p[0].x = (sint16)(second + first + x - edge);
    rect->w = (style->border_width);
    rect->p[0].y = (sint16)(style->y + y);
    rect->h = (style->height);
    hd_capture_ui_rectangle(rect, sizeof(*rect), rect->rgbc.rgbc, ((uint16)rect->p[0].x | ((uint32)(uint16)rect->p[0].y << 16)), (uint16)rect->w | ((uint32)(uint16)rect->h << 16), 0, 0, 0);
    graphics_link_ui_packet(ordering, rect);
    return packet + 64;
}

static void gallery_draw_black_tile(void)
{
    uint32 tile = GALLERY_BLACK_TILE_OFFSET + frame_clock.draw_bank * sizeof(TILE);
    uint32 *ordering;
    TILE *rect;

    rect = (TILE *)ui_packet_view(tile, sizeof(*rect));

    setTile(rect);
    rect->rgbc.b = (uint8)(0);
    rect->rgbc.g = (uint8)(0);
    rect->rgbc.r = (uint8)(0);
    ordering = gallery_ordering_entry(0);
    rect->w = (sint16)(368);
    rect->p[0].x = (sint16)(0);
    rect->p[0].y = (sint16)(0);
    rect->h = (sint16)(480);
    hd_capture_ui_rectangle(rect, sizeof(*rect), rect->rgbc.rgbc, ((uint16)rect->p[0].x | ((uint32)(uint16)rect->p[0].y << 16)), (uint16)rect->w | ((uint32)(uint16)rect->h << 16), 0, 0, 0);
    graphics_link_ui_packet(ordering, rect);
    frame_clock.rebuild_scene = FRAME_REBUILD_OPAQUE_BACKDROP;
}

static sint32 gallery_next_series(void)
{
    uint32 kind = gallery_state.series;
    uint32 unlocked = (sint16)(gallery_state.all_movies_unlocked) != 0;
    uint32 attempt;

    if (kind < 1 || kind > 3)
        kind = 3;
    for (attempt = 0; attempt < 3; ++attempt)
    {
        kind = kind == 3 ? 1 : kind + 1;
        if (!unlocked && kind != 3)
            continue;
        if (resource_select_series(kind))
            return (sint32)kind;
#ifdef _DEBUG
        fprintf(stderr, "Gallery resources unavailable for Tekken %u\n", kind);
#endif
    }
    return -1;
}

static void gallery_reset_selection(void)
{
    FUNCTION_MARKER(0x8010215C, "SLUS_004.02-BNS-logical-08");
    gallery_state.selection = 0;
    gallery_state.scroll = 0;
    gallery_state.selection_reset = 0;
    gallery_state.action = 0;
    gallery_state.idle_ticks = 0;
    return;
}

static uint32 gallery_update_music_input(void)
{
    uint32 original_selection;
    uint32 selection;
    uint32 pressed_first;
    uint32 pressed;
    uint32 held_first;
    uint32 held;
    uint32 count;
    uint32 scroll;
    uint32 kind;
    const GALLERY_MUSIC_ENTRY *table;
    sint32 original_mode;
    sint32 mode;

    FUNCTION_MARKER(0x80102740, "SLUS_004.02-BNS-logical-08");
    original_selection = gallery_state.selection;
    pressed_first = pad_input.pressed[0];
    pressed = pressed_first | pad_input.pressed[1];
    held_first = pad_input.repeated[0];
    held = held_first | pad_input.repeated[1];
    original_mode = (sint16)gallery_state.action;
    selection = original_selection;
    count = gallery_state.music_count;
    if (original_mode == 0)
    {
        if (held & 0x2000)
        {
            gallery_state.action = 2;
        }
        else if (held & 0x1000)
        {
            if (original_selection != 0)
            {
                scroll = gallery_state.scroll;
                selection = original_selection - 1;
                if (selection < scroll)
                    gallery_state.scroll = scroll - 1;
            }
        }
        else if ((held & 0x4000) && (sint32)original_selection < (sint32)count - 1)
        {
            scroll = gallery_state.scroll;
            selection = original_selection + 1;
            if (selection >= scroll + 14)
                gallery_state.scroll = scroll + 1;
        }
    }
    else if (held & 0x8000)
    {
        gallery_state.action = 0;
    }
    else if (held & 0x1000)
    {
        if (original_mode == 1)
            gallery_state.action = 3;
        else if (original_mode == 3)
            gallery_state.action = 4;
        else if (original_mode == 4)
            gallery_state.action = 2;
    }
    else if (held & 0x4000)
    {
        if (original_mode == 2)
            gallery_state.action = 4;
        else if (original_mode == 3)
            gallery_state.action = 1;
        else if (original_mode == 4)
            gallery_state.action = 3;
    }
    if ((sint16)gallery_state.all_movies_unlocked == 0 && (sint16)gallery_state.action == 3)
        gallery_state.action = (uint32)original_mode;
    gallery_state.selection = selection;
    if (selection != original_selection || (sint16)gallery_state.action != original_mode)
        sound_play_effect(0, 0x546C, 0);
    if ((pressed & 0x8F0) == 0)
    {
        if ((pressed & 0x100) == 0)
            return 0;
        sound_play_effect(0, 0x4CEB, 0);
        return 4;
    }
    mode = (sint16)gallery_state.action;
    if (mode == 0)
    {
        kind = gallery_state.series;
        if (kind == 1 || kind == 2 || kind == 3)
        {
            if (kind == 1)
                table = gallery_music_tekken1;
            else if (kind == 2)
                table = gallery_music_tekken2;
            else
                table = gallery_music_tekken3;
            selection = gallery_state.selection;
            gallery_state.track_selection = table[selection].track;
        }
        if (gallery_state.mode == 3)
            gallery_state.track_selection = gallery_state.track_selection | 1;
        music_stop(0);
        return 1;
    }
    switch (mode)
    {
        case 1:
            sound_play_effect(0, 0x4CEB, 0);
            return 4;
        case 2:
            music_stop(0);
            sound_play_effect(0, 0x4CEB, 0);
            gallery_state.selection = 0;
            gallery_state.scroll = 0;
            gallery_state.selection_reset = 0;
            gallery_state.action = 0;
            gallery_state.idle_ticks = 0;
            gallery_state.mode = 1;
            return 0;
        case 3:
            sound_play_effect(0, 0x4CEB, 0);
            return 5;
        case 4:
            music_stop(0);
            sound_play_effect(0, 0x4CEB, 0);
            gallery_state.mode = gallery_state.mode ^ 1;
            return 0;
        default:
            return 0;
    }
}

static uint32 gallery_movie_idx(const GALLERY_MOVIE_ENTRY *desc)
{
    uint32 mask;
    uint32 kind;

    FUNCTION_MARKER(0x801004A8, "SLUS_004.02-BNS-logical-08");
    mask = desc->unlock_mask;
    if (mask == 0)
        return desc->primary_id;
    kind = desc->unlock_kind;
    switch (kind)
    {
        case 0:
            if (game_settings.ending_unlocks & mask)
                return desc->primary_id;
            return 0xFFFFFFFF;
        case 1:
            if (game_settings.feature_flags & 0x800)
                return desc->alternate_id;
            if (game_settings.ending_unlocks & 0x800)
                return desc->primary_id;
            return 0xFFFFFFFF;
        case 2:
            if (game_settings.feature_flags & 0x10000)
                return desc->alternate_id;
            if (game_settings.ending_unlocks & 0x10000)
                return desc->primary_id;
            return 0xFFFFFFFF;
        case 3:
            if (game_settings.feature_flags & 0x100)
                return desc->primary_id;
            return 0xFFFFFFFF;
        default:
            return game_exit(1);
    }
}

static uint32 gallery_all_movies_unlocked(void)
{
    uint32 idx;

    FUNCTION_MARKER(0x80100F58, "SLUS_004.02-BNS-logical-08");
    for (idx = 0; idx < 26; ++idx)
    {
        if (gallery_movie_idx(&gallery_movies_tekken3[idx]) == 0xFFFFFFFF)
            return 0;
    }
    return 1;
}

static uint32 gallery_update_movie_input(void)
{
    uint32 pressed;
    uint32 held;
    uint32 first;
    uint32 count;
    uint32 prev;
    uint32 kind;
    const GALLERY_MOVIE_ENTRY *table;
    uint32 selection;
    uint32 column;
    uint32 row;
    uint32 scroll;
    uint32 saved_kind;
    sint32 prev_mode;
    sint32 mode;
    sint32 movie;

    FUNCTION_MARKER(0x801021BC, "SLUS_004.02-BNS-logical-08");
    first = pad_input.pressed[0];
    pressed = first | pad_input.pressed[1];
    first = pad_input.repeated[0];
    held = first | pad_input.repeated[1];
    count = gallery_state.movie_count;
    prev = gallery_state.selection;
    kind = gallery_state.series;
    prev_mode = (sint16)gallery_state.action;
    table = NULL;
    if (kind == 1)
        table = gallery_movies_tekken1;
    else if (kind == 2)
        table = gallery_movies_tekken2;
    else if (kind == 3)
        table = gallery_movies_tekken3;
    selection = gallery_state.selection;
    column = selection % 6;
    row = selection / 6;
    mode = (sint16)gallery_state.action;
    if (mode == 0)
    {
        if (held & 0x8000)
        {
            if (column != 0 && (sint32)gallery_movie_idx(&table[column + row * 6 - 1]) >= -1)
                --column;
        }
        else if ((held & 0x2000) && column < 5)
        {
            if ((sint32)gallery_movie_idx(&table[column + row * 6 + 1]) >= -1)
                ++column;
        }
        if (held & 0x1000)
        {
            if ((sint32)row > 0)
                --row;
            scroll = gallery_state.scroll;
            if ((sint32)row < (sint32)scroll)
                gallery_state.scroll = scroll - 1;
        }
        else if (held & 0x4000)
        {
            ++row;
            if ((sint32)row < (sint32)(count / 6))
            {
                if ((sint32)gallery_movie_idx(&table[column + row * 6]) < -1)
                {
                    if ((sint32)column < 3)
                    {
                        while ((sint32)gallery_movie_idx(&table[column + row * 6]) < -1)
                            ++column;
                    }
                    else
                    {
                        while ((sint32)gallery_movie_idx(&table[column + row * 6]) < -1)
                            --column;
                    }
                }
            }
            else
            {
                gallery_state.action = (sint16)gallery_state.all_movies_unlocked != 0 ? 2 : 1;
                --row;
            }
            scroll = gallery_state.scroll;
            if ((sint32)row >= (sint32)scroll + 4)
                gallery_state.scroll = scroll + 1;
        }
    }
    else
    {
        if ((sint16)gallery_state.all_movies_unlocked != 0)
        {
            if (held & 0x8000)
            {
                if (mode == 2)
                    gallery_state.action = 3;
                else if (mode == 1)
                    gallery_state.action = 2;
            }
            else if (held & 0x2000)
            {
                if (mode == 2)
                    gallery_state.action = 1;
                else if (mode == 3)
                    gallery_state.action = 2;
            }
        }
        if (held & 0x1000)
            gallery_state.action = 0;
    }
    selection = column + row * 6;
    if ((sint32)selection < 0)
        selection = count - 1;
    else if ((sint32)selection >= (sint32)count)
        selection = 0;
    gallery_state.selection = selection;
    if (selection != prev || (sint16)gallery_state.action != prev_mode)
        sound_play_effect(0, 0x546C, 0);
    if ((pressed & 0x8F0) == 0)
    {
        if ((pressed & 0x100) == 0)
            return 0;
        sound_play_effect(0, 0x4CEB, 0);
        return 4;
    }
    mode = (sint16)gallery_state.action;
    if (mode == 0)
    {
        kind = gallery_state.series;
        movie = -1;
        if (kind == 1 || kind == 2 || kind == 3)
        {
            if (kind == 1)
                table = gallery_movies_tekken1;
            else if (kind == 2)
                table = gallery_movies_tekken2;
            else
                table = gallery_movies_tekken3;
            selection = gallery_state.selection;
            movie = gallery_movie_idx(&table[selection]);
        }
        if (movie < 0)
            return 0;
        music_stop(0);
        gallery_state.movie = (uint32)movie;
        return 1;
    }
    switch (mode)
    {
        case 1:
            sound_play_effect(0, 0x4CEB, 0);
            return 4;
        case 2:
            sound_play_effect(0, 0x4CEB, 0);
            saved_kind = gallery_state.series;
            gallery_state.selection = 0;
            gallery_state.scroll = 0;
            gallery_state.selection_reset = 0;
            gallery_state.action = 0;
            gallery_state.idle_ticks = 0;
            gallery_state.mode = 2;
            gallery_upload_tex(saved_kind * 2 - 2);
            gallery_upload_tex(gallery_state.series * 2u - 1);
            gallery_upload_tex(6);
            gallery_upload_tex(7);
            return 0;
        case 3:
            sound_play_effect(0, 0x4CEB, 0);
            return 5;
        default:
            return 0;
    }
}

static uint32 gallery_update_input(void)
{
    FUNCTION_MARKER(0x8010217C, "SLUS_004.02-BNS-logical-08");
    if (gallery_state.mode == 1)
        return gallery_update_movie_input();
    return gallery_update_music_input();
}

static uint32 gallery_draw_idle_help(void)
{
    uint32 first;
    uint32 phase;
    uint32 center;
    uint32 offset;
    uint8 *text;
    uint8 *text_buffer = gallery_state.label;
    uint32 mode;
    uint32 kind;
    uint32 color;
    uint32 len;
    uint32 x;

    FUNCTION_MARKER(0x80102CA8, "SLUS_004.02-BNS-logical-08");
    first = pad_input.held[0];
    if ((first | pad_input.held[1]) != 0)
        gallery_state.idle_ticks = 0;
    else
        gallery_state.idle_ticks = gallery_state.idle_ticks + 1;
    phase = 0;
    if (gallery_state.idle_ticks >= 480)
        phase = gallery_state.idle_ticks - 480;
    center = (phase & 0x100) != 0 ? 552 : 184;
    if ((phase & 0xE0) == 0xE0)
    {
        offset = ((phase & 31) * 23) >> 1;
        if (phase & 0x100)
            center -= offset;
        else
            center += offset;
    }
    text = text_copy_to_buffer(text_buffer, text_format_prefix);
    mode = gallery_state.mode;
    if (mode == 1 || mode == 2 || mode == 3)
    {
        kind = gallery_state.series;
        offset = mode == 1 ? 0 : mode == 2 ? 1 : 2;
        color = mode == 2 ? 1 : 6;
        text_copy_to_buffer(text, gallery_idle_titles[kind - 1][offset]);
    }
    len = (uint32)strlen((const char *)text);
    x = center - (uint32)((sint32)(len * 13) >> 1);
    if (mode == 1 || mode == 2 || mode == 3)
        text_render_native(text_buffer, 6u, 1u, x, 34u, color);
    else
        text_render_native(text_buffer, 6u, 1u, x, 34u);
    text_copy_to_buffer(text, gallery_presentation_text_800bb8f8);
    len = (uint32)strlen((const char *)text);
    x = center - (uint32)((sint32)(len * 9) >> 1) - 368;
    return text_render_native(text_buffer, 6u, 0u, x, 34u, 5u, 6u, 5u);
}

static uint32 gallery_select_entry(void)
{
    uint32 pad;
    sint32 character;
    uint32 variation;
    uint32 movie;

    FUNCTION_MARKER(0x800FEFD4, "SLUS_004.02-BNS-logical-08");
    pad = match_control.input_mask;
    gallery_state.mode = 0;
    if (!pad || pad >= 3)
    {
        gallery_state.mode = 1;
        return 0;
    }
    character = (sint16)actor_identity[(pad - 1)].variant_key / 4;
    variation = actor_identity[(pad - 1)].variant_key & 3;
    if ((uint32)character >= 21)
    {
        variation = 0;
        character = 0;
    }
    movie = gallery_ending_movies[character][variation];
    if (character == 16 && (game_settings.feature_flags & 0x10000))
        movie = 24;
    return movie;
}

static uint32 gallery_packets[(GALLERY_BLACK_TILE_OFFSET + 2 * sizeof(TILE)) / sizeof(uint32)];

uint32 gallery_update(uint32 incoming_a2, uint32 incoming_s3)
{
    uint32 buffer;
    uint32 saved_packet;
    const UI_PACKET_BANK *saved_bank;
    UI_PACKET_BANK bank = {gallery_packets, sizeof(gallery_packets)};
    uint32 first_input;
    uint32 second_input;
    uint32 buttons;
    uint32 phase;
    uint32 selection;
    uint32 mode;
    uint32 action;
    sint32 kind;

    FUNCTION_MARKER(0x800FF0C4, "SLUS_004.02-BNS-logical-08");
    buffer = frame_clock.draw_bank;
    saved_packet = work_memory.packet_cursor;
    saved_bank = work_memory.ui_packet_bank;
    if (!gpu_register_packet_range(gallery_packets, sizeof(gallery_packets)))
        abort();
    work_memory.ui_packet_bank = &bank;
    work_memory.packet_cursor = buffer * GALLERY_PANEL_BANK_BYTES;
    first_input = pad_input.pressed[0];
    second_input = pad_input.pressed[1];
    phase = (sint16)game_flow.phase;
    buttons = first_input | second_input;
    switch (phase)
    {
        case 0:
        {
            work_memory_configure(0);
            sound_stop_unreserved_voices(0);
            gallery_state.series = 3;
            gallery_state.all_movies_unlocked = gallery_all_movies_unlocked();
            gallery_reset_selection();
            selection = gallery_select_entry();
            mode = gallery_state.mode;
            gallery_state.movie = selection;
            gallery_state.selection = selection;
            if (mode == 0)
            {
                game_flow.phase = (uint16)2;
                break;
            }
            game_flow.phase = (uint16)1;
            tim_load_archive(gallery_tex_archive.data, gallery_tex_archive.bytes, NULL);
            gallery_upload_tex(4);
            gallery_upload_tex(5);
            gallery_upload_tex(6);
            gallery_upload_tex(7);
            break;
        }
        case 1:
            gallery_draw(0);
            frame_clock.rebuild_scene = FRAME_REBUILD_GALLERY;
            action = gallery_update_input();
            switch (action)
            {
                case 0:
                    break;
                case 1:
                    mode = gallery_state.mode;
                    if (mode == 1)
                        game_flow.phase = (uint16)2;
                    else if (mode - 2 < 2)
                        music_play_selection(gallery_state.track_selection, 0);
                    break;
                case 2:
                    music_stop(0);
                    break;
                case 3:
                    music_begin_fade(60);
                    break;
                case 4:
                    game_flow.phase = (uint16)10;
                    break;
                case 5:
                    game_flow.phase = (uint16)4;
                    break;
                default:
                    game_exit(1);
                    goto play_movie;
            }
            break;
        case 2:
        play_movie:
            gallery_movie_prepare(gallery_state.movie);
            while (media_is_render_held() != 0)
                gallery_movie_poll();
            if (gallery_state.mode == 0)
            {
                credits_update(1, incoming_s3);
                sound_restore_game_banks();
                music_play(4, 1);
                game_flow.phase = (uint16)3;
            }
            else
            {
                game_flow.phase = (uint16)1;
                gallery_upload_tex(6);
            }
            break;
        case 3:
            gallery_draw_black_tile();
            if (credits_update(0, incoming_s3) != 0)
                game_flow_open_score_scr();
            break;
        case 4:
            music_stop(0);
            gallery_reset_selection();
            game_flow.phase = (uint16)6;
            gallery_draw(1);
            break;
        case 5:
            if ((buttons & 0x8F0) != 0)
                game_flow.phase = (uint16)6;
            gallery_draw(1);
            break;
        case 6:
            gallery_draw((sint16)gallery_state.all_movies_unlocked != 0 ? 2 : 4);
            game_flow.phase = (uint16)8;
            break;
        case 7:
            gallery_draw(4);
            game_flow.phase = (uint16)8;
            break;
        case 8:
            game_flow.phase = (uint16)9;
            break;
        case 9:
            gallery_draw(3);
            kind = gallery_next_series();
            gallery_reset_selection();
            if ((sint16)gallery_state.all_movies_unlocked != 0)
            {
                if ((uint32)kind - 1 < 3)
                {
                    gallery_state.series = kind;
                    game_flow.phase = (uint16)1;
                    gallery_upload_tex((uint32)kind * 2 - 2);
                    gallery_upload_tex((uint32)kind * 2 - 1);
                    break;
                }
            }
            else if (kind == 3)
            {
                gallery_state.series = 3;
                game_flow.phase = (uint16)1;
                gallery_upload_tex(4);
                gallery_upload_tex(5);
                break;
            }
            game_flow.phase = (uint16)5;
            break;
        case 10:
            gallery_draw_black_tile();
            music_stop(0);
            if (resource_select_series(3))
            {
                game_flow_start_frontend(4);
            }
            else
            {
                gallery_draw(5);
                if ((buttons & 0x8F0) != 0)
                    game_flow.phase = (uint16)7;
            }
            break;
        default:
            game_exit(1);
            break;
    }
    work_memory.ui_packet_bank = saved_bank;
    work_memory.packet_cursor = saved_packet;
    return 0x800B0000;
}

static void gallery_copy_movie_label(const GALLERY_MOVIE_ENTRY *table, uint32 selection)
{
    const uint8 *src;
    uint32 character;
    uint32 flags;
    uint32 mask;

    FUNCTION_MARKER(0x800FFE60, "SLUS_004.02-BNS-logical-08");
    src = table[selection].label;
    character = *src;
    switch (character)
    {
        case '0':
            flags = game_settings.ending_unlocks;
            mask = (flags & 0x10) != 0;
            if (flags & 0x80000)
                mask |= 2;
            if (mask == 0)
                return;
            src = mask == 1 ? (const uint8 *)"YOSHIMITSU" : (mask == 2 ? (const uint8 *)"DOCTOR B." : (const uint8 *)"YOSHIMITSU,DOCTOR B.");
            break;
        case '1':
            mask = (game_settings.ending_unlocks & 0x800) != 0;
            if (game_settings.feature_flags & 0x800)
                mask |= 2;
            if (mask == 0)
                return;
            src = mask == 1 ? (const uint8 *)"KUMA" : (mask == 2 ? (const uint8 *)"PANDA" : (const uint8 *)"KUMA, PANDA");
            break;
        case '2':
            mask = (game_settings.ending_unlocks & 0x10000) != 0;
            if (game_settings.feature_flags & 0x10000)
                mask |= 2;
            if (mask == 0)
                return;
            src = mask == 1 ? (const uint8 *)"GUN JACK -BAD-" : (const uint8 *)"GUN JACK";
            break;
        case '3':
            flags = game_settings.ending_unlocks;
            mask = (flags & 0x4000) != 0;
            if (flags & 0x100000)
                mask |= 2;
            if (mask == 0)
                return;
            src = mask == 1 ? (const uint8 *)"OGRE" : (mask == 2 ? (const uint8 *)"TRUE OGRE" : (const uint8 *)"OGRE, TRUE OGRE");
            break;
    }
    text_copy_to_buffer(gallery_state.label, src);
}

static void gallery_draw_movies(uint32 count, const GALLERY_MOVIE_ENTRY *table)
{
    uint32 sel;
    const uint8 *label_buffer = gallery_state.label;
    uint32 packet;
    uint32 *ordering;
    uint32 row;
    uint32 column;
    uint32 item;
    const GALLERY_MOVIE_ENTRY *desc;
    const GALLERY_SPRITE_COORDINATES *coords;
    uint32 clut_x;
    uint32 clut_y;
    uint32 tex_x;
    uint32 tex_y;
    uint32 x;
    uint32 y;
    uint32 page;
    uint32 color;
    uint32 active;
    uint32 mode;
    const uint8 *message_text;
    uint32 len;
    sint32 available;
    sint32 portrait;
    sint32 action;
    sint32 message;

    SPRT *spr;

    FUNCTION_MARKER(0x80100FDC, "SLUS_004.02-BNS-logical-08");
    sel = gallery_state.selection;
    if ((sint16)gallery_state.action == 0 && (frame_clock.i & 0x1C) != 0)
    {
        ordering = gallery_ordering_entry(28);
        packet = work_memory.packet_cursor;
        x = (sel % 6) * 48 + 38;
        y = ((sel / 6 - gallery_state.scroll) << 6) + 69;
        work_memory.packet_cursor = gallery_draw_border(packet, ordering, 2, x, y);
    }
    y = 72;
    for (row = 0; row < 4; ++row)
    {
        x = 40;
        for (column = 0; column < 6; ++column)
        {
            item = (row + gallery_state.scroll) * 6;
            active = gallery_state.movie_count;
            item += column;
            if ((sint32)item >= (sint32)active)
                break;
            desc = &table[item];
            available = gallery_movie_idx(desc);
            if (available >= 0 || desc->primary_id >= 0)
            {
                packet = work_memory.packet_cursor;
                clut_x = gallery_portrait_border[0].clut_x;
                ordering = gallery_ordering_entry(28);
                clut_y = (sint16)gallery_portrait_border[0].clut_y;
                tex_x = (sint16)gallery_portrait_border[0].tex_x;
                tex_y = (sint16)gallery_portrait_border[0].tex_y;
                spr = (SPRT *)ui_packet_view(packet, sizeof(*spr));
                setSprt(spr);
                spr->p[0].xy.x = (sint16)x;
                spr->p[0].uv.u = (uint8)96;
                spr->p[0].uv.v = (uint8)tex_y;
                spr->w = (sint16)48;
                spr->p[0].attr = (uint16)((clut_y << 6) | ((clut_x >> 4) & 63));
                spr->rgbc.b = (uint8)128;
                spr->rgbc.g = (uint8)128;
                spr->rgbc.r = (uint8)128;
                spr->p[0].xy.y = (sint16)y;
                spr->h = (sint16)64;
                hd_capture_ui_rectangle(spr, sizeof(*spr), spr->rgbc.rgbc, spr->p[0].xy.xy, (uint16)spr->w | ((uint32)(uint16)spr->h << 16), spr->p[0].uv_attr, 0, 1);
                graphics_link_ui_packet(ordering, spr);
                page = ((tex_y & 0x100) >> 4) | ((tex_x & 0x3C0) >> 6);
                packet = graphics_append_native_draw_mode(ordering, packet + 20, page);
                if (available >= 0)
                {
                    portrait = desc->portrait;
                    work_memory.packet_cursor = packet;
                }
                else
                {
                    work_memory.packet_cursor = packet;
                    portrait = 0;
                }
                if (portrait >= 0)
                {
                    coords = &gallery_portraits[portrait];
                    clut_x = coords->clut_x;
                    ordering = gallery_ordering_entry(28);
                    clut_y = (sint16)coords->clut_y;
                    tex_x = (sint16)coords->tex_x;
                    tex_y = (sint16)coords->tex_y;
                    spr = (SPRT *)ui_packet_view(packet, sizeof(*spr));
                    setSprt(spr);
                    spr->p[0].xy.x = (sint16)x;
                    spr->p[0].uv.u = (uint8)((tex_x & 127) << 1);
                    spr->p[0].uv.v = (uint8)tex_y;
                    spr->w = (sint16)48;
                    spr->p[0].attr = (uint16)((clut_y << 6) | ((clut_x >> 4) & 63));
                    spr->rgbc.b = (uint8)128;
                    spr->rgbc.g = (uint8)128;
                    spr->rgbc.r = (uint8)128;
                    spr->p[0].xy.y = (sint16)y;
                    spr->h = (sint16)64;
                    hd_capture_ui_rectangle(spr, sizeof(*spr), spr->rgbc.rgbc, spr->p[0].xy.xy, (uint16)spr->w | ((uint32)(uint16)spr->h << 16), spr->p[0].uv_attr, 0, 1);
                    graphics_link_ui_packet(ordering, spr);
                    page = ((tex_y & 0x100) >> 4) | ((tex_x & 0x380) >> 6) | 0x80;
                    work_memory.packet_cursor = graphics_append_native_draw_mode(ordering, packet + 20, page);
                }
            }
            x += 48;
        }
        y += 64;
    }
    if ((sint16)gallery_state.all_movies_unlocked != 0)
    {
        color = (sint16)gallery_state.action == 3 ? 5 : 10;
        active = (sint16)gallery_state.action == 3;
        gallery_draw_framed_label(color, 8, 6, 82, 344, gallery_disc_label, active);
        color = (sint16)gallery_state.action == 2 ? 5 : 10;
        active = (sint16)gallery_state.action == 2;
        gallery_draw_framed_label(color, 8, 6, 162, 344, gallery_music_label, active);
        x = 252;
    }
    else
    {
        x = 162;
    }
    color = (sint16)gallery_state.action == 1 ? 5 : 10;
    active = (sint16)gallery_state.action == 1;
    gallery_draw_framed_label(color, 8, 6, x, 344, gallery_exit_label, active);
    if ((sint16)gallery_state.action == 0 && (sint32)sel < (sint32)count)
    {
        desc = &table[sel];
        if ((sint32)gallery_movie_idx(desc) < 0)
        {
            if (desc->portrait <= 0)
                return;
            text_render_native(gallery_unknown_format, 1u, 6u, 193u, 386u);
            return;
        }
        gallery_copy_movie_label(table, sel);
        portrait = desc->portrait;
        if (portrait > 0)
        {
            coords = &gallery_portraits[portrait];
            packet = work_memory.packet_cursor;
            clut_x = coords->clut_x;
            ordering = gallery_ordering_entry(28);
            clut_y = (sint16)coords->clut_y;
            tex_x = (sint16)coords->tex_x;
            tex_y = (sint16)coords->tex_y;
            spr = (SPRT *)ui_packet_view(packet, sizeof(*spr));
            setSprt(spr);
            spr->p[0].xy.x = (sint16)30;
            spr->p[0].xy.y = (sint16)384;
            spr->p[0].uv.u = (uint8)((tex_x & 127) << 1);
            spr->w = (sint16)48;
            spr->h = (sint16)64;
            spr->p[0].uv.v = (uint8)tex_y;
            spr->p[0].attr = (uint16)((clut_y << 6) | ((clut_x >> 4) & 63));
            spr->rgbc.b = (uint8)128;
            spr->rgbc.g = (uint8)128;
            spr->rgbc.r = (uint8)128;
            hd_capture_ui_rectangle(spr, sizeof(*spr), spr->rgbc.rgbc, spr->p[0].xy.xy, (uint16)spr->w | ((uint32)(uint16)spr->h << 16), spr->p[0].uv_attr, 0, 1);
            graphics_link_ui_packet(ordering, spr);
            page = ((tex_y & 0x100) >> 4) | ((tex_x & 0x380) >> 6) | 0x80;
            work_memory.packet_cursor = graphics_append_native_draw_mode(ordering, packet + 20, page);
        }
        len = (uint32)strlen((const char *)label_buffer);
        x = ((233u - len * 13) >> 1) + 96;
        text_render_native_strings(gallery_label_format, 1u, 6u, x, 386u, label_buffer);
        if (desc->detail_secondary == NULL)
        {
            len = (uint32)strlen((const char *)desc->detail_primary);
            x = ((230u - len * 9) >> 1) + 100;
            text_render_native_strings(gallery_label_format, 0u, 5u, x, 422u, desc->detail_primary);
            return;
        }
        len = (uint32)strlen((const char *)desc->detail_primary);
        x = ((230u - len * 9) >> 1) + 100;
        text_render_native_strings(gallery_label_format, 0u, 5u, x, 413u, desc->detail_primary);
        len = (uint32)strlen((const char *)desc->detail_secondary);
        x = ((230u - len * 9) >> 1) + 100;
        text_render_native_strings(gallery_label_format, 0u, 5u, x, 431u, desc->detail_secondary);
        return;
    }
    mode = gallery_state.mode;
    action = (sint16)gallery_state.action;
    message = -1;
    if (mode == 1)
    {
        if (action == 2)
            message = 5;
        else if (action == 3)
            message = 0;
        else if (action == 1)
            message = 7;
    }
    else
    {
        if (action == 2)
            message = 4;
        else if (action == 1)
            message = 7;
        else if (action == 3)
            message = 1;
        else if (action == 4)
            message = 6;
    }
    if (message < 0)
        return;
    message_text = gallery_messages[message];
    len = (uint32)strlen((const char *)message_text);
    x = (368u - len * 9) >> 1;
    text_render_native_strings(gallery_label_format, 0u, 6u, x, 400u, message_text);
    return;
}

static uint32 gallery_draw_music(uint32 count, const GALLERY_MUSIC_ENTRY *table)
{
    uint32 packet;
    uint32 tile;
    uint32 *ordering;
    uint32 sel;
    uint32 row;
    uint32 item;
    uint32 color;
    uint32 text_y;
    uint32 highlight_y;
    uint32 val;
    const uint8 *label;
    const uint8 *message_text;
    uint32 len;
    uint32 center;
    uint32 mode;
    uint32 active;
    sint32 action;
    sint32 message;

    TILE *rect;

    FUNCTION_MARKER(0x8010193C, "SLUS_004.02-BNS-logical-08");
    packet = work_memory.packet_cursor;
    ordering = gallery_ordering_entry(28);
    sel = gallery_state.selection;
    rect = (TILE *)ui_packet_view(packet, sizeof(*rect));
    setTile(rect);
    rect->rgbc.rgbc = (rect->rgbc.rgbc & 0xFF000000) | 0xFFFFFF;
    rect->p[0].x = (sint16)24;
    rect->w = (sint16)206;
    rect->p[0].y = (sint16)72;
    rect->h = (sint16)2;
    hd_capture_ui_rectangle(rect, sizeof(*rect), rect->rgbc.rgbc, ((uint16)rect->p[0].x | ((uint32)(uint16)rect->p[0].y << 16)), (uint16)rect->w | ((uint32)(uint16)rect->h << 16), 0, 0, 0);
    graphics_link_ui_packet(ordering, rect);
    tile = packet + 16;
    rect = (TILE *)ui_packet_view(tile, sizeof(*rect));
    setTile(rect);
    rect->rgbc.rgbc = (rect->rgbc.rgbc & 0xFF000000) | 0xFFFFFF;
    rect->p[0].x = (sint16)24;
    rect->w = (sint16)2;
    rect->p[0].y = (sint16)72;
    rect->h = (sint16)290;
    hd_capture_ui_rectangle(rect, sizeof(*rect), rect->rgbc.rgbc, ((uint16)rect->p[0].x | ((uint32)(uint16)rect->p[0].y << 16)), (uint16)rect->w | ((uint32)(uint16)rect->h << 16), 0, 0, 0);
    graphics_link_ui_packet(ordering, rect);
    tile = packet + 32;
    rect = (TILE *)ui_packet_view(tile, sizeof(*rect));
    setTile(rect);
    rect->rgbc.rgbc = (rect->rgbc.rgbc & 0xFF000000) | 0xFFFFFF;
    rect->p[0].x = (sint16)24;
    rect->w = (sint16)206;
    rect->p[0].y = (sint16)360;
    rect->h = (sint16)2;
    hd_capture_ui_rectangle(rect, sizeof(*rect), rect->rgbc.rgbc, ((uint16)rect->p[0].x | ((uint32)(uint16)rect->p[0].y << 16)), (uint16)rect->w | ((uint32)(uint16)rect->h << 16), 0, 0, 0);
    graphics_link_ui_packet(ordering, rect);
    tile = packet + 48;
    rect = (TILE *)ui_packet_view(tile, sizeof(*rect));
    setTile(rect);
    rect->rgbc.rgbc = (rect->rgbc.rgbc & 0xFF000000) | 0xFFFFFF;
    rect->p[0].x = (sint16)228;
    rect->w = (sint16)2;
    rect->p[0].y = (sint16)72;
    rect->h = (sint16)290;
    hd_capture_ui_rectangle(rect, sizeof(*rect), rect->rgbc.rgbc, ((uint16)rect->p[0].x | ((uint32)(uint16)rect->p[0].y << 16)), (uint16)rect->w | ((uint32)(uint16)rect->h << 16), 0, 0, 0);
    graphics_link_ui_packet(ordering, rect);
    work_memory.packet_cursor = packet + 64;
    text_y = 80;
    highlight_y = 79;
    for (row = 0; row < 14; ++row)
    {
        item = gallery_state.scroll;
        mode = gallery_state.mode;
        item += row;
        color = mode == 2 ? 11 : 10;
        if ((sint16)gallery_state.action == 0 && item == sel)
            color = 5;
        label = table[item].label;
        text_render_native_strings(gallery_track_line_format, 0u, color, 30u, text_y, item + 1, label);
        if ((sint16)gallery_state.action == 0 && item == sel)
        {
            val = graphics_triangle_wave(frame_clock.sampled_tick << 4);
            color = graphics_scale_rgb(0xFF4020, (val >> 1) + 128);
            packet = work_memory.packet_cursor;
            ordering = gallery_ordering_entry(28);
            rect = (TILE *)ui_packet_view(packet, sizeof(*rect));
            setTile(rect);
            rect->p[0].x = (sint16)25;
            rect->w = (sint16)204;
            val = rect->rgbc.rgbc;
            rect->p[0].y = (sint16)highlight_y;
            rect->h = (sint16)18;
            rect->rgbc.rgbc = (val & 0xFF000000) | color;
            hd_capture_ui_rectangle(rect, sizeof(*rect), rect->rgbc.rgbc, ((uint16)rect->p[0].x | ((uint32)(uint16)rect->p[0].y << 16)), (uint16)rect->w | ((uint32)(uint16)rect->h << 16), 0, 0, 0);
            graphics_link_ui_packet(ordering, rect);
            work_memory.packet_cursor = packet + 16;
        }
        highlight_y += 20;
        text_y += 20;
    }
    color = (sint16)gallery_state.action == 2 ? 5 : 10;
    active = (sint16)gallery_state.action == 2;
    gallery_draw_framed_label(color, 8, 6, 250, 200, gallery_theater_label, active);
    color = (sint16)gallery_state.action == 4 ? 5 : 10;
    active = (sint16)gallery_state.action == 4;
    gallery_draw_framed_label(color, 8, 6, 250, 230, gallery_bgm_label, active);
    color = (sint16)gallery_state.action == 3 ? 5 : 10;
    active = (sint16)gallery_state.action == 3;
    gallery_draw_framed_label(color, 8, 6, 250, 260, gallery_disc_label, active);
    color = (sint16)gallery_state.action == 1 ? 5 : 10;
    active = (sint16)gallery_state.action == 1;
    gallery_draw_framed_label(color, 8, 6, 250, 290, gallery_exit_label, active);
    if ((sint16)gallery_state.action == 0 && (sint32)sel < (sint32)count)
    {
        label = table[sel].label;
        len = (uint32)strlen((const char *)label);
        center = (368u - len * 13) >> 1;
        text_render_native_strings(gallery_label_format, 1u, 6u, center + 16, 390u, label);
        gallery_draw_tex(center - 14, 386, 7);
        if (gallery_state.mode == 2)
            text_render_native(gallery_remixed_format, 0u, 5u, 260u, 422u);
        else
            text_render_native(gallery_arcade_format, 0u, 5u, 260u, 422u);
    }
    else
    {
        mode = gallery_state.mode;
        action = (sint16)gallery_state.action;
        message = -1;
        if (mode == 1)
        {
            if (action == 2)
                message = 5;
            else if (action == 3)
                message = 0;
            else if (action == 1)
                message = 7;
        }
        else
        {
            if (action == 2)
                message = 4;
            else if (action == 1)
                message = 7;
            else if (action == 3)
                message = 1;
            else if (action == 4)
                message = 6;
        }
        if (message >= 0)
        {
            message_text = gallery_messages[message];
            len = (uint32)strlen((const char *)message_text);
            center = (368u - len * 9) >> 1;
            text_render_native_strings(gallery_label_format, 0u, 6u, center, 400u, message_text);
        }
    }
    gallery_draw_tex(242, 90, gallery_state.series * 2u - 2);
    return gallery_draw_tex(242, 346, gallery_state.series * 2u - 1);
}

static uint32 gallery_draw_panel(uint32 presentation)
{
    sint32 message;
    uint32 pointer;
    const uint8 *message_text;
    uint32 len;
    uint32 *ordering;
    uint32 packet;
    uint32 flags;
    uint32 border;
    uint32 blend;
    uint32 result;

    POLY_G4 *poly;

    FUNCTION_MARKER(0x80100834, "SLUS_004.02-BNS-logical-08");
    message = -1;
    if (presentation == 0)
        gallery_draw_idle_help();
    switch (presentation)
    {
        case 1:
            text_render_native(gallery_cancel_format, 0u, 9u, 24u, 5u, 6u);
            gallery_draw_spr_strip(197, 432);
            message = (sint16)gallery_state.all_movies_unlocked != 0 ? 2 : 3;
            break;
        case 2:
        case 3:
            message = (sint16)gallery_state.all_movies_unlocked != 0 ? 2 : 3;
            break;
        case 5:
            text_render_native(gallery_cancel_format, 0u, 9u, 24u, 5u, 6u);
            gallery_draw_spr_strip(197, 432);
            message = 3;
            break;
        case 4:
        case 6:
            message = 3;
            break;
        default:
            break;
    }
    if (message >= 0)
    {
        message_text = gallery_messages[message];
        len = (uint32)strlen((const char *)message_text);
        text_render_native_strings(gallery_label_format, 0u, 6u, (368u - len * 9) >> 1, 400u, message_text);
    }
    ordering = gallery_ordering_entry(0);
    packet = work_memory.packet_cursor;
    ordering += 7;
    flags = gallery_panel_styles[1].flags;
    border = gallery_panel_styles[1].border_width;
    blend = flags & 2;
    if (border != 0)
    {
        packet = gallery_draw_border(packet, ordering, 1, 0, 0);
        flags = gallery_panel_styles[1].flags;
    }
    if (flags & 1)
    {
        poly = (POLY_G4 *)ui_packet_view(packet, sizeof(*poly));
        setPolyG4(poly);
        poly->p[0].xy.x = (gallery_panel_styles[1].x);
        poly->p[0].xy.y = (gallery_panel_styles[1].y);
        poly->p[1].xy.x = (sint16)(gallery_panel_styles[1].x + gallery_panel_styles[1].width);
        poly->p[1].xy.y = (gallery_panel_styles[1].y);
        poly->p[2].xy.x = (gallery_panel_styles[1].x);
        poly->p[2].xy.y = (sint16)(gallery_panel_styles[1].y + gallery_panel_styles[1].height);
        poly->p[3].xy.x = (sint16)(gallery_panel_styles[1].x + gallery_panel_styles[1].width);
        poly->p[3].xy.y = (sint16)(gallery_panel_styles[1].y + gallery_panel_styles[1].height);
        poly->p[0].rgbc.rgbc = (poly->p[0].rgbc.rgbc & 0xFF000000) | gallery_panel_styles[1].fill_color[0] | blend;
        poly->p[1].rgbc.rgbc = (poly->p[1].rgbc.rgbc & 0xFF000000) | gallery_panel_styles[1].fill_color[1];
        poly->p[2].rgbc.rgbc = (poly->p[2].rgbc.rgbc & 0xFF000000) | gallery_panel_styles[1].fill_color[2];
        poly->p[3].rgbc.rgbc = (poly->p[3].rgbc.rgbc & 0xFF000000) | gallery_panel_styles[1].fill_color[3];
        pointer = packet;
        packet += 36;
        hd_capture_ui_polygon(poly, sizeof(*poly), 4, (uint32[]){poly->p[0].rgbc.rgbc, poly->p[1].rgbc.rgbc, poly->p[2].rgbc.rgbc, poly->p[3].rgbc.rgbc}, (uint32[]){poly->p[0].xy.xy, poly->p[1].xy.xy, poly->p[2].xy.xy, poly->p[3].xy.xy}, NULL, 0, 0);
        graphics_link_ui_packet(ordering, poly);
    }
    ordering = gallery_ordering_entry(0);
    work_memory.packet_cursor = packet;
    ordering += 7;
    flags = gallery_panel_styles[0].flags;
    border = gallery_panel_styles[0].border_width;
    blend = flags & 2;
    if (border != 0)
    {
        packet = gallery_draw_border(packet, ordering, 0, 0, 0);
        flags = gallery_panel_styles[0].flags;
    }
    result = flags & 1;
    if (result != 0)
    {
        poly = (POLY_G4 *)ui_packet_view(packet, sizeof(*poly));
        setPolyG4(poly);
        poly->p[0].xy.x = (gallery_panel_styles[0].x);
        poly->p[0].xy.y = (gallery_panel_styles[0].y);
        poly->p[1].xy.x = (sint16)(gallery_panel_styles[0].x + gallery_panel_styles[0].width);
        poly->p[1].xy.y = (gallery_panel_styles[0].y);
        poly->p[2].xy.x = (gallery_panel_styles[0].x);
        poly->p[2].xy.y = (sint16)(gallery_panel_styles[0].y + gallery_panel_styles[0].height);
        poly->p[3].xy.x = (sint16)(gallery_panel_styles[0].x + gallery_panel_styles[0].width);
        poly->p[3].xy.y = (sint16)(gallery_panel_styles[0].y + gallery_panel_styles[0].height);
        poly->p[0].rgbc.rgbc = (poly->p[0].rgbc.rgbc & 0xFF000000) | gallery_panel_styles[0].fill_color[0] | blend;
        poly->p[1].rgbc.rgbc = (poly->p[1].rgbc.rgbc & 0xFF000000) | gallery_panel_styles[0].fill_color[1];
        poly->p[2].rgbc.rgbc = (poly->p[2].rgbc.rgbc & 0xFF000000) | gallery_panel_styles[0].fill_color[2];
        poly->p[3].rgbc.rgbc = (poly->p[3].rgbc.rgbc & 0xFF000000) | gallery_panel_styles[0].fill_color[3];
        pointer = packet;
        packet += 36;
        hd_capture_ui_polygon(poly, sizeof(*poly), 4, (uint32[]){poly->p[0].rgbc.rgbc, poly->p[1].rgbc.rgbc, poly->p[2].rgbc.rgbc, poly->p[3].rgbc.rgbc}, (uint32[]){poly->p[0].xy.xy, poly->p[1].xy.xy, poly->p[2].xy.xy, poly->p[3].xy.xy}, NULL, 0, 0);
        result = graphics_link_ui_packet(ordering, poly);
    }
    work_memory.packet_cursor = packet;
    return result;
}

static uint32 gallery_draw(uint32 presentation)
{
    uint32 kind;
    uint32 count;
    const GALLERY_MOVIE_ENTRY *table = NULL;
    uint32 mode;
    const GALLERY_MUSIC_ENTRY *music_table = NULL;

    FUNCTION_MARKER(0x80101FE8, "SLUS_004.02-BNS-logical-08");
    kind = gallery_state.series;
    if (presentation != 0)
        return gallery_draw_panel(presentation);
    gallery_state.series = kind;
    mode = gallery_state.mode;
    if (mode == 1)
    {
        if (kind == 2)
        {
            count = 30;
            table = gallery_movies_tekken2;
        }
        else if (kind < 3)
        {
            count = 12;
            if (kind == 1)
                table = gallery_movies_tekken1;
            else
                game_exit(1);
        }
        else
        {
            count = 26;
            if (kind == 3)
                table = gallery_movies_tekken3;
            else
                game_exit(1);
        }
        gallery_state.movie_count = count;
    }
    else if (mode - 2 < 2)
    {
        if (kind == 2)
        {
            count = 28;
            music_table = gallery_music_tekken2;
        }
        else if (kind < 3)
        {
            count = 14;
            if (kind == 1)
                music_table = gallery_music_tekken1;
            else
                game_exit(1);
        }
        else
        {
            count = 29;
            if (kind == 3)
                music_table = gallery_music_tekken3;
            else
                game_exit(1);
        }
        gallery_state.music_count = count;
    }
    mode = gallery_state.mode;
    if (mode == 1)
        gallery_draw_movies(count, table);
    else if (mode >= 2 && mode < 4)
        gallery_draw_music(count, music_table);
    else
        return mode < 4;
    return gallery_draw_panel(presentation);
}

static uint32 gallery_movie_prepare(uint32 selection)
{
    uint32 kind;
    const MOVIE_PROFILE *profiles;
    const MOVIE_PROFILE *profile;
    uint32 val;
    DISPENV disp;

    kind = media_get_series();
    resource_cache_invalidate(31);
    actor_motion_invalidate(-1);
    switch (kind)
    {
        case 1:
            profiles = movie_profiles_tekken1;
            break;
        case 2:
            profiles = movie_profiles_tekken2;
            break;
        case 3:
            profiles = movie_profiles_tekken3;
            break;
        default:
            return game_exit(1);
    }
    profile = selection == 255 ? &gallery_legacy_ff_profiles[kind - 1] : &profiles[selection];
    gallery_state.playback.kind = kind;
    gallery_state.playback.selection = selection;
    gallery_state.playback.repeat = (uint16)(profile->flags & 4);
    gallery_state.playback.caption_bank = (uint16)((profile->flags >> 8) & 15);
    gallery_state.playback.finish_mode = (uint16)(profile->flags & 3);
    gallery_state.playback.restore_flags = (uint16)(profile->flags & 8);
    music_volume_set_scale(profile->volume);
    val = music_volume_set_master(-1);
    music_volume_set_master((sint32)val);
    music_volume_fade(127, -1);
    music_volume_update();
    gallery_state.playback.caption_bottom_band = (uint16)(((sint32)(sint16)gallery_state.playback.caption_bank) == 3);
    if (((sint32)(sint16)gallery_state.playback.finish_mode) == 3)
    {
        gallery_state.playback.finish_mode = (uint16)(0);
        gallery_state.playback.resume_audio = (uint16)(1);
    }
    else
    {
        gallery_state.playback.resume_audio = (uint16)(0);
    }
    val = (sint16)profile->width < 257 ? 256 : 320;
    gallery_state.playback.disp_width = (uint16)(val);
    gallery_state.playback.disp_height = (uint16)(240);
    gallery_state.playback.movie_width = (uint16)(profile->width);
    val = profile->height;
    gallery_state.playback.caption_frame = (uint16)(1);
    gallery_state.playback.audio_continuation = (uint16)(0);
    gallery_state.playback.movie_height = (uint16)(val);
    music_stop(0);
    media_set_io_mode(5);
    if (((sint32)(sint16)gallery_state.playback.caption_bank) != 0)
    {
        gallery_caption_reset();
        gallery_caption_timeline(((sint32)(sint16)gallery_state.playback.caption_bank) - 1);
    }
    gallery_state.playback.completed = (uint16)(0);
    SetDispMask(0);
    if (((sint32)(sint16)gallery_state.playback.caption_bank) != 0)
        gallery_caption_frame(((sint32)(sint16)gallery_state.playback.caption_frame));
    gallery_state.playback.phase = (uint16)(1);
    gallery_state.playback.preroll_frames = (uint16)(3);
    SetDefDispEnv(&disp, 0, 0, 384, 240);
    disp.isinter = 1;
    disp.screen.x = (sint8)game_settings.scr_x;
    disp.screen.w = 258;
    disp.screen.h = 240;
    disp.screen.y = (sint8)game_settings.scr_y;
    pad_update(0);
    VSync(0);
    PutDispEnv(&disp);
    gallery_state.playback.result = (uint16)(0);
    gallery_state.playback.disp_page = (uint16)(0);
    media_set_io_mode(5);
    gallery_state.playback.clear_frames = (uint16)(1);
    return 0;
}

static sint32 gallery_movie_present_caption(void *context, uint32 number)
{
    gallery_caption_frame((sint16)number);
    return 1;
}

static sint32 gallery_movie_tick(void *context)
{
    music_update();
    return 1;
}

static sint32 gallery_movie_configure_presentation(XportFmvPresentation *presentation, uint32 width, uint32 height, uint32 caption)
{
    if (!presentation || !width || width > 320 || (width & 15) || !height || height > 240 || caption > 5)
        return 0;
    memset(presentation, 0, sizeof(*presentation));
    presentation->width = width <= 256 ? 256 : 320;
    presentation->height = 240;
    presentation->video_x = (presentation->width - width) / 2;
    presentation->video_y = (240 - height) / 2;
    presentation->bottom_rows = caption == 3 ? 32 : 0;
    presentation->screen_x = (sint8)game_settings.scr_x;
    presentation->screen_y = (sint8)game_settings.scr_y;
    presentation->screen_width = 256;
    presentation->screen_height = 240;
    presentation->interlace = 1;
    presentation->controllers = 3;
    presentation->skip_buttons = PADstart;
    presentation->skip_held = 1;
    presentation->context = presentation;
    presentation->tick = gallery_movie_tick;
    if (caption)
    {
        presentation->frame = gallery_movie_present_caption;
        presentation->strip = gallery_movie_caption_strip;
    }
    return 1;
}

static sint32 gallery_movie_configure_finish(XportFmvPresentation *presentation, uint32 mode)
{
    if (!presentation || mode > 2)
        return 0;
    gallery_state.playback.finish_mode = (uint16)(mode);
    presentation->context = presentation;
    presentation->finish = mode ? gallery_movie_finish_frame : NULL;
    return 1;
}

static uint32 gallery_movie_poll(void)
{
    XportFmvPresentation presentation;
    uint32 phase;
    uint32 val;
    sint32 result;

    music_update();
    if (media_is_render_held() == 0)
        return 0xFFFFFFFF;
    if (((sint32)(sint16)gallery_state.playback.clear_frames) > 0)
    {
        PSX_RECT rect = {0, 0, 480, 480};
        ClearImage(&rect, 0, 0, 0);
        gallery_state.playback.clear_frames = (uint16)(((uint32)gallery_state.playback.clear_frames) - 1);
    }
    phase = ((sint32)(sint16)gallery_state.playback.phase);
    if (phase == 1)
    {
        val = (uint16)(((uint32)gallery_state.playback.preroll_frames) - 1);
        gallery_state.playback.preroll_frames = (uint16)(val);
        if (val == 0)
        {
            pad_update(0);
            VSync(0);
            gallery_state.playback.phase = (uint16)(2);
        }
        pad_update(0);
        VSync(0);
        return 0;
    }
    if (phase == 2)
    {
        result = -1;
        if (gallery_movie_configure_presentation(&presentation, ((uint32)gallery_state.playback.movie_width), ((uint32)gallery_state.playback.movie_height), ((uint32)gallery_state.playback.caption_bank)) && gallery_movie_configure_finish(&presentation, ((uint32)gallery_state.playback.finish_mode)))
        {
            result = movie_play_series(gallery_state.playback.kind, gallery_state.playback.selection, ((uint32)gallery_state.playback.repeat) != 0, &presentation);
        }
        if (result == 1)
        {
            gallery_state.playback.completed = (uint16)(1);
            if (((sint32)(sint16)gallery_state.playback.resume_audio) == 0)
            {
                music_volume_fade(0, -1);
                if (((sint32)(sint16)gallery_state.playback.audio_continuation) == 0)
                    music_stop_playback();
            }
            gallery_state.playback.phase = (uint16)(5);
            gallery_state.playback.result = (uint16)(1);
        }
        else
        {
            music_volume_fade(0, -1);
            if (((sint32)(sint16)gallery_state.playback.audio_continuation) == 0)
                music_stop_playback();
            if (result != 2)
                gallery_movie_clear(0);
            gallery_state.playback.phase = (uint16)(5);
            gallery_state.playback.resume_audio = (uint16)(0);
            gallery_state.playback.finish_mode = (uint16)(0);
            gallery_state.playback.result = (uint16)(result == 2 ? 0xFFFE : 0xFFFF);
        }
        return 0;
    }
    if (phase == 5)
    {
        gallery_movie_clear(((uint32)gallery_state.playback.restore_flags));
        val = ((sint32)(sint16)gallery_state.playback.resume_audio);
        gallery_state.playback.phase = (uint16)(0);
        media_set_io_mode(val != 0 ? 7 : 1);
        return ((sint32)(sint16)gallery_state.playback.result);
    }
    game_exit(1);
    return 0;
}

static void gallery_caption_reset(void)
{
    FUNCTION_MARKER(0x800FF7A8, "SLUS_004.02-BNS-logical-08");
    gallery_state.captions.sel = (uint16)0xFFFF;
    gallery_state.captions.timeline_start = (uint16)0xFFFF;
    return;
}

static void gallery_caption_select(sint32 idx)
{
    const GALLERY_CAPTION_LAYOUT *layout;
    uint32 offset;
    uint32 fields[7];

    FUNCTION_MARKER(0x800FF7C0, "SLUS_004.02-BNS-logical-08");
    gallery_state.captions.sel = (uint16)idx;
    if (idx < 0)
        return;
    layout = &gallery_caption_layouts[idx];
    offset = layout->bitmap_offset;
    fields[0] = layout->ox;
    fields[1] = layout->row_y;
    fields[2] = layout->left_x;
    fields[3] = layout->width;
    fields[4] = layout->height;
    fields[5] = layout->pitch;
    fields[6] = layout->pal_mode;
    gallery_state.captions.bitmap_offset = (offset);
    gallery_state.captions.ox = (uint16)fields[0];
    gallery_state.captions.row_y = (uint16)fields[1];
    gallery_state.captions.left_x = (uint16)fields[2];
    gallery_state.captions.width = (uint16)fields[3];
    gallery_state.captions.height = (uint16)fields[4];
    gallery_state.captions.pitch = (uint16)fields[5];
    gallery_state.captions.pal_mode = (uint16)fields[6];
    return;
}

static void gallery_caption_timeline(sint32 ordinal)
{
    uint32 idx;
    const GALLERY_CAPTION_EVENT *cursor;
    uint32 remaining;

    FUNCTION_MARKER(0x800FF830, "SLUS_004.02-BNS-logical-08");
    if (ordinal < 0)
    {
        gallery_state.captions.timeline_start = (uint16)0xFFFF;
        gallery_state.captions.sel = (uint16)0xFFFF;
        return;
    }
    idx = 0;
    cursor = gallery_caption_events;
    remaining = ordinal;
    do
    {
        if (!cursor->frame)
        {
            --remaining;
            if ((sint32)remaining < 0)
                break;
        }
        ++idx;
        ++cursor;
    } while (idx < 30);
    gallery_state.captions.timeline_start = (uint16)idx;
    gallery_state.captions.sel = (uint16)idx;
    if ((sint32)remaining >= 0)
        gallery_caption_select(gallery_caption_events[idx].caption);
    gallery_state.captions.sel = (uint16)0xFFFF;
    return;
}

static void gallery_caption_frame(sint32 frame)
{
    sint32 start;
    uint32 idx;
    const GALLERY_CAPTION_EVENT *cursor;

    FUNCTION_MARKER(0x800FF8E0, "SLUS_004.02-BNS-logical-08");
    start = ((sint16)gallery_state.captions.timeline_start);
    if (frame <= 0)
        return;
    if (start < 0)
        return;
    idx = start;
    cursor = &gallery_caption_events[idx];
    while ((sint32)cursor->frame < frame)
    {
        ++cursor;
        ++idx;
    }
    gallery_caption_select(gallery_caption_events[idx - 1].caption);
}

static void gallery_caption_compose_strip(uint32 strip, uint8 *dst)
{
    uint32 pos;
    uint32 origin;
    uint32 edge;
    uint32 end;
    uint32 offset;
    const uint8 *bank;
    sint32 height;
    uint32 line;
    sint32 mode;

    FUNCTION_MARKER(0x800FFC24, "SLUS_004.02-BNS-logical-08");
    if (((sint32)(sint16)gallery_state.captions.sel) < 0)
        return;
    pos = ((sint32)(strip << 1) / 3);
    origin = ((sint32)(sint16)gallery_state.captions.ox);
    edge = ((sint32)(sint16)gallery_state.captions.left_x);
    pos -= origin;
    if ((sint32)pos < (sint32)edge)
        return;
    end = edge + (uint32)((sint32)(sint16)gallery_state.captions.width);
    if ((sint32)pos >= (sint32)end)
        return;
    offset = (gallery_state.captions.bitmap_offset);
    bank = gallery_caption_bitmap;
    height = ((sint16)gallery_state.captions.height);
    bank += (offset >> 1) << 1;
    bank += (pos >> 2) << 1;
    line = ((sint32)(sint16)gallery_state.captions.row_y);
    mode = ((sint16)gallery_state.captions.pal_mode);
    gallery_caption_blend(bank, dst + line * 48, height, mode);
    return;
}

static void gallery_movie_apply_curve(const uint32 *src, uint32 *dst)
{
    uint32 count = 3840;

    FUNCTION_MARKER(0x80105340, "SLUS_004.02-BNS-logical-08");
    do
    {
        uint32 val = *src;
        uint32 byte0 = gallery_state.playback.fade_curve[val & 255];
        uint32 byte1 = gallery_state.playback.fade_curve[(val >> 8) & 255];
        uint32 byte2 = gallery_state.playback.fade_curve[(val >> 16) & 255];
        uint32 byte3 = gallery_state.playback.fade_curve[val >> 24];
        ++src;
        *dst = byte0 | (byte1 << 8) | (byte2 << 16) | (byte3 << 24);
        ++dst;
    } while (--count);
}

static uint32 gallery_movie_build_curve(uint32 scale, uint32 mode)
{
    uint32 idx;

    FUNCTION_MARKER(0x801053C0, "SLUS_004.02-BNS-logical-08");
    if (mode > 1)
        return 255;
    if (mode)
        scale = 0 - scale;
    idx = 255;
    do
    {
        uint32 val = (idx * scale) >> 6;
        if (mode)
            val += 255;
        gallery_state.playback.fade_curve[idx] = (uint8)val;
    } while (idx--);
    return 0xFFFFFFFF;
}

static sint32 gallery_movie_finish_frame(void *context, uint32 step)
{
    const XportFmvPresentation *presentation = (const XportFmvPresentation *)context;
    DISPENV disp;
    PSX_RECT rect;
    PSX_RECT upload_rect = {0, 0, 480, 16};
    sint32 mode;
    sint32 counter;
    uint32 page;
    uint32 band;
    uint32 target_y;

    if (!presentation || !gpu_get_display_env(&disp) || (disp.disp.y != 0 && disp.disp.y != 240))
        return -1;
    mode = ((sint16)gallery_state.playback.finish_mode);
    if (mode != 1 && mode != 2)
        return -1;
    page = (uint32)disp.disp.y / 240;
    if (!step)
    {
        music_volume_fade(0, -1);
        music_volume_fade(0, 180);
        rect = (PSX_RECT){(sint16)(uint16)disp.disp.x, (sint16)(uint16)disp.disp.y, 480, 240};
        StoreImage(&rect, gallery_movie_pix);
        if (mode == 2)
            gallery_movie_invert(gallery_movie_pix);
        gallery_state.playback.fade_level = (uint16)(124);
        gallery_state.playback.disp_page = (uint16)(page);
        media_set_io_mode(6);
        return 1;
    }
    counter = ((sint16)gallery_state.playback.fade_level);
    gallery_movie_build_curve(counter < 64 ? (uint32)counter : 64, (uint32)mode - 1);
    for (band = 0; band < 15; ++band)
    {
        gallery_movie_apply_curve(gallery_movie_pix + band * GALLERY_MOVIE_STRIP_WORDS, gallery_movie_pix + GALLERY_MOVIE_SNAPSHOT_WORDS);
        target_y = gallery_movie_upload_y[page] + band * 16;
        upload_rect.y = (sint16)(uint16)target_y;
        LoadImagePSX(&upload_rect, gallery_movie_pix + GALLERY_MOVIE_SNAPSHOT_WORDS);
    }
    page = !page;
    gallery_state.playback.disp_page = (uint16)(page);
    SetDefDispEnv(&disp, 0, page * 240, presentation->width, presentation->height);
    disp.isrgb24 = 1;
    disp.isinter = 1;
    disp.screen.x = (sint8)game_settings.scr_x;
    disp.screen.y = (sint8)game_settings.scr_y;
    disp.screen.w = 256;
    disp.screen.h = 240;
    PutDispEnv(&disp);
    counter = (sint16)(((uint32)gallery_state.playback.fade_level) - 2);
    gallery_state.playback.fade_level = (uint16)(counter);
    return counter >= 0;
}

static uint32 gallery_draw_framed_label(uint32 color, uint32 border_x, uint32 border_y, uint32 x, uint32 y, const uint8 *text, uint32 sel)
{
    uint32 text_width;
    uint32 left;
    uint32 top;
    uint32 width;
    uint32 height;
    uint32 packet;
    uint32 tile;
    uint32 *ordering;
    uint32 val;
    uint32 background;
    uint32 result;
    TILE *prim;

    FUNCTION_MARKER(0x80100C2C, "SLUS_004.02-BNS-logical-08");
    text_width = (uint32)strlen((const char *)text) * 9;
    text_render_native_strings(gallery_label_format, 0u, color, x, y, text);
    packet = work_memory.packet_cursor;
    left = (x - border_x) & 0xFFFF;
    top = (y - border_y) & 0xFFFF;
    width = ((border_x << 1) + text_width) & 0xFFFF;
    height = ((border_y << 1) + 16) & 0xFFFF;
    ordering = gallery_ordering_entry(28);
    prim = ui_packet_view(packet, sizeof(*prim));
    setTile(prim);
    prim->rgbc.rgbc = (prim->rgbc.rgbc & 0xFF000000) | 0xFFFFFF;
    prim->p[0].x = (sint16)left;
    prim->w = (sint16)width;
    prim->p[0].y = (sint16)top;
    prim->h = (sint16)2;
    hd_capture_ui_rectangle(prim, sizeof(*prim), prim->rgbc.rgbc, ((uint16)prim->p[0].x | ((uint32)(uint16)prim->p[0].y << 16)), (uint16)prim->w | ((uint32)(uint16)prim->h << 16), 0, 0, 0);
    graphics_link_ui_packet(ordering, prim);
    tile = packet + 16;
    prim = ui_packet_view(tile, sizeof(*prim));
    setTile(prim);
    prim->rgbc.rgbc = (prim->rgbc.rgbc & 0xFF000000) | 0xFFFFFF;
    prim->p[0].x = (sint16)left;
    prim->w = (sint16)2;
    prim->p[0].y = (sint16)top;
    prim->h = (sint16)height;
    hd_capture_ui_rectangle(prim, sizeof(*prim), prim->rgbc.rgbc, ((uint16)prim->p[0].x | ((uint32)(uint16)prim->p[0].y << 16)), (uint16)prim->w | ((uint32)(uint16)prim->h << 16), 0, 0, 0);
    graphics_link_ui_packet(ordering, prim);
    tile = packet + 32;
    prim = ui_packet_view(tile, sizeof(*prim));
    setTile(prim);
    prim->rgbc.rgbc = (prim->rgbc.rgbc & 0xFF000000) | 0xFFFFFF;
    prim->p[0].x = (sint16)left;
    prim->w = (sint16)width;
    prim->p[0].y = (sint16)(top + height - 2);
    prim->h = (sint16)2;
    hd_capture_ui_rectangle(prim, sizeof(*prim), prim->rgbc.rgbc, ((uint16)prim->p[0].x | ((uint32)(uint16)prim->p[0].y << 16)), (uint16)prim->w | ((uint32)(uint16)prim->h << 16), 0, 0, 0);
    graphics_link_ui_packet(ordering, prim);
    tile = packet + 48;
    prim = ui_packet_view(tile, sizeof(*prim));
    setTile(prim);
    prim->rgbc.rgbc = (prim->rgbc.rgbc & 0xFF000000) | 0xFFFFFF;
    prim->p[0].x = (sint16)(left + width - 2);
    prim->w = (sint16)2;
    prim->p[0].y = (sint16)top;
    prim->h = (sint16)height;
    hd_capture_ui_rectangle(prim, sizeof(*prim), prim->rgbc.rgbc, ((uint16)prim->p[0].x | ((uint32)(uint16)prim->p[0].y << 16)), (uint16)prim->w | ((uint32)(uint16)prim->h << 16), 0, 0, 0);
    graphics_link_ui_packet(ordering, prim);
    work_memory.packet_cursor = packet + 64;
    if (sel != 0)
    {
        val = graphics_triangle_wave(frame_clock.sampled_tick << 4);
        background = graphics_scale_rgb(0xFF4020, (val >> 1) + 128);
    }
    else
    {
        background = 0x800000;
    }
    packet = work_memory.packet_cursor;
    ordering = gallery_ordering_entry(28);
    prim = ui_packet_view(packet, sizeof(*prim));
    setTile(prim);
    prim->p[0].x = (sint16)(x - border_x);
    val = prim->rgbc.rgbc;
    prim->w = (sint16)((border_x << 1) + text_width);
    prim->h = (sint16)((border_y << 1) + 16);
    prim->p[0].y = (sint16)(y - border_x);
    prim->rgbc.rgbc = (val & 0xFF000000) | background;
    hd_capture_ui_rectangle(prim, sizeof(*prim), prim->rgbc.rgbc, ((uint16)prim->p[0].x | ((uint32)(uint16)prim->p[0].y << 16)), (uint16)prim->w | ((uint32)(uint16)prim->h << 16), 0, 0, 0);
    result = graphics_link_ui_packet(ordering, prim);
    work_memory.packet_cursor = packet + 16;
    return result;
}

static uint32 gallery_draw_spr_strip(uint32 x, uint32 y)
{
    uint32 packet;
    uint32 *ordering;
    uint32 tex;
    uint32 packed_y;

    FUNCTION_MARKER(0x800FFCDC, "SLUS_004.02-BNS-logical-08");
    packed_y = y << 16;
    packet = work_memory.packet_cursor;
    ordering = gallery_ordering_entry(0);
    tex = 0x7ED4E060;
    ordering += 7;
    packet = graphics_append_native_four_word_packet(ordering, packet, 0x65000000, (x & 0xFFFF) | packed_y, 0x14000C, tex);
    packet = graphics_append_native_draw_mode(ordering, packet, 31);
    ordering = gallery_ordering_entry(0);
    tex = 0x7ED5E06C;
    work_memory.packet_cursor = packet;
    ordering += 7;
    packet = graphics_append_native_four_word_packet(ordering, packet, 0x65000000, ((x + 18) & 0xFFFF) | packed_y, 0x14000C, tex);
    packet = graphics_append_native_draw_mode(ordering, packet, 31);
    ordering = gallery_ordering_entry(0);
    tex = 0x7ED6E078;
    work_memory.packet_cursor = packet;
    ordering += 7;
    packet = graphics_append_native_four_word_packet(ordering, packet, 0x65000000, ((x + 36) & 0xFFFF) | packed_y, 0x14000C, tex);
    packet = graphics_append_native_draw_mode(ordering, packet, 31);
    ordering = gallery_ordering_entry(0);
    tex = 0x7ED7E084;
    work_memory.packet_cursor = packet;
    ordering += 7;
    packet = graphics_append_native_four_word_packet(ordering, packet, 0x65000000, ((x + 80) & 0xFFFF) | packed_y, 0x14000C, tex);
    packet = graphics_append_native_draw_mode(ordering, packet, 31);
    work_memory.packet_cursor = packet;
    return packet;
}

static uint32 *gallery_ordering_entry(uint32 byte_offset)
{
    return graphics_ui_ordering_entry(byte_offset);
}

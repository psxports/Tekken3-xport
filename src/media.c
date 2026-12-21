#include "media.h"
#include "game_functions.h"
#include "psx_spu.h"
#include "resource_files.h"

typedef struct MEDIA_TRACK_ENTRY
{
    uint8 stream;
    uint8 flags;
} MEDIA_TRACK_ENTRY;

typedef struct MEDIA_XA_STREAM
{
    uint32 begin;
    uint32 end;
    sint16 channel;
} MEDIA_XA_STREAM;

static const MEDIA_TRACK_ENTRY media_tekken3_tracks[64] = {
    {3,   100},
    {3,   100},
    {43,  228},
    {17,  228},
    {24,  100},
    {1,   100},
    {28,  100},
    {4,   100},
    {130, 115},
    {130, 115},
    {40,  100},
    {14,  100},
    {18,  115},
    {18,  115},
    {42,  223},
    {16,  228},
    {35,  223},
    {10,  228},
    {36,  223},
    {11,  228},
    {33,  223},
    {9,   248},
    {46,  213},
    {20,  228},
    {38,  232},
    {12,  238},
    {30,  223},
    {7,   228},
    {45,  223},
    {19,  228},
    {25,  223},
    {2,   228},
    {31,  223},
    {8,   228},
    {32,  223},
    {6,   228},
    {34,  223},
    {6,   228},
    {23,  223},
    {6,   228},
    {29,  223},
    {5,   228},
    {39,  237},
    {13,  243},
    {37,  223},
    {6,   228},
    {27,  223},
    {6,   228},
    {21,  223},
    {6,   228},
    {22,  223},
    {6,   228},
    {26,  223},
    {6,   228},
    {41,  223},
    {15,  218},
    {44,  223},
    {6,   228},
    {47,  255},
    {47,  255},
    {48,  255},
    {48,  255},
    {49,  255},
    {49,  255},
};

static const MEDIA_XA_STREAM media_tekken3_xa[50] = {
    {115784, 118840, 6},
    {112656, 121752, 2},
    {101200, 117688, 7},
    {112776, 121792, 3},
    {117144, 117336, 4},
    {85824,  103456, 4},
    {85912,  103136, 3},
    {101352, 116616, 1},
    {62552,  81728,  7},
    {60432,  82672,  0},
    {82880,  101488, 0},
    {82416,  101144, 1},
    {83848,  101848, 2},
    {102816, 112592, 5},
    {116672, 117208, 0},
    {101688, 115576, 6},
    {81936,  100992, 7},
    {112800, 120672, 5},
    {101696, 113200, 0},
    {83072,  101480, 6},
    {59928,  82208,  1},
    {31896,  59568,  5},
    {32936,  59720,  1},
    {59888,  83640,  2},
    {102056, 112448, 2},
    {32792,  59680,  2},
    {59776,  84688,  5},
    {59696,  85704,  3},
    {116824, 117056, 1},
    {31776,  62344,  7},
    {59376,  85616,  4},
    {0,      31568,  7},
    {0,      31688,  5},
    {0,      31632,  6},
    {33576,  60224,  0},
    {0,      33368,  0},
    {0,      32312,  3},
    {32520,  59488,  3},
    {31840,  61800,  6},
    {84896,  102608, 5},
    {116360, 116936, 4},
    {62008,  82864,  6},
    {0,      32728,  1},
    {103344, 112568, 3},
    {32152,  59168,  4},
    {0,      32584,  2},
    {0,      31944,  4},
    {113096, 116152, 4},
    {113408, 116464, 0},
    {103664, 112888, 4},
};

static const MEDIA_TRACK_ENTRY media_tekken3_track_tail[448] = {
    {0,   0  },
    {1,   0  },
    {2,   0  },
    {3,   0  },
    {4,   0  },
    {5,   0  },
    {6,   0  },
    {7,   0  },
    {8,   0  },
    {9,   0  },
    {16,  0  },
    {17,  0  },
    {18,  0  },
    {19,  0  },
    {20,  0  },
    {21,  0  },
    {22,  0  },
    {23,  0  },
    {24,  0  },
    {25,  0  },
    {32,  0  },
    {33,  0  },
    {34,  0  },
    {35,  0  },
    {36,  0  },
    {37,  0  },
    {38,  0  },
    {39,  0  },
    {40,  0  },
    {41,  0  },
    {48,  0  },
    {49,  0  },
    {50,  0  },
    {51,  0  },
    {52,  0  },
    {53,  0  },
    {54,  0  },
    {55,  0  },
    {56,  0  },
    {57,  0  },
    {92,  84 },
    {69,  75 },
    {75,  69 },
    {78,  51 },
    {92,  84 },
    {69,  75 },
    {75,  69 },
    {78,  51 },
    {46,  66 },
    {78,  83 },
    {59,  49 },
    {0,   0  },
    {92,  84 },
    {69,  75 },
    {75,  69 },
    {78,  51 },
    {92,  84 },
    {69,  75 },
    {75,  69 },
    {78,  51 },
    {46,  88 },
    {65,  83 },
    {59,  49 },
    {0,   0  },
    {164, 184},
    {6,   128},
    {72,  183},
    {6,   128},
    {200, 183},
    {6,   128},
    {236, 183},
    {6,   128},
    {64,  184},
    {6,   128},
    {64,  184},
    {6,   128},
    {80,  184},
    {6,   128},
    {164, 184},
    {6,   128},
    {164, 184},
    {6,   128},
    {164, 184},
    {6,   128},
    {160, 198},
    {6,   128},
    {208, 198},
    {6,   128},
    {104, 199},
    {6,   128},
    {4,   199},
    {6,   128},
    {104, 199},
    {6,   128},
    {104, 199},
    {6,   128},
    {104, 199},
    {6,   128},
    {56,  199},
    {6,   128},
    {104, 199},
    {6,   128},
    {104, 199},
    {6,   128},
    {104, 199},
    {6,   128},
    {104, 199},
    {6,   128},
    {104, 199},
    {6,   128},
    {104, 199},
    {6,   128},
    {104, 199},
    {6,   128},
    {108, 198},
    {6,   128},
    {204, 1  },
    {0,   0  },
    {184, 1  },
    {0,   0  },
    {94,  1  },
    {0,   0  },
    {34,  1  },
    {0,   0  },
    {204, 1  },
    {0,   0  },
    {204, 1  },
    {0,   0  },
    {34,  1  },
    {0,   0  },
    {204, 1  },
    {0,   0  },
    {34,  1  },
    {0,   0  },
    {34,  1  },
    {0,   0  },
    {84,  1  },
    {0,   0  },
    {54,  1  },
    {0,   0  },
    {34,  1  },
    {0,   0  },
    {94,  1  },
    {0,   0  },
    {34,  1  },
    {0,   0  },
    {104, 1  },
    {0,   0  },
    {104, 1  },
    {0,   0  },
    {255, 128},
    {0,   0  },
    {1,   0  },
    {0,   0  },
    {2,   0  },
    {0,   0  },
    {4,   0  },
    {0,   0  },
    {8,   0  },
    {0,   0  },
    {5,   0  },
    {0,   0  },
    {9,   0  },
    {0,   0  },
    {12,  0  },
    {0,   0  },
    {13,  0  },
    {0,   0  },
    {15,  0  },
    {0,   0  },
    {16,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {128, 241},
    {6,   128},
    {144, 241},
    {6,   128},
    {152, 241},
    {6,   128},
    {168, 241},
    {6,   128},
    {184, 241},
    {6,   128},
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {1,   0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {2,   0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {3,   0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {4,   0  },
    {0,   0  },
    {6,   0  },
    {0,   0  },
    {5,   0  },
    {0,   0  },
    {6,   0  },
    {0,   0  },
    {6,   0  },
    {0,   0  },
    {6,   0  },
    {0,   0  },
    {7,   0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {8,   0  },
    {0,   0  },
    {10,  0  },
    {0,   0  },
    {9,   0  },
    {0,   0  },
    {10,  0  },
    {0,   0  },
    {10,  0  },
    {0,   0  },
    {10,  0  },
    {0,   0  },
    {11,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {12,  0  },
    {0,   0  },
    {14,  0  },
    {0,   0  },
    {13,  0  },
    {0,   0  },
    {14,  0  },
    {0,   0  },
    {14,  0  },
    {0,   0  },
    {14,  0  },
    {0,   0  },
    {15,  0  },
    {0,   0  },
    {17,  0  },
    {0,   0  },
    {16,  0  },
    {0,   0  },
    {17,  0  },
    {0,   0  },
    {17,  0  },
    {0,   0  },
    {17,  0  },
    {0,   0  },
    {18,  0  },
    {0,   0  },
    {10,  0  },
    {0,   0  },
    {19,  0  },
    {0,   0  },
    {10,  0  },
    {0,   0  },
    {20,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {21,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {22,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {23,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {24,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {25,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {152, 249},
    {6,   128},
    {168, 249},
    {6,   128},
    {184, 249},
    {6,   128},
    {200, 249},
    {6,   128},
    {216, 249},
    {6,   128},
    {232, 249},
    {6,   128},
    {248, 249},
    {6,   128},
    {8,   250},
    {6,   128},
    {24,  250},
    {6,   128},
    {40,  250},
    {6,   128},
    {56,  250},
    {6,   128},
    {72,  250},
    {6,   128},
    {88,  250},
    {6,   128},
    {104, 250},
    {6,   128},
    {208, 250},
    {6,   128},
    {120, 250},
    {6,   128},
    {136, 250},
    {6,   128},
    {152, 250},
    {6,   128},
    {168, 250},
    {6,   128},
    {184, 250},
    {6,   128},
    {200, 250},
    {6,   128},
    {128, 128},
    {0,   0  },
    {128, 144},
    {0,   0  },
    {201, 255},
    {201, 255},
    {0,   0  },
    {0,   0  },
    {55,  0  },
    {201, 255},
    {0,   0  },
    {0,   0  },
    {201, 255},
    {55,  0  },
    {0,   0  },
    {0,   0  },
    {55,  0  },
    {55,  0  },
    {0,   0  },
    {0,   0  },
    {116, 255},
    {116, 255},
    {0,   0  },
    {0,   0  },
    {140, 0  },
    {116, 255},
    {0,   0  },
    {0,   0  },
    {116, 255},
    {140, 0  },
    {0,   0  },
    {0,   0  },
    {140, 0  },
    {140, 0  },
    {0,   0  },
    {0,   0  },
    {192, 192},
    {255, 0  },
    {80,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {80,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {100, 0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {100, 0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {60,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {60,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {90,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {90,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {90,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {90,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {90,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {90,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {80,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {80,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {90,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {90,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {90,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {90,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {80,  0  },
    {0,   0  },
    {0,   0  },
    {0,   0  },
    {80,  0  },
    {0,   0  },
};

static const MEDIA_XA_STREAM media_tekken3_xa_tail[78] = {
    {1677943811, 3826377771, 25624 },
    {1678009372, 1937929090, 25640 },
    {1930588946, 3826310954, -8413 },
    {3825983268, 4161396513, -10962},
    {3993823270, 3825721118, -8403 },
    {3825393433, 3825786655, -8416 },
    {3825655586, 3825655575, -8419 },
    {4077776167, 3825655589, -8421 },
    {3825655573, 3825655574, -8422 },
    {3658473257, 3825655596, -209  },
    {4281401136, 4281466673, 0     },
    {196610,     327684,     6     },
    {589832,     1114128,    18    },
    {1376276,    1507350,    24    },
    {2162720,    2293794,    36    },
    {2555942,    2687016,    48    },
    {3342386,    3473460,    54    },
    {3735608,    1262834780, 17739 },
    {1262834780, 860767563,  16942 },
    {12603,      1262834780, 17739 },
    {1262834780, 860767563,  22574 },
    {12603,      2147924132, -18616},
    {2147923912, 2147923948, -18368},
    {2147924032, 2147924048, -18268},
    {2147924132, 2147924132, -14688},
    {2147927760, 2147927912, -14588},
    {2147927912, 2147927912, -14488},
    {2147927864, 2147927912, -14488},
    {2147927912, 2147927912, -14488},
    {2147927912, 2147927912, -14740},
    {460,        440,        350   },
    {290,        460,        460   },
    {290,        460,        290   },
    {290,        340,        310   },
    {290,        350,        290   },
    {360,        360,        -32513},
    {1,          2,          4     },
    {8,          5,          9     },
    {12,         13,         15    },
    {16,         0,          -3712 },
    {2147938704, 2147938712, -3672 },
    {2147938744, 0,          0     },
    {1,          0,          2     },
    {0,          3,          0     },
    {4,          6,          5     },
    {6,          6,          6     },
    {7,          0,          8     },
    {10,         9,          10    },
    {10,         10,         11    },
    {0,          12,         14    },
    {13,         14,         14    },
    {14,         15,         17    },
    {16,         17,         17    },
    {17,         18,         10    },
    {19,         10,         20    },
    {0,          21,         0     },
    {22,         0,          23    },
    {0,          24,         0     },
    {25,         0,          0     },
    {2147940760, 2147940776, -1608 },
    {2147940808, 2147940824, -1560 },
    {2147940856, 2147940872, -1512 },
    {2147940904, 2147940920, -1464 },
    {2147940952, 2147940968, -1328 },
    {2147940984, 2147941000, -1384 },
    {2147941032, 2147941048, -1336 },
    {32896,      36992,      -55   },
    {0,          4291362871, 0     },
    {3669961,    0,          55    },
    {0,          4285857652, 0     },
    {4285792396, 0,          -140  },
    {0,          9175180,    0     },
    {16761024,   80,         0     },
    {80,         0,          100   },
    {0,          100,        0     },
    {60,         0,          60    },
    {0,          90,         0     },
    {90,         0,          90    },
};

static const MEDIA_TRACK_ENTRY media_tekken1_tracks[28] = {
    {130, 127},
    {144, 117},
    {131, 106},
    {145, 117},
    {132, 105},
    {146, 117},
    {133, 100},
    {147, 117},
    {134, 103},
    {148, 117},
    {135, 127},
    {149, 117},
    {136, 56 },
    {150, 117},
    {137, 115},
    {151, 117},
    {138, 127},
    {152, 117},
    {139, 110},
    {153, 117},
    {140, 106},
    {154, 117},
    {141, 117},
    {155, 117},
    {142, 127},
    {142, 127},
    {143, 127},
    {143, 127},
};

static const MEDIA_TRACK_ENTRY media_tekken2_tracks[56] = {
    {9,   70 },
    {24,  80 },
    {10,  80 },
    {38,  70 },
    {7,   70 },
    {49,  80 },
    {31,  70 },
    {8,   75 },
    {6,   70 },
    {32,  70 },
    {27,  80 },
    {28,  70 },
    {0,   70 },
    {39,  70 },
    {3,   70 },
    {36,  70 },
    {5,   70 },
    {17,  70 },
    {15,  70 },
    {30,  80 },
    {2,   70 },
    {25,  70 },
    {4,   70 },
    {34,  70 },
    {14,  80 },
    {34,  70 },
    {16,  80 },
    {13,  70 },
    {19,  70 },
    {26,  70 },
    {55,  90 },
    {43,  100},
    {130, 120},
    {130, 120},
    {47,  100},
    {45,  110},
    {51,  90 },
    {53,  90 },
    {29,  80 },
    {42,  80 },
    {20,  90 },
    {33,  70 },
    {21,  80 },
    {44,  80 },
    {1,   90 },
    {37,  80 },
    {23,  80 },
    {48,  80 },
    {12,  100},
    {35,  70 },
    {22,  80 },
    {41,  70 },
    {11,  90 },
    {46,  80 },
    {18,  90 },
    {40,  80 },
};

static const MEDIA_XA_STREAM media_tekken2_xa[56] = {
    {0,      34654,  0},
    {1,      26976,  1},
    {2,      31170,  2},
    {3,      28284,  3},
    {4,      30246,  4},
    {5,      28952,  5},
    {6,      29970,  6},
    {7,      29500,  7},
    {34848,  61070,  0},
    {34849,  59504,  1},
    {34850,  61010,  2},
    {34851,  59564,  3},
    {34852,  60934,  4},
    {34853,  60096,  5},
    {34854,  60562,  6},
    {34855,  60444,  7},
    {61264,  85654,  0},
    {61265,  82256,  1},
    {61266,  85162,  2},
    {61267,  82676,  3},
    {61268,  84542,  4},
    {61269,  82816,  5},
    {61270,  83394,  6},
    {61271,  83220,  7},
    {85848,  106454, 0},
    {85849,  104544, 1},
    {85850,  106034, 2},
    {85851,  104700, 3},
    {85852,  105646, 4},
    {85853,  104896, 5},
    {85854,  105298, 6},
    {85855,  104972, 7},
    {106648, 125198, 0},
    {106649, 122200, 1},
    {106650, 124954, 2},
    {106651, 122220, 3},
    {106652, 124662, 4},
    {106653, 122944, 5},
    {106654, 124426, 6},
    {106655, 124204, 7},
    {125392, 140782, 0},
    {125393, 136296, 1},
    {125394, 139738, 2},
    {125395, 136748, 3},
    {125396, 139014, 4},
    {125397, 137112, 5},
    {125398, 137802, 6},
    {125399, 137204, 7},
    {140976, 151854, 0},
    {140977, 148352, 1},
    {140978, 140986, 2},
    {140979, 149996, 3},
    {140980, 140990, 4},
    {140981, 150000, 5},
    {140982, 140994, 6},
    {140983, 151500, 7},
};

MEDIA_STATE media_state;

enum
{
    MEDIA_XAS_LBA = 604
};

static sint32 music_source_status;
static uint32 music_source_xa;

static void music_source_ready(uint8 status, uint8 *result)
{
    if (status == CdlDataEnd)
        music_source_status = 2;
    else if (status == CdlDiskError)
        music_source_status = -1;
}

void music_stop_playback(void)
{
    CdReadyCallback(NULL);
    CdControl(CdlStop, NULL, NULL);
    music_source_status = 0;
}

static void music_source_started(uint32 xa)
{
    music_source_xa = xa;
    music_source_status = 1;
    CdReadyCallback(music_source_ready);
}

sint32 music_playback_status(uint32 *sector)
{
    uint32 value = media_state.cur_sector;
    CdlLOC position;
    if (music_source_status == 1 && music_source_xa && xport_xa_file_position(&position, NULL))
    {
        sint32 lba = CdPosToInt(&position);
        if (lba >= MEDIA_XAS_LBA)
            value = (uint32)lba - MEDIA_XAS_LBA;
    }
    if (sector)
        *sector = value;
    return music_source_status;
}

uint32 media_set_io_mode(uint32 mode)
{
    FUNCTION_MARKER(0x8006AD28, "SLUS_004.02");
    media_state.io_mode = (uint16)mode;
    media_state.render_hold = mode - 5 < 2;
    return 0x800B0000;
}

void media_init(void)
{
    FUNCTION_MARKER(0x8006AB64, "SLUS_004.02");
    if (!resource_files_init())
    {
        XASSERT(0 && "Cannot open BNS/XAS data files in DATA/TEKKEN3");
        return;
    }
    music_volume_fade(127, -1);
    if (media_state.initialized != 0)
    {
        music_stop(0);
        return;
    }
    media_state.initialized = 1;
    gallery_state.series = 3;
    media_state.render_hold = 0;
    media_state.track = 0xFFFF;
    media_state.resume_track = 0xFFFFFFFF;
    media_state.resume_sector = 0xFFFFFFFF;
    media_state.status_ticks = 0xFFFF;
    media_set_io_mode(1);
    media_state.series = 3;
    music_volume_initialize_levels();
    music_volume_fade(127, -1);
    media_state.io_error = 0;
    resource_queue_init();
}

void media_set_series(uint32 mode)
{
    FUNCTION_MARKER(0x8006ACDC, "SLUS_004.02");
    media_state.series = (uint16)mode;
}

uint32 music_is_stopped(void)
{
    FUNCTION_MARKER(0x8006C250, "SLUS_004.02");
    return (uint32)(sint32)(sint16)media_state.track >> 31;
}

uint32 music_stop(uint32 flags)
{
    sint32 cur;
    uint32 begin;
    uint32 end;
    uint32 prev;
    uint32 saved_track;
    FUNCTION_MARKER(0x8006B54C, "SLUS_004.02");
    cur = (sint16)media_state.track;
    media_state.play_state = 4;
    if (cur < 0)
    {
        if ((uint32)media_state.io_mode - 5 >= 3)
            return 0;
        music_volume_fade(0, -1);
        music_stop_playback();
        media_state.io_mode = 1;
        media_state.render_hold = 0;
        media_state.play_state = 4;
        return 0x800B0000;
    }
    music_volume_fade(0, -1);
    if (flags & 1)
    {
        saved_track = (sint16)media_state.track;
        prev = media_state.cur_sector;
        media_state.cur_sector = 0xFFFFFFFF;
        media_state.resume_track = saved_track;
        media_state.resume_sector = prev;
        music_playback_status(&prev);
        media_state.cur_sector = prev;
        media_state.resume_sector = media_state.cur_sector;
        end = media_state.end_sector;
        prev = media_state.cur_sector;
        if ((sint32)(end - 375) < (sint32)prev)
            media_state.resume_track = 0xFFFFFFFF;
        else
        {
            prev = media_state.cur_sector;
            begin = media_state.start_sector;
            if ((sint32)prev < (sint32)begin)
                media_state.resume_track = 0xFFFFFFFF;
        }
    }
    else
        media_state.resume_track = 0xFFFFFFFF;
    media_state.track = 0xFFFF;
    music_stop_playback();
    media_state.io_mode = 1;
    media_state.render_hold = 0;
    return 0x800B0000;
}

uint32 media_poll_init(void)
{
    sint32 timer, mode;
    uint32 val;
    FUNCTION_MARKER(0x8006B9E0, "SLUS_004.02");
    timer = (sint16)media_state.status_ticks;
    val = media_state.status_ticks;
    if (timer < 0)
    {
        media_init();
        return 0;
    }
    mode = (sint16)media_state.play_state;
    media_state.status_ticks = val - 1;
    return mode == 0 || mode == 2;
}

uint32 music_play(uint32 mode, uint32 val)
{
    uint32 selector;
    const MEDIA_TRACK_ENTRY *native_entry;
    uint32 stream;
    uint32 start;
    sint32 resumed = 0;
    char music_path[40];

    FUNCTION_MARKER(0x8006AE14, "SLUS_004.02");
    if (resource_queue_is_busy())
    {
        if (val)
            return 0x80090000;
        if (!resource_queue_pump())
        {
            XASSERT(0 && "Cannot complete BNS resource read");
            return 0xFFFFFFFF;
        }
    }
    selector = game_settings.bgm_selection;
    if (selector >= 2)
    {
        selector = 0;
        if ((uint32)(game_flow.scr - 8) < 10)
            selector = 0xFFFFFFFF;
    }
    if ((sint32)selector < 0)
        return selector;
    native_entry = mode < 32 ? &media_tekken3_tracks[mode * 2 + selector] : &media_tekken3_track_tail[(mode - 32) * 2 + selector];
    media_state.status_ticks = 600;
    stream = native_entry->stream;
    if (mode == (uint32)(sint16)media_state.track)
        return music_volume_fade(127, -1);
    music_stop_playback();
    music_volume_fade(0, -1);
    if (!(stream & 0x80))
    {
        const MEDIA_XA_STREAM *xa = stream < 50 ? &media_tekken3_xa[stream] : &media_tekken3_xa_tail[stream - 50];
        start = xa->begin;
        media_state.start_sector = start;
        media_state.end_sector = xa->end;
        media_state.loop = native_entry->flags & 0x80;
        music_volume_set_scale(native_entry->flags & 0x7F);
        if (media_state.resume_track == mode && (sint32)mode > 0)
        {
            uint32 saved_pos = media_state.resume_sector;
            if ((sint32)saved_pos > 0)
            {
                start = saved_pos;
                resumed = 1;
                media_state.resume_track = 0xFFFFFFFF;
                media_state.resume_sector = 0xFFFFFFFF;
            }
        }
        if (val)
        {
            media_state.play_state = 0;
            music_volume_fade(0, -1);
        }
        else
        {
            media_state.track = mode;
            media_state.play_state = 0;
            music_volume_fade(127, resumed ? 45 : -1);
            snprintf(music_path, sizeof(music_path), "MUSIC/T3_XA_%02u.XA", stream);
            if (!xport_xa_play_file_at(music_path, (sint16)media_state.loop != 0, MEDIA_XAS_LBA + (sint32)start))
            {
                music_stop(0);
                XASSERT(0 && "Cannot play XA audio from MUSIC");
                return 0xFFFFFFFF;
            }
            music_source_started(1);
            media_state.io_mode = 2;
            media_state.render_hold = 0;
        }
        media_state.cur_sector = 0;
    }
    else
    {
        media_state.loop = native_entry->flags & 0x80;
        music_volume_set_scale(native_entry->flags & 0x7F);
        if (!val)
        {
            music_stop(0);
            stream &= 0x7F;
            {
                sint32 tracks[2] = {(sint32)stream, 0};
                if (stream != 2 || !CdPlay(0, tracks, 0))
                {
                    music_stop(0);
                    XASSERT(0 && "Cannot play CD audio from MUSIC");
                    return 0xFFFFFFFF;
                }
                music_source_started(0);
            }
            media_state.track = mode;
            media_state.play_state = 2;
            music_volume_fade(127, -1);
            media_state.io_mode = 4;
            media_state.render_hold = 0;
        }
    }
    media_state.resume_sector = 0xFFFFFFFF;
    media_state.resume_track = 0xFFFFFFFF;
    return 0x800A05D8;
}

static const MEDIA_TRACK_ENTRY *music_lookup_gallery_series(uint32 series, uint32 choice, const MEDIA_XA_STREAM **streams)
{
    FUNCTION_MARKER(0x801005D4, "SLUS_004.02-BNS-logical-08");
    switch (series)
    {
        case 1:
            *streams = NULL;
            return &media_tekken1_tracks[choice];
        case 2:
            *streams = media_tekken2_xa;
            return &media_tekken2_tracks[choice];
        case 3:
            *streams = media_tekken3_xa;
            return &media_tekken3_tracks[choice];
        default:
            return NULL;
    }
}

uint32 music_play_selection(sint32 selection, uint32 prepare)
{
    uint32 busy;
    sint32 track;
    uint32 src_kind;
    const MEDIA_TRACK_ENTRY *entry;
    const MEDIA_XA_STREAM *streams;
    uint32 stream;
    char music_path[40];

    FUNCTION_MARKER(0x8006B194, "SLUS_004.02");
    busy = resource_queue_is_busy();
    if (busy)
    {
        if (prepare)
            return busy;
        if (!resource_queue_pump())
        {
            XASSERT(0 && "Cannot complete BNS resource read");
            return 0xFFFFFFFF;
        }
    }
    track = selection / 2;
    src_kind = gallery_state.series;
    entry = music_lookup_gallery_series(src_kind, selection, &streams);
    if (!entry)
        return game_exit(1);
    media_state.status_ticks = 600;
    stream = entry->stream;
    music_stop_playback();
    music_volume_fade(0, -1);
    if (!(stream & 0x80))
    {
        const MEDIA_XA_STREAM *xa = &streams[stream];
        src_kind = gallery_state.series;
        media_state.start_sector = xa->begin;
        media_state.loop = 0;
        media_state.end_sector = xa->end;
        music_volume_set_scale(entry->flags & 0x7F);
        if (src_kind != 3 || stream >= 50)
        {
            XASSERT(0 && "Music source is not prepared for this series");
            return 0xFFFFFFFF;
        }
        snprintf(music_path, sizeof(music_path), "MUSIC/T3_XA_%02u.XA", stream);
        if (prepare)
        {
            media_state.play_state = 0;
            music_volume_fade(0, -1);
        }
        else
        {
            media_state.track = track;
            media_state.play_state = 0;
            music_volume_fade(127, -1);
            if (!xport_xa_play_file(music_path, 0))
            {
                music_stop(0);
                XASSERT(0 && "Cannot play XA audio from MUSIC");
                return 0xFFFFFFFF;
            }
            music_source_started(1);
            media_state.io_mode = 2;
            media_state.render_hold = 0;
        }
        media_state.cur_sector = 0;
    }
    else
    {
        media_state.loop = 0;
        music_volume_set_scale(entry->flags & 0x7F);
        if (!prepare)
        {
            music_stop(0);
            stream &= 0x7F;
            {
                sint32 tracks[2] = {(sint32)stream, 0};
                if (src_kind != 3 || stream != 2 || !CdPlay(0, tracks, 0))
                {
                    music_stop(0);
                    XASSERT(0 && "CD audio source is not prepared for this series");
                    return 0xFFFFFFFF;
                }
                music_source_started(0);
            }
            media_state.track = track;
            media_state.play_state = 2;
            music_volume_fade(127, -1);
            media_state.io_mode = 4;
            media_state.render_hold = 0;
        }
    }
    media_state.resume_sector = 0xFFFFFFFF;
    media_state.resume_track = 0xFFFFFFFF;
    return 0x800A05D8;
}

uint32 music_set_range(uint32 begin, uint32 end)
{
    FUNCTION_MARKER(0x8006B524, "SLUS_004.02");
    media_state.cur_sector = begin;
    media_state.start_sector = begin;
    media_state.end_sector = end;
    media_state.loop = 0;
    return 0x800A05D8;
}

void music_update(void)
{
    uint32 pos;
    sint32 status;
    sint32 state;

    FUNCTION_MARKER(0x8006B6FC, "SLUS_004.02");
    state = (sint16)(media_state.io_mode - 1);
    switch (state)
    {
        case 0:
        case 7:
        case 8:
        case 9:
            return;
        case 1:
            music_volume_update();
            status = music_playback_status(&pos);
            media_state.cur_sector = pos;
            if (status != 1)
            {
                if (status < 0)
                    XASSERT(0 && "Error reading XA audio file");
                music_stop(0);
                return;
            }
            if ((sint32)media_state.cur_sector < (sint32)media_state.end_sector)
                return;
            if (!(sint16)media_state.loop)
                music_stop(0);
            else
                media_state.cur_sector = media_state.start_sector;
            return;
        case 2:
            music_volume_update();
            if (music_volume_is_silent())
                music_stop(0);
            return;
        case 3:
            status = music_playback_status(&pos);
            media_state.cur_sector = pos;
            if (status != 1)
            {
                if (status < 0)
                    XASSERT(0 && "Error reading PCM audio file");
                music_stop(0);
            }
            music_volume_update();
            return;
        case 4:
        case 5:
            music_volume_update();
            return;
        case 6:
            status = music_playback_status(&pos);
            if (status != 0)
                media_state.cur_sector = pos;
            if (status != 1 || (sint32)media_state.end_sector < (sint32)media_state.cur_sector)
                music_stop(0);
            return;
        default:
            media_state.io_mode = 1;
            return;
    }
}

uint32 music_begin_fade(uint32 level)
{
    FUNCTION_MARKER(0x8006B6C8, "SLUS_004.02");
    music_volume_fade(level, 180);
    media_state.io_mode = 3;
    media_state.render_hold = 0;
    return 0x800B0000;
}

uint32 media_is_render_held(void)
{
    FUNCTION_MARKER(0x8006C558, "SLUS_004.02");
    return media_state.render_hold;
}

uint32 media_get_series(void)
{
    FUNCTION_MARKER(0x8006AD18, "SLUS_004.02");
    return (sint16)(media_state.series);
}

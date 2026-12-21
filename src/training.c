#include "training.h"
#include "game_functions.h"
#include "hd.h"
static void training_prepare_action_sequence(TRAINING_CONTROL *control);
static uint32 training_update_input_tint(void);
static void training_update_actor_status(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 return_entry);
static void training_draw_settings_page(void);
static void training_draw_menu(void);
static void training_draw_panel(void);
static void training_update_selection(void);
static uint32 training_check_playback_transition(TRAINING_CONTROL *control);
static void training_accept_mode(void);
static void training_draw_mode_list(void);
static void training_draw_freestyle_settings(void);
static void training_draw_cpu_settings(void);
static void training_draw_combo_settings(void);
static void training_update_settings(void);
static uint32 training_check_rec_idle(uint32 index);
static void training_menu_noop(void);

static const uint8 training_menu_commands[3][8] = {
    {0, 7, 13, 2,  1, 3, 4, 14},
    {0, 7, 9,  10, 1, 3, 4, 14},
    {0, 7, 15, 16, 1, 3, 4, 14},
};
#include <string.h>

static const uint8 training_text_800b08a8[20] = "%c%h%vPLAY = SELECT";
static const uint8 training_text_800b08bc[8] = "%c%h%vP";
static const uint8 training_text_800b08c4[26] = "%c%h%vSTART REC = ANY KEY";
static const uint8 training_text_800b08e0[23] = "%c%h%vREC (STOP = SEL)";
static const uint8 training_text_800b08f8[11] = "%c%h%vPLAY";
static const uint8 training_text_800b0904[17] = "%c%h%vGUIDE MODE";
static const uint8 training_text_800b0918[22] = "%c%h%vREPLAY = SELECT";
static const uint8 training_text_800b0930[19] = "%c%h%vTOTAL DMG:%d";
static const uint8 training_text_800b0944[23] = "%c%h%vDMG:%03d(%03d%%)";
static const uint8 training_text_800b095c[14] = "%c%h%vCOUNTER";
static const uint8 training_text_800b096c[16] = "%c%h%vCLEAN HIT";

static const uint32 training_command_data[1276] = {
    0,       197632,  198144,  131584,  196616,  2424832, 459264,  328200,  328192,  983040,  328704,  198144,  131585,  65537,   2147483648, 721920,  132608,  198145,  460288,  394753,  67072,   4587520, 328704,  199680,  67584,   67588,   131076,  327680,  327681,  2686976, 655368,  0,       131080,  262144,  196609,  327680, 196612,     458752,  327681,  1441792, 327688,  1376256, 393217,  1376256, 458760,  1179648, 327682,  1114112, 524289,  851968,  393224,  0,       131080,  393216,  196609, 393216,     131076,  458752,  262152, 1638400, 393218,  1245184, 393217,  1179648,    327688,  1048576, 393218,  983040,  458753,  1245184, 393224,  0,       67072,   198152,  67072,   524288,  196609,  458752,  327681,  983040,  393224, 1376256,    327684,  1179648, 524292,  851968,  524292,  1048576, 589826,  589824,  393220,  786432, 458754,  0,       67072,   198152,  67072,   327680,  262148,  786432,  458753,  720896,  393217,  1310720, 393220,  720896,  197632,
    459780,  65540,   1245184, 524292,  1114112, 524290,  720896,  327684,  786432,  327682,  0,       132608,  198152,  67072,   458752,     262145,  393216,  327681,  983040,  327688,  1048576, 458756,  655360,  197632,  721924,  65540,   786432,  524292,  1114112, 524290,  589824,  327684,  851968,  458754,  0,       67072,  198152,     263680,  196608,  196612,  655360,  458753,  1048576, 458753,  1048576, 458756,  589824,  263168,  459780,  1311744, 394244,  1180672, 263172,  1246208, 394242, 1180672,    328706,  5440512, 0,      67072,   198152,  198144,  196608,  262148,     655360,  589825,  917504,  458753,  1048576, 524292,  720896,  263168,  525316,  1377280, 590852,  1246208, 590850,  1246208, 590850,  1115136, 394242, 3671040,    0,       131840,  131842,  2490368, 132608,  525832,  67072,   1507328, 66048,   197121, 393736,  0,       133120,  198664,  65544,   655360,  327681,  458752,  327688,  4325376, 131074,  65794,   393472,  65796,   131076,
    2949120, 198144,  1508868, 0,       196616,  327680,  327681,  655360,  327688,  1179648, 393222,  1572864, 393217,  1966080, 393224,     1441792, 393218,  1179648, 327688,  1376256, 393218,  851968,  458754,  0,       196616,  327680,  327681,  458752,  327688,  1048576, 327686,  65538,   1638400, 393217,  2097152, 327688, 1507328,    393218,  1245184, 327688,  1048576, 327681,  1114112, 327684,  0,       196616,  262144,  393217,  786432,  327688,  1179648, 327686,  65538,   1835008, 327686, 2031616,    327686,  1966080, 327688, 1900544, 327688,  2359296, 327681,  2147483648, 263174,  66562,   65538,   1245184, 262400,  393216,  327684,  3735552, 197120,  131072,  196610,  393216,  196616,  589824,  327681,  589824,  327684, 2147483648, 197376,  131842,  66304,   2424832, 262656,  131072,  196616,  1638400, 262656,  131072, 196616,  1572864, 328192,  327680,  262152,  1507328, 328192,  327680,  196616,  0,       196616,  393216,  262145,  393216,  262152,
    983040,  327688,  1179648, 393217,  1245184, 327682,  1310720, 327682,  1376256, 393218,  1048576, 327688,  851968,  327684,  0,          196616,  393216,  262145,  393216,  393224,  983040,  327688,  1114112, 393217,  1114112, 458754,  1245184, 458754,  1114112, 458754,  1048576, 327688,  983040,  393224,  0,       196616, 393216,     196609,  393216,  262152,  655360,  327688,  1048576, 458756,  1310720, 393220,  1703936, 393218,  983040,  458756,  1114112, 524289,  983040,  524297,  65537,  2147483648, 66304,   131842,  197376, 2424832, 262152,  1572864, 196609,  262144,     262152,  2424832, 133120,  198658,  65538,   0,       67072,   263681,  1900544, 133120,  133128,  133120,  2424832, 196616,  327680,  262145,  262144, 393224,     1114112, 458754,  0,       196616,  327680,  327681,  589824,  393224,  655360,  458754, 1179648, 393217,  917504,  327681,  1310720, 393217,  1114112, 393218,  720896,  393224,  786432,  393224,  0,       131080,  327680,
    393217,  589824,  393224,  1179648, 458754,  1310720, 655362,  1179648, 589826,  1376256, 524296,  1376256, 458760,  1507328, 589832,     1179648, 393224,  0,       196616,  327680,  327681,  524288,  393224,  1048576, 589826,  1048576, 589826,  1048576, 720898,  1310720, 589832,  1114112, 327686,  65538,   0,       262146, 393216,     393218,  1507328, 458753,  1179648, 393217,  1507328, 458754,  1245184, 589826,  1638400, 458760,  1441792, 458760,  1507328, 524296,  1114112, 327688,  0,      196616,     393216,  262145,  327680, 327688,  393216,  393217,  786432,  327684,     917504,  262148,  1376256, 393217,  1048576, 393224,  917504,  458754,  720896,  393220,  0,       262152,  327680,  196609,  327680,  262152,  524288, 458753,     786432,  327684,  917504,  262148,  983040,  393217,  1245184, 458760,  851968,  458753, 786432,  393218,  0,       262152,  327680,  327681,  327680,  196616,  458752,  262145,  851968,  327682,  1245184, 262148,  1048576,
    327682,  1179648, 327681,  1179648, 393218,  917504,  327684,  0,       265222,  68610,   134144,  3145728, 66304,   131844,  197376,     2621440, 132096,  197634,  66560,   393216,  327688,  2621440, 66048,   197129,  66056,   0,       393728,  197632,  132608,  67074,   65538,   4128768, 327684,  262146,  2686976, 197632, 197634,     525312,  328706,  525312,  0,       459264,  65536,   132096,  198144,  132610,  65538,   3473408, 787200,  131842,  131074,  1900544, 197120,  262144,  524800, 65536,      131080,  393216,  262145, 393216,  393218,  0,       197120,  197122,     65538,   2162688, 327688,  720896,  327681,  1376256, 393220,  786432,  393218,  983040,  524292,  1179648, 851970,  1310720, 524290,  1769472, 327682, 1179648,    393218,  2490368, 393220,  0,       66048,   262660,  65540,   1179648, 262145,  524288, 393217,  1245184, 524292,  1048576, 458754,  1179648, 458756,  1245184, 720898,  1245184, 458754,  1638400, 458754,  1310720, 393218,
    2228224, 327684,  0,       196864,  131330,  65538,   458752,  327688,  1114112, 393217,  786432,  393225,  65537,   851968,  458760,     1048576, 458756,  1310720, 458754,  1048576, 720898,  1179648, 589826,  1048576, 327688,  0,       131328,  131330,  262146,  524288,  327688,  983040,  393217,  1114112, 458754,  655360, 524290,     1507328, 524289,  1245184, 589833,  65544,   1769472, 589832,  1966080, 786434,  1441792, 458753,  0,       66560,   328713,  66568,   66560,   1572864, 590848, 327680,     327689,  3276800, 131328, 196873,  65800,   65792,   458752,  327681,     2490368, 393224,  0,       66560,   328713,  66561,   132096,  1179648, 263168,  394249,  131081,  2686976, 132096,  328713,  66561,   66560,   393216, 196864,     327938,  65792,   2293760, 262145,  2097152, 262145,  262144,  196616,  720896,  393218, 0,       66560,   394249,  66561,   1376256, 132096,  394249,  66561,   132096,  2818048, 66560,   263177,  66560,   524288,  131840,
    197380,  197376,  262144,  327682,  0,       66560,   394249,  65537,   1114112, 393984,  1310720, 327684,  3014656, 393217,  1966080,    393217,  1572864, 393217,  1572864, 393217,  1769472, 589826,  0,       67072,   263686,  66048,   2031616, 1376768, 524808,  1573376, 262664,  262656,  1114112, 132608,  329220,  65540,  2147483648, 262146,  327684,  2031616, 327682,  2359296, 327681,  1572864, 327682,  1441792, 262146,  1966080, 327686,  65538,   1638400, 327686,  2424832, 196614,  65538,  2031616,    68608,   134150,  68608,  1835008, 131840,  131846,  66304,   0,          262148,  393216,  262145,  917504,  327682,  851968,  327684,  1179648, 589834,  65538,   2228224, 327681,  1638400, 262145,  917504,  262152,  917504, 327681,     0,       262148,  393216,  327681,  983040,  393218,  720896,  327684,  1114112, 589834, 2162688, 327681,  1114112, 327688,  0,       67584,   198657,  133120,  393216,  262146,  1572864, 327682,  655360,  458754,  1900544,
    327682,  1310720, 393217,  1376256, 458762,  2228224, 393217,  983040,  327688,  0,       133120,  264193,  67584,   524288,  393218,     1310720, 262146,  720896,  327682,  1703936, 327682,  1245184, 393217,  1638400, 327690,  1638400, 327681,  1835008, 66560,   328710,  263168,  0,       131584,  262144,  328192,  851968, 393217,     393224,  720896,  327681,  262144,  327681,  589824,  327684,  851968,  524290,  983040,  917506,  1245184, 589832,  851968,  851969,  983040,  458760,  0,      197120,     327680,  197120,  458752, 262145,  393216,  262152,  655360,  262145,     393216,  262145,  720896,  327684,  851968,  327682,  1245184, 393218,  1376256, 327684,  1310720, 393217,  1114112, 196616,  0,       197120,  262144, 262656,     589824,  262145,  393216,  196616,  720896,  262146,  524288,  327682,  851968,  262145, 786432,  327682,  1048576, 327684,  1048576, 327681,  1114112, 327688,  0,       262145,  393216,  327688,  589824,  327688,  786432,
    327681,  1310720, 393220,  1245184, 458756,  917504,  458756,  1114112, 589826,  1179648, 458754,  917504,  327688,  0,       262145,     393216,  196616,  327680,  262152,  983040,  393217,  1376256, 393220,  655360,  458756,  1114112, 458753,  1441792, 458756,  1310720, 524289,  1114112, 327688,  0,       262145,  393216, 262152,     393216,  393224,  720896,  458753,  1179648, 393220,  720896,  458756,  1179648, 524289,  1310720, 458760,  1376256, 524290,  983040,  458756,  0,       198656, 198660,     65540,   393216,  458754, 1245184, 327688,  2097152, 327681,  1048576,    327688,  1179648, 327682,  1114112, 393217,  1048576, 393224,  1179648, 458754,  851968,  327681,  0,       133120,  198660,  65540,   458752,  327682, 1310720,    458760,  2162688, 393217,  1048576, 393224,  1048576, 327682,  1048576, 393217,  983040, 458754,  0,       133120,  264196,  458752,  327682,  1572864, 327688,  1900544, 393217,  1179648, 393224,  851968,  393218,  851968,
    262148,  851968,  327684,  0,       262656,  262144,  328192,  1376256, 327681,  327688,  655360,  262145,  327680,  262145,  851968,     458756,  983040,  786434,  917504,  655362,  1179648, 524296,  851968,  786433,  983040,  720904,  0,       67072,   263684,  67072,   524288,  262145,  524288,  393217,  983040,  393218, 1114112,    393218,  1572864, 393224,  1441792, 458754,  1245184, 524296,  1048576, 393217,  917504,  327682,  0,       67072,   263684,  67072,   458752,  262145,  786432, 393217,     1048576, 393218,  983040, 458754,  1179648, 458760,  1441792, 458754,     983040,  524296,  1048576, 458753,  1179648, 327688,  0,       132608,  198148,  198144,  262144,  327681,  655360,  327681,  1179648, 524290,  851968, 393218,     1441792, 327688,  1245184, 458753,  1179648, 458760,  1048576, 458753,  917504,  327688, 0,       132096,  263169,  132096,  262144,  327688,  1376256, 393224,  1703936, 655368,  1245184, 393217,  1048576, 393224,  1179648,
    524289,  720896,  458760,  983040,  393225,  65544,   851968,  393225,  0,       132096,  263169,  132096,  262144,  393224,  1245184,    458760,  1376256, 589832,  1048576, 393217,  1310720, 393224,  1048576, 393217,  851968,  524296,  1048576, 263168,  328713,  66561,   655360,  327689,  65537,   0,       66304,   197384, 66304,      524288,  262152,  983040,  393218,  1376256, 458756,  1638400, 589826,  1376256, 458760,  1441792, 589825,  1310720, 458760,  1245184, 524297,  851968,  393225, 0,          131840,  197384,  66304,  458752,  262152,  1179648, 393218,  1572864,    393220,  1245184, 589826,  1114112, 524296,  1376256, 720897,  1245184, 393224,  1245184, 132096,  394249,  66560,   524288,  393225,  0,       262152, 327680,     196609,  327680,  262152,  524288,  458753,  786432,  327684,  917504,  262148,  983040, 393217,  1245184, 458760,  851968,  458753,  786432,  393218,
};

static const uint16 training_action_data[605] = {
    3,    711,  302,  715,  5,    725,  726,  734,  729,  709,  10,   295,  297,  746,  747,  748,  749,  750,  751,  752,  753,  10,   295,  297,  746,  754,  755,  756,  757,  758,  759,  760,  10,   357,  856,  857,  858,  859,  860,  861,  862,  863,  864,  10,   357,  865,  866,  867,  868,  869,  861,  862,  863,  864,  10,   357,  856,  857,  858,  859,  860,  861,  862,  863,  864,  10,   357, 865, 866,  867,  868,  869,  873,  870,  871,  872,  10,   357, 865, 866, 867, 868, 869, 873, 874, 875, 872, 3,   3378, 357, 855, 6,   306, 819, 815, 301, 834,  360,  10,   295,  1888, 1889, 1892, 1900, 1901, 1902, 1903, 1906, 1907, 10,   295,  1888, 1889, 1892, 1900, 1901, 1902, 1903, 1904, 1905, 9,    295,  1888, 1889, 1892, 1893, 1894, 1895, 1897, 1899, 5,    262,  1763, 1725, 1738, 1751, 5,    3378, 1715, 1715, 1715, 1715, 10,   295,  297,  1010, 1062, 1063, 1064, 1065, 1066, 1067,
    1068, 10,   295,  297,  1010, 1062, 1063, 1064, 1065, 1066, 1067, 1077, 9,    295,  297,  1010, 1062, 1069, 1070, 1071, 1072, 1074, 5,    3378, 295,  296,  1011, 310,  6,    359,  306,  295,  1193, 1194, 1195, 10,   295,  1193, 1194, 1195, 1207, 1208, 1209, 1210, 1211, 1212, 10,   295,  1193, 1194, 1195, 1196, 1197, 1198, 1199, 1200, 1201, 8,    295,  1193, 1194, 1195, 1196, 1197, 1198, 1206, 10,  301, 1156, 1202, 1203, 1204, 1197, 1198, 1199, 1200, 1201, 10,  295, 297, 882, 889, 987, 988, 989, 990, 999, 998, 10,   295, 297, 882, 889, 987, 988, 989, 990,  991,  992,  10,   295,  297,  882,  889,  993,  994,  995,  996,  997,  998,  5,    907,  3363, 356,  884,  313,  5,    2013, 2041, 2042, 356,  2024, 5,    2013, 3384, 295,  297,  2036, 10,   1984, 2046, 2047, 2048, 2049, 2050, 2051, 2052, 2053, 2054, 11,   1934, 1987, 2045, 2047, 2048, 2049, 2050, 2051, 2052, 2053, 2054, 10,
    1426, 1427, 1428, 1429, 1430, 1431, 1433, 1434, 1435, 1436, 10,   1426, 1427, 1428, 1438, 1439, 1440, 1441, 1442, 1443, 1444, 5,    1405, 1337, 1338, 1349, 1343, 6,    1405, 1386, 373,  1311, 1308, 1392, 3,    1405, 1369, 1400, 7,    1375, 373,  319,  321,  321,  321,  326,  4,    369,  302,  302,  360,  13,   1589, 1590, 1577, 1622, 1623, 1624, 1625, 1627, 1628, 1629, 1630, 1631, 1632, 10,   613, 614, 615,  617,  618,  619,  620,  621,  622,  623,  8,    613, 614, 615, 617, 618, 619, 620, 624, 10,  308, 635, 625,  627, 628, 629, 630, 631, 632, 624, 11,   308,  635,  625,  627,  628,  629,  630,  631,  632,  633,  634,  10,   594,  595,  596,  597,  598,  599,  600,  601,  602,  603,  10,   594,  595,  596,  597,  598,  599,  600,  611,  612,  610,  9,    594,  595,  604,  605,  606,  607,  608,  609,  610,  10,   296,  1267, 1268, 1269, 1270, 1271, 1272, 1273, 1274, 1275, 10,
    296,  1267, 1268, 1269, 1270, 1271, 1276, 1277, 1279, 1281, 10,   296,  1267, 1268, 1269, 1270, 1271, 1276, 1282, 1283, 1284, 10,   309,  2097, 2098, 2099, 2100, 2101, 2102, 2103, 2104, 2105, 8,    309,  2097, 2098, 2099, 2100, 2101, 2102, 361,  8,    309,  2097, 2098, 2099, 2100, 2101, 2090, 2092, 10,   594,  595,  596,  597,  598,  599,  600,  601,  602,  603,  10,   360,  684,  685,  686,  687, 688, 689,  690,  691,  692,  10,   360,  684,  685,  686,  687, 688, 689, 690, 691, 697, 10,  360, 684, 685, 686, 687,  688, 693, 694, 695, 696, 10,  354, 2154, 2155, 2156, 2157, 2158, 2159, 2160, 2161, 2162, 10,   354,  2154, 2155, 2156, 2157, 2158, 2159, 2160, 2169, 2170, 10,   3334, 2163, 2164, 2165, 2166, 2167, 2168, 2160, 2161, 2162, 10,   3334, 2163, 2164, 2165, 2166, 2167, 2168, 2160, 2169, 2170, 10,   295,  297,  882,  889,  987,  988,  989,  990,  991,  992,
};

static const TRAINING_SEQUENCE training_sequence_data[63] = {
    {training_command_data + 0,    training_action_data + 0,   14, 4 },
    {training_command_data + 14,   training_action_data + 4,   17, 6 },
    {training_command_data + 31,   training_action_data + 10,  20, 11},
    {training_command_data + 51,   training_action_data + 21,  20, 11},
    {training_command_data + 71,   training_action_data + 32,  22, 11},
    {training_command_data + 93,   training_action_data + 43,  24, 11},
    {training_command_data + 117,  training_action_data + 54,  24, 11},
    {training_command_data + 141,  training_action_data + 65,  24, 11},
    {training_command_data + 165,  training_action_data + 76,  24, 11},
    {training_command_data + 189,  training_action_data + 87,  11, 4 },
    {training_command_data + 200,  training_action_data + 91,  17, 7 },
    {training_command_data + 217,  training_action_data + 98,  20, 11},
    {training_command_data + 237,  training_action_data + 109, 21, 11},
    {training_command_data + 258,  training_action_data + 120, 19, 10},
    {training_command_data + 277,  training_action_data + 130, 18, 6 },
    {training_command_data + 295,  training_action_data + 136, 20, 6 },
    {training_command_data + 315,  training_action_data + 142, 20, 11},
    {training_command_data + 335,  training_action_data + 153, 20, 11},
    {training_command_data + 355,  training_action_data + 164, 21, 10},
    {training_command_data + 376,  training_action_data + 174, 14, 6 },
    {training_command_data + 390,  training_action_data + 180, 15, 7 },
    {training_command_data + 405,  training_action_data + 187, 20, 11},
    {training_command_data + 425,  training_action_data + 198, 20, 11},
    {training_command_data + 445,  training_action_data + 209, 17, 9 },
    {training_command_data + 462,  training_action_data + 218, 20, 11},
    {training_command_data + 482,  training_action_data + 229, 20, 11},
    {training_command_data + 502,  training_action_data + 240, 20, 11},
    {training_command_data + 522,  training_action_data + 251, 20, 11},
    {training_command_data + 542,  training_action_data + 262, 18, 6 },
    {training_command_data + 560,  training_action_data + 268, 15, 6 },
    {training_command_data + 575,  training_action_data + 274, 21, 6 },
    {training_command_data + 596,  training_action_data + 280, 24, 11},
    {training_command_data + 620,  training_action_data + 291, 24, 12},
    {training_command_data + 644,  training_action_data + 303, 23, 11},
    {training_command_data + 667,  training_action_data + 314, 23, 11},
    {training_command_data + 690,  training_action_data + 325, 18, 6 },
    {training_command_data + 708,  training_action_data + 331, 26, 7 },
    {training_command_data + 734,  training_action_data + 338, 19, 4 },
    {training_command_data + 753,  training_action_data + 342, 18, 8 },
    {training_command_data + 771,  training_action_data + 350, 14, 5 },
    {training_command_data + 785,  training_action_data + 355, 27, 14},
    {training_command_data + 812,  training_action_data + 369, 19, 11},
    {training_command_data + 831,  training_action_data + 380, 14, 9 },
    {training_command_data + 845,  training_action_data + 389, 20, 11},
    {training_command_data + 865,  training_action_data + 400, 22, 12},
    {training_command_data + 887,  training_action_data + 412, 23, 11},
    {training_command_data + 910,  training_action_data + 423, 24, 11},
    {training_command_data + 934,  training_action_data + 434, 22, 10},
    {training_command_data + 956,  training_action_data + 444, 20, 11},
    {training_command_data + 976,  training_action_data + 455, 20, 11},
    {training_command_data + 996,  training_action_data + 466, 20, 11},
    {training_command_data + 1016, training_action_data + 477, 22, 11},
    {training_command_data + 1038, training_action_data + 488, 18, 9 },
    {training_command_data + 1056, training_action_data + 497, 17, 9 },
    {training_command_data + 1073, training_action_data + 506, 23, 11},
    {training_command_data + 1096, training_action_data + 517, 22, 11},
    {training_command_data + 1118, training_action_data + 528, 22, 11},
    {training_command_data + 1140, training_action_data + 539, 22, 11},
    {training_command_data + 1162, training_action_data + 550, 23, 11},
    {training_command_data + 1185, training_action_data + 561, 25, 11},
    {training_command_data + 1210, training_action_data + 572, 22, 11},
    {training_command_data + 1232, training_action_data + 583, 24, 11},
    {training_command_data + 1256, training_action_data + 594, 20, 11},
};

const TRAINING_SEQUENCE_SET training_sequence_sets[20] = {
    {training_sequence_data + 0,  4},
    {training_sequence_data + 4,  7},
    {training_sequence_data + 11, 5},
    {training_sequence_data + 16, 4},
    {training_sequence_data + 20, 5},
    {training_sequence_data + 25, 4},
    {training_sequence_data + 29, 4},
    {training_sequence_data + 33, 6},
    {training_sequence_data + 39, 2},
    {training_sequence_data + 41, 7},
    {training_sequence_data + 48, 3},
    {NULL,                        0},
    {training_sequence_data + 51, 3},
    {training_sequence_data + 54, 4},
    {NULL,                        0},
    {NULL,                        0},
    {training_sequence_data + 58, 4},
    {training_sequence_data + 62, 1},
    {NULL,                        0},
    {NULL,                        0},
};

static const uint8 *const training_toggle_labels[2] = {
    (const uint8 *)"OFF",
    (const uint8 *)"ON",
};

static const uint8 *const training_confirm_labels[2] = {
    (const uint8 *)"OK",
    (const uint8 *)"CANCEL",
};

static const uint8 *const training_behavior_labels[9] = {
    (const uint8 *)"STAND",
    (const uint8 *)"CROUCH",
    (const uint8 *)"STAND GUARD",
    (const uint8 *)"CROUCH GUARD",
    (const uint8 *)"GUARD ALL",
    (const uint8 *)"AUTO GUARD",
    (const uint8 *)"UKEMI MAE",
    (const uint8 *)"UKEMI OKU",
    (const uint8 *)"CONTROLLER",
};

static const uint8 *const training_replay_labels[5] = {
    (const uint8 *)"OFF",
    (const uint8 *)"+4 COMBO",
    (const uint8 *)"+5 COMBO",
    (const uint8 *)"+6 COMBO",
    (const uint8 *)"MANUAL",
};

static const uint8 *const training_difficulty_labels[3] = {
    (const uint8 *)"EASY",
    (const uint8 *)"MEDIUM",
    (const uint8 *)"HARD",
};

static const uint8 *const training_stage_labels[10] = {
    (const uint8 *)"STAGE 1",
    (const uint8 *)"STAGE 2",
    (const uint8 *)"STAGE 3",
    (const uint8 *)"STAGE 4",
    (const uint8 *)"STAGE 5",
    (const uint8 *)"STAGE 6",
    (const uint8 *)"STAGE 7",
    (const uint8 *)"STAGE 8",
    (const uint8 *)"STAGE 9",
    (const uint8 *)"FINAL STAGE",
};

static const uint8 *const training_sequence_labels[7] = {
    (const uint8 *)"1",
    (const uint8 *)"2",
    (const uint8 *)"3",
    (const uint8 *)"4",
    (const uint8 *)"5",
    (const uint8 *)"6",
    (const uint8 *)"7",
};

static const uint8 training_mode_heading[20] = "%c%f%H%VMODE SELECT";
static const uint8 training_freestyle_heading[21] = "%c%f%H%V1P FREESTYLE";
static const uint8 training_cpu_mode[15] = "%c%f%H%VVS CPU";
static const uint8 training_combo_heading[23] = "%c%f%H%VCOMBO TRAINING";
static const uint8 training_player_select_mode[22] = "%c%f%H%VPLAYER SELECT";
static const uint8 training_reset_mode[14] = "%c%f%H%VRESET";
static const uint8 training_setting_format[11] = "%c%f%H%V%s";
static const uint8 training_command_list_label[13] = "COMMAND LIST";
static const uint8 training_dummy_label[15] = "TRAINING DUMMY";
static const uint8 training_setting_space[2] = {32, 0};
static const uint8 training_counter_attacks_label[16] = "COUNTER ATTACKS";
static const uint8 training_attack_data_label[12] = "ATTACK DATA";
static const uint8 training_hit_analysis_label[13] = "HIT ANALYSIS";
static const uint8 training_combo_replay_label[13] = "COMBO REPLAY";
static const uint8 training_return_to_mode_label[22] = "RETURN TO MODE SELECT";
static const uint8 training_cpu_heading[15] = "%c%f%H%VVS.CPU";
static const uint8 training_cpu_difficulty_label[15] = "CPU DIFFICULTY";
static const uint8 training_cpu_level_label[10] = "CPU LEVEL";
static const uint8 training_combo_player_format[25] = "%c%f%H%VCOMBO PLAYER %d-";
static const uint8 training_combo_type_label[11] = "COMBO TYPE";
static const uint8 training_no_combo_label[5] = "NONE";

TRAINING_STATS training_stats[2];
TRAINING_HIT_MESSAGES training_hit_messages;
static HD_UI_ANCHOR training_hit_anchors[4];
TRAINING_INPUT training_input;
TRAINING_CONTROL training_control;
TRAINING_RECORDING_IO training_recording_io;

static const uint8 *const training_symbol_captions[3] = {(const uint8 *)"QUICK ROLL d", (const uint8 *)"QUICK ROLL u", (const uint8 *)"PLAY(SEL) REC(d+SEL)"};

static const uint8 training_symbol_caption_format[11] = "%c%f%H%V%s";

static void training_play_button_cues(uint32 idx, uint32 pressed)
{
    FUNCTION_MARKER(0x800B61BC, "SLUS_004.02-BNS-logical-01");
    if (pressed & 0x80)
        sound_play_effect(idx, 0x4C70, 0);
    if (pressed & 0x10)
        sound_play_effect(idx, 0x4C71, 0);
    if (pressed & 0x40)
        sound_play_effect(idx, 0x4C72, 0);
    if (pressed & 0x20)
        sound_play_effect(idx, 0x4C73, 0);
}

static void training_draw_symbol_caption(uint32 mode, uint32 x, uint32 y, uint32 color)
{
    uint8 text[256];
    uint32 output = 0;
    const uint8 *src;
    uint32 cur_x = x;
    uint32 character;
    uint32 clut;

    FUNCTION_MARKER(0x800B70C8, "SLUS_004.02-BNS-logical-01");
    if (frame_clock.catch_up_frame)
        return;
    src = training_symbol_captions[mode];
    character = *src++;
    if (character)
    {
        clut = (((((uint32)((sint32)color >> 4) + 24) & 31) + 480) << 6) | (color & 15) | 16;
        clut <<= 16;
        do
        {
            if (character == 'u' || character == 'd')
            {
                uint32 packet;
                packet = graphics_append_native_four_word_packet(graphics_ui_ordering_entry(28), work_memory.packet_cursor, 0x65000000, (cur_x & 0xFFFF) | (y << 16), 0x10000A, clut | (character == 'u' ? 0xE078 : 0xE082));
                work_memory.packet_cursor = packet;
                packet = graphics_append_native_draw_mode(graphics_ui_ordering_entry(28), packet, 6);
                work_memory.packet_cursor = packet;
                character = 32;
            }
            text[output++] = character;
            cur_x += 9;
            character = *src++;
        } while (character);
    }
    text[output] = 0;
    text_render_native_strings(training_symbol_caption_format, color, (uint32)0, x, y, (const uint8 *)text);
}

static uint32 training_update_auto_replay(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, TRAINING_CONTROL *control)
{
    TRAINING_STATS *row;
    uint32 prev;
    uint32 val;
    uint32 elapsed;
    uint32 len;
    uint32 flags;
    ACTOR_ANIMATION_REFERENCE animation;
    sint32 ready = 0;

    FUNCTION_MARKER(0x800B8730, "SLUS_004.02-BNS-logical-01");
    const ACTOR_MOTION_PLAYBACK *motion_playback_opponent = &actor_motion.playback[(uint32)(opponent - actor_identity)];
    row = &training_stats[(uint32)actor->side];
    if (!row->hits)
    {
        prev = row->replay_prev_hits;
        row->replay_ended_hits = (uint8)prev;
    }
    else
    {
        row->replay_ended_hits = (uint8)0;
    }
    row->replay_prev_hits = (row->hits);
    if (replay_is_finished())
    {
        replay_reset_control(2);
        effects_reset();
        attack_history_reset();
        particles_clear();
        ground_effects_reset();
        actor_reset_sound_sequence(actor);
        actor_reset_sound_sequence(opponent);
        control->elapsed = (uint16)0;
        camera_reset_pair_views(actor, opponent);
        control->elapsed = (uint16)0;
    }
    val = round_state.replay_state;
    if (val)
        return val;
    if (control->paused)
    {
        control->replay_idle_ticks = (uint16)0;
    }
    else
    {
        if ((sint8)control->auto_replay_mode == 4)
        {
            control->replay_idle_ticks = (uint16)0;
        }
        else if (row->replay_ended_hits || row->hits || !control->actor_busy[(uint32)opponent->side])
        {
            control->replay_idle_ticks = (uint16)(control->replay_idle_ticks + 1);
        }
        else
        {
            animation = motion_playback_opponent->animation;
            control->replay_idle_ticks = (((animation_record_field(actor_motion_animation_view(&animation), pose_frames))));
        }
        elapsed = (control->elapsed + 1) & 0xFFFF;
        control->elapsed = (uint16)elapsed;
        if (elapsed >= 301)
            control->elapsed = (uint16)300;
    }
    if (control->elapsed < 90)
        return 1;
    switch ((sint8)control->auto_replay_mode)
    {
        case 1:
            ready = (sint8)row->ended_hits >= 4;
            break;
        case 2:
            ready = (sint8)row->ended_hits >= 5;
            break;
        case 3:
            ready = (sint8)row->ended_hits >= 6;
            break;
        case 4:
            if (training_input.pressed & 0x100)
            {
                if (control->elapsed >= 281)
                    control->elapsed = (uint16)280;
                ready = control->elapsed >= 90;
            }
            break;
        default:
            break;
    }
    if (!ready)
        return 4;
    len = control->elapsed;
    if ((sint8)control->auto_replay_mode != 4)
    {
        val = control->replay_idle_ticks;
        if (val)
            len = val + 30;
    }
    elapsed = control->elapsed;
    if (elapsed < len)
        len = elapsed;
    if (len >= 300)
        len = 300;
    else if (len < 90)
        len = 90;
    flags = training_input.pressed;
    control->elapsed = (uint16)0;
    control->replay_idle_ticks = (uint16)0;
    training_input.pressed = (uint16)(flags & 0xFEFF);
    replay_begin_playback(len - 2);
    sound_key_off_voice_zero();
    particles_clear();
    ground_effects_reset();
    actor_reset_sound_sequence(actor);
    return actor_reset_sound_sequence(opponent);
}

uint32 training_init(void)
{
    uint32 first, second, row;
    ACTOR_RENDER_TINT *tint;
    TRAINING_CONTROL *control;
    TRAINING_STATS *stats;
    TRAINING_HIT_MESSAGE *message;

    FUNCTION_MARKER(0x800B2894, "SLUS_004.02-BNS-logical-01");
    training_control.elapsed = (uint16)0;
    training_control.paused = (uint8)0;
    training_control.prev_paused = (uint8)0;
    training_control.mode_menu_active = (uint8)1;
    training_control.menu_mode = (uint8)0;
    control = &training_control;
    round_state.pause.training_entry = (1);
    control->entry_pause_ticks = (uint8)30;
    training_control.selection[0] = (uint8)0;
    training_control.selection[1] = (uint8)0;
    training_control.selection[2] = (uint8)0;
    training_control.status_enabled = (uint8)0;
    training_control.stats_enabled = (uint8)1;
    training_control.force_hit_enabled = (uint8)0;
    training_control.auto_replay_mode = (uint8)0;
    training_control.pose_flag = (uint8)0;
    training_control.opponent_control = (uint8)1;
    training_control.opponent_move_category = (uint8)1;
    training_control.opponent_move_variant = (uint8)2;
    training_control.command_history_enabled = (uint8)1;
    training_control.playback_buttons = (uint8)15;
    training_control.playback_enabled = (uint8)0;
    training_control.playback_input_mode = (uint8)0;
    training_control.opponent_behavior = (uint8)0;
    control = &training_control;
    control->playback_actor = (match_control.primary_player);
    training_control.playback_sequence = (uint8)0;
    training_control.menu_exit_flag = (uint8)0;
    for (row = 0; row < 2; ++row)
    {
        training_control.actor_busy[row] = (uint8)0;
        training_control.actor_status[row] = (uint8)0;
    }
    training_clear_recorded_commands(0);
    training_clear_recorded_commands(1);
    training_control.menu_delay = (uint8)0;
    training_control.key_config_active = (uint8)0;
    training_control.playback_state = (uint8)0;
    training_prepare_action_sequence(&training_control);
    actor_set_all_input_modes(1);
    for (row = 0; row < 2; ++row)
    {
        tint = &actor_render_state.training_tint[row];
        tint->enabled = 0;
        tint->b = 0;
        tint->g = 0;
        tint->r = 0;
    }
    message = training_hit_messages.entries;
    for (row = 0; row < 4; ++row)
    {
        message->ticks = 0;
        ++message;
    }
    training_hit_messages.head = 0;
    training_control.command_ui_ticks = (uint8)0;
    training_control.command_ui_state = (uint8)0;
    training_control.default_settings = (uint8)1;
    training_control.pose_flag = (uint8)0;
    control = &training_control;
    first = (sint8)control->opponent_move_category;
    second = (sint8)control->opponent_move_variant;
    actor_ai_reset_actor(&actor_identity[1], first, second, 0xFFFFFFFF);
    actor_set_all_input_modes(0);
    control = &training_control;
    round_state.training_hit_override[0] = (0);
    round_state.training_hit_override[1] = (0);
    round_state.training_hit_override[2] = (0);
    stats = training_stats;
    for (row = 0; row < 2; ++row)
    {
        stats->total_damage = 0;
        stats->combo_damage = 0;
        stats->shown_damage = 0;
        stats->base_damage = (uint16)0;
        stats->hit_damage = (uint16)0;
        stats->hits = (uint8)0;
        stats->added_hits = (uint8)0;
        stats->ended_hits = (uint8)0;
        stats->prev_hits = (uint8)0;
        stats->replay_prev_hits = (uint8)0;
        stats->replay_ended_hits = (uint8)0;
        stats->damage_frames = (uint16)0;
        stats->hit_flag_d3 = (uint8)0;
        stats->hit_flag_d4 = (uint8)0;
        stats->prev_peer_state = (uint8)0;
        stats->shown_hits = (uint8)0;
        stats->show_ticks = (uint16)0;
        stats->chain = (uint8)0;
        stats->prev_chain = (uint8)0;
        ++stats;
    }
    return 0;
}

static uint32 training_pair_is_busy(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 active, reacting;
    ACTOR_ANIMATION_REFERENCE resource;
    sint32 action;

    FUNCTION_MARKER(0x800B42FC, "SLUS_004.02-BNS-logical-01");
    const ACTOR_MOTION_CONTROL *motion_control_opponent = &actor_motion.control[(uint32)(opponent - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_opponent = &actor_motion.playback[(uint32)(opponent - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    const ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(actor - actor_identity)];
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    active = 1;
    if (!animation_record_field(animation, attack_first_frame))
    {
        resource = transition_actor->animation;
        active = 0;
        if (actor_motion_animation_identity(&resource))
        {
            const ACTOR_ANIMATION_RECORD *next = actor_motion_animation_rec(&resource);
            active = animation_record_field(next, attack_first_frame) != 0;
        }
    }
    animation = actor_motion_animation_rec(&motion_playback_opponent->animation);
    action = (sint16)motion_control_opponent->action;
    reacting = 0;
    if (action != (sint32)animation_record_field(animation, action_id))
    {
        reacting = 1;
        if (!motion_control_opponent->reaction_active && !motion_playback_opponent->motion_ticks)
            reacting = 0;
    }
    return active || reacting;
}

static uint32 training_animation_has_input_command(const ACTOR_IDENTITY *actor)
{
    const ACTOR_ANIMATION_RECORD *animation;
    ACTOR_ANIMATION_REFERENCE command_src;
    uint32 entry;

    FUNCTION_MARKER(0x800B8574, "SLUS_004.02-BNS-logical-01");
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    command_src = motion_playback_actor->animation;
    entry = animation_record_field(animation, commands);
    while (actor_input_command_opcode(command_src, entry) != 0xC000)
    {
        if (actor_input_command_row(command_src, entry)->action == 28)
            return 1;
        entry += 12;
    }
    return 0;
}

static uint32 training_apply_pose_input(const ACTOR_IDENTITY *actor, uint32 forward)
{
    ACTOR_INPUT_SAMPLES *samples = &actor_input_state.samples[(uint32)(actor - actor_identity)];
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 input;

    FUNCTION_MARKER(0x800B84CC, "SLUS_004.02-BNS-logical-01");
    const ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    const ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(actor - actor_identity)];
    if (actor_motion_animation_identity(&transition_actor->animation))
        return 0;
    if (!motion_control_actor->alternate_pose)
        return 0;
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    if (!animation_record_field(animation, secondary_kind))
        return 0;
    if (!training_animation_has_input_command(actor))
        return 0;
    input = forward ? 0x60 : 0x90;
    if (!(frame_clock.i & 1))
        input = 0;
    samples->scripted_input = (uint16)input;
    return 0;
}

static uint32 training_apply_forward_pose_input(const ACTOR_IDENTITY *actor)
{
    FUNCTION_MARKER(0x800B848C, "SLUS_004.02-BNS-logical-01");
    return training_apply_pose_input(actor, 1);
}

static uint32 training_apply_backward_pose_input(const ACTOR_IDENTITY *actor)
{
    FUNCTION_MARKER(0x800B84AC, "SLUS_004.02-BNS-logical-01");
    return training_apply_pose_input(actor, 0);
}

static uint32 training_update_transition_input(const ACTOR_IDENTITY *actor)
{
    ACTOR_INPUT_SAMPLES *samples = &actor_input_state.samples[(uint32)(actor - actor_identity)];
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 flags;
    ACTOR_ANIMATION_REFERENCE resource;

    FUNCTION_MARKER(0x800B82E4, "SLUS_004.02-BNS-logical-01");
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    const ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(actor - actor_identity)];
    resource = transition_actor->animation;
    if (!actor_motion_animation_identity(&resource))
    {
        sint16 key;
        animation = actor_motion_animation_rec(&motion_playback_actor->animation);
        key = animation_record_field(animation, action_id);
        XASSERT(key >= 0 && key < ACTOR_ANIMATION_DIRECTORY_COUNT);
        resource = actor_get_animation(actor, key);
    }
    const ACTOR_ANIMATION_RECORD *next = actor_motion_animation_rec(&resource);
    flags = (uint16)animation_record_field(next, action_flags);
    samples->scripted_input = (uint16)(flags & 0x204 ? 0x1000 : 0);
    return samples->scripted_input == 0;
}

static uint32 training_hold_input_until_default_action(const ACTOR_IDENTITY *actor)
{
    ACTOR_INPUT_SAMPLES *samples = &actor_input_state.samples[(uint32)(actor - actor_identity)];
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 frame;

    FUNCTION_MARKER(0x800B8358, "SLUS_004.02-BNS-logical-01");
    const ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    samples->scripted_input = (uint16)0x4000;
    frame = (sint16)motion_control_actor->action;
    return frame == animation_record_field(animation, action_id);
}

static uint32 training_guard_attack_mask_10(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    ACTOR_INPUT_SAMPLES *samples = &actor_input_state.samples[(uint32)(actor - actor_identity)];
    const ACTOR_ANIMATION_RECORD *animation;
    sint32 frame;

    FUNCTION_MARKER(0x800B8628, "SLUS_004.02-BNS-logical-01");
    ACTOR_MOTION_PLAYBACK *motion_playback_opponent = &actor_motion.playback[(uint32)(opponent - actor_identity)];
    if (!(motion_playback_opponent->attack_mask & 0x10))
        return 0;
    animation = actor_motion_animation_rec(&motion_playback_opponent->animation);
    frame = (sint16)motion_playback_opponent->frame;
    if ((sint32)animation_record_field(animation, attack_last_frame) < frame)
        return 0;
    samples->scripted_input = (uint16)0x8000;
    return 1;
}

static uint32 training_guard_attack_mask_08(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    ACTOR_INPUT_SAMPLES *samples = &actor_input_state.samples[(uint32)(actor - actor_identity)];
    const ACTOR_ANIMATION_RECORD *animation;
    sint32 frame;

    FUNCTION_MARKER(0x800B866C, "SLUS_004.02-BNS-logical-01");
    ACTOR_MOTION_PLAYBACK *motion_playback_opponent = &actor_motion.playback[(uint32)(opponent - actor_identity)];
    samples->scripted_input = (uint16)0x4000;
    if (!(motion_playback_opponent->attack_mask & 8))
        return 0;
    animation = actor_motion_animation_rec(&motion_playback_opponent->animation);
    frame = (sint16)motion_playback_opponent->frame;
    if ((sint32)animation_record_field(animation, attack_last_frame) < frame)
        return 0;
    samples->scripted_input = (uint16)0xC000;
    return 1;
}

static uint32 training_guard_attacks(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    ACTOR_INPUT_SAMPLES *samples = &actor_input_state.samples[(uint32)(actor - actor_identity)];
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 flags, input;
    sint32 frame;

    FUNCTION_MARKER(0x800B85CC, "SLUS_004.02-BNS-logical-01");
    ACTOR_MOTION_PLAYBACK *motion_playback_opponent = &actor_motion.playback[(uint32)(opponent - actor_identity)];
    flags = motion_playback_opponent->attack_mask;
    if (!(flags & 0x18))
        return 0;
    animation = actor_motion_animation_rec(&motion_playback_opponent->animation);
    frame = (sint16)motion_playback_opponent->frame;
    if ((sint32)animation_record_field(animation, attack_last_frame) < frame)
        return 0;
    input = flags & 0x10 ? 0x8000 : 0xC000;
    samples->scripted_input = (uint16)input;
    return 1;
}

static uint32 training_apply_opponent_behavior(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 behavior)
{
    uint32 active, result;

    FUNCTION_MARKER(0x800B81A8, "SLUS_004.02-BNS-logical-01");
    const ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    if ((sint16)actor->motion_character == 18)
        return 18;
    if (behavior == 6 || behavior == 7)
    {
        active = motion_control_actor->alternate_pose;
        combat_actor->guard_enabled = (uint8)0;
        if (active)
        {
            if (behavior == 6)
                return training_apply_forward_pose_input(actor);
            return training_apply_backward_pose_input(actor);
        }
        return training_update_transition_input(actor);
    }
    result = training_update_transition_input(actor);
    if (!result)
        return behavior < 8;
    if (behavior >= 8)
    {
        combat_actor->guard_enabled = (uint8)0;
        return 0x800B0000;
    }
    switch (behavior)
    {
        case 1:
            result = training_hold_input_until_default_action(actor);
            break;
        case 2:
            result = training_guard_attack_mask_10(actor, opponent);
            break;
        case 3:
            result = training_guard_attack_mask_08(actor, opponent);
            break;
        case 4:
            result = training_guard_attacks(actor, opponent);
            break;
        case 5:
            combat_actor->guard_enabled = (uint8)1;
            return 1;
        default:
            result = 0x800B82C4;
            break;
    }
    combat_actor->guard_enabled = (uint8)0;
    return result;
}

static void training_update_actor_control(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    uint32 side;
    TRAINING_CONTROL *control;
    sint32 mode, behavior;

    FUNCTION_MARKER(0x800B4168, "SLUS_004.02-BNS-logical-01");
    ACTOR_COMBAT_STATE *combat_opponent = &actor_combat[(uint32)(opponent - actor_identity)];
    ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    combat_actor->guard_enabled = (uint8)1;
    side = (uint32)(actor - actor_identity);
    combat_actor->ai_enabled = (uint8)0;
    control = &training_control;
    actor_input_state.mode[side] = (1);
    mode = (sint8)control->menu_mode;
    if (mode == 1)
    {
        control->opponent_control = (uint8)2;
    }
    else if (mode == 0)
    {
        control->opponent_control = (uint8)((sint8)control->opponent_behavior == 8 ? 0 : 1);
    }
    else if (mode == 2)
    {
        control->opponent_control = (uint8)1;
        training_control.opponent_behavior = (uint8)0;
    }
    control = &training_control;
    mode = (sint8)control->opponent_control;
    switch (mode)
    {
        case 0:
            side = (uint32)(opponent - actor_identity);
            combat_opponent->guard_enabled = (uint8)1;
            combat_opponent->ai_enabled = (uint8)0;
            actor_input_state.mode[side] = (1);
            break;
        case 1:
            side = (uint32)(opponent - actor_identity);
            combat_opponent->guard_enabled = (uint8)0;
            combat_opponent->ai_enabled = (uint8)0;
            actor_input_state.mode[side] = (2);
            control = &training_control;
            behavior = (sint8)control->opponent_behavior;
            training_apply_opponent_behavior(opponent, actor, behavior);
            break;
        case 2:
            side = (uint32)(opponent - actor_identity);
            combat_opponent->guard_enabled = (uint8)0;
            combat_opponent->ai_enabled = (uint8)1;
            actor_input_state.mode[side] = (1);
            break;
        default:
            break;
    }
}

static uint32 training_check_playback_action(const ACTOR_IDENTITY *actor)
{
    ACTOR_INPUT_SAMPLES *samples = &actor_input_state.samples[(uint32)(actor - actor_identity)];
    uint32 sel;
    sint32 action;

    FUNCTION_MARKER(0x800B837C, "SLUS_004.02-BNS-logical-01");
    const ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(actor - actor_identity)];
    const ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    const ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(actor - actor_identity)];
    if ((sint16)transform_actor->facing[0].quadrant)
    {
        sel = actor_motion_animation_identity(&transition_actor->animation);
        samples->scripted_input = (uint16)(sel ? 0 : 0x8000);
        return 0;
    }
    sel = actor_motion_primary_defeat_action();
    action = (sint16)motion_control_actor->action;
    if (action == (sint16)(uint16)sel || action == 3 || action == 4 || action == 5 || action == (sint32)(animation_record_field(actor_motion_animation_view(&motion_playback_actor->animation), action_id)))
    {
        samples->scripted_input = (uint16)0;
        return 1;
    }
    return 0;
}

static void training_update_playback(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    ACTOR_INPUT_SAMPLES *samples = &actor_input_state.samples[(uint32)(actor - actor_identity)];
    uint32 val, buttons, row, animation;
    const ACTOR_IDENTITY *cur, *other;
    TRAINING_CONTROL *control;
    TRAINING_STATS *rec;
    uint32 point, scr, amount;
    TRAINING_HIT_MESSAGE *message;
    sint32 mode, counter, prev, delta, first_damage;
    SVECTOR origin = {0};

    const ACTOR_HIT_RESULT *hit_result;
    FUNCTION_MARKER(0x800B3328, "SLUS_004.02-BNS-logical-01");
    const ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_opponent = &actor_combat[(uint32)(opponent - actor_identity)];
    training_update_actor_control(actor, opponent);
    control = &training_control;
    if (!control->playback_enabled)
    {
        control->playback_buttons = (uint8)15;
        training_control.playback_input_mode = (uint8)0;
        training_control.command_ui_state = (uint8)1;
        training_control.command_ui_ticks = (uint8)0;
        if (training_check_rec_idle(((sint8)(training_control.playback_actor))))
            training_clear_recorded_commands(((sint8)(training_control.playback_actor)));
        training_rec_command_input(((sint8)(training_control.playback_actor)));
    }
    else
    {
        switch ((sint8)control->playback_state)
        {
            case 0:
                control = &training_control;
                mode = (sint8)control->menu_mode;
                if (mode == 2)
                {
                    control->playback_input_mode = (uint8)1;
                    training_rewind_command_playback(((sint8)(training_control.playback_actor)));
                    training_prepare_action_sequence(&training_control);
                    control = &training_control;
                    val = training_load_command_sequence((uint32)(sint8)(control->playback_actor), (uint32)(sint8)(control->playback_sequence));
                    training_control.playback_buttons = (uint8)val;
                    if (!(val & 0xFF))
                        training_control.playback_buttons = (uint8)15;
                    training_control.playback_state = (uint8)1;
                }
                else if (!mode && control->playback_enabled)
                    control->playback_state = (uint8)1;
                break;
            case 1:
                control = &training_control;
                val = control->command_ui_ticks;
                if (val)
                    control->command_ui_ticks = (uint8)(val - 1);
                else
                {
                    control->command_ui_ticks = (uint8)0;
                    training_control.command_ui_state = (uint8)2;
                }
                control = &training_control;
                mode = (sint8)control->menu_mode;
                if (mode == 2 && training_get_sequence_count(control))
                {
                    control = &training_control;
                    if (training_input.pressed & 0x100)
                    {
                        val = (sint8)control->playback_actor;
                        actor_clear_input(&actor_identity[val]);
                        actor_set_input_mode(((sint8)(training_control.playback_actor)), 2);
                        training_control.command_ui_state = (uint8)4;
                        training_control.playback_input_mode = (uint8)((uint32)mode);
                        training_control.playback_state = (uint8)4;
                        break;
                    }
                }
                else
                    control = &training_control;
                if ((sint8)control->menu_mode || !control->playback_enabled)
                    break;
                if (!(training_input.pressed & 0x100) && !control->rec_trigger)
                    break;
                buttons = training_input.held;
                if (buttons & 0x4000)
                {
                    training_clear_recorded_commands(((sint8)(control->playback_actor)));
                    training_control.playback_input_mode = (uint8)2;
                    training_control.command_ui_state = (uint8)1;
                    training_control.playback_state = (uint8)2;
                    break;
                }
                if (buttons & 0xA000)
                    control->rec_trigger = (uint8)1;
                val = (sint8)training_control.playback_actor;
                actor_clear_input(&actor_identity[val]);
                training_rewind_command_playback(((sint8)(training_control.playback_actor)));
                actor_set_input_mode(((sint8)(training_control.playback_actor)), 2);
                training_control.playback_input_mode = (uint8)2;
                training_control.command_ui_state = (uint8)1;
                training_control.playback_state = (uint8)6;
                break;
            case 2:
                control = &training_control;
                if (!(training_input.mapped_pressed & 0xF0FF))
                    break;
                control->playback_state = (uint8)(control->playback_state + 1);
                /* Fall through */
            case 3:
                training_rec_command_input(((sint8)(training_control.playback_actor)));
                control = &training_control;
                if (!(training_input.pressed & 0x100) && training_recorded_command_pos(((sint8)(control->playback_actor))) != 49)
                    break;
                training_finish_command_recording(((sint8)(training_control.playback_actor)));
                training_control.playback_state = (uint8)1;
                break;
            case 4:
                val = (sint8)training_control.playback_actor;
                if (!training_update_transition_input(&actor_identity[val]))
                    break;
                val = (sint8)training_control.playback_actor;
                if (training_check_playback_action(&actor_identity[val]))
                    training_control.playback_state = (uint8)5;
                break;
            case 5:
                if (!training_apply_command_playback(((sint8)(training_control.playback_actor))))
                {
                    training_control.command_ui_ticks = (uint8)96;
                    training_control.command_ui_state = (uint8)3;
                    training_control.playback_state = (uint8)0;
                    break;
                }
                if (training_check_playback_transition(&training_control))
                {
                    training_control.command_ui_state = (uint8)2;
                    training_control.playback_state = (uint8)0;
                    break;
                }
                training_capture_action_history(((sint8)(training_control.playback_actor)));
                break;
            case 6:
                if (!training_apply_command_playback(((sint8)(training_control.playback_actor))))
                    training_control.playback_state = (uint8)7;
                else
                    training_capture_action_history(((sint8)(training_control.playback_actor)));
                break;
            case 7:
                val = actor_motion_primary_defeat_action();
                counter = (sint16)motion_control_actor->action;
                if (counter == (sint16)(uint16)val || counter == (sint32)(animation_record_field(actor_motion_animation_view(&motion_playback_actor->animation), action_id)))
                {
                    training_control.playback_input_mode = (uint8)1;
                    training_control.playback_state = (uint8)0;
                    control = &training_control;
                    if (training_input.held & 0x100)
                        control->rec_trigger = (uint8)0;
                }
                else
                    training_capture_action_history(((sint8)(training_control.playback_actor)));
                break;
            case 9:
                if (!(animation_record_field(actor_motion_animation_view(&motion_playback_actor->animation), attack_first_frame)) || (sint16)motion_control_actor->prev_action == 3)
                    training_control.playback_state = (uint8)0;
                break;
        }
    }
    control = &training_control;
    val = samples->scripted_input;
    buttons = training_input.actor_prev_held;
    training_input.actor_pressed = (uint16)(val & (val ^ buttons));
    val = samples->scripted_input;
    amount = control->playback_input_mode;
    training_input.actor_prev_held = (uint16)val;
    if (amount && ((sint8)control->menu_mode || !control->playback_enabled))
        training_play_button_cues(actor->side, (uint32)(sint16)training_input.actor_pressed);
    control = &training_control;
    val = control->force_hit_enabled != 0;
    round_state.training_hit_override[(uint32)opponent->side] = (val);
    cur = actor;
    for (row = 0; row < 2; ++row)
    {
        val = training_pair_is_busy(actor, opponent);
        control = &training_control;
        control->actor_busy[(uint32)(sint16)actor_identity[(uint32)(cur - actor_identity)].side] = (uint8)val;
        cur = opponent;
    }
    cur = actor;
    other = opponent;
    for (row = 0; row < 2; ++row)
    {
        val = (sint16)actor_identity[(uint32)(cur - actor_identity)].side;
        rec = &training_stats[val];
        counter = (sint16)actor_combat[(uint32)(cur - actor_identity)].event_damage;
        hit_result = actor_contact_state.sel_result[(uint32)(cur - actor_identity)];
        if (counter)
            rec->damage_frames = (uint16)(rec->damage_frames + 1);
        if (actor_combat[(uint32)(other - actor_identity)].animation_committed)
            rec->damage_frames = (uint16)0;
        if ((sint16)actor_motion.playback[(uint32)(other - actor_identity)].mode <= 0)
            rec->prev_peer_state = (uint8)0;
        if (actor_combat[(uint32)(other - actor_identity)].animation_committed)
        {
            rec->prev_chain = (rec->chain);
            ACTOR_ANIMATION_REFERENCE chain_src = actor_motion.playback[(uint32)(other - actor_identity)].animation;
            animation = actor_motion_animation_identity(&actor_motion.playback[(uint32)(other - actor_identity)].animation);
            const ACTOR_ANIMATION_RECORD_WIRE *chain_wire = animation_resource_rec_view(animation_resource_payload_input(&chain_src, animation));
            rec->chain = (uint8)(((chain_wire ? chain_wire->flags : (uint32)animation_record_field(actor_motion_animation_view(&(ACTOR_ANIMATION_REFERENCE){{animation}}), flags)) >> 13) & 1);
            counter = (sint16)actor_identity[(uint32)(other - actor_identity)].motion_character;
            if (counter == 4)
            {
                mode = (sint16)actor_motion.control[(uint32)(other - actor_identity)].action;
                if (mode == 0x12D || mode == 0x131 || mode == 0x136 || mode == 0x484)
                    rec->chain = (uint8)1;
                counter = (sint16)actor_identity[(uint32)(other - actor_identity)].motion_character;
            }
            if (counter == 7 && (uint32)(actor_motion.control[(uint32)(other - actor_identity)].action - 0x5A1) < 3)
                rec->chain = (uint8)1;
            if ((sint16)actor_identity[(uint32)(other - actor_identity)].motion_character == 12 && (uint32)(actor_motion.control[(uint32)(other - actor_identity)].action - 0x832) < 3)
                rec->chain = (uint8)1;
        }
        buttons = actor_combat[(uint32)(cur - actor_identity)].hit;
        if (buttons || (sint16)actor_combat[(uint32)(cur - actor_identity)].event_damage)
        {
            if ((sint16)actor_motion.playback[(uint32)(cur - actor_identity)].mode < 0)
            {
                if ((sint16)actor_combat[(uint32)(cur - actor_identity)].event_damage)
                {
                    if ((sint8)rec->prev_peer_state != (sint16)actor_motion.playback[(uint32)(other - actor_identity)].mode)
                    {
                        if ((sint16)actor_identity[(uint32)(other - actor_identity)].motion_character != 3 || (sint16)actor_motion.control[(uint32)(other - actor_identity)].action != 0xB82)
                            rec->hits = (uint8)(rec->hits + 1);
                        rec->prev_peer_state = ((uint8)actor_motion.playback[(uint32)(other - actor_identity)].mode);
                    }
                }
                else if (buttons)
                    rec->hits = (uint8)(rec->hits + 1);
            }
            else if (actor_motion.playback[(uint32)(cur - actor_identity)].motion_ticks || (rec->chain && rec->prev_chain))
                rec->hits = (uint8)(rec->hits + 1);
            else
                rec->hits = (uint8)1;
        }
        else if (rec->chain && rec->prev_chain)
        {
            if (actor_combat[(uint32)(other - actor_identity)].attack_missed)
                rec->hits = (uint8)0;
        }
        else if (!actor_motion.control[(uint32)(cur - actor_identity)].reaction_active && !actor_motion.playback[(uint32)(cur - actor_identity)].motion_ticks)
            rec->hits = (uint8)0;
        if ((sint8)rec->hits >= 100)
        {
            rec->hits = (uint8)0;
            rec->show_ticks = (uint16)90;
        }
        counter = (sint8)rec->hits;
        prev = (sint8)rec->prev_hits;
        val = rec->hits;
        rec->added_hits = (uint8)0;
        rec->ended_hits = (uint8)0;
        if (counter != prev)
        {
            if (prev < counter)
            {
                rec->added_hits = (uint8)val;
                rec->shown_hits = (uint8)val;
            }
            if (!(sint8)rec->hits)
                rec->ended_hits = (rec->prev_hits);
        }
        if ((sint8)rec->hits >= 2)
        {
            if ((sint8)rec->added_hits)
                rec->show_ticks = (uint16)90;
        }
        if ((sint8)rec->hits < 2 && (sint16)rec->damage_frames >= 2)
            rec->show_ticks = (uint16)90;
        counter = (sint16)rec->show_ticks;
        val = rec->show_ticks;
        if (counter > 0)
            rec->show_ticks = (uint16)(val - 1);
        rec->prev_hits = (rec->hits);
        if (actor_combat[(uint32)(cur - actor_identity)].hit)
        {
            rec->hit_flag_d3 = (uint8)(actor_combat[(uint32)(cur - actor_identity)].counter_hit != 0);
            rec->hit_flag_d4 = (uint8)(actor_combat[(uint32)(cur - actor_identity)].range_hit != 0);
        }
        if ((sint16)actor_motion.playback[(uint32)(cur - actor_identity)].mode < 0)
        {
            rec->hit_flag_d3 = (uint8)0;
            rec->hit_flag_d4 = (uint8)0;
        }
        if (actor_combat[(uint32)(cur - actor_identity)].contact_pending || actor_combat[(uint32)(cur - actor_identity)].hit || (sint16)actor_combat[(uint32)(cur - actor_identity)].event_damage)
        {
            delta = (sint16)actor_combat[(uint32)(cur - actor_identity)].event_damage;
            first_damage = delta;
            if (!delta)
            {
                first_damage = 0;
                if (actor_combat[(uint32)(cur - actor_identity)].hit)
                {
                    first_damage = (sint16)hit_result->base_damage;
                    delta = (sint16)hit_result->damage;
                }
            }
            counter = (sint8)rec->hits;
            rec->base_damage = (uint16)((uint32)first_damage);
            rec->hit_damage = (uint16)((uint32)delta);
            if (counter < 2 && (sint16)rec->damage_frames < 2)
                rec->combo_damage = delta;
            else
            {
                val = rec->combo_damage + (uint32)delta;
                rec->combo_damage = val;
                rec->shown_damage = val;
            }
            if ((sint32)rec->combo_damage >= 1000)
            {
                rec->combo_damage = 0;
                rec->shown_damage = 999;
            }
            if ((sint32)rec->combo_damage < -999)
            {
                rec->combo_damage = 0;
                rec->shown_damage = (uint32)-999;
            }
            delta = (sint16)actor_combat[(uint32)(cur - actor_identity)].event_damage;
            if (delta <= 0)
                delta = (sint16)hit_result->damage;
        }
        else
            delta = (sint16)hit_result->damage;
        rec->total_damage = rec->total_damage + (uint32)delta;
        cur = opponent;
        other = actor;
    }
    message = training_hit_messages.entries;
    for (row = 0; row < 4; ++row)
    {
        val = message->ticks - 1;
        message->ticks = (uint16)val;
        if ((sint16)(uint16)val < 0)
            message->ticks = 0;
        ++message;
    }
    if (!combat_opponent->hit)
        return;
    control = &training_control;
    training_hit_messages.head = (uint8)(training_hit_messages.head + 1);
    control = &training_control;
    if (training_hit_messages.head >= 4)
        training_hit_messages.head = 0;
    control = &training_control;
    ACTOR_ANIMATION_REFERENCE script_src = motion_playback_actor->animation;
    animation = actor_motion_animation_identity(&motion_playback_actor->animation);
    val = training_hit_messages.head;
    const ACTOR_ANIMATION_RECORD_WIRE *script_wire = animation_resource_rec_view(animation_resource_payload_input(&script_src, animation));
    animation = script_wire ? script_wire->special_script : (uint32)animation_record_field(actor_motion_animation_view(&(ACTOR_ANIMATION_REFERENCE){{animation}}), special_script);
    message = &training_hit_messages.entries[val];
    const uint8 *script_header = actor_motion_script_view(animation_resource_payload_input(&motion_playback_actor->animation, animation), 1);
    XASSERT(script_header != NULL);
    if (script_header[0] >= 24)
    {
        hit_result = actor_contact_state.sel_result[(uint32)(opponent - actor_identity)];
        point = actor_contact_hit_bones[hit_result->part];
        const ACTOR_POSE_MATRIX *pose_point = &actor_pose_hierarchy[(uint32)(opponent - actor_identity)].node[point].world;
        camera_apply_gte_origin(pose_point->word[5], pose_point->word[6], pose_point->word[7]);
        hd_ui_anchor_project(&training_hit_anchors[message - training_hit_messages.entries], &camera_state.matrix.data, &(VECTOR){(sint32)pose_point->word[5], (sint32)pose_point->word[6], (sint32)pose_point->word[7]});
    }
    else
    {
        const ACTOR_CONTACT_VECTOR *end = &actor_contact_state.seg[(uint32)(actor - actor_identity)][0].p[1];
        camera_apply_gte_origin(end->x, (uint32)end->y, (uint32)end->z);
        hd_ui_anchor_project(&training_hit_anchors[message - training_hit_messages.entries], &camera_state.matrix.data, &(VECTOR){end->x, end->y, end->z});
    }
    geometry_project_point_quarter_depth(&origin, &scr);
    val = motion_playback_actor->attack_mask;
    message->y = (uint16)(scr >> 16);
    message->x = (uint16)scr;
    message->ticks = 60;
    message->action = (uint16)val;
}

static const uint8 training_combo_number_format[11] = "%H%V%f%c%d";

static const uint8 training_combo_label[14] = "%H%V%f%cCOMBO";

static const uint8 training_damage_label[15] = "%H%V%f%cDAMAGE";

static const uint16 training_dir_icons[9][2] = {
    {57384, 0},
    {57424, 2},
    {57404, 3},
    {57444, 1},
    {57404, 1},
    {57424, 0},
    {57404, 0},
    {57444, 0},
    {57404, 2},
};

static const uint32 training_hit_icon_texs[3] = {2142683296, 2142687392, 2142691488};

static void training_draw_combo_damage(sint32 hits, uint32 amount)
{
    uint32 x, mag;

    FUNCTION_MARKER(0x800B691C, "SLUS_004.02-BNS-logical-01");
    if (hits)
    {
        text_render_native(training_combo_number_format, 12, 136, 1, 6, (uint32)hits);
        x = hits < 10 ? 32 : 42;
        text_render_native(training_combo_label, x, 136, 1, 5);
    }
    text_render_native(training_combo_number_format, 22, 166, 1, 6, amount);
    mag = (sint32)amount < 0 ? 0 - amount : amount;
    if ((sint32)mag < 100)
        x = (sint32)mag < 10 ? 42 : 53;
    else
        x = 64;
    if ((sint32)amount < 0)
        x += 13;
    text_render_native(training_damage_label, x, 176, 0, 7);
}

static void training_draw_hit_icon(sint32 x, sint32 y, uint32 kind)
{
    uint32 *ordering_entry;
    uint32 packet, packed, tex, background;

    FUNCTION_MARKER(0x800B6F70, "SLUS_004.02-BNS-logical-01");
    ordering_entry = graphics_ui_ordering_entry(0);
    if (frame_clock.catch_up_frame)
        return;
    if (kind == 3)
    {
        ordering_entry += 2;
        packed = (((uint32)x - 6) & 0xFFFF) | (((uint32)y - 24) << 16);
        packet = work_memory.packet_cursor;
        packet = graphics_append_native_four_word_packet(ordering_entry, packet, 0x65000000, packed, 0x30000C, 0x7FF6C090);
        background = 0x7FF7C0D0;
    }
    else
    {
        ordering_entry += 1;
        packed = (((uint32)x - 24) & 0xFFFF) | (((uint32)y - 8) << 16);
        packet = work_memory.packet_cursor;
        tex = training_hit_icon_texs[kind];
        packet = graphics_append_native_four_word_packet(ordering_entry, packet, 0x65000000, packed, 0x100030, tex);
        background = 0x7FB7C0D0;
    }
    work_memory.packet_cursor = packet;
    packed = (((uint32)x - 24) & 0xFFFF) | (((uint32)y - 24) << 16);
    packet = work_memory.packet_cursor;
    packet = graphics_append_native_four_word_packet(ordering_entry, packet, 0x65000000, packed, 0x300030, background);
    work_memory.packet_cursor = packet;
    packet = graphics_append_native_draw_mode(ordering_entry, packet, 31);
    work_memory.packet_cursor = packet;
}

void training_draw_dir_icon(uint32 x, uint32 y, uint32 input, uint32 color)
{
    uint32 packet, sel, uv, flags, first, second, third, fourth, pal, pos, tag;

    ACTOR_RESOURCE_INPUT ordering;
    POLY_FT4 *poly;
    uint32 *ordering_header;

    FUNCTION_MARKER(0x800B6D18, "SLUS_004.02-BNS-logical-01");
    packet = work_memory.packet_cursor;
    ordering = work_memory.ui_ordering;
    if (frame_clock.catch_up_frame)
        return;
    switch (input & 0xF000)
    {
        case 0x1000:
            sel = 1;
            break;
        case 0x3000:
            sel = 2;
            break;
        case 0x2000:
            sel = 3;
            break;
        case 0x6000:
            sel = 4;
            break;
        case 0x4000:
            sel = 5;
            break;
        case 0xC000:
            sel = 6;
            break;
        case 0x8000:
            sel = 7;
            break;
        case 0x9000:
            sel = 8;
            break;
        default:
            sel = 0;
            break;
    }
    poly = (POLY_FT4 *)ui_packet_view(packet, sizeof(*poly));
    uv = training_dir_icons[sel][0];
    flags = training_dir_icons[sel][1];
    poly->rgbc.rgbc = 0x2D000000;
    poly->p[1].uv_attr = uv + 19;
    poly->p[0].uv_attr = uv;
    poly->p[2].uv_attr = uv + 0x1F00;
    poly->p[3].uv_attr = uv + 0x1F13;
    if (flags & 1)
    {
        first = poly->p[0].uv_attr;
        second = poly->p[1].uv_attr;
        third = poly->p[3].uv_attr;
        poly->p[1].uv_attr = first;
        fourth = poly->p[2].uv_attr;
        poly->p[0].uv_attr = second;
        poly->p[2].uv_attr = third;
        poly->p[3].uv_attr = fourth;
    }
    if (flags & 2)
    {
        first = poly->p[0].uv_attr;
        second = poly->p[2].uv_attr;
        third = poly->p[3].uv_attr;
        poly->p[2].uv_attr = first;
        fourth = poly->p[1].uv_attr;
        poly->p[0].uv_attr = second;
        poly->p[1].uv_attr = third;
        poly->p[3].uv_attr = fourth;
    }
    pal = color == 1 ? 0x7FB30000 : color == 2 ? 0x7FB40000 : color == 3 ? 0x7FB50000 : 0x7FB20000;
    uv = poly->p[0].uv_attr;
    poly->p[0].uv_attr = uv | pal;
    pos = (y << 16) | x;
    poly->p[1].xy.xy = pos + 19;
    poly->p[2].xy.xy = pos + 0x1F0000;
    poly->p[0].xy.xy = pos;
    poly->p[3].xy.xy = pos + 0x1F0013;
    poly->p[1].uv_attr = poly->p[1].uv_attr | 0x60000;
    ordering_header = graphics_ordering_tag(ordering, 12);
    tag = *ordering_header;
    poly->tag = (tag & 0xFFFFFF) | 0x09000000;
    tag = *ordering_header;
    *ordering_header = ui_packet_link(packet, poly) | (tag & 0xFF000000);
    hd_capture_ui_polygon(poly, sizeof(*poly), 4, (uint32[]){poly->rgbc.rgbc, poly->rgbc.rgbc, poly->rgbc.rgbc, poly->rgbc.rgbc}, (uint32[]){poly->p[0].xy.xy, poly->p[1].xy.xy, poly->p[2].xy.xy, poly->p[3].xy.xy}, (uint32[]){poly->p[0].uv_attr, poly->p[1].uv_attr, poly->p[2].uv_attr, poly->p[3].uv_attr}, poly->p[1].attr, poly->p[0].attr);
    work_memory.packet_cursor = packet + sizeof(*poly);
}

void training_draw_button_icon(uint32 x, uint32 y, uint32 input, uint32 color)
{
    uint32 *ordering_entry;
    uint32 packet, buttons, tex, pos;

    FUNCTION_MARKER(0x800B6BE0, "SLUS_004.02-BNS-logical-01");
    ordering_entry = graphics_ui_ordering_entry(12);
    packet = work_memory.packet_cursor;
    if (frame_clock.catch_up_frame)
        return;
    buttons = (input & 0x80) != 0;
    if (input & 0x10)
        buttons |= 2;
    if (input & 0x40)
        buttons |= 4;
    if (input & 0x20)
        buttons |= 8;
    tex = (((buttons & 0x18) << 3) | 0x7F00 | (buttons & 7) | 0x30) << 16;
    tex |= 0xE000;
    pos = (x & 0xFFFF) | (y << 16);
    packet = graphics_append_native_four_word_packet(ordering_entry, packet, 0x65000000, pos, 0x200014, tex);
    tex = ((color != 0 ? 0x7FB1 : 0x7FB0) << 16) | 0xE014;
    packet = graphics_append_native_four_word_packet(ordering_entry, packet, 0x65000000, pos, 0x200014, tex);
    packet = graphics_append_native_draw_mode(ordering_entry, packet, 6);
    work_memory.packet_cursor = packet;
}

static void training_draw_status(void)
{
    uint32 color, cur, other, amount, shown, x, y, kind, row;
    const uint8 *status_text;
    TRAINING_CONTROL *control;
    TRAINING_HIT_MESSAGE *entry;
    TRAINING_STATS *actor_stats, *stats;
    sint32 state, hits, damage, total, percentage, cursor, action;

    FUNCTION_MARKER(0x800B6248, "SLUS_004.02-BNS-logical-01");
    if (round_state.pause.training_entry)
        return;
    control = &training_control;
    if (control->playback_enabled && ((sint8)(control->menu_mode) != 2 || training_get_sequence_count(control)))
    {
        control = &training_control;
        state = (sint8)(control->playback_state);
        status_text = NULL;
        color = 1;
        switch (state)
        {
            case 1:
                if ((sint8)(training_control.menu_mode) == 2)
                {
                    status_text = training_text_800b08a8;
                }
                else
                {
                    training_draw_symbol_caption(2, 9, 379, 7);
                    status_text = training_text_800b08bc;
                    color = 5;
                }
                break;
            case 2:
                status_text = training_text_800b08c4;
                break;
            case 3:
                status_text = training_text_800b08e0;
                color = 2;
                break;
            case 5:
                status_text = training_text_800b08f8;
                color = 5;
                break;
            case 8:
                status_text = training_text_800b0904;
                color = 6;
                break;
        }
        if (status_text)
            text_render_native(status_text, color, 1, 21);
    }
    else
    {
        control = &training_control;
        if (!control->paused && (sint8)(control->auto_replay_mode) == 4 && !(sint8)(control->menu_mode))
            text_render_native(training_text_800b0918, 1, 1, 21);
    }
    control = &training_control;
    if (control->stats_enabled && !control->paused)
    {
        cur = control->primary_actor;
        other = control->secondary_actor;
        actor_stats = &training_stats[cur];
        stats = &training_stats[other];
        damage = (sint16)stats->hit_damage;
        total = (sint16)stats->base_damage;
        amount = actor_stats->total_damage;
        text_render_native(training_text_800b0930, 1, 23, 3, amount);
        amount = stats->total_damage;
        text_render_native(training_text_800b0930, 1, 1, 3, amount);
        hits = (sint8)stats->shown_hits;
        shown = 0;
        if (hits >= 2 && (sint16)stats->show_ticks)
        {
            amount = stats->shown_damage;
            if ((sint32)amount > 0)
            {
                training_draw_combo_damage(hits, amount);
                shown = 1;
            }
        }
        if (!shown && (sint16)stats->damage_frames >= 2)
            training_draw_combo_damage(0, stats->shown_damage);
        color = total < damage ? 7 : damage < total ? 3 : 6;
        percentage = 0;
        if (total && damage)
            percentage = damage * 100 / total;
        text_render_native(training_text_800b0944, color, 1, 4, damage, percentage);
        if (stats->hit_flag_d3)
            text_render_native(training_text_800b095c, 2, 1, 5);
        if (stats->hit_flag_d4)
            text_render_native(training_text_800b096c, 5, 1, 6);
        cursor = training_hit_messages.head;
        for (row = 0; row < 4; ++row, --cursor)
        {
            if (cursor < 0)
                cursor = 3;
            entry = &training_hit_messages.entries[(uint32)cursor];
            if (!(sint16)entry->ticks)
                continue;
            x = entry->x;
            action = (sint16)entry->action;
            y = entry->y;
            kind = 0;
            switch (action)
            {
                case 0x10F:
                    kind = 2;
                    break;
                case 0x217:
                case 0x31F:
                case 0x51F:
                    kind = 1;
                    break;
                case 0x607:
                case 0x706:
                    kind = 3;
                    break;
                case 0x800:
                    continue;
            }
            hd_ui_text_offset(training_hit_anchors[cursor].x - (sint16)x, training_hit_anchors[cursor].y - (sint16)y, 0.0f);
            training_draw_hit_icon((sint16)(uint16)x, (sint16)(uint16)y, kind);
            hd_ui_text_offset(0.0f, 0.0f, 0.0f);
        }
    }
    control = &training_control;
    if (control->command_history_enabled)
        training_draw_command_history(control);
}

static uint32 training_resume(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    uint32 first, second;
    TRAINING_CONTROL *control;
    sint32 mode;

    FUNCTION_MARKER(0x800B26E4, "SLUS_004.02-BNS-logical-01");
    training_update_actor_control(actor, opponent);
    control = &training_control;
    if ((sint8)control->opponent_control == 2)
    {
        first = (sint8)control->opponent_move_category;
        second = (sint8)control->opponent_move_variant;
        actor_ai_reset_actor(opponent, first, second, 0xFFFFFFFF);
    }
    training_control.rec_trigger = (uint8)0;
    control = &training_control;
    mode = (sint8)control->menu_mode;
    switch (mode)
    {
        case 0:
            if ((training_input.held & 0x2F) == 0x2F && (sint8)control->auto_replay_mode != 4)
                control->playback_enabled = (uint8)1;
            else
                training_control.playback_enabled = (uint8)0;
            training_clear_recorded_commands(training_control.primary_actor);
            training_rewind_command_playback(training_control.primary_actor);
            break;
        case 1:
            control->force_hit_enabled = (uint8)0;
            training_control.playback_enabled = (uint8)0;
            training_clear_recorded_commands(training_control.primary_actor);
            break;
        case 2:
            control->force_hit_enabled = (uint8)0;
            training_control.playback_enabled = (uint8)1;
            training_control.command_history_enabled = (uint8)1;
            training_clear_recorded_commands(((sint8)(training_control.playback_actor)));
            training_rewind_command_playback(((sint8)(training_control.playback_actor)));
            training_load_command_sequence(((sint8)(training_control.playback_actor)), 0);
            break;
        default:
            break;
    }
    return stage_scene_request_overlay();
}

static sint32 training_step_menu_val(uint32 val, sint32 maximum)
{
    uint32 buttons;
    sint32 sel;

    FUNCTION_MARKER(0x800B468C, "SLUS_004.02-BNS-logical-01");
    buttons = training_input.repeated;
    if (buttons & 0x4000)
    {
        ++val;
        sound_play_effect(0, 0x546C, 0);
    }
    else if (buttons & 0x1000)
    {
        --val;
        sound_play_effect(0, 0x546C, 0);
    }
    sel = (sint8)(uint8)val;
    if (sel < 0)
        val = maximum;
    else if (maximum < sel)
        val = 0;
    return (sint8)(uint8)val;
}

uint32 training_update(void)
{
    uint32 first_idx, second_idx, return_entry;
    const ACTOR_IDENTITY *actor, *opponent;
    TRAINING_CONTROL *control;
    TRAINING_CONTROL *other_control;
    uint32 idx, val, frozen, paused, prev_pause;
    uint32 row;
    ACTOR_RENDER_TINT *tint;
    TRAINING_HIT_MESSAGE *message;

    FUNCTION_MARKER(0x800B2BA4, "SLUS_004.02-BNS-logical-01");
    first_idx = match_control.primary_player;
    second_idx = match_control.secondary_player;
    control = &training_control;
    match_control.hud_enabled = (uint16)0;
    control->primary_actor = (uint8)first_idx;
    control = &training_control;
    val = match_control.secondary_player;
    control->secondary_actor = (uint8)val;
    return_entry = 0x800A9228 + second_idx * 6284;
    actor = &actor_identity[first_idx];
    opponent = &actor_identity[second_idx];
    if (!frame_clock.catch_up_frame)
    {
        idx = match_control.primary_player * 2;
        control = &training_control;
        training_input.held = (pad_input.held[(idx) >> 1]);
        training_input.pressed = (pad_input.pressed[(idx) >> 1]);
        training_input.repeated = (pad_input.repeated[(idx) >> 1]);
    }
    else
    {
        control = &training_control;
        training_input.held = (uint16)0;
        training_input.pressed = (uint16)0;
        training_input.repeated = (uint16)0;
    }
    idx = match_control.primary_player * 2;
    control = &training_control;
    training_input.mapped_held = (pad_input.mapped_held[(idx) >> 1]);
    val = pad_input.mapped_pressed[idx >> 1];
    frozen = round_state.replay_state;
    training_input.mapped_pressed = (uint16)val;
    if (!frozen)
    {
        control->paused = ((uint8)round_state.pause.owner);
        if (round_state.pause.training_entry)
        {
            control = &training_control;
            val = round_state.pause.owner;
            training_input.held = (uint16)0;
            training_input.pressed = (uint16)0;
            training_input.repeated = (uint16)0;
            if (val)
            {
                control->entry_pause_ticks = (uint8)(control->entry_pause_ticks - 1);
                control = &training_control;
                if ((sint8)control->entry_pause_ticks < 0)
                {
                    control->entry_pause_ticks = (uint8)0;
                    round_state.pause.training_entry = (0);
                    actor_set_all_input_modes(1);
                    training_clear_recorded_commands(0);
                    training_clear_recorded_commands(1);
                }
            }
        }
        control = &training_control;
        paused = control->paused;
        prev_pause = control->prev_paused;
        if (paused != prev_pause)
        {
            if (paused)
            {
                val = training_input.pressed;
                control->key_config_active = (uint8)0;
                other_control = &training_control;
                training_input.pressed = (uint16)(val & 0xF7FF);
                other_control->playback_state = (uint8)0;
                training_prepare_action_sequence(&training_control);
                actor_set_all_input_modes(1);
                for (row = 0; row < 2; ++row)
                {
                    tint = &actor_render_state.training_tint[row];
                    tint->enabled = 0;
                    tint->b = 0;
                    tint->g = 0;
                    tint->r = 0;
                }
                message = training_hit_messages.entries;
                for (row = 0; row < 4; ++row)
                {
                    message->ticks = 0;
                    ++message;
                }
                training_hit_messages.head = 0;
                training_control.command_ui_ticks = (uint8)0;
                training_control.command_ui_state = (uint8)0;
                training_control.default_settings = (uint8)1;
                training_control.pose_flag = (uint8)0;
                training_control.menu_delay = (uint8)3;
                if (training_control.menu_exit_flag)
                    sound_stop_unreserved_voices(0);
            }
            else
            {
                training_resume(actor, opponent);
            }
        }
        control = &training_control;
        control->prev_paused = (control->paused);
        control = &training_control;
        val = control->menu_delay;
        if (val)
        {
            control->menu_delay = (uint8)(val - 1);
            control = &training_control;
        }
        if (!control->paused)
        {
            training_update_playback(actor, opponent);
        }
        else if (!control->menu_delay && !frame_clock.catch_up_frame)
        {
            if (!control->key_config_active)
                training_draw_panel();
            if (!frame_clock.catch_up_frame)
            {
                if (!training_control.key_config_active)
                    training_draw_settings_page();
                if (!frame_clock.catch_up_frame)
                {
                    if (!training_control.key_config_active)
                        training_update_selection();
                    if (!frame_clock.catch_up_frame)
                        training_draw_menu();
                }
            }
        }
        if (!round_state.replay_state)
            training_draw_status();
    }
    training_update_actor_status(actor, opponent, return_entry);
    training_update_input_tint();
    training_update_auto_replay(opponent, actor, &training_control);
    return training_control.paused;
}

void training_restore_shared_presentation(void)
{
    // preserve the two shared values published by the original training load
    force_ball.shared.settle_ticks = 0x10E20009;
    force_camera.ox = 0x00808021;
}

static void training_prepare_action_sequence(TRAINING_CONTROL *control)
{
    uint32 first, second;

    FUNCTION_MARKER(0x800B8144, "SLUS_004.02-BNS-logical-01");
    first = (sint8)control->playback_actor;
    second = (sint8)control->playback_sequence;
    control->command_flags[1] = (uint8)1;
    control->command_flags[0] = (uint8)0;
    training_load_action_sequence(first, second);
}

static uint32 training_update_input_tint(void)
{
    uint32 result, row;
    ACTOR_RENDER_TINT *tint;
    TRAINING_CONTROL *control;

    FUNCTION_MARKER(0x800B66B8, "SLUS_004.02-BNS-logical-01");
    result = round_state.pause.training_entry;
    if (result)
        return result;
    control = &training_control;
    if (control->paused)
        return 0x800B0000;
    tint = actor_render_state.training_tint;
    for (row = 0; row < 2; ++row)
    {
        control = &training_control;
        if (!(sint8)control->status_enabled)
        {
            tint->enabled = 0;
            tint->r = 0;
            tint->g = 0;
        }
        else if (!control->actor_status[row])
        {
            tint->enabled = 1;
            tint->r = 250;
            tint->g = 0;
        }
        else
        {
            tint->enabled = 1;
            tint->r = 0;
            tint->g = 250;
        }
        tint->b = 0;
        ++tint;
    }
    return 0;
}

uint32 training_get_pose_flag(void)
{
    FUNCTION_MARKER(0x800B42E4, "SLUS_004.02-BNS-logical-01");
    return training_control.pose_flag;
}

static uint32 training_actor_has_command(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 return_entry)
{
    ACTOR_ANIMATION_REFERENCE lookup_reference;
    ACTOR_ANIMATION_REFERENCE command_src;
    uint32 animation, entry, opcode, kind, first_frame;
    sint32 frame;

    FUNCTION_MARKER(0x800B3040, "SLUS_004.02-BNS-logical-01");
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    command_src = motion_playback_actor->animation;
    animation = actor_motion_animation_identity(&motion_playback_actor->animation);
    const ACTOR_ANIMATION_RECORD_WIRE *command_wire = animation_resource_rec_view(animation_resource_payload_input(&command_src, animation));
    entry = command_wire ? command_wire->commands : (uint32)animation_record_field(actor_motion_animation_view(&(ACTOR_ANIMATION_REFERENCE){{animation}}), commands);
    frame = (sint16)motion_playback_actor->frame;
    opcode = actor_input_command_opcode(command_src, entry);
    while (opcode != 0xC000)
    {
        if (opcode == 0xC00D)
        {
            entry = return_entry + 12;
            opcode = actor_input_command_opcode(command_src, entry);
            continue;
        }
        if (opcode == 0xC00C)
        {
            const ACTOR_COMMAND_ROW *expansion = actor_input_command_row(command_src, entry);
            opcode = expansion->animation_key;
            return_entry = entry;
            entry = 0x80017C78 + opcode * 12;
        }
        const ACTOR_COMMAND_ROW *row = actor_input_command_row(command_src, entry);
        if (frame >= (sint32)row->first_frame && (sint32)row->last_frame >= frame && actor_input_match_character(actor, opponent, row->character_filter))
        {
            kind = row->predicate;
            if (kind < 0x45 && (row->input != 16 || kind || row->action != 2))
            {
                kind = row->predicate;
                if (kind - 0x3A < 3 || actor_input_test_command(row, actor, opponent))
                    break;
            }
        }
        entry += 12;
        opcode = actor_input_command_opcode(command_src, entry);
    }
    if (actor_input_command_opcode(command_src, entry) != 0xC000)
        return 1;
    const ACTOR_COMMAND_ROW *tail = actor_input_command_row(command_src, entry);
    first_frame = tail->first_frame;
    frame = (sint16)motion_playback_actor->frame;
    if (frame < (sint32)first_frame)
    {
        if (frame < (sint32)first_frame - 5)
            return actor_input_command_opcode(command_src, entry) != 0xC000;
    }
    else if ((sint32)tail->last_frame < frame)
        return actor_input_command_opcode(command_src, entry) != 0xC000;
    if ((sint16)motion_playback_actor->frame_step <= 0)
        return actor_input_command_opcode(command_src, entry) != 0xC000;
    lookup_reference = actor_get_animation(actor, tail->animation_key);
    animation = actor_motion_animation_identity(&lookup_reference);
    command_wire = animation_resource_rec_view(animation_resource_payload_input(&command_src, animation));
    entry = command_wire ? command_wire->commands : (uint32)animation_record_field(actor_motion_animation_view(&(ACTOR_ANIMATION_REFERENCE){{animation}}), commands);
    opcode = actor_input_command_opcode(command_src, entry);
    while (opcode != 0xC000)
    {
        if (opcode == 0xC00D)
        {
            entry = return_entry + 12;
            opcode = actor_input_command_opcode(command_src, entry);
            continue;
        }
        if (opcode == 0xC00C)
        {
            const ACTOR_COMMAND_ROW *expansion = actor_input_command_row(command_src, entry);
            opcode = expansion->animation_key;
            return_entry = entry;
            entry = 0x80017C78 + opcode * 12;
        }
        const ACTOR_COMMAND_ROW *row = actor_input_command_row(command_src, entry);
        if (row->first_frame <= 1 && row->last_frame >= 1 && actor_input_match_character(actor, opponent, row->character_filter))
        {
            kind = row->predicate;
            if (kind < 0x45 && (row->input != 16 || kind || row->action != 2) && actor_input_test_command(row, actor, opponent))
                break;
        }
        entry += 12;
        opcode = actor_input_command_opcode(command_src, entry);
    }
    return actor_input_command_opcode(command_src, entry) != 0xC000;
}

static void training_update_actor_status(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 return_entry)
{
    uint32 result;
    TRAINING_CONTROL *control;
    uint8 *dst;

    FUNCTION_MARKER(0x800B40E4, "SLUS_004.02-BNS-logical-01");
    control = &training_control;
    if (!(sint8)control->status_enabled)
        return;
    result = training_actor_has_command(actor, opponent, return_entry);
    control = &training_control;
    dst = &control->actor_status[(uint32)actor->side];
    *dst = result;
    result = training_actor_has_command(opponent, actor, return_entry);
    control = &training_control;
    dst = &control->actor_status[(uint32)opponent->side];
    *dst = result;
}

static void training_draw_settings_page(void)
{
    TRAINING_CONTROL *control;
    sint32 mode;

    FUNCTION_MARKER(0x800B5290, "SLUS_004.02-BNS-logical-01");
    control = &training_control;
    if (control->mode_menu_active)
    {
        training_draw_mode_list();
        return;
    }
    mode = (sint8)control->menu_mode;
    if (!mode)
        training_draw_freestyle_settings();
    else if (mode == 1)
        training_draw_cpu_settings();
    else if (mode == 2)
        training_draw_combo_settings();
}

static void training_draw_menu(void)
{
    TRAINING_CONTROL *control;

    FUNCTION_MARKER(0x800B4728, "SLUS_004.02-BNS-logical-01");
    control = &training_control;
    if (control->mode_menu_active)
        training_accept_mode();
    else
        training_update_settings();
}

static void training_draw_panel(void)
{
    uint32 height, inner_xy, inner_size, outer_xy, outer_size;
    TRAINING_CONTROL *control;
    uint32 *ordering_entry;
    uint32 packet, bottom;
    PSX_RECT rect;

    FUNCTION_MARKER(0x800B6764, "SLUS_004.02-BNS-logical-01");
    control = &training_control;
    if (control->mode_menu_active)
    {
        height = 192;
        inner_xy = 0x00280008;
        inner_size = 0x00C000AC;
        outer_xy = 0x00260007;
        outer_size = 0x00C400AE;
    }
    else
    {
        if (control->menu_mode >= 3)
            return;
        height = 316;
        inner_xy = 0x00280040;
        inner_size = 0x013C00F0;
        outer_xy = 0x0026003F;
        outer_size = 0x014000F2;
    }
    ordering_entry = graphics_ui_ordering_entry(0);
    packet = work_memory.packet_cursor;
    packet = graphics_append_native_three_word_packet(ordering_entry, packet, 0x60301000, inner_xy, inner_size);
    ordering_entry = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = packet;
    packet = graphics_append_native_three_word_packet(ordering_entry, packet, 0x60E0E0E0, outer_xy, outer_size);
    work_memory.packet_cursor = packet;
    bottom = height + 42;
    rect.x = ((uint16)render_viewport.x);
    rect.h = ((uint16)(((uint16)render_viewport.y) + ((uint16)render_viewport.h) - bottom));
    rect.w = ((uint16)render_viewport.w);
    rect.y = (sint16)bottom;
    ordering_entry = graphics_game_ordering_entry(work_memory.ordering_table, 2);
    packet = work_memory.packet_cursor;
    packet = graphics_append_native_draw_area(ordering_entry, packet, &rect);
    ordering_entry = graphics_ui_ordering_entry(0);
    work_memory.packet_cursor = packet;
    packet = graphics_append_native_draw_area(ordering_entry, packet, &render_viewport);
    ordering_entry = graphics_game_ordering_tail(work_memory.ordering_table);
    work_memory.packet_cursor = packet;
    packet = graphics_append_native_draw_area(ordering_entry, packet, &rect);
    work_memory.packet_cursor = packet;
}

static void training_update_selection(void)
{
    uint32 val, idx, offset;
    TRAINING_CONTROL *control;
    sint32 prev, mode;

    FUNCTION_MARKER(0x800B44A8, "SLUS_004.02-BNS-logical-01");
    control = &training_control;
    if (!control->mode_menu_active)
    {
        mode = (sint8)control->menu_mode;
        if (mode < 0 || mode > 2)
            return;
        offset = mode;
        val = training_step_menu_val((uint32)(sint8)(control->selection[offset]), 7);
        control = &training_control;
        control->selection[offset] = (uint8)val;
        return;
    }
    prev = (sint8)control->menu_mode;
    val = training_step_menu_val((uint32)prev, 4);
    control = &training_control;
    control->menu_mode = (uint8)val;
    control = &training_control;
    mode = (sint8)control->menu_mode;
    if (mode == prev)
        return;
    switch (mode)
    {
        case 0:
            idx = control->primary_actor;
            val = control->primary_actor;
            control->stats_enabled = (uint8)1;
            control->playback_enabled = (uint8)0;
            control->key_config_active = (uint8)0;
            control->pose_flag = (uint8)0;
            control->playback_sequence = (uint8)0;
            control->playback_actor = (uint8)val;
            training_rewind_command_playback(idx);
            training_clear_recorded_commands(control->primary_actor);
            control->command_ui_state = (uint8)1;
            break;
        case 1:
            idx = control->primary_actor;
            val = control->primary_actor;
            control->force_hit_enabled = (uint8)0;
            control->auto_replay_mode = (uint8)0;
            control->playback_enabled = (uint8)0;
            control->key_config_active = (uint8)0;
            control->pose_flag = (uint8)0;
            control->playback_sequence = (uint8)0;
            control->playback_actor = (uint8)val;
            training_rewind_command_playback(idx);
            training_clear_recorded_commands(control->primary_actor);
            control->command_ui_state = (uint8)((uint32)mode);
            break;
        case 2:
            control->playback_actor = (control->primary_actor);
            idx = (sint8)control->playback_actor;
            control->force_hit_enabled = (uint8)0;
            control->auto_replay_mode = (uint8)0;
            control->command_history_enabled = (uint8)1;
            control->playback_enabled = (uint8)0;
            control->key_config_active = (uint8)0;
            control->pose_flag = (uint8)0;
            control->opponent_behavior = (uint8)0;
            control->playback_sequence = (uint8)0;
            training_rewind_command_playback(idx);
            training_clear_recorded_commands(((sint8)(control->playback_actor)));
            control->command_ui_state = (uint8)((uint32)mode);
            break;
    }
}

static uint32 training_check_playback_transition(TRAINING_CONTROL *control)
{
    FUNCTION_MARKER(0x800B80D0, "SLUS_004.02-BNS-logical-01");
    if (actor_combat[((uint32)(sint8)control->playback_actor)].hit)
        return 1;
    if (!actor_motion_animation_identity(&actor_motion.transition[((uint32)(sint8)control->playback_actor)].animation))
        return 0;
    return (sint16)actor_motion.transition[((uint32)(sint8)control->playback_actor)].kind == 4;
}

static void training_accept_mode(void)
{
    uint32 idx, sequence;
    TRAINING_CONTROL *control;
    sint32 mode;

    FUNCTION_MARKER(0x800B4770, "SLUS_004.02-BNS-logical-01");
    control = &training_control;
    mode = (sint8)control->menu_mode;
    if (mode < 0 || mode > 4)
        return;
    if (!(training_input.pressed & 0x9F0))
        return;
    if (mode == 3)
    {
        round_state.phase = (9);
        sound_play_effect(0, 0x4CEB, 0);
        return;
    }
    if (mode == 4)
    {
        round_state.phase = (11);
        return;
    }
    control->mode_menu_active = (uint8)0;
    training_control.selection[0] = (uint8)0;
    training_control.selection[1] = (uint8)0;
    training_control.selection[2] = (uint8)0;
    training_control.default_settings = (uint8)0;
    training_control.menu_delay = (uint8)3;
    control = &training_control;
    if ((sint8)control->menu_mode == 2)
    {
        control->playback_actor = (control->primary_actor);
        training_control.playback_sequence = (uint8)0;
        training_control.playback_enabled = (uint8)1;
        training_control.command_history_enabled = (uint8)1;
        training_control.command_ui_state = (uint8)1;
        training_clear_recorded_commands(((sint8)(training_control.playback_actor)));
        training_rewind_command_playback(((sint8)(training_control.playback_actor)));
        control = &training_control;
        idx = (sint8)control->playback_actor;
        sequence = (sint8)control->playback_sequence;
        training_load_command_sequence(idx, sequence);
    }
    sound_play_effect(0, 0x4CEB, 0);
    stage_scene_request_overlay();
}

static void training_draw_mode_list(void)
{
    uint32 offset;
    TRAINING_CONTROL *control;

    FUNCTION_MARKER(0x800B5318, "SLUS_004.02-BNS-logical-01");
    text_render_native(training_mode_heading, 10, 1, 16, 56);
    control = &training_control;
    for (offset = 0; offset < 17; ++offset)
        control->colors[offset] = (uint8)11;
    control = &training_control;
    offset = (sint8)control->menu_mode;
    control->colors[offset] = (uint8)10;
    control = &training_control;
    text_render_native(training_freestyle_heading, control->colors[0], 0, 16, 110);
    control = &training_control;
    text_render_native(training_cpu_mode, control->colors[1], 0, 16, 132);
    control = &training_control;
    text_render_native(training_combo_heading, control->colors[2], 0, 16, 154);
    control = &training_control;
    text_render_native(training_player_select_mode, control->colors[3], 0, 16, 176);
    control = &training_control;
    text_render_native(training_reset_mode, control->colors[4], 0, 16, 198);
}

static void training_draw_freestyle_settings(void)
{
    uint32 offset, color, len, x;
    const uint8 *text;
    TRAINING_CONTROL *control;
    sint32 mode;

    FUNCTION_MARKER(0x800B545C, "SLUS_004.02-BNS-logical-01");
    text_render_native(training_freestyle_heading, 10, 1, 72, 56);
    control = &training_control;
    for (offset = 0; offset < 17; ++offset)
        control->colors[offset] = (uint8)11;
    control = &training_control;
    offset = (sint8)control->selection[0];
    control->colors[offset] = (uint8)10;
    control = &training_control;
    color = control->colors[0];
    text = training_confirm_labels[control->default_settings];
    text_render_native_strings(training_setting_format, color, 0, 72, 110, text);
    control = &training_control;
    text_render_native_strings(training_setting_format, control->colors[1], 0, 72, 132, training_command_list_label);
    control = &training_control;
    text_render_native_strings(training_setting_format, control->colors[2], 0, 72, 162, training_dummy_label);
    control = &training_control;
    mode = (sint8)control->opponent_behavior;
    if (mode == 6 || mode == 7)
    {
        training_draw_symbol_caption(mode == 7, 189, 184, control->colors[2]);
    }
    else
    {
        text_render_native_strings(training_setting_format, control->colors[2], 0, 72, 184, training_setting_space);
        control = &training_control;
        offset = (sint8)control->opponent_behavior;
        text = training_behavior_labels[offset];
        len = (uint32)strlen((const char *)text);
        x = 72 + 9 * (25 - len);
        control = &training_control;
        color = control->colors[2];
        offset = (sint8)control->opponent_behavior;
        text = training_behavior_labels[offset];
        text_render_native_strings(training_setting_format, color, 0, x, 184, text);
    }
    control = &training_control;
    text_render_native_strings(training_setting_format, control->colors[3], 0, 72, 206, training_counter_attacks_label);
    control = &training_control;
    text = training_toggle_labels[control->force_hit_enabled];
    len = (uint32)strlen((const char *)text);
    x = 72 + 9 * (25 - len);
    control = &training_control;
    color = control->colors[3];
    text = training_toggle_labels[control->force_hit_enabled];
    text_render_native_strings(training_setting_format, color, 0, x, 206, text);
    control = &training_control;
    text_render_native_strings(training_setting_format, control->colors[4], 0, 72, 228, training_attack_data_label);
    control = &training_control;
    text = training_toggle_labels[control->stats_enabled];
    len = (uint32)strlen((const char *)text);
    x = 72 + 9 * (25 - len);
    control = &training_control;
    color = control->colors[4];
    text = training_toggle_labels[control->stats_enabled];
    text_render_native_strings(training_setting_format, color, 0, x, 228, text);
    control = &training_control;
    text_render_native_strings(training_setting_format, control->colors[5], 0, 72, 250, training_hit_analysis_label);
    control = &training_control;
    offset = (sint8)control->status_enabled;
    text = training_toggle_labels[offset];
    len = (uint32)strlen((const char *)text);
    x = 72 + 9 * (25 - len);
    control = &training_control;
    color = control->colors[5];
    offset = (sint8)control->status_enabled;
    text = training_toggle_labels[offset];
    text_render_native_strings(training_setting_format, color, 0, x, 250, text);
    control = &training_control;
    text_render_native_strings(training_setting_format, control->colors[6], 0, 72, 272, training_combo_replay_label);
    control = &training_control;
    offset = (sint8)control->auto_replay_mode;
    text = training_replay_labels[offset];
    len = (uint32)strlen((const char *)text);
    control = &training_control;
    x = 72 + 9 * (25 - len);
    color = control->colors[6];
    offset = (sint8)control->auto_replay_mode;
    text = training_replay_labels[offset];
    text_render_native_strings(training_setting_format, color, 0, x, 272, text);
    control = &training_control;
    text_render_native_strings(training_setting_format, control->colors[7], 0, 72, 328, training_return_to_mode_label);
}

static void training_draw_cpu_settings(void)
{
    uint32 offset, color, len, x;
    const uint8 *text;
    TRAINING_CONTROL *control;

    FUNCTION_MARKER(0x800B5918, "SLUS_004.02-BNS-logical-01");
    text_render_native(training_cpu_heading, 10, 1, 72, 56);
    control = &training_control;
    for (offset = 0; offset < 17; ++offset)
        control->colors[offset] = (uint8)11;
    control = &training_control;
    offset = (sint8)control->selection[1];
    control->colors[offset] = (uint8)10;
    control = &training_control;
    color = control->colors[0];
    text = training_confirm_labels[control->default_settings];
    text_render_native_strings(training_setting_format, color, 0, 72, 110, text);
    control = &training_control;
    text_render_native_strings(training_setting_format, control->colors[1], 0, 72, 132, training_command_list_label);
    control = &training_control;
    text_render_native_strings(training_setting_format, control->colors[2], 0, 72, 162, training_cpu_difficulty_label);
    control = &training_control;
    offset = (sint8)control->opponent_move_category;
    text = training_difficulty_labels[offset];
    len = (uint32)strlen((const char *)text);
    x = 72 + 9 * (25 - len);
    control = &training_control;
    color = control->colors[2];
    offset = (sint8)control->opponent_move_category;
    text = training_difficulty_labels[offset];
    text_render_native_strings(training_setting_format, color, 0, x, 162, text);
    control = &training_control;
    text_render_native_strings(training_setting_format, control->colors[3], 0, 72, 184, training_cpu_level_label);
    control = &training_control;
    offset = (sint8)control->opponent_move_variant;
    text = training_stage_labels[offset];
    len = (uint32)strlen((const char *)text);
    x = 72 + 9 * (25 - len);
    control = &training_control;
    color = control->colors[3];
    offset = (sint8)control->opponent_move_variant;
    text = training_stage_labels[offset];
    text_render_native_strings(training_setting_format, color, 0, x, 184, text);
    control = &training_control;
    text_render_native_strings(training_setting_format, control->colors[4], 0, 72, 206, training_attack_data_label);
    control = &training_control;
    text = training_toggle_labels[control->stats_enabled];
    len = (uint32)strlen((const char *)text);
    x = 72 + 9 * (25 - len);
    control = &training_control;
    color = control->colors[4];
    text = training_toggle_labels[control->stats_enabled];
    text_render_native_strings(training_setting_format, color, 0, x, 206, text);
    control = &training_control;
    text_render_native_strings(training_setting_format, control->colors[5], 0, 72, 228, training_hit_analysis_label);
    control = &training_control;
    offset = (sint8)control->status_enabled;
    text = training_toggle_labels[offset];
    len = (uint32)strlen((const char *)text);
    x = 72 + 9 * (25 - len);
    control = &training_control;
    color = control->colors[5];
    offset = (sint8)control->status_enabled;
    text = training_toggle_labels[offset];
    text_render_native_strings(training_setting_format, color, 0, x, 228, text);
    control = &training_control;
    text_render_native_strings(training_setting_format, control->colors[6], 0, 72, 250, training_combo_replay_label);
    control = &training_control;
    offset = (sint8)control->auto_replay_mode;
    text = training_replay_labels[offset];
    len = (uint32)strlen((const char *)text);
    control = &training_control;
    x = 72 + 9 * (25 - len);
    color = control->colors[6];
    offset = (sint8)control->auto_replay_mode;
    text = training_replay_labels[offset];
    text_render_native_strings(training_setting_format, color, 0, x, 250, text);
    control = &training_control;
    text_render_native_strings(training_setting_format, control->colors[7], 0, 72, 328, training_return_to_mode_label);
}

static void training_draw_combo_settings(void)
{
    uint32 offset, color, len, x;
    const uint8 *name;
    const ACTOR_CHARACTER_RECORD *rec;
    const uint8 *text;
    TRAINING_CONTROL *control;

    FUNCTION_MARKER(0x800B5D18, "SLUS_004.02-BNS-logical-01");
    text_render_native(training_combo_heading, 10, 1, 72, 56);
    control = &training_control;
    for (offset = 0; offset < 17; ++offset)
        control->colors[offset] = (uint8)11;
    control = &training_control;
    offset = (sint8)control->selection[2];
    control->colors[offset] = (uint8)10;
    control = &training_control;
    color = control->colors[0];
    text = training_confirm_labels[control->default_settings];
    text_render_native_strings(training_setting_format, color, 0, 72, 110, text);
    control = &training_control;
    text_render_native_strings(training_setting_format, control->colors[1], 0, 72, 132, training_command_list_label);
    control = &training_control;
    color = control->colors[2];
    offset = (uint32)(sint8)control->playback_actor + 1;
    text_render_native(training_combo_player_format, color, 0, 72, 162, offset);
    control = &training_control;
    rec = actor_get_character_rec_by_key((sint16)actor_identity[((uint32)(sint8)control->playback_actor)].variant_key);
    control = &training_control;
    color = control->colors[2];
    name = rec->name.native;
    text_render_native_strings(training_setting_format, color, (uint32)0, (uint32)207, (uint32)162, name);
    control = &training_control;
    if (training_get_sequence_count(control))
    {
        control = &training_control;
        text_render_native_strings(training_setting_format, control->colors[3], 0, 72, 184, training_combo_type_label);
        control = &training_control;
        offset = (sint8)control->playback_sequence;
        text = training_sequence_labels[offset];
        len = (uint32)strlen((const char *)text);
        x = 72 + 9 * (25 - len);
        control = &training_control;
        color = control->colors[3];
        offset = (sint8)control->playback_sequence;
        text = training_sequence_labels[offset];
        text_render_native_strings(training_setting_format, color, 0, x, 184, text);
    }
    else
    {
        control = &training_control;
        text_render_native_strings(training_setting_format, control->colors[3], 0, 72, 184, training_combo_type_label);
        control = &training_control;
        text_render_native_strings(training_setting_format, control->colors[3], 0, 261, 184, training_no_combo_label);
    }
    control = &training_control;
    text_render_native_strings(training_setting_format, control->colors[4], 0, 72, 206, training_attack_data_label);
    control = &training_control;
    text = training_toggle_labels[control->stats_enabled];
    len = (uint32)strlen((const char *)text);
    x = 72 + 9 * (25 - len);
    control = &training_control;
    color = control->colors[4];
    text = training_toggle_labels[control->stats_enabled];
    text_render_native_strings(training_setting_format, color, 0, x, 206, text);
    control = &training_control;
    text_render_native_strings(training_setting_format, control->colors[5], 0, 72, 228, training_hit_analysis_label);
    control = &training_control;
    offset = (sint8)control->status_enabled;
    text = training_toggle_labels[offset];
    len = (uint32)strlen((const char *)text);
    x = 72 + 9 * (25 - len);
    control = &training_control;
    color = control->colors[5];
    offset = (sint8)control->status_enabled;
    text = training_toggle_labels[offset];
    text_render_native_strings(training_setting_format, color, 0, x, 228, text);
    control = &training_control;
    text_render_native_strings(training_setting_format, control->colors[6], 0, 72, 250, training_combo_replay_label);
    control = &training_control;
    offset = (sint8)control->auto_replay_mode;
    text = training_replay_labels[offset];
    len = (uint32)strlen((const char *)text);
    control = &training_control;
    x = 72 + 9 * (25 - len);
    color = control->colors[6];
    offset = (sint8)control->auto_replay_mode;
    text = training_replay_labels[offset];
    text_render_native_strings(training_setting_format, color, 0, x, 250, text);
    control = &training_control;
    text_render_native_strings(training_setting_format, control->colors[7], 0, 72, 328, training_return_to_mode_label);
}

static void training_update_settings(void)
{
    uint32 selection, input, val, maximum, idx, other, changed;
    TRAINING_CONTROL *control;
    sint32 mode, signed_val;
    uint8 *setting;

    FUNCTION_MARKER(0x800B4930, "SLUS_004.02-BNS-logical-01");
    control = &training_control;
    mode = (sint8)control->menu_mode;
    selection = 0;
    if (!mode)
        selection = training_menu_commands[0][(uint32)(sint8)control->selection[0]];
    else if (mode == 1)
        selection = training_menu_commands[1][(uint32)(sint8)control->selection[1]];
    else if (mode == 2)
        selection = training_menu_commands[2][(uint32)(sint8)control->selection[2]];
    switch (selection)
    {
        case 0:
            control = &training_control;
            if (training_input.pressed & 0x9F0)
            {
                round_state.pause.resume_request = (1);
                control->menu_exit_flag = (uint8)1;
            }
            else
            {
                training_menu_noop();
            }
            return;
        case 1:
        case 2:
        case 3:
            setting = selection == 1 ? &control->stats_enabled : selection == 2 ? &control->force_hit_enabled : &control->status_enabled;
            control = &training_control;
            input = training_input.pressed;
            if (input & 0x9F0)
                goto reset_selection;
            if (!(input & 0xA000))
                return;
            *setting = (((*setting) + 1) & 1);
            goto settings_changed;
        case 4:
        case 9:
        case 10:
        case 13:
            setting = selection == 4 ? &control->auto_replay_mode : selection == 9 ? &control->opponent_move_category : selection == 10 ? &control->opponent_move_variant : &control->opponent_behavior;
            control = &training_control;
            input = training_input.pressed;
            if (input & 0x9F0)
                goto reset_selection;
            if (input & 0x2000)
            {
                *setting = ((*setting) + 1);
                training_control.default_settings = (uint8)0;
                sound_play_effect(0, 0x546C, 0);
            }
            control = &training_control;
            if (training_input.pressed & 0x8000)
            {
                *setting = ((*setting) - 1);
                training_control.default_settings = (uint8)0;
                sound_play_effect(0, 0x546C, 0);
            }
            control = &training_control;
            if (selection == 4)
                maximum = (sint8)control->menu_mode == 2 ? 3 : 4;
            else
                maximum = selection == 9 ? 2 : selection == 10 ? 9 : 8;
            signed_val = (sint8)(*setting);
            val = (*setting);
            if (signed_val < 0)
                val = maximum;
            else if (signed_val > (sint32)maximum)
                val = 0;
            *setting = val;
            return;
        case 5:
            control = &training_control;
            input = training_input.pressed;
            if (input & 0x9F0)
                goto reset_selection;
            if (!(input & 0xA000))
                return;
            control->command_history_enabled = (uint8)((control->command_history_enabled + 1) & 1);
            training_clear_recorded_commands(training_control.primary_actor);
            training_clear_recorded_commands(training_control.secondary_actor);
            goto settings_changed;
        case 6:
            control = &training_control;
            input = training_input.pressed;
            if (input & 0x9F0)
                goto reset_selection;
            if (!(input & 0xA000))
                return;
            control->playback_enabled = (uint8)((control->playback_enabled + 1) & 1);
            training_control.default_settings = (uint8)0;
            sound_play_effect(0, 0x546C, 0);
            training_clear_recorded_commands(0);
            training_clear_recorded_commands(1);
            return;
        case 7:
            control = &training_control;
            if (training_input.pressed & 0x9F0)
            {
                control->key_config_active = (uint8)((control->key_config_active + 1) & 1);
                training_control.menu_delay = (uint8)3;
                stage_scene_request_overlay();
                control = &training_control;
                if (control->key_config_active)
                {
                    round_state.pause.menu_cooldown = (uint8)3;
                }
                else
                {
                    control->default_settings = (uint8)0;
                    training_control.selection[0] = (uint8)0;
                    training_control.selection[1] = (uint8)0;
                    training_control.selection[2] = (uint8)0;
                }
            }
            control = &training_control;
            if (!control->key_config_active)
                return;
            signed_val = (sint8)control->opponent_control;
            idx = control->primary_actor;
            val = (uint32)1 << (idx & 31);
            if (!signed_val)
            {
                other = control->secondary_actor;
                val |= (uint32)1 << (other & 31);
            }
            movelist_draw_training(val, idx);
            return;
        case 11:
            if (training_input.pressed & 0x9F0)
            {
                round_state.phase = (9);
                sound_play_effect(0, 0x546C, 0);
            }
            return;
        case 12:
            if (training_input.pressed & 0x9F0)
                round_state.phase = (11);
            return;
        case 14:
            control = &training_control;
            if (!(training_input.pressed & 0x9F0))
                return;
            control->mode_menu_active = (uint8)1;
            training_control.menu_delay = (uint8)3;
            stage_scene_request_overlay();
            control = &training_control;
            if ((sint8)control->menu_mode == 2)
            {
                training_clear_recorded_commands(((sint8)(control->playback_actor)));
                training_rewind_command_playback(((sint8)(training_control.playback_actor)));
            }
            return;
        case 15:
            control = &training_control;
            input = training_input.pressed;
            if (input & 0x9F0)
                goto reset_selection;
            if (!(input & 0xA000))
                return;
            control->playback_actor = (uint8)((control->playback_actor + 1) & 1);
            control = &training_control;
            signed_val = (sint8)control->playback_actor;
            val = control->playback_actor;
            if (signed_val < 0)
                val = 1;
            else if (signed_val >= 2)
                val = 0;
            control->playback_actor = (uint8)val;
            training_control.playback_sequence = (uint8)0;
            goto reset_playback;
        case 16:
            control = &training_control;
            input = training_input.pressed;
            if (input & 0x9F0)
                goto reset_selection;
            changed = 0;
            if (input & 0x2000)
            {
                val = control->playback_sequence;
                changed = 1;
                control->playback_sequence = (uint8)(val + 1);
            }
            control = &training_control;
            if (training_input.pressed & 0x8000)
            {
                val = control->playback_sequence;
                changed = 1;
                control->playback_sequence = (uint8)(val - 1);
            }
            control = &training_control;
            signed_val = (sint8)control->playback_sequence;
            val = training_get_sequence_count(control) - 1;
            if (signed_val < 0)
            {
                control->playback_sequence = (uint8)val;
            }
            else
            {
                if ((sint32)val < signed_val)
                    val = 0;
                else
                    val = training_control.playback_sequence;
                control->playback_sequence = (uint8)val;
            }
            if (changed)
                goto reset_playback;
            return;
        default:
            return;
    }

reset_playback:
    training_clear_recorded_commands(((sint8)(training_control.playback_actor)));
    training_rewind_command_playback(((sint8)(training_control.playback_actor)));
    control = &training_control;
    idx = (sint8)control->playback_actor;
    other = (sint8)control->playback_sequence;
    training_load_command_sequence(idx, other);
settings_changed:
    training_control.default_settings = (uint8)0;
    sound_play_effect(0, 0x546C, 0);
    return;

reset_selection:
    control = &training_control;
    mode = (sint8)control->menu_mode;
    if (!mode)
        control->selection[0] = (uint8)0;
    else if (mode == 1)
        control->selection[1] = (uint8)0;
    else if (mode == 2)
        control->selection[2] = (uint8)0;
}

uint32 training_set_held(const ACTOR_IDENTITY *actor, uint32 held)
{
    uint32 dst, side;

    FUNCTION_MARKER(0x800B74B0, "SLUS_004.02-BNS-logical-01");
    const ACTOR_IDENTITY *identity_actor = actor;
    side = identity_actor->side;
    dst = 0x800B8B54 + side * 2;
    training_recording_io.held[side] = (uint16)held;
    return dst;
}

static uint32 training_check_rec_idle(uint32 idx)
{
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 input, val;
    uint32 *timer;
    sint32 action;

    FUNCTION_MARKER(0x800B732C, "SLUS_004.02-BNS-logical-01");
    input = pad_input.mapped_held[((idx << 1)) >> 1];
    animation = actor_motion_animation_rec(&actor_motion.playback[idx].animation);
    action = (sint16)actor_motion.control[idx].action;
    input = (input & 0xF0F0) != 0;
    timer = &training_recording_io.idle_ticks[idx];
    if (action == (sint32)animation_record_field(animation, action_id))
        *timer = *timer - 1;
    if (!input && (!actor_motion_animation_identity(&actor_motion.transition[idx].animation) || (sint16)actor_motion.transition[idx].kind == 4 || (sint16)actor_motion.control[idx].action == (sint16)actor_motion.transition[idx].animation_id))
        *timer = *timer - 1;
    if ((sint32)(*timer) < 0)
        *timer = 0;
    if (!input)
        return 0;
    val = *timer;
    *timer = 30;
    return val == 0;
}

static void training_menu_noop(void)
{
    FUNCTION_MARKER(0x800B4920, "SLUS_004.02-BNS-logical-01");
}

uint32 training_draw_selection_shading(uint32 *ordering, uint32 packet)
{
    FUNCTION_MARKER(0x800B6A24, "SLUS_004.02-BNS-logical-01");
    packet = graphics_append_native_gouraud_quad(ordering, packet, 0x3A000000, 0x00282828, 0, 0x00808080, 0x01400050, 0x01400094, 0x01B00050, 0x01B00094);
    packet = graphics_append_native_gouraud_quad(ordering, packet, 0x3A282828, 0, 0x00808080, 0, 0x014000DC, 0x01400120, 0x01B000DC, 0x01B00120);
    return graphics_append_native_draw_mode(ordering, packet, 64);
}

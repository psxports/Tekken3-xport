#include <stdlib.h>
#include <string.h>

#include "resource_queue.h"
#include "game_functions.h"

typedef struct RESOURCE_ARCHIVE_ENTRY
{
    uint32 sector;
    uint32 bytes;
} RESOURCE_ARCHIVE_ENTRY;

static const uint16 resource_file_ranks[303] = {
    5,   6,   7,   8,   9,   10,  11,  0,   301, 302, 12,  13,  14,  15,  16,  17,  18,  19,  20,  21,  22,  23,  24,  25,  26,  27,  28,  29,  30,  31,  32,  33,  34,  35,  36,  37,  38,  39,  40,  41,  42,  43,  44,  45,  46,  47,  48,  49,  50,  51,  52,  53,  54,  55,  56,  57,  58,  59,  60,  61,  62,  63,  64,  65,  66,  67,  68,  69,  70,  1,   2,   3,   4,   279, 280, 281, 282, 283, 284, 285, 286, 287, 288, 289, 290, 291, 292, 293, 294, 295, 296, 297, 298, 299, 300, 71,  72,  73,  74,  75,  76,  77,  78,  79,  80,  81,  82,  83,  84,  85,  86,  87,  88,  89,  90,  91,  92,  93,  94,  95,  96,  97,  98,  99,  100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127,
    128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155, 156, 157, 158, 159, 160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175, 176, 177, 178, 179, 180, 181, 182, 183, 184, 185, 186, 187, 188, 189, 190, 191, 192, 193, 194, 195, 196, 197, 198, 199, 200, 201, 202, 203, 204, 205, 206, 207, 208, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 219, 220, 221, 222, 223, 224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237, 238, 239, 240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, 252, 253, 254, 255, 256, 257, 258, 259, 260, 261, 262, 263, 264, 265, 266, 267, 268, 269, 270, 271, 272, 273, 274, 275, 276, 277, 278,
};

static const RESOURCE_ARCHIVE_ENTRY resource_archive_entries[303] = {
    {0,     514860},
    {252,   725384},
    {607,   721940},
    {960,   725048},
    {1315,  0     },
    {1315,  17664 },
    {1324,  34328 },
    {1341,  24640 },
    {1354,  24376 },
    {1366,  460856},
    {1592,  284988},
    {1732,  76576 },
    {1770,  23928 },
    {1782,  18616 },
    {1792,  16888 },
    {1801,  14548 },
    {1809,  15484 },
    {1817,  18100 },
    {1826,  18488 },
    {1836,  15328 },
    {1844,  15612 },
    {1852,  14648 },
    {1860,  16912 },
    {1869,  15516 },
    {1877,  17384 },
    {1886,  20080 },
    {1896,  16364 },
    {1904,  15596 },
    {1912,  22204 },
    {1923,  18532 },
    {1933,  14168 },
    {1940,  15716 },
    {1948,  14872 },
    {1956,  17780 },
    {1965,  25348 },
    {1978,  4344  },
    {1981,  292900},
    {2125,  273892},
    {2259,  323300},
    {2417,  196772},
    {2514,  183268},
    {2604,  263076},
    {2733,  105668},
    {2785,  275684},
    {2920,  181636},
    {3009,  185380},
    {3100,  271012},
    {3233,  57508 },
    {3262,  180836},
    {3351,  224804},
    {3461,  151172},
    {3535,  188180},
    {3627,  200880},
    {3726,  156320},
    {3803,  54360 },
    {3830,  186044},
    {3921,  18076 },
    {3930,  20120 },
    {3940,  23100 },
    {3952,  20368 },
    {3962,  18068 },
    {3971,  15720 },
    {3979,  16396 },
    {3988,  21000 },
    {3999,  17676 },
    {4008,  18036 },
    {4017,  19756 },
    {4027,  8836  },
    {4032,  18708 },
    {4042,  19100 },
    {4052,  18180 },
    {4061,  26500 },
    {4074,  3616  },
    {4076,  131572},
    {4141,  313472},
    {4295,  24696 },
    {4308,  3616  },
    {4310,  133716},
    {4376,  313472},
    {4530,  29628 },
    {4545,  3616  },
    {4547,  121180},
    {4607,  313308},
    {4760,  29020 },
    {4775,  3616  },
    {4777,  114684},
    {4833,  313308},
    {4986,  27232 },
    {5000,  3104  },
    {5002,  120636},
    {5061,  318524},
    {5217,  27256 },
    {5231,  3104  },
    {5233,  120476},
    {5292,  318524},
    {5448,  25832 },
    {5461,  3104  },
    {5463,  95144 },
    {5510,  403732},
    {5708,  24488 },
    {5720,  3104  },
    {5722,  96488 },
    {5770,  403732},
    {5968,  25020 },
    {5981,  3104  },
    {5983,  138152},
    {6051,  327920},
    {6212,  26824 },
    {6226,  3104  },
    {6228,  135880},
    {6295,  327920},
    {6456,  26112 },
    {6469,  3616  },
    {6471,  135604},
    {6538,  333384},
    {6701,  27128 },
    {6715,  3616  },
    {6717,  138324},
    {6785,  333384},
    {6948,  26552 },
    {6961,  3104  },
    {6963,  99688 },
    {7012,  312268},
    {7165,  26468 },
    {7178,  3104  },
    {7180,  95976 },
    {7227,  312268},
    {7380,  26364 },
    {7393,  3616  },
    {7395,  106356},
    {7447,  326972},
    {7607,  26152 },
    {7620,  3616  },
    {7622,  105972},
    {7674,  326972},
    {7834,  23920 },
    {7846,  3616  },
    {7848,  133776},
    {7914,  336652},
    {8079,  25704 },
    {8092,  3616  },
    {8094,  130384},
    {8158,  336652},
    {8323,  26364 },
    {8336,  3104  },
    {8338,  85624 },
    {8380,  328396},
    {8541,  26548 },
    {8554,  3104  },
    {8556,  83128 },
    {8597,  328396},
    {8758,  26300 },
    {8771,  3104  },
    {8773,  103536},
    {8824,  267924},
    {8955,  26812 },
    {8969,  3104  },
    {8971,  105360},
    {9023,  267924},
    {9154,  25424 },
    {9167,  3104  },
    {9169,  92068 },
    {9214,  285432},
    {9354,  24004 },
    {9366,  3104  },
    {9368,  80052 },
    {9408,  285432},
    {9548,  26028 },
    {9561,  3104  },
    {9563,  109460},
    {9617,  264372},
    {9747,  25040 },
    {9760,  3104  },
    {9762,  112932},
    {9818,  264372},
    {9948,  25808 },
    {9961,  3616  },
    {9963,  129548},
    {10027, 268796},
    {10159, 24660 },
    {10172, 3616  },
    {10174, 126156},
    {10236, 268796},
    {10368, 26720 },
    {10382, 3616  },
    {10384, 132928},
    {10449, 315396},
    {10604, 26676 },
    {10618, 3616  },
    {10620, 132928},
    {10685, 315396},
    {10840, 18412 },
    {10849, 3616  },
    {10851, 131752},
    {10916, 127368},
    {10979, 19136 },
    {10989, 3616  },
    {10991, 132104},
    {11056, 127368},
    {11119, 25604 },
    {11132, 3104  },
    {11134, 118264},
    {11192, 315396},
    {11347, 25740 },
    {11360, 3104  },
    {11362, 118456},
    {11420, 315396},
    {11575, 24728 },
    {11588, 3616  },
    {11590, 142364},
    {11660, 316944},
    {11815, 25264 },
    {11828, 3616  },
    {11830, 148412},
    {11903, 316944},
    {12058, 25488 },
    {12071, 3104  },
    {12073, 111700},
    {12128, 314684},
    {12282, 26272 },
    {12295, 3616  },
    {12297, 126288},
    {12359, 336652},
    {12524, 24640 },
    {12537, 3616  },
    {12539, 106100},
    {12591, 326972},
    {12751, 27316 },
    {12765, 3104  },
    {12767, 90520 },
    {12812, 328396},
    {12973, 28840 },
    {12988, 3616  },
    {12990, 111004},
    {13045, 313308},
    {13198, 25488 },
    {13211, 3104  },
    {13213, 111700},
    {13268, 314684},
    {13422, 28276 },
    {13436, 3104  },
    {13438, 108784},
    {13492, 322196},
    {13650, 28772 },
    {13665, 3104  },
    {13667, 113072},
    {13723, 322196},
    {13881, 22420 },
    {13892, 3616  },
    {13894, 120296},
    {13953, 332372},
    {14116, 23420 },
    {14128, 3616  },
    {14130, 127272},
    {14193, 332372},
    {14356, 24780 },
    {14369, 3104  },
    {14371, 115220},
    {14428, 314684},
    {14582, 11204 },
    {14588, 0     },
    {14588, 24252 },
    {14600, 106948},
    {14653, 11892 },
    {14659, 0     },
    {14659, 24252 },
    {14671, 106948},
    {14724, 12064 },
    {14730, 0     },
    {14730, 24252 },
    {14742, 106948},
    {14795, 12380 },
    {14802, 0     },
    {14802, 24252 },
    {14814, 106948},
    {14867, 23164 },
    {14879, 3616  },
    {14881, 137436},
    {14949, 316944},
    {15104, 240468},
    {15222, 313472},
    {15376, 313308},
    {15529, 318524},
    {15685, 403732},
    {15883, 327920},
    {16044, 333384},
    {16207, 312268},
    {16360, 326972},
    {16520, 336652},
    {16685, 328396},
    {16846, 267924},
    {16977, 285432},
    {17117, 264372},
    {17247, 268796},
    {17379, 315396},
    {17534, 0     },
    {17534, 316944},
    {17689, 314684},
    {17843, 332372},
    {18006, 322196},
    {18164, 106948},
    {18217, 570252},
    {18496, 268492},
};

typedef struct RESOURCE_REQUEST RESOURCE_REQUEST;

typedef enum RESOURCE_DESTINATION_KIND
{
    RESOURCE_DESTINATION_NATIVE,
    RESOURCE_DESTINATION_MAPPED_NATIVE,
    RESOURCE_DESTINATION_MODE_STATE,
    RESOURCE_DESTINATION_KIND_COUNT
} RESOURCE_DESTINATION_KIND;

typedef enum RESOURCE_IMPORT_REGION
{
    RESOURCE_IMPORT_NONE,
    RESOURCE_IMPORT_MAIN,
    RESOURCE_IMPORT_OVERLAY,
    RESOURCE_IMPORT_REGION_COUNT
} RESOURCE_IMPORT_REGION;

struct RESOURCE_REQUEST
{
    uint16 rank;
    RESOURCE_DESTINATION_KIND dst_kind;

    union
    {
        struct
        {
            uint32 address;
            uint8 *data;
        } mapped_native;

        struct
        {
            uint8 *data;
            RESOURCE_IMPORT_REGION import_region;
        } native;

        struct
        {
            uint8 component;
            uint8 mapped_aliases;
        } mode_state;
    } dst;

    uint32 bytes;
    RESOURCE_REQUEST *next;
};

typedef struct RESOURCE_QUEUE_STATE
{
    RESOURCE_REQUEST requests[8];
    RESOURCE_REQUEST *head;
    uint16 count;
    uint8 cancel;
    uint8 active;
    uint32 remaining;
} RESOURCE_QUEUE_STATE;

static RESOURCE_QUEUE_STATE resource_queue;

static uint32 resource_archive_word(const uint8 *data)
{
    FUNCTION_MARKER(0x80031CF0, "SLUS_004.02");
    return (uint32)data[0] | ((uint32)data[1] << 8) | ((uint32)data[2] << 16) | ((uint32)data[3] << 24);
}

uint32 resource_file_size(uint32 file)
{
    if (file >= sizeof(resource_file_ranks) / sizeof(resource_file_ranks[0]))
        abort();
    return resource_archive_entries[resource_file_ranks[file]].bytes;
}

void resource_archive_sections(uint32 address, uint32 size, const uint8 *native_data, RESOURCE_ARCHIVE_SECTION *sections, uint32 count)
{
    const uint8 *archive;
    const uint8 *entry;
    uint32 available;
    uint32 directory_size;
    uint32 idx;

    FUNCTION_MARKER(0x80031CBC, "SLUS_004.02");
    if (size < 4)
        abort();
    archive = native_data;
    XASSERT(archive != NULL);
    available = resource_archive_word(archive);
    if (available > (size - 4) / 8 || count > available)
        abort();
    directory_size = 4 + available * 8;
    entry = archive + 4;
    for (idx = 0; idx < count; ++idx)
    {
        uint32 offset = resource_archive_word(entry);
        uint32 len = resource_archive_word(entry + 4);
        if (offset < directory_size || offset > size || len > size - offset)
            abort();
        sections[idx].data = archive + offset;
        sections[idx].address = address + offset;
        sections[idx].size = len;
        entry += 8;
    }
}

void resource_queue_init(void)
{
    FUNCTION_MARKER(0x8006BE80, "SLUS_004.02");
    resource_queue.count = 0;
    resource_queue.active = 0;
    resource_queue.head = resource_queue.requests;
    resource_queue.cancel = 0;
}

uint32 resource_queue_is_busy(void)
{
    FUNCTION_MARKER(0x8006C23C, "SLUS_004.02");
    return resource_queue.active;
}

static void resource_queue_cancel(void)
{
    FUNCTION_MARKER(0x8006C1FC, "SLUS_004.02");
    if (resource_queue_is_busy() == 0)
        return;
    resource_queue.cancel = 1;
}

static void resource_queue_step(uint32 event)
{
    uint32 bytes;
    uint32 remaining;
    uint32 dst;
    RESOURCE_IMPORT_REGION import_region;
    RESOURCE_REQUEST *node;
    uint32 offset;
    uint32 count;
    uint8 *copied;
    uint32 transferred;
    sint32 read_ok;
    FUNCTION_MARKER(0x8006C2A0, "SLUS_004.02");
    event &= 0xFF;
    if (event != 1)
    {
        if (event != 5)
            return;
        media_state.io_error = 1;
        media_state.io_mode = 9;
        media_state.render_hold = 0;
        return;
    }
    if (resource_queue.cancel)
    {
        resource_queue.active = 0;
        media_state.io_mode = 1;
        media_state.render_hold = 0;
        resource_queue.cancel = 0;
        return;
    }
    bytes = resource_queue.remaining;
    if (bytes > 2048)
        bytes = 2048;
    node = resource_queue.head;
    offset = node->bytes - resource_queue.remaining;
    count = bytes;
    if (node->dst_kind == RESOURCE_DESTINATION_MODE_STATE)
    {
        uint32 component = node->dst.mode_state.component;

        XASSERT(component < 10);
        import_region = component < 4 ? RESOURCE_IMPORT_MAIN : RESOURCE_IMPORT_OVERLAY;
        copied = NULL;
        transferred = count;
        read_ok = 1;
        if (node->dst.mode_state.mapped_aliases)
        {
            if (component >= 4 && offset == 0)
                selection_scr_restore_component(component);
            if (offset == 0x5800)
            {
                switch (component)
                {
                    case 1:
                        ball_control.active_effect_mask = 0xC8;
                        break;
                    case 2:
                        ball_control.active_effect_mask = 0x30;
                        break;
                    case 3:
                        ball_control.active_effect_mask = 0;
                        break;
                    default:
                        break;
                }
            }
            if (offset == 0x49000)
                extras_results_restore_component_background(component);
        }
        if (component == 1 && offset == 0x6000)
            training_restore_shared_presentation();
    }
    else if (node->dst_kind == RESOURCE_DESTINATION_NATIVE)
    {
        import_region = node->dst.native.import_region;
        copied = node->dst.native.data + offset;
        read_ok = resource_read_archive(resource_archive_entries[node->rank].sector, offset, copied, count, &transferred);
    }
    else
    {
        const uint32 ball_effect_mask_address = 0x800B5F98;
        uint32 base = node->dst.mapped_native.address;

        XASSERT(node->dst_kind == RESOURCE_DESTINATION_MAPPED_NATIVE);
        import_region = base == 0x800B0548 ? RESOURCE_IMPORT_MAIN : base == 0x800B8D58 ? RESOURCE_IMPORT_OVERLAY : RESOURCE_IMPORT_NONE;
        dst = base + offset;
        copied = node->dst.mapped_native.data + offset;
        read_ok = resource_read_archive(resource_archive_entries[node->rank].sector, offset, copied, count, &transferred);
        if (dst <= ball_effect_mask_address && transferred > ball_effect_mask_address - dst)
            ball_control.active_effect_mask = copied[ball_effect_mask_address - dst];
    }
    if (!read_ok)
    {
        resource_queue_step(5);
        return;
    }
    if (node->rank == FORCE_RESOURCE_RANK && import_region == RESOURCE_IMPORT_MAIN)
    {
        if (offset <= 0x5FA0 && count >= 0x6000 - offset)
            force_reset_hud_presentation();
        if (offset <= 0x6000 && count >= 0x6040 - offset)
            force_reset_stage_title();
    }
    if (node->rank == CREDITS_RESOURCE_RANK && import_region == RESOURCE_IMPORT_OVERLAY && offset <= CREDITS_PROGRESS_FILE_OFFSET && count >= CREDITS_PROGRESS_FILE_OFFSET - offset + CREDITS_PROGRESS_FILE_BYTES)
        credits_reset_progress();
    if (node->rank == BALL_OVERLAY_RESOURCE_RANK && import_region == RESOURCE_IMPORT_MAIN && offset <= BALL_BACKGROUND_HISTORY_FILE_OFFSET && count >= BALL_BACKGROUND_HISTORY_FILE_OFFSET - offset + BALL_BACKGROUND_HISTORY_FILE_BYTES)
        ball_background_reset_history();
    remaining = resource_queue.remaining;
    remaining -= bytes;
    resource_queue.remaining = remaining;
    if ((sint32)remaining > 0)
        return;
    if (node->rank == TRAINING_RESOURCE_RANK && import_region == RESOURCE_IMPORT_MAIN)
        training_recording_io = (TRAINING_RECORDING_IO){0};
    if (node->rank == OPTION_MENU_RESOURCE_RANK && import_region == RESOURCE_IMPORT_OVERLAY)
        option_menu_reset_state();
    node = resource_queue.head->next;
    if (node)
    {
        resource_queue.head = node;
        resource_queue.remaining = node->bytes;
        return;
    }
    resource_queue.active = 0;
    media_state.io_mode = 1;
    media_state.render_hold = 0;
}

sint32 resource_queue_pump(void)
{
    while (resource_queue.active)
    {
        resource_queue_step(1);
        if (media_state.io_error && media_state.io_mode == 9)
            return 0;
    }
    return 1;
}

void resource_queue_clear(void)
{
    FUNCTION_MARKER(0x8006BEA8, "SLUS_004.02");
    if (resource_queue.active != 0)
    {
        resource_queue_cancel();
        while (resource_queue.cancel != 0)
        {
            resource_queue_step(1);
        }
    }
    resource_queue.active = 0;
    resource_queue.count = 0;
    resource_queue.head = 0;
    resource_queue.cancel = 0;
}

void resource_queue_add(sint32 file, uint32 dst, uint8 *native_dst, uint32 native_capacity)
{
    sint32 count;
    RESOURCE_REQUEST *node;
    uint32 rank;
    uint32 length;
    sint32 mode_state;
    RESOURCE_REQUEST *prev;
    RESOURCE_REQUEST *cur;
    FUNCTION_MARKER(0x8006BF20, "SLUS_004.02");
    if ((uint32)file >= sizeof(resource_file_ranks) / sizeof(resource_file_ranks[0]))
        abort();
    count = (sint16)resource_queue.count;
    node = &resource_queue.requests[count];
    rank = resource_file_ranks[file];
    if (count >= 8)
        game_exit(1);
    length = resource_archive_entries[rank].bytes;
    mode_state = (uint32)file < 10;
    if (mode_state)
    {
        uint32 expected = file < 4 ? 0x800B0548u : 0x800B8D58u;
        XASSERT(dst == expected);
        if (dst != expected)
            abort();
    }
    if (!mode_state && native_dst && length > native_capacity)
        abort();
    node->rank = (uint16)rank;
    XASSERT(mode_state || native_dst != NULL || (sint32)length <= 0);
    node->dst_kind = RESOURCE_DESTINATION_NATIVE;
    node->dst.native.data = native_dst;
    node->dst.native.import_region = dst == 0x800B0548 ? RESOURCE_IMPORT_MAIN : dst == 0x800B8D58 ? RESOURCE_IMPORT_OVERLAY : RESOURCE_IMPORT_NONE;
    if (mode_state)
    {
        node->dst_kind = RESOURCE_DESTINATION_MODE_STATE;
        node->dst.mode_state.component = (uint8)file;
        node->dst.mode_state.mapped_aliases = 0;
    }
    node->bytes = length;
    if ((sint32)length <= 0)
        return;
    // Native reads use archive-relative sectors
    prev = 0;
    if ((sint16)resource_queue.count <= 0)
    {
        node->next = 0;
        resource_queue.head = node;
    }
    else
    {
        cur = resource_queue.head;
        while ((sint32)rank >= (sint16)cur->rank)
        {
            prev = cur;
            cur = prev->next;
            if (!cur)
                break;
        }
        node->next = cur;
        if (prev)
            prev->next = node;
        else
            resource_queue.head = node;
    }
    count = resource_queue.count + 1;
    resource_queue.count = (uint16)count;
}

void resource_queue_start(void)
{
    sint32 count;
    RESOURCE_REQUEST *node;

    FUNCTION_MARKER(0x8006C084, "SLUS_004.02");
    count = (sint16)resource_queue.count;
    if (count != 8)
        resource_queue.requests[count].next = NULL;
    music_stop(0);
    count = (sint16)resource_queue.count;
    if (count <= 0)
        return;
    if (resource_queue_is_busy() != 0)
        game_exit(1);
    node = resource_queue.head;
    resource_queue.remaining = node->bytes;
    resource_queue.active = 1;
    media_state.io_mode = 8;
    media_state.render_hold = 0;
    if (!resource_queue_pump())
    {
        XASSERT(0 && "Cannot read DATA/TEKKEN3/TEKKEN3.BNS");
    }
}

uint32 resource_archive_member_address(ACTOR_RESOURCE_INPUT storage, RESOURCE_ARCHIVE_SECTION archive, sint32 idx)
{
    sint32 count;
    uint32 entry_offset;
    uint32 member_offset;
    uint32 offset;
    FUNCTION_MARKER(0x80077590, "SLUS_004.02");
    if (archive.data && archive.size >= sizeof(uint32))
    {
        count = resource_archive_word(archive.data);
    }
    else
    {
        offset = archive.address - storage.address;
        XASSERT(storage.data != NULL && offset <= storage.size && sizeof(uint32) <= storage.size - offset);
        count = resource_archive_word(storage.data + offset);
    }
    if (idx >= count)
        return 0;
    entry_offset = (uint32)idx * 8 + 4;
    if (archive.data && archive.size >= sizeof(uint32) && entry_offset <= archive.size - sizeof(uint32))
    {
        member_offset = resource_archive_word(archive.data + entry_offset);
    }
    else
    {
        offset = archive.address + entry_offset - storage.address;
        XASSERT(storage.data != NULL && offset <= storage.size && sizeof(uint32) <= storage.size - offset);
        member_offset = resource_archive_word(storage.data + offset);
    }
    return archive.address + member_offset;
}

void resource_queue_initialize_state(void)
{
    resource_queue = (RESOURCE_QUEUE_STATE){0};
}

void resource_queue_add_mapped(sint32 file, ACTOR_RESOURCE_INPUT dst)
{
    sint32 idx = (sint16)resource_queue.count;
    uint32 bytes = resource_file_size((uint32)file);

    if ((uint32)file < 10)
    {
        resource_queue_add(file, dst.address, NULL, 0);
        resource_queue.requests[idx].dst.mode_state.mapped_aliases = 1;
        return;
    }

    if (bytes && (!dst.data || bytes > dst.size))
    {
        uint32 physical = dst.address & 0x1FFFFFFFu;
        uint32 seg = dst.address >> 29;
        uint32 pos = dst.address & (PSX_DRAM_SIZE - 1u);

        XASSERT(physical < PSX_DRAM_SIZE || ((seg == 4 || seg == 5) && physical < 0x00800000u));
        if (pos < sizeof(work_unallocated_carry))
        {
            XASSERT(bytes <= sizeof(work_unallocated_carry) - pos);
            dst.data = work_unallocated_carry.bytes + pos;
            dst.size = (uint32)sizeof(work_unallocated_carry) - pos;
        }
        else
        {
            ACTOR_RESOURCE_INPUT storage = work_resource_storage_input();
            uint32 offset = pos - (storage.address & (PSX_DRAM_SIZE - 1u));

            XASSERT(storage.data != NULL && offset <= storage.size && bytes <= storage.size - offset);
            dst.data = storage.data + offset;
            dst.size = storage.size - offset;
        }
    }
    resource_queue_add(file, dst.address, dst.data, dst.size);
    RESOURCE_REQUEST *node = &resource_queue.requests[idx];
    node->dst_kind = RESOURCE_DESTINATION_MAPPED_NATIVE;
    node->dst.mapped_native.address = dst.address;
    node->dst.mapped_native.data = dst.data;
}

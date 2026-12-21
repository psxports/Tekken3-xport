#include <string.h>
#include <stdlib.h>

#include "actor_motion.h"
#include "motion_tables.h"
#include "game_functions.h"

static uint32 actor_motion_fill_missing(void);
static void actor_motion_prepare_reaction(const ACTOR_IDENTITY *actor);
static uint32 actor_motion_next_attack_window_open(const ACTOR_IDENTITY *object);
static uint32 actor_motion_track_recovery_chain(const ACTOR_IDENTITY *actor);
static uint32 actor_motion_resolve_transition_kind(const ACTOR_IDENTITY *object, uint32 mode);
static uint32 actor_motion_apply_root_delta(const ACTOR_IDENTITY *actor);
static void actor_motion_update_scale(const ACTOR_IDENTITY *object);

enum
{
    MOTION_RELOCATE_ALL = (1u << MOTION_RESOURCE_SECTION_COUNT) - 1u,
    MOTION_RELOCATE_SHARED = (1u << MOTION_RESOURCE_COMMANDS) | (1u << MOTION_RESOURCE_RECORDS) | (1u << MOTION_RESOURCE_RECORD_HALFWORDS) | (1u << MOTION_RESOURCE_RECORD_WORDS) | (1u << MOTION_RESOURCE_POSE_DATA)
};

static void actor_motion_relocate_header(ACTOR_MOTION_RESOURCE_SOURCE source, uint32 section_mask);

static const uint8 motion_builtin_script_data[424] = {
    0x00, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x19, 0x00, 0x00, 0x00, 0x1A, 0x00, 0x00, 0x00, 0x1B, 0x00, 0x00, 0x00, 0x1C, 0x00, 0x00, 0x00, 0x0A, 0x02, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x0E, 0x00, 0x00, 0x00, 0x0E, 0x00, 0x0E, 0x0C, 0x02, 0x00, 0x17, 0x02, 0x17, 0x00, 0x17, 0x02, 0x11, 0x00, 0x01, 0x11, 0x00, 0x00, 0x00, 0x00, 0xDC, 0x7B, 0x01, 0x80, 0xF0, 0x7F, 0x00, 0x00, 0xE0, 0x7B, 0x01, 0x80, 0xF1, 0x7F, 0x00, 0x00, 0xE4, 0x7B, 0x01, 0x80, 0xF2, 0x7F, 0x00, 0x00, 0xE8, 0x7B, 0x01, 0x80, 0xF3, 0x7F, 0x00, 0x00, 0xEC, 0x7B, 0x01, 0x80, 0xF4, 0x7F, 0x00, 0x00, 0xF0, 0x7B, 0x01, 0x80, 0xF5, 0x7F, 0x00, 0x00, 0xF4, 0x7B, 0x01, 0x80, 0xF6, 0x7F, 0x00, 0x00, 0xF8, 0x7B, 0x01, 0x80, 0xF7, 0x7F, 0x00, 0x00, 0xFC, 0x7B, 0x01, 0x80, 0xF8, 0x7F, 0x00, 0x00, 0x00, 0x7C, 0x01, 0x80, 0xF9, 0x7F, 0x00, 0x00, 0x04, 0x7C, 0x01, 0x80, 0xFA, 0x7F,
    0x00, 0x00, 0x08, 0x7C, 0x01, 0x80, 0xFB, 0x7F, 0x00, 0x00, 0x0C, 0x7C, 0x01, 0x80, 0x10, 0x00, 0x00, 0x3D, 0x00, 0x00, 0x66, 0x0D, 0x06, 0x01, 0xFF, 0x01, 0x05, 0x01, 0x0A, 0x00, 0x00, 0x00, 0xEE, 0x01, 0x06, 0x01, 0xFF, 0x01, 0x0A, 0x01, 0x0A, 0x00, 0x00, 0x00, 0xEE, 0x01, 0x06, 0x01, 0xFF, 0x01, 0x05, 0x01, 0x01, 0x00, 0x00, 0x00, 0xEE, 0x01, 0x06, 0x01, 0xFF, 0x01, 0x0A, 0x01, 0x01, 0x00, 0x00, 0x00, 0xEE, 0x01, 0x06, 0x01, 0xFF, 0x01, 0x05, 0x01, 0x06, 0x00, 0x00, 0x00, 0xEE, 0x01, 0x06, 0x01, 0xFF, 0x01, 0x0A, 0x01, 0x06, 0x00, 0x00, 0x00, 0xEE, 0x01, 0x06, 0x01, 0xFF, 0x01, 0x05, 0x01, 0x04, 0x00, 0x00, 0x00, 0xEE, 0x01, 0x06, 0x01, 0xFF, 0x01, 0x0A, 0x01, 0x04, 0x00, 0x00, 0x00, 0xEE, 0x01, 0x06, 0x01, 0xFF, 0x01, 0x05, 0x01, 0x12, 0x00, 0x00, 0x00, 0xEE, 0x01, 0x06, 0x01, 0xFF, 0x01, 0x0A, 0x01, 0x12, 0x00, 0x00, 0x00, 0xEE, 0x01,
    0x06, 0x01, 0xFF, 0x01, 0x09, 0x07, 0x08, 0x00, 0x00, 0x00, 0xF1, 0x01, 0x06, 0x01, 0xFF, 0x01, 0x05, 0x01, 0x02, 0x00, 0x00, 0x00, 0xF1, 0x01, 0x06, 0x01, 0xFF, 0x01, 0x0A, 0x01, 0x02, 0x00, 0x00, 0x00, 0xF1, 0x01, 0x06, 0x01, 0xFF, 0x01, 0x05, 0x00, 0x00, 0x24, 0x00, 0x00, 0x03, 0x0B, 0x8E, 0x01, 0xFF, 0x01, 0x0A, 0x00, 0x00, 0x24, 0x00, 0x00, 0x04, 0x0B, 0x8E, 0x01, 0xFF, 0x01, 0x45, 0x00, 0x04, 0x00, 0x00, 0x00, 0xF2, 0x0A, 0x0C, 0x01, 0xFF, 0x01, 0x4A, 0x00, 0x04, 0x00, 0x00, 0x00, 0xF2, 0x0A, 0x0C, 0x01, 0xFF, 0x01, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0xE8, 0x0A, 0x0E, 0x01, 0xFF, 0x01, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00, 0xEC, 0x0A, 0x0E, 0x01, 0xFF, 0x01, 0x0D, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x01, 0x0A, 0x00, 0x00, 0x00, 0xEE, 0x01, 0x06, 0x09, 0xFF, 0x09, 0x0A, 0x01, 0x0A, 0x00,
};

const uint8 *actor_motion_script_view(ACTOR_RESOURCE_INPUT src, uint32 size)
{
    uint32 offset = src.address - 0x80017BDC;

    if (offset <= sizeof(motion_builtin_script_data) && size <= sizeof(motion_builtin_script_data) - offset)
        return motion_builtin_script_data + offset;
    return src.data && size <= src.size ? src.data : NULL;
}

ACTOR_MOTION_STATE actor_motion;

static const sint16 actor_motion_recovery_steps[] = {
    0, 0, 200, 200, 100, 100, 50,  40,  20,  20,  0,  0,  200, 100, 50,  40,  20,  0,   0,   0,  0,  0,  300, 200, 150, 100, 50,  40, 20,  20,  0,   0,   400, 300, 250, 150, 75,  40,  20,  20, 0,  0, 300, 300, 200, 200, 100, 80, 40,  20,  0,   0,   400, 400, 300, 200, 200, 100, 80,  40, 0,  0, 150, 150, 75,  75,  37,  30,  15,  15,  0,   0,   100, 100, 50,  50, 25,  20,  10, 10, 44, 30, 100, 100, 50,  50, 40,  20,  20,  10,  0,   0,  200, 200, 100, 30, 20,  0,   0,   0,   0,   0,  400, 300, 200, 100, 30,  20,  0,   0,  0,  0, 100, 50, 30,  20,  10,  0,   0,   0,  0,  0,  50, 30, 20,  10,  0,   0,   0,   0,   20,  20, 200, 200, 100, 100, 50,  40,  20,   20,  20,  20,  350, 350, 150, 100, 50,  40,   20, 20, 20, 10, 200, 150, 100, 75,  50,  40,  20,  10,  20, 20, 200, 150, 100, 75, 50,  40,  20,  10,  38, 50, 300, 200, 100, 50,  0,   0,
    0, 0, 40,  75,  600, 600, 400, 400, 200, 100, 50, 50, 38,  75,  600, 400, 200, 100, 50,  0,  0,  0,  38,  20,  150, 100, 50,  25, 0,   0,   0,   0,   48,  10,  160, 80,  40,  20,  0,   0,  0,  0, 33,  70,  300, 200, 100, 50, 0,   0,   0,   0,   48,  70,  300, 200, 100, 50,  0,   0,  0,  0, 33,  75,  450, 300, 150, 75,  35,  20,  20,  20,  52,  10,  160, 80, 40,  20,  0,  0,  0,  0,  52,  30,  160, 0,  0,   0,   0,   0,   0,   0,  67,  10,  160, 80, 40,  20,  0,   0,   0,   0,  52,  70,  160, 80,  40,  20,  0,   0,  0,  0, 32,  50, 300, 200, 100, 50,  0,   0,  0,  0,  32, 60, 300, 200, 100, 50,  0,   0,   0,   0,  32,  70,  300, 200, 100, 50,  0,    0,   0,   0,   73,  70,  300, 200, 100, 50,   0,  0,  0,  0,  105, 70,  300, 200, 100, 50,  0,   0,   0,  0,  33,  5,   80,  40, 20,  10,  0,   0,   0,  0,  33,  -5,  -80, -40, -20, -10,
    0, 0, 0,   0,   33,  5,   40,  20,  10,  0,   0,  0,  0,   0,   20,  10,  100, 50,  20,  10, 0,  0,  0,   0,   38,  10,  100, 50, 20,  10,  0,   0,   0,   0,   38,  25,  250, 125, 50,  25, 13, 0, 0,   0,   0,   0,   0,   0,  0,   0,   0,   0,   0,   0,   62,  30,  160, 80,  40,  20, 0,  0, 0,   0,   56,  70,  300, 200, 100, 50,  0,   0,   0,   0,   60,  35, 300, 200, 0,  0,  0,  0,  0,   0,   20,  20, 300, 250, 200, 150, 100, 50, 25,  5,   20,  30, 300, 300, 200, 150, 100, 50, 25,  5,   10,  10,  200, 200, 100, 30, 20, 0, 0,   0,  20,  20,  200, 150, 100, 50, 50, 25, 25, 5,  10,  30,  300, 250, 200, 150, 100, 50, 25,  5,   30,  40,  400, 300, 200,  150, 100, 50,  25,  10,  0,   0,   200, 0,    0,  0,  0,  0,  0,   0,   25,  5,   80,  40,  20,  10,  0,  0,  0,   0,   40,  40, 320, 240, 160, 80,  40, 20, 10,  0,   0,   0,   100, 0,
    0, 0, 0,   0,   0,   0,   32,  37,  225, 150, 75, 37, 0,   0,   0,   0,   62,  20,  160, 80, 40, 20, 0,   0,   0,   0,   20,  20, 400, 400, 200, 200, 100, 80,  40,  20,  50,  40,  100, 50, 20, 0, 0,   0,   0,   0,   20,  20, 400, 400, 200, 200, 100, 40,  20,  20,  60,  20,  100, 50, 20, 0, 0,   0,   0,   0,   18,  20,  300, 200, 150, 100, 50,  40,  20,  20, 0,   0,   -5, 0,  0,  0,  0,   0,   0,   0,  0,   0,   -3,  0,   0,   0,  0,   0,   0,   0,  45,  70,  300, 200, 100, 50, 15,  0,   0,   0,   0,   -5,  0,   0,  0,  0, 0,   0,  0,   0,   0,   -10, 0,   0,  0,  0,  0,  0,  0,   0,   78,  70,  300, 200, 100, 50, 0,   0,   0,   0,   52,  -30, -160, -80, -40, -20, 0,   0,   0,   0,   35,  -125, 0,  0,  0,  0,  0,   0,   0,   0,   -45, -30, -20, -10, 0,  0,  0,   0,   0,   0,  -75, -50, -40, -30, 0,  0,  0,   0,   0,   0,
};

static const sint16 actor_motion_airborne_steps[] = {
    100,
    50,
    10,
    0,
    0,
    0,
    0,
    0,
};

static const sint16 *actor_motion_recovery_curve(sint32 idx)
{
    XASSERT((uint32)idx <= sizeof(actor_motion_recovery_steps) / sizeof(actor_motion_recovery_steps[0]) - 10);
    if ((uint32)idx <= sizeof(actor_motion_recovery_steps) / sizeof(actor_motion_recovery_steps[0]) - 10)
        return actor_motion_recovery_steps + idx;
    return NULL;
}

static const uint16 actor_motion_special_reaction[21] = {
    0x0A0D, 0x0A0D, 0x0A13, 0x0A13, 0x0A0E, 0x0A0E, 0x0A0F, 0x0A0F, 0x0A10, 0x0A10, 0x0A97, 0x0AAE, 0x0A49, 0x0A4C, 0x0000, 0x00DC, 0x0000, 0x0140, 0x0000, 0x0122, 0x01B8,
};

typedef MOTION_CONTACT_PROFILE ACTOR_CONTACT_RANGE;

static const ACTOR_CONTACT_RANGE actor_contact_ranges[58] = {
    {0x0ED6, 0   },
    {0x019E, 1300},
    {0x019C, 1100},
    {0x013E, 680 },
    {0x01D7, 730 },
    {0x013F, 900 },
    {0x013F, 1077},
    {0x00F8, 1100},
    {0x00F8, 1100},
    {0x00F8, 1100},
    {0x00F8, 1100},
    {0x0143, 777 },
    {0x0172, 678 },
    {0x0151, 777 },
    {0x0143, 1000},
    {0x0143, 925 },
    {0x0143, 1000},
    {0x01F3, 1000},
    {0x0122, 790 },
    {0x0122, 790 },
    {0x0122, 790 },
    {0x014E, 700 },
    {0x0149, 777 },
    {0x0143, 700 },
    {0x01E3, 700 },
    {0x01E4, 700 },
    {0x0143, 700 },
    {0x0143, 800 },
    {0x0143, 800 },
    {0x017F, 1100},
    {0x0201, 1277},
    {0x0120, 1300},
    {0x0118, 1160},
    {0x00CD, 1100},
    {0x0118, 1100},
    {0x00CD, 1100},
    {0x0118, 1200},
    {0x00CD, 1200},
    {0x011C, 1100},
    {0x00CD, 1100},
    {0x0118, 1100},
    {0x00CD, 1100},
    {0x011C, 1100},
    {0x00CD, 1100},
    {0x0110, 1200},
    {0x00CD, 1100},
    {0x0110, 1180},
    {0x00CD, 1100},
    {0x00CD, 1100},
    {0x017B, 1100},
    {0x0157, 1100},
    {0x0122, 790 },
    {0x0122, 790 },
    {0x0143, 920 },
    {0x0238, 922 },
    {0x0122, 800 },
    {0x00E9, 920 },
    {0x021D, 2000},
};

static const struct
{
    uint16 idx;
    ACTOR_CONTACT_RANGE profile;
} actor_contact_range_exceptions[] = {
    {0x1F86, {0x0865, 2143}},
    {0x3706, {0x0050, 0}   },
    {0x3C06, {0x0000, 0}   },
};

static const uint16 *actor_motion_selector_reaction(uint16 selector)
{
    uint32 word = selector & 0xF000 ? 13294u + (selector & 0xFFFu) : (uint32)selector * 21u;

    if (word == 26860u)
        return actor_motion_special_reaction;
    return motion_reaction_row(selector);
}

const uint16 *actor_motion_animation_reaction(const ACTOR_ANIMATION_RECORD *animation)
{
    uint16 selector = animation_record_field(animation, partner_motion_key);

    return actor_motion_selector_reaction(selector);
}

const uint16 *actor_motion_special_hit_reaction(void)
{
    return actor_motion_special_reaction;
}

static ACTOR_CONTACT_RANGE actor_motion_contact_range(uint16 idx)
{
    size_t i;

    if (idx < sizeof(actor_contact_ranges) / sizeof(actor_contact_ranges[0]))
        return actor_contact_ranges[idx];
    for (i = 0; i < sizeof(actor_contact_range_exceptions) / sizeof(actor_contact_range_exceptions[0]); ++i)
    {
        if (actor_contact_range_exceptions[i].idx == idx)
            return actor_contact_range_exceptions[i].profile;
    }
    return motion_contact_profile(idx);
}

sint32 actor_motion_contact_limit(uint16 idx)
{
    return actor_motion_contact_range(idx).limit;
}

const uint16 *actor_motion_range_reaction(uint16 idx)
{
    ACTOR_CONTACT_RANGE range = actor_motion_contact_range(idx);

    return actor_motion_selector_reaction(range.selector);
}

static const uint16 *actor_motion_damage_reaction(const ACTOR_MOTION_TRANSITION *transition)
{
    return transition->damage_resource ? transition->damage_resource : work_unallocated_carry.reaction_words;
}

typedef struct ACTOR_RECOVERY_POSE
{
    uint16 parameter;
    uint16 animation;
} ACTOR_RECOVERY_POSE;

static const ACTOR_RECOVERY_POSE actor_recovery_poses[6] = {
    {0x01B8, 0x0D56},
    {0x0226, 0x0D61},
    {0x00CC, 0x0D62},
    {0x01B4, 0x0D63},
    {0x01B4, 0x0D64},
    {0x054D, 0x0D57},
};

static uint32 actor_motion_relocate_shared(void)
{
    uint32 base;
    FUNCTION_MARKER(0x8006989C, "SLUS_004.02");
    base = work_memory.animation_banks.encoded_base;
    if (base)
        base += 0xB4C94;
    ACTOR_MOTION_RESOURCE_HEADER *header = base ? motion_resource_header((ACTOR_MOTION_RESOURCE_HEADER_WIRE *)((uint8 *)work_memory.animation_banks.header->wire + 0xB4C94)) : NULL;
    actor_motion.banks[2] = (ACTOR_MOTION_RESOURCE_SOURCE){base, header};
    actor_motion_relocate_header(actor_motion.banks[2], MOTION_RELOCATE_SHARED);
    actor_motion.requests[2].key = (uint16)99;
    return base;
}

uint32 actor_motion_relocate_intro(ACTOR_MOTION_RESOURCE_SOURCE src)
{
    uint32 base;
    FUNCTION_MARKER(0x8006994C, "SLUS_004.02");
    base = src.encoded_base;
    actor_motion.banks[0] = src;
    actor_motion.banks[1] = src;
    actor_motion_relocate_header(src, MOTION_RELOCATE_ALL);
    actor_motion.requests[0].key = (uint16)(0xFFFE);
    actor_motion.requests[1].key = (uint16)(0xFFFE);
    return base;
}

uint32 actor_motion_bind_characters(void)
{
    uint32 idx;
    FUNCTION_MARKER(0x8006A158, "SLUS_004.02");
    for (idx = 0; idx < 2; ++idx)
    {
        sint32 character = (sint16)actor_identity[idx].motion_character;
        // preparation binds both character keys before this call
        uint32 asset_slot = character == (sint16)actor_motion.requests[0].key ? 0 : 1;
        actor_motion.banks[idx] = actor_motion.requests[asset_slot].resource;
        actor_motion_relocate_bank(idx);
    }
    return actor_motion_fill_missing();
}

static const struct
{
    uint16 key;
    uint32 address;
} actor_motion_special_scripts[] = {
    {0x0000, 0x80017BDC},
    {0x7FF0, 0x80017BE0},
    {0x7FF1, 0x80017BE4},
    {0x7FF2, 0x80017BE8},
    {0x7FF3, 0x80017BEC},
    {0x7FF4, 0x80017BF0},
    {0x7FF5, 0x80017BF4},
    {0x7FF6, 0x80017BF8},
    {0x7FF7, 0x80017BFC},
    {0x7FF8, 0x80017C00},
    {0x7FF9, 0x80017C04},
    {0x7FFA, 0x80017C08},
    {0x7FFB, 0x80017C0C},
};

static uint32 actor_motion_accumulate_command_delay(ACTOR_MOTION_SECTION_VIEW animation, ACTOR_RESOURCE_INPUT input)
{
    ACTOR_FRAME_EVENT_INPUT event;
    size_t event_idx = 0;
    uint32 val;
    uint32 command;
    uint32 encoded;
    FUNCTION_MARKER(0x8002D2C8, "SLUS_004.02");
    encoded = motion_animation_relocation_field(animation, MOTION_RELOC_FRAME_EVENTS);
    event = actor_frame_events(input, encoded);
    command = actor_frame_event_field(event, event_idx, ACTOR_EVENT_FRAME);
    val = motion_animation_relocation_field(animation, MOTION_RELOC_COMMAND_DELAY);
    while (command)
    {
        uint32 argument = actor_frame_event_field(event, event_idx, ACTOR_EVENT_COMMAND);
        if ((argument >> 8) == 11)
            val += argument & 255;
        ++event_idx;
        command = actor_frame_event_field(event, event_idx, ACTOR_EVENT_FRAME);
    }
    return ((sint32)(sint16)val);
}

uint32 actor_motion_relocate_bank(sint32 bank_idx)
{
    uint32 rec;
    sint32 count;
    uint32 idx;
    FUNCTION_MARKER(0x8002CE14, "SLUS_004.02");
    if (bank_idx < 0)
    {
        bank_idx = 2;
    }
    else
    {
        uint32 loaded = actor_motion.banks[(uint32)bank_idx].header->wire->relocated;
        if (loaded)
            return loaded;
    }
    ACTOR_MOTION_RESOURCE_SOURCE src = actor_motion.banks[(uint32)bank_idx];
    ACTOR_MOTION_RESOURCE_HEADER *header = src.header;
    ACTOR_RESOURCE_INPUT recs;
    count = header->wire->rec_count;
    recs = motion_resource_section_input(src, MOTION_RESOURCE_RECORDS);
    rec = recs.address;
    if (count > 0)
    {
        idx = 0;
        do
        {
            uint32 rec_offset = rec - recs.address;
            ACTOR_RESOURCE_INPUT animation_input = {recs.data && rec_offset <= recs.size && sizeof(ACTOR_ANIMATION_RECORD_WIRE) <= recs.size - rec_offset ? recs.data + rec_offset : NULL, rec, sizeof(ACTOR_ANIMATION_RECORD_WIRE)};
            ACTOR_MOTION_SECTION_VIEW animation = motion_animation_section_view(animation_input, sizeof(ACTOR_ANIMATION_RECORD_WIRE));
            uint32 val = motion_animation_relocation_field(animation, MOTION_RELOC_POSE);
            uint32 pointer;
            uint32 reference;
            uint32 entry;
            uint32 byte;
            ACTOR_RESOURCE_INPUT pose_input;
            if (val <= 0x3FFFFFFF)
            {
                pose_input = motion_resource_section_input(src, MOTION_RESOURCE_POSE_DATA);
                pointer = val + pose_input.address;
            }
            else
            {
                pose_input = motion_resource_section_input(actor_motion.banks[2], MOTION_RESOURCE_POSE_DATA);
                pointer = val + pose_input.address + 0xC0000000;
            }
            motion_animation_relocation_store(animation, MOTION_RELOC_POSE, pointer);
            byte = motion_animation_pose_frame(pose_input, pointer);
            reference = motion_animation_relocation_field(animation, MOTION_RELOC_SPECIAL_SCRIPT);
            entry = motion_animation_relocation_field(animation, MOTION_RELOC_COMMANDS);
            motion_animation_relocation_store(animation, MOTION_RELOC_POSE_FRAMES, (uint8)byte);
            pointer = header->wire->sections[MOTION_RESOURCE_COMMANDS] + entry * 12;
            motion_animation_relocation_store(animation, MOTION_RELOC_COMMANDS, pointer);
            if ((sint32)reference >= 0)
            {
                uint32 row;
                uint32 replacement = 0;
                for (row = 0; row < sizeof(actor_motion_special_scripts) / sizeof(actor_motion_special_scripts[0]); ++row)
                {
                    if (reference == actor_motion_special_scripts[row].key)
                    {
                        replacement = actor_motion_special_scripts[row].address;
                        break;
                    }
                }
                if (!replacement)
                    replacement = reference - 4 + header->wire->sections[MOTION_RESOURCE_SCRIPT_DATA];
                motion_animation_relocation_store(animation, MOTION_RELOC_SPECIAL_SCRIPT, replacement);
            }
            entry = motion_animation_relocation_field(animation, MOTION_RELOC_FRAME_EVENTS);
            if (entry == 0xFFFFFFFF)
            {
                motion_animation_relocation_store(animation, MOTION_RELOC_FRAME_EVENTS, 0);
            }
            else
            {
                ACTOR_RESOURCE_INPUT event_input = motion_resource_section_input(src, MOTION_RESOURCE_RECORD_WORDS);
                pointer = event_input.address + entry * 4;
                motion_animation_relocation_store(animation, MOTION_RELOC_FRAME_EVENTS, pointer);
                motion_animation_relocation_store(animation, MOTION_RELOC_COMMAND_DELAY, (sint16)actor_motion_accumulate_command_delay(animation, event_input));
            }
            entry = motion_animation_relocation_field(animation, MOTION_RELOC_HALFWORD_EVENTS);
            if (entry == 0xFFFFFFFF)
                motion_animation_relocation_store(animation, MOTION_RELOC_HALFWORD_EVENTS, 0);
            else
                motion_animation_relocation_store(animation, MOTION_RELOC_HALFWORD_EVENTS, header->wire->sections[MOTION_RESOURCE_RECORD_HALFWORDS] + entry * 2);
            ++idx;
            count = header->wire->rec_count;
            rec += (uint32)sizeof(ACTOR_ANIMATION_RECORD_WIRE);
        } while ((sint32)idx < count);
    }
    if (bank_idx < 2)
    {
        ACTOR_RESOURCE_INPUT input = motion_resource_section_input(actor_motion.banks[(uint32)bank_idx], MOTION_RESOURCE_ANIMATIONS);
        ACTOR_MOTION_SECTION_VIEW table = motion_animation_section_view(input, 4023 * sizeof(uint32));
        for (idx = 0; idx < 4023; ++idx)
        {
            uint32 val = motion_animation_table_entry(table, idx);
            uint32 owner;
            if (val <= 0x3FFFFFFF)
            {
                owner = header->wire->sections[MOTION_RESOURCE_RECORDS];
            }
            else
            {
                val += 0xC0000000;
                owner = actor_motion.banks[2].header->wire->sections[MOTION_RESOURCE_RECORDS];
            }
            motion_animation_table_store(table, idx, owner + val * (uint32)sizeof(ACTOR_ANIMATION_RECORD_WIRE));
        }
    }
    header->wire->relocated = 1;
    return 1;
}

static uint32 actor_motion_fill_missing(void)
{
    ACTOR_MOTION_SECTION_VIEW first_data;
    ACTOR_MOTION_SECTION_VIEW second_data;
    ACTOR_MOTION_SECTION_VIEW first_masks;
    ACTOR_MOTION_SECTION_VIEW second_masks;
    uint32 first_bits;
    uint32 second_bits;
    uint32 first_fill;
    uint32 second_fill;
    uint32 idx;
    uint32 first_mask_idx = 0;
    uint32 second_mask_idx = 0;
    FUNCTION_MARKER(0x8002D07C, "SLUS_004.02");
    ACTOR_RESOURCE_INPUT input;
    input = motion_resource_section_input(actor_motion.banks[0], MOTION_RESOURCE_ANIMATIONS);
    first_data = motion_animation_section_view(input, 4023 * sizeof(uint32));
    input = motion_resource_section_input(actor_motion.banks[0], MOTION_RESOURCE_MISSING_MASK);
    first_masks = motion_animation_section_view(input, 252 * sizeof(uint16));
    input = motion_resource_section_input(actor_motion.banks[1], MOTION_RESOURCE_ANIMATIONS);
    second_data = motion_animation_section_view(input, 4023 * sizeof(uint32));
    input = motion_resource_section_input(actor_motion.banks[1], MOTION_RESOURCE_MISSING_MASK);
    second_masks = motion_animation_section_view(input, 252 * sizeof(uint16));
    first_bits = motion_animation_missing_mask(first_masks, first_mask_idx);
    ++first_mask_idx;
    second_bits = motion_animation_missing_mask(second_masks, second_mask_idx);
    ++second_mask_idx;
    first_fill = motion_animation_table_entry(first_data, 3525);
    second_fill = motion_animation_table_entry(second_data, 3525);
    first_bits |= 0x10000;
    second_bits |= 0x10000;
    for (idx = 0; idx < 4023; ++idx)
    {
        if (first_bits & 1)
        {
            if (second_bits & 1)
                motion_animation_table_store(first_data, idx, first_fill);
            else
                motion_animation_table_store(first_data, idx, motion_animation_table_entry(second_data, idx));
        }
        if (second_bits & 1)
        {
            if (first_bits & 1)
                motion_animation_table_store(second_data, idx, second_fill);
            else
                motion_animation_table_store(second_data, idx, motion_animation_table_entry(first_data, idx));
        }
        first_bits >>= 1;
        second_bits >>= 1;
        if (first_bits == 1)
        {
            first_bits = motion_animation_missing_mask(first_masks, first_mask_idx) | 0x10000;
            ++first_mask_idx;
            second_bits = motion_animation_missing_mask(second_masks, second_mask_idx) | 0x10000;
            ++second_mask_idx;
        }
    }
    return 0;
}

ACTOR_MOTION_SECTION_VIEW actor_motion_get_table(uint32 idx)
{
    FUNCTION_MARKER(0x8002D154, "SLUS_004.02");
    ACTOR_RESOURCE_INPUT input = motion_resource_section_input(actor_motion.banks[idx], MOTION_RESOURCE_ANIMATIONS);
    return motion_animation_section_view(input, sizeof(uint32));
}

void actor_motion_invalidate(sint32 channel)
{
    uint32 idx;
    FUNCTION_MARKER(0x800697D4, "SLUS_004.02");
    if ((((channel & 1) && (sint16)actor_motion.requests[0].key == 14) || ((channel & 2) && (sint16)actor_motion.requests[1].key == 14)) && ((sint16)actor_identity[0].character == 20 || (sint16)actor_identity[1].character == 20))
        resource_cache_invalidate(3);
    for (idx = 0; idx < 3; ++idx)
    {
        if (((uint32)channel >> idx) & 1)
        {
            ACTOR_MOTION_REQUEST *request = &actor_motion.requests[idx];
            request->key = 0xFFFF;
            request->dirty = 0;
            request->resource = (ACTOR_MOTION_RESOURCE_SOURCE){0};
        }
    }
}

uint32 actor_motion_prepare(uint32 mode)
{
    uint32 mapping[2];
    sint32 actors[2] = {-1, -1};
    uint32 dirty[2] = {0, 0};
    sint32 keys[2];
    uint32 idx;
    uint32 base;
    FUNCTION_MARKER(0x80069AA8, "SLUS_004.02");
    if ((sint16)actor_motion.requests[0].dirty || (sint16)actor_motion.requests[1].dirty)
    {
        actor_motion.requests[0].key = (uint16)0xFFFF;
        actor_motion.requests[1].key = (uint16)0xFFFF;
        actor_motion.requests[2].key = (uint16)0xFFFF;
    }
    if ((sint16)actor_motion.requests[2].key != 99 && !mode)
    {
        base = work_memory.animation_banks.encoded_base;
        actor_motion.requests[2].dirty = (uint16)1;
        actor_motion.requests[2].resource.encoded_base = (base ? base + 0xB4C94 : 0);
        actor_motion.requests[2].resource.header = base ? motion_resource_header((ACTOR_MOTION_RESOURCE_HEADER_WIRE *)((uint8 *)work_memory.animation_banks.header->wire + 0xB4C94)) : NULL;
    }
    keys[0] = (sint16)actor_motion.requests[0].key;
    keys[1] = (sint16)actor_motion.requests[1].key;
    for (idx = 0; idx < 2; ++idx)
    {
        const ACTOR_IDENTITY *actor = &actor_identity[idx];
        sint32 key = (sint16)actor->motion_character;
        uint32 slot;
        if (key == keys[0])
            slot = 0;
        else if (key == keys[1])
            slot = 1;
        else
        {
            sint32 other = (sint16)actor_identity[(1 - idx)].motion_character;
            if (other == keys[0])
                slot = 1;
            else if (other == keys[1])
                slot = 0;
            else
                slot = idx;
        }
        mapping[idx] = slot;
        actors[slot] = idx;
        keys[slot] = (sint16)actor->motion_character;
    }
    for (idx = 0; idx < 2; ++idx)
    {
        sint32 key = (sint16)actor_identity[idx].motion_character;
        sint32 prev = (sint16)actor_motion.requests[mapping[idx]].key;
        if (key != prev)
            dirty[mapping[idx]] = 1;
    }
    if (actors[0] >= 0 && actors[0] < 2)
    {
        actor_motion.requests[0].dirty = ((uint16)dirty[0]);
        if (dirty[0])
            actor_motion.requests[0].key = (actor_identity[(uint32)actors[0]].motion_character);
        actor_motion.requests[0].resource = work_memory.animation_banks;
    }
    if (actors[1] >= 0 && actors[1] < 2)
    {
        uint32 offset;
        actor_motion.requests[1].dirty = ((uint16)dirty[1]);
        if (dirty[1])
            actor_motion.requests[1].key = (actor_identity[(uint32)actors[1]].motion_character);
        offset = (sint16)actor_motion.requests[1].key == 3 ? 0x5233C : 0x62958;
        base = work_memory.animation_banks.encoded_base;
        actor_motion.requests[1].resource.encoded_base = (base ? base + offset : 0);
        actor_motion.requests[1].resource.header = base ? motion_resource_header((ACTOR_MOTION_RESOURCE_HEADER_WIRE *)((uint8 *)work_memory.animation_banks.header->wire + offset)) : NULL;
    }
    if (dirty[0])
        return work_memory.animation_banks.encoded_base;
    if (!dirty[1])
        return 0;
    base = work_memory.animation_banks.encoded_base;
    return base ? base + 0x62958 : 0;
}

uint32 actor_motion_reserve_first(void)
{
    FUNCTION_MARKER(0x80069DF4, "SLUS_004.02");
    if (!(sint16)actor_motion.requests[0].dirty)
    {
        actor_motion.requests[0].dirty = (uint16)1;
        actor_motion.requests[0].resource = work_memory.animation_banks;
    }
    return work_memory.animation_banks.encoded_base;
}

static void actor_motion_queue_resource(ACTOR_MOTION_RESOURCE_SOURCE dst, sint32 motion_character)
{
    uint32 logical_file = 73;
    uint32 bytes;
    uint8 *native_dst = NULL;

    FUNCTION_MARKER(0x80052958, "SLUS_004.02");
    if (motion_character != -1)
        logical_file = (uint32)motion_character + 74;
    bytes = resource_file_size(logical_file);
    if (dst.header && dst.encoded_base >= 0x80000000u && dst.encoded_base < 0x80000000u + PSX_DRAM_SIZE && bytes <= 0x80000000u + PSX_DRAM_SIZE - dst.encoded_base)
        native_dst = (uint8 *)dst.header->wire;
    resource_queue_add_mapped(logical_file, (ACTOR_RESOURCE_INPUT){native_dst, dst.encoded_base, bytes});
}

uint32 actor_motion_load_pending(void)
{
    uint32 idx;
    FUNCTION_MARKER(0x80069F74, "SLUS_004.02");
    if ((sint16)actor_motion.requests[0].dirty || (sint16)actor_motion.requests[1].dirty || (sint16)actor_motion.requests[2].dirty)
    {
        music_stop(1);
        resource_queue_clear();
        if ((sint16)actor_motion.requests[2].dirty)
            actor_motion_queue_resource(actor_motion.requests[2].resource, -1);
        for (idx = 0; idx < 2; ++idx)
        {
            ACTOR_MOTION_REQUEST *slot = &actor_motion.requests[idx];
            if ((sint16)slot->dirty)
            {
                ACTOR_MOTION_RESOURCE_SOURCE dst = slot->resource;
                sint32 key = (sint16)slot->key;
                actor_motion_queue_resource(dst, key);
            }
        }
        resource_queue_start();
        while (resource_queue_is_busy())
        {
        }
        if ((sint16)actor_motion.requests[2].dirty)
        {
            uint32 resource;
            resource = actor_motion_relocate_shared();
            if (resource)
                actor_motion_relocate_bank(-1);
            actor_motion.requests[2].dirty = (uint16)0;
        }
    }
    for (idx = 0; idx < 2; ++idx)
    {
        ACTOR_MOTION_REQUEST *slot = &actor_motion.requests[idx];
        if ((sint16)slot->dirty)
        {
            actor_motion_relocate_header(slot->resource, MOTION_RELOCATE_ALL);
            slot->dirty = 0;
        }
    }
    return 0;
}

static uint32 actor_motion_update(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    ACTOR_ANIMATION_REFERENCE animation;
    const ACTOR_ANIMATION_RECORD *animation_rec;
    const ACTOR_ANIMATION_RECORD *other_animation;
    ACTOR_ANIMATION_REFERENCE next;
    const ACTOR_ANIMATION_RECORD *next_rec;
    uint32 flags;
    uint32 frame;
    uint32 alternate_frame;
    uint32 val;
    uint32 extra;
    uint32 angle;
    uint32 other_angle;
    uint32 x;
    uint32 z;
    const uint16 *reaction;
    const sint16 *movement_script;
    uint32 script;
    uint32 snap_pos;
    sint32 dir;
    sint32 count;
    sint32 state;
    sint32 kind;
    sint32 delta;
    sint32 divisor;
    int transition = 0;
    FUNCTION_MARKER(0x8002F3AC, "SLUS_004.02");
    const ACTOR_TRANSFORM *transform_opponent = &actor_transform[(uint32)(opponent - actor_identity)];
    ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(actor - actor_identity)];
    const ACTOR_IDENTITY *identity_actor = actor;
    ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_opponent = &actor_combat[(uint32)(opponent - actor_identity)];
    ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_TRANSITION *transition_opponent = &actor_motion.transition[(uint32)(opponent - actor_identity)];
    ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(actor - actor_identity)];
    val = combat_actor->active;
    if (!val)
        return 0;
    val = combat_actor->command_cooldown - 1;
    combat_actor->command_cooldown = (uint16)val;
    if ((sint16)val < 0)
        combat_actor->command_cooldown = (uint16)0;
    next = transition_actor->animation;
    if (actor_motion_animation_identity(&next))
    {
        dir = (sint16)motion_playback_actor->frame_step;
        if (dir > 0)
        {
            state = (sint16)motion_playback_actor->frame;
            count = (sint16)transition_actor->start_frame;
            if (state >= count)
            {
                transition = 1;
            }
            else
            {
                animation = motion_playback_actor->animation;
                animation_rec = actor_motion_animation_rec(&animation);
                transition = state >= (sint32)animation_record_field(animation_rec, pose_frames);
            }
        }
        else if (!dir)
        {
            transition = 1;
        }
        else
        {
            state = (sint16)motion_playback_actor->frame;
            count = (sint16)transition_actor->start_frame;
            transition = state <= count || state <= 0;
        }
    }
    if (!transition)
    {
        val = motion_playback_actor->animation_age;
        extra = motion_playback_actor->special_pose;
        motion_playback_actor->animation_age = (uint16)(val + 1);
        count = (sint16)motion_playback_actor->special_pose;
        combat_actor->animation_committed = (uint8)0;
        if (count > 0)
        {
            val = extra - 1;
            motion_playback_actor->special_pose = (uint16)val;
            val <<= 16;
            if (val)
                return val;
            frame = motion_playback_actor->frame;
            animation = motion_playback_actor->animation;
            motion_playback_actor->special_pose = (uint16)0;
            val = frame + 1;
            motion_playback_actor->frame = (uint16)val;
            motion_playback_actor->pose_frame = (uint16)val;
            motion_playback_actor->pose_animation = animation;
            return val;
        }
        count = (sint16)motion_playback_actor->landing_timer;
        extra = motion_playback_actor->landing_timer;
        if (count >= 0)
        {
            animation = motion_playback_actor->animation;
            animation_rec = actor_motion_animation_rec(&animation);
            state = (sint16)motion_playback_actor->frame;
            val = animation_record_field(animation_rec, reaction_frames);
            frame = motion_playback_actor->frame;
            if (state != (sint32)val)
            {
                alternate_frame = motion_playback_actor->pose_frame;
                motion_playback_actor->frame = (uint16)(frame + 1);
            }
            else if (count > 0)
            {
                alternate_frame = motion_playback_actor->pose_frame;
                motion_playback_actor->landing_timer = (uint16)(extra - 1);
            }
            else
            {
                animation = motion_playback_actor->animation;
                val = frame + 1;
                motion_playback_actor->frame = (uint16)val;
                motion_playback_actor->pose_frame = (uint16)val;
                motion_playback_actor->pose_animation = animation;
                return val;
            }
            val = alternate_frame + 1;
            motion_playback_actor->pose_frame = (uint16)val;
            return val;
        }
        if ((sint16)motion_control_actor->velocity_active)
        {
            animation = motion_playback_actor->animation;
            animation_rec = actor_motion_animation_rec(&animation);
            state = (sint16)motion_playback_actor->frame;
            extra = animation_record_field(animation_rec, reaction_frames);
            frame = motion_playback_actor->frame;
            val = frame + 1;
            if (state != (sint32)extra)
            {
                motion_playback_actor->frame = (uint16)val;
                motion_playback_actor->pose_frame = (uint16)val;
            }
            return val;
        }
        frame = motion_playback_actor->frame;
        extra = motion_playback_actor->frame_step;
        val = frame + extra;
        motion_playback_actor->frame = (uint16)val;
        if ((sint16)val <= 0)
            motion_playback_actor->frame = (uint16)1;
        val = motion_playback_actor->frame;
        motion_playback_actor->pose_frame = (uint16)val;
        return val;
    }
    if (motion_control_actor->transition_path == 3)
        transition_actor->start_frame = (uint16)1;
    frame = motion_playback_actor->frame;
    val = motion_control_actor->action;
    next = transition_actor->animation;
    next_rec = actor_motion_animation_rec(&next);
    combat_actor->last_motion_frame = (uint16)frame;
    combat_actor->prev_motion_action = (uint16)val;
    val = animation_record_field(next_rec, action_id);
    extra = motion_control_actor->transition_path;
    combat_actor->last_motion_action = (uint16)val;
    if (extra == 3)
        transition_actor->start_frame = (uint16)1;
    motion_control_actor->frame_reset = (uint8)0;
    motion_control_actor->pos_change_kind = (uint8)0;
    motion_control_actor->approach_mode = (uint8)0;
    motion_control_actor->turn_mode = (uint8)0;
    motion_playback_actor->landing_timer = (uint16)0xFFFF;
    x = actor_pose_root[(uint32)(opponent - actor_identity)].word[5];
    motion_control_actor->root_origin_x = (x);
    z = actor_pose_root[(uint32)(opponent - actor_identity)].word[7];
    motion_playback_actor->frame_step = (uint16)1;
    state = (sint16)combat_actor->damage_override;
    transform_actor->turn_accumulator = (uint16)0;
    motion_control_actor->pose_variant = (uint8)0;
    motion_control_actor->button_latch_hold = (uint8)0;
    motion_control_actor->effect_active = (uint8)0;
    motion_control_actor->blend_trigger = (uint8)0;
    motion_playback_actor->special_pose = (uint16)0;
    motion_control_actor->attack_seen[0] = (uint8)0;
    motion_control_actor->attack_seen[1] = (uint8)0;
    motion_control_actor->attack_seen[2] = (uint8)0;
    combat_actor->hit_pause_ticks = (uint16)0;
    motion_control_actor->root_origin_z = (z);
    val = combat_actor->damage_override;
    /* Preserve class 1 when EA is retained */
    if (state && ((uint16)animation_record_field(actor_motion_animation_rec(&transition_actor->animation), command_delay) >> 14) != 1)
    {
        motion_playback_actor->power = (uint16)val;
    }
    else
    {
        next = transition_actor->animation;
        next_rec = actor_motion_animation_rec(&next);
        val = (uint16)animation_record_field(next_rec, command_delay);
        motion_playback_actor->power = (uint16)val;
        motion_control_actor->attack_power_class = (uint8)(val >> 14);
        motion_playback_actor->power = (uint16)(val & 0x3FFF);
        if (motion_control_actor->attack_power_class == 1)
            motion_playback_actor->power = (uint16)0;
    }
    next = transition_actor->animation;
    next_rec = actor_motion_animation_rec(&next);
    animation = transition_actor->animation;
    animation_rec = actor_motion_animation_rec(&animation);
    val = animation_record_field(next_rec, action_flags);
    motion_playback_actor->properties = (val);
    val = (uint16)animation_record_field(animation_rec, action_attributes);
    flags = motion_playback_actor->properties;
    motion_playback_actor->attack_mask = (uint16)val;
    val = (uint16)motion_playback_actor->properties;
    motion_playback_actor->guard_mask = (uint16)(val & 0x18);
    val = motion_playback_actor->attack_mask;
    motion_playback_actor->hit_height = (uint8)((flags >> 11) & 31);
    motion_playback_actor->damage_class = (uint8)(val >> 8);
    if (match_control.session.mode != 5)
        combat_actor->guard_enabled = (uint8)(combat_actor->ai_enabled == 0);
    flags = motion_playback_actor->properties;
    if ((flags & 0x100) && !combat_actor->guard_enabled)
    {
        val = motion_playback_actor->guard_mask;
        motion_playback_actor->properties = (flags & 0xFFFFFFE7);
        motion_playback_actor->guard_mask = (uint16)(val & 0xFFE7);
    }
    next = transition_actor->animation;
    next_rec = actor_motion_animation_rec(&next);
    if ((animation_record_field(next_rec, flags) >> 8) & 0x20)
    {
        motion_control_actor->sequence_history_enabled = (uint8)1;
        actor_input_enable_sequence_history(actor);
    }
    else
    {
        motion_control_actor->sequence_history_enabled = (uint8)0;
        actor_input_disable_sequence_history(actor);
    }
    actor_input_advance_sequence_history(actor);
    motion_control_actor->guard_retained = (uint8)(combat_actor->guarded != 0);
    if (!combat_actor->contact_pending)
    {
        motion_control_actor->reaction_active = (uint8)0;
        motion_control_actor->velocity_active = (uint16)0;
        motion_control_actor->vertical_mode = (uint16)0;
    }
    if (!combat_actor->attack_connected)
        motion_control_actor->attack_registered = (uint8)0;
    if (combat_actor->hit)
        goto increment_transition_count;
    animation = motion_playback_actor->animation;
    animation_rec = actor_motion_animation_rec(&animation);
    if ((animation_record_field(animation_rec, flags) >> 8) & 0x400)
    {
        next = transition_actor->animation;
        next_rec = actor_motion_animation_rec(&next);
        if ((animation_record_field(next_rec, flags) >> 8) & 0x400)
            goto increment_transition_count;
    }
    if ((sint16)motion_playback_actor->mode < 0)
    {
        next = transition_actor->animation;
        next_rec = actor_motion_animation_rec(&next);
        if ((animation_record_field(next_rec, flags) >> 8) & 0x400)
            goto increment_transition_count;
    }
    if (!motion_control_actor->alternate_pose && (sint16)motion_playback_actor->mode >= 0)
        goto clear_transition_count;
    val = transition_actor->kind;
    if (val - 26 < 2)
        goto transition_count_ready;
    if ((sint16)val == 34)
        goto increment_transition_count;
    state = (sint16)transition_actor->animation_id;
    if (state == 2470)
        goto transition_count_ready;
    if (state == 3270)
        goto increment_transition_count;
clear_transition_count:
    motion_playback_actor->motion_ticks = (uint16)0;
    goto transition_count_ready;
increment_transition_count:
    val = motion_playback_actor->motion_ticks;
    motion_playback_actor->motion_ticks = (uint16)(val + 1);
transition_count_ready:
    val = combat_actor->hit;
    extra = combat_actor->contact_pending;
    motion_control_actor->alternate_pose = (uint8)val;
    if (extra && actor_health[(uint32)(actor - actor_identity)].cur)
        motion_playback_actor->special_pose = (combat_actor->hit_freeze_frames);
    val = motion_control_actor->transition_path;
    if (val == 3 || val == 1)
    {
        combat_actor->animation_committed = (uint8)1;
    }
    else
    {
        next = transition_actor->animation;
        next_rec = actor_motion_animation_rec(&next);
        animation = motion_playback_actor->animation;
        animation_rec = actor_motion_animation_rec(&animation);
        val = animation_record_field(next_rec, pose);
        extra = animation_record_field(animation_rec, pose);
        if (val != extra)
            combat_actor->animation_committed = (uint8)1;
    }
    animation = motion_playback_actor->animation;
    animation_rec = actor_motion_animation_rec(&animation);
    flags = animation_record_field(animation_rec, flags);
    snap_pos = (flags >> 28) & 1;
    if ((flags >> 8) & 0x100)
        combat_actor->counter_window_ticks = (uint16)120;
    next = transition_actor->animation;
    next_rec = actor_motion_animation_rec(&next);
    if ((animation_record_field(next_rec, flags) >> 8) & 8)
        combat_actor->turn_lock_ticks = (uint16)9;
    if ((sint16)transition_actor->command_bit7)
    {
        angle = transform_actor->facing[0].heading;
        other_angle = transform_actor->angle[1];
        transition_actor->command_bit7 = (uint16)0;
        transform_actor->facing[0].heading = (uint16)(angle + 0x8000);
        transform_actor->angle[1] = (uint16)(other_angle + 0x8000);
    }
    if (motion_control_actor->script_transition_pending && (sint16)transition_actor->kind != 34)
    {
        animation = motion_playback_actor->animation;
        animation_rec = actor_motion_animation_rec(&animation);
        angle = transform_actor->facing[0].heading;
        extra = animation_record_field(animation_rec, turn_delta);
        transform_actor->facing[0].heading = (uint16)(angle + extra);
        transform_actor->angle[1] = (uint16)(angle + extra);
    }
    actor_update_facing(actor, opponent);
    kind = (sint16)transition_actor->kind;
    switch (kind)
    {
        case 1:
            transform_actor->angle[1] = (transform_actor->facing[0].heading);
            goto advance_frames;
        case 25:
            motion_playback_actor->mode = (uint16)0;
            goto advance_frames;
        case 2:
        case 3:
        case 18:
        case 19:
        case 20:
        case 21:
        case 22:
        case 29:
        advance_frames:
            if (actor_motion_next_attack_window_open(actor))
            {
                frame = motion_playback_actor->frame;
                alternate_frame = motion_playback_actor->pose_frame;
                motion_playback_actor->frame = (uint16)(frame + 1);
                motion_playback_actor->pose_frame = (uint16)(alternate_frame + 1);
            }
            else
            {
                motion_playback_actor->frame = (uint16)1;
                motion_playback_actor->pose_frame = (uint16)1;
            }
            next = transition_actor->animation;
            next_rec = actor_motion_animation_rec(&next);
            state = (sint16)motion_playback_actor->frame;
            val = animation_record_field(next_rec, pose_frames);
            if ((sint32)val < state)
            {
                val = animation_record_field(next_rec, pose_frames);
                motion_playback_actor->frame = (uint16)val;
                motion_playback_actor->pose_frame = (uint16)val;
            }
            break;
        default:
            break;
    }
    switch (kind)
    {
        case 0:
            next = transition_actor->animation;
            angle = transform_actor->facing[0].axis;
            x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
            z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
            motion_playback_actor->frame = (uint16)1;
            motion_playback_actor->pose_frame = (uint16)1;
            motion_playback_actor->mode = (uint16)0;
            motion_playback_actor->pose_animation = next;
            transform_actor->facing[0].heading = (uint16)angle;
            transform_actor->angle[1] = (uint16)angle;
            transform_actor->pos[0] = (x);
            transform_actor->pos[2] = (z);
            goto finish_transition;
        case 1:
        case 2:
        case 3:
        case 22:
        case 25:
            next = transition_actor->animation;
            x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
            z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
            motion_control_actor->turn_mode = (uint8)(kind <= 3 ? 11 : 8);
            if (kind != 25)
                motion_playback_actor->mode = (uint16)0;
            if (kind == 22)
            {
                combat_actor->rotation_ticks = (uint16)0;
                combat_actor->rotation_step = (uint16)0;
            }
            motion_control_actor->root_delta_pending = (uint8)1;
            motion_playback_actor->pose_animation = next;
            transform_actor->pos[0] = (x);
            transform_actor->pos[2] = (z);
            goto finish_transition;
        case 4:
        case 5:
            alternate_frame = motion_playback_actor->pose_frame;
            animation_rec = actor_motion_pose_rec(actor);
            motion_playback_actor->frame = (uint16)1;
            val = alternate_frame + 1;
            motion_playback_actor->pose_frame = (uint16)val;
            extra = animation_record_field(animation_rec, pose_frames);
            if ((sint32)extra < (sint16)val)
                motion_playback_actor->pose_frame = ((animation_record_field(animation_rec, pose_frames)));
            extra = motion_playback_actor->frame_offset;
            if (kind == 4)
            {
                angle = transform_actor->facing[0].heading;
                state = (sint16)transform_actor->facing[0].mag;
                motion_control_actor->turn_mode = (uint8)11;
                motion_playback_actor->landing_timer = (uint16)extra;
                transform_actor->angle[1] = (uint16)angle;
                if (state < 0x4FA5)
                {
                    next = transition_actor->animation;
                    next_rec = actor_motion_animation_rec(&next);
                    count = (sint32)animation_record_field(next_rec, attack_first_frame) - 1;
                    combat_actor->rotation_ticks = (uint16)count;
                    if (count <= 0)
                        combat_actor->rotation_ticks = (uint16)1;
                    angle = transform_actor->facing[0].axis;
                    other_angle = transform_actor->facing[0].heading;
                    divisor = (sint16)combat_actor->rotation_ticks;
                    delta = (sint16)(angle - other_angle);
                    combat_actor->rotation_step = (uint16)(delta / divisor);
                }
            }
            else
            {
                state = (sint16)transform_actor->facing[0].mag;
                angle = transform_actor->facing[0].heading;
                motion_playback_actor->landing_timer = (uint16)extra;
                transform_actor->angle[1] = (uint16)angle;
                motion_control_actor->turn_mode = (uint8)(state < 0x4FA4 ? 4 : 6);
                combat_actor->rotation_ticks = (uint16)0;
                combat_actor->rotation_step = (uint16)0;
            }
            motion_playback_actor->mode = (uint16)0;
            goto finish_transition;
        case 6:
        case 23:
            next = transition_actor->animation;
            angle = transform_actor->facing[0].heading;
            motion_playback_actor->frame = (uint16)1;
            motion_playback_actor->pose_frame = (uint16)1;
            motion_playback_actor->pose_animation = next;
            transform_actor->angle[1] = (uint16)angle;
            if (snap_pos)
            {
                x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
                z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
                transform_actor->pos[0] = (x);
                transform_actor->pos[2] = (z);
            }
            if (kind == 23)
                motion_control_actor->turn_mode = (uint8)9;
            motion_playback_actor->mode = (uint16)0;
            goto finish_transition;
        case 7:
            next = transition_actor->animation;
            next_rec = actor_motion_animation_rec(&next);
            frame = animation_record_field(next_rec, pose_frames);
            angle = transform_actor->facing[0].heading;
            motion_playback_actor->pose_animation = next;
            transform_actor->angle[1] = (uint16)angle;
            motion_playback_actor->frame = (uint16)frame;
            motion_playback_actor->pose_frame = (uint16)frame;
            if (snap_pos)
            {
                x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
                z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
                transform_actor->pos[0] = (x);
                transform_actor->pos[2] = (z);
            }
            motion_playback_actor->frame_step = (uint16)0xFFFF;
            motion_playback_actor->mode = (uint16)0;
            goto finish_transition;
        case 8:
            val = motion_playback_actor->frame - 1;
            motion_playback_actor->frame = (uint16)val;
            if ((sint16)val <= 0)
                motion_playback_actor->frame = (uint16)1;
            frame = motion_playback_actor->frame;
            next = transition_actor->animation;
            angle = transform_actor->facing[0].heading;
            x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
            z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
            motion_playback_actor->frame_step = (uint16)0xFFFF;
            motion_control_actor->root_delta_pending = (uint8)1;
            motion_playback_actor->mode = (uint16)0;
            motion_playback_actor->pose_frame = (uint16)frame;
            motion_playback_actor->pose_animation = next;
            transform_actor->angle[1] = (uint16)angle;
            transform_actor->pos[0] = (x);
            transform_actor->pos[2] = (z);
            goto finish_transition;
        case 9:
        case 15:
        case 24:
            next = transition_actor->animation;
            angle = transform_actor->facing[0].movement_heading;
            motion_playback_actor->frame = (uint16)1;
            motion_playback_actor->pose_frame = (uint16)1;
            if (kind == 24)
            {
                motion_playback_actor->mode = (uint16)0;
                motion_control_actor->turn_mode = (uint8)8;
            }
            else
            {
                motion_control_actor->turn_mode = (uint8)(kind == 9 ? 5 : 1);
                motion_playback_actor->mode = (uint16)0;
                combat_actor->rotation_ticks = (uint16)0;
                combat_actor->rotation_step = (uint16)0;
            }
            motion_playback_actor->pose_animation = next;
            transform_actor->angle[1] = (uint16)angle;
            goto snap_and_finish;
        case 10:
        case 11:
            angle = (kind == 10 ? transform_actor->facing[0].heading : transform_actor->facing[0].movement_heading);
            transform_actor->angle[1] = (uint16)angle;
            next = transition_actor->animation;
            next_rec = actor_motion_animation_rec(&next);
            motion_playback_actor->frame = (uint16)1;
            motion_playback_actor->pose_frame = (uint16)1;
            motion_playback_actor->pose_animation = next;
            if (animation_record_field(next_rec, attack_first_frame))
            {
                val = animation_record_field(next_rec, attack_first_frame) - 1;
            }
            else
            {
                animation = motion_playback_actor->animation;
                animation_rec = actor_motion_animation_rec(&animation);
                val = animation_record_field(animation_rec, pose_frames);
                val = val < 16 ? animation_record_field(animation_rec, pose_frames) : 16;
            }
            combat_actor->rotation_ticks = (uint16)val;
            if ((sint16)combat_actor->rotation_ticks <= 0)
                combat_actor->rotation_ticks = (uint16)1;
            val = transform_actor->facing[0].mag;
            angle = transform_actor->facing[0].axis;
            transform_actor->facing[0].movement_heading = (uint16)(val < 0x4000 ? angle : angle + 0x8000);
            angle = transform_actor->facing[0].movement_heading;
            other_angle = transform_actor->facing[0].heading;
            divisor = (sint16)combat_actor->rotation_ticks;
            delta = (sint16)(angle - other_angle);
            combat_actor->rotation_step = (uint16)(delta / divisor);
            if (snap_pos)
            {
                x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
                z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
                transform_actor->pos[0] = (x);
                transform_actor->pos[2] = (z);
            }
            motion_control_actor->turn_mode = (uint8)11;
            motion_playback_actor->mode = (uint16)0;
            goto finish_transition;
        case 12:
        case 13:
        case 14:
            next = transition_actor->animation;
            if (kind != 12)
                other_angle = transform_actor->facing[0].movement_heading;
            state = (sint16)transform_actor->facing[0].mag;
            motion_playback_actor->frame = (uint16)1;
            motion_playback_actor->pose_frame = (uint16)1;
            motion_playback_actor->pose_animation = next;
            if (kind != 12)
                transform_actor->angle[1] = (uint16)other_angle;
            angle = (state < 0x4FA4 ? transform_actor->facing[0].axis : transform_actor->facing[0].movement_heading);
            motion_control_actor->turn_mode = (uint8)(state < 0x4FA4 ? 16 - kind : 6);
            transform_actor->angle[1] = (uint16)angle;
            motion_playback_actor->mode = (uint16)0;
            combat_actor->rotation_ticks = (uint16)0;
            combat_actor->rotation_step = (uint16)0;
            goto snap_and_finish;
        case 16:
            next = transition_actor->animation;
            next_rec = actor_motion_animation_rec(&next);
            angle = transform_actor->facing[0].axis;
            motion_playback_actor->frame = (uint16)1;
            motion_playback_actor->pose_frame = (uint16)1;
            motion_control_actor->turn_mode = (uint8)11;
            motion_playback_actor->pose_animation = next;
            transform_actor->angle[1] = (uint16)angle;
            count = (sint32)animation_record_field(next_rec, attack_first_frame) - 1;
            combat_actor->rotation_ticks = (uint16)count;
            if (count <= 0)
                combat_actor->rotation_ticks = (uint16)1;
            angle = transform_actor->facing[0].axis;
            other_angle = transform_actor->facing[0].heading;
            divisor = (sint16)combat_actor->rotation_ticks;
            delta = (sint16)(angle - other_angle);
            val = delta / divisor;
            motion_playback_actor->mode = (uint16)0;
            motion_control_actor->approach_mode = (uint8)1;
            motion_playback_actor->approach_dx = (0);
            motion_playback_actor->approach_dz = (0);
            combat_actor->rotation_step = (uint16)val;
            goto snap_and_finish;
        case 17:
            goto finish_transition;
        case 18:
        case 19:
            next = transition_actor->animation;
            next_rec = actor_motion_animation_rec(&next);
            angle = transform_actor->facing[0].axis;
            motion_control_actor->approach_mode = (uint8)1;
            if (kind == 19)
                motion_control_actor->turn_mode = (uint8)11;
            if (kind == 19)
                other_angle = transform_actor->facing[0].heading;
            motion_playback_actor->mode = (uint16)0;
            motion_playback_actor->approach_dx = (0);
            motion_playback_actor->approach_dz = (0);
            if (kind == 18)
                motion_control_actor->turn_mode = (uint8)11;
            motion_playback_actor->pose_animation = next;
            transform_actor->angle[1] = (uint16)angle;
            if (kind == 19)
            {
                next = transition_actor->animation;
                next_rec = actor_motion_animation_rec(&next);
                transform_actor->facing[0].heading = (uint16)(other_angle + 0x8000);
            }
            count = (sint32)animation_record_field(next_rec, attack_first_frame) - 1;
            combat_actor->rotation_ticks = (uint16)count;
            if (count <= 0)
                combat_actor->rotation_ticks = (uint16)1;
            angle = transform_actor->facing[0].axis;
            other_angle = transform_actor->facing[0].heading;
            divisor = (sint16)combat_actor->rotation_ticks;
            delta = (sint16)(angle - other_angle);
            combat_actor->rotation_step = (uint16)(delta / divisor);
            goto snap_and_finish;
        case 20:
        case 21:
            state = (sint16)transform_actor->facing[0].mag;
            next = transition_actor->animation;
            motion_playback_actor->pose_animation = next;
            motion_control_actor->turn_mode = (uint8)(state < 0x4FA4 ? (kind == 20 ? 4 : 2) : 6);
            x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
            z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
            motion_playback_actor->mode = (uint16)0;
            combat_actor->rotation_ticks = (uint16)0;
            combat_actor->rotation_step = (uint16)0;
            motion_control_actor->root_delta_pending = (uint8)1;
            transform_actor->pos[0] = (x);
            transform_actor->pos[2] = (z);
            goto finish_transition;
        case 26:
        case 27:
            frame = motion_playback_actor->frame;
            alternate_frame = motion_playback_actor->pose_frame;
            next = transition_actor->animation;
            next_rec = actor_motion_animation_rec(&next);
            motion_playback_actor->frame = (uint16)(frame + 1);
            motion_playback_actor->pose_frame = (uint16)(alternate_frame + 1);
            state = (sint16)motion_playback_actor->frame;
            val = animation_record_field(next_rec, pose_frames);
            if ((sint32)val < state)
            {
                val = animation_record_field(next_rec, pose_frames);
                motion_playback_actor->frame = (uint16)val;
                motion_playback_actor->pose_frame = (uint16)val;
            }
            next = transition_actor->animation;
            angle = transform_actor->facing[0].heading;
            motion_playback_actor->pose_animation = next;
            state = (sint16)transition_actor->kind;
            transform_actor->angle[1] = (uint16)angle;
            motion_control_actor->pose_variant = (uint8)(state == 26 ? 1 : 2);
            goto finish_transition;
        case 28:
            angle = transform_actor->facing[0].heading;
            next = transition_actor->animation;
            motion_playback_actor->frame = (uint16)1;
            motion_playback_actor->pose_frame = (uint16)1;
            motion_control_actor->turn_mode = (uint8)10;
            motion_playback_actor->mode = (uint16)0;
            combat_actor->rotation_ticks = (uint16)0;
            combat_actor->rotation_step = (uint16)0;
            transform_actor->angle[1] = (uint16)angle;
            motion_playback_actor->pose_animation = next;
            if (snap_pos)
            {
                x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
                z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
                transform_actor->pos[0] = (x);
                transform_actor->pos[2] = (z);
            }
            combat_actor->command_cooldown = (uint16)24;
            goto finish_transition;
        case 29:
            angle = transform_actor->facing[0].heading;
            next = transition_actor->animation;
            motion_control_actor->turn_mode = (uint8)10;
            motion_playback_actor->mode = (uint16)0;
            combat_actor->rotation_ticks = (uint16)0;
            combat_actor->rotation_step = (uint16)0;
            transform_actor->angle[1] = (uint16)angle;
            motion_playback_actor->pose_animation = next;
            goto snap_and_finish;
        case 30:
            motion_control_actor->launch_mode = (uint16)5;
            state = (sint16)motion_control_actor->launch_mode;
            count = (sint16)motion_control_actor->launch_mode;
            x = actor_pose_root[(uint32)(actor - actor_identity)].word[6];
            val = actor_recovery_poses[(uint32)state].animation;
            extra = actor_recovery_poses[(uint32)count].parameter;
            motion_control_actor->airborne_motion = (uint16)1;
            transform_actor->pos[1] = (x);
            transition_actor->animation_id = (uint16)val;
            motion_control_actor->floor_height = (uint16)extra;
            actor_motion_prepare_reaction(actor);
            frame = transition_actor->start_frame;
            next = transition_actor->animation;
            motion_playback_actor->frame = (uint16)frame;
            val = motion_control_actor->vertical_mode;
            motion_playback_actor->pose_frame = (uint16)frame;
            animation = motion_playback_actor->animation;
            animation_rec = actor_motion_animation_rec(&animation);
            motion_control_actor->pos_change_kind = (uint8)1;
            motion_control_actor->velocity_active = (uint16)1;
            motion_playback_actor->mode = (uint16)0;
            motion_playback_actor->pose_animation = next;
            motion_control_actor->vertical_mode = (uint16)(val + 1);
            goto set_recovery_height;
        case 33:
            next = transition_actor->animation;
            state = (sint16)motion_playback_actor->mode;
            motion_playback_actor->frame = (uint16)1;
            motion_playback_actor->pose_frame = (uint16)1;
            motion_playback_actor->pose_animation = next;
            if (!state)
            {
                angle = transform_actor->facing[0].axis;
                count = (sint16)transform_actor->facing[1].quadrant;
                transform_actor->facing[0].heading = (uint16)(angle - 0x8000);
                if (count == 1)
                    transform_actor->facing[0].heading = (uint16)(angle - 0x4000);
                else if (count == 2)
                    transform_actor->facing[0].heading = (uint16)(angle - 0x10000);
                else if (count == 3)
                    transform_actor->facing[0].heading = (uint16)(angle - 0xC000);
                angle = transform_actor->facing[0].heading;
                combat_actor->rotation_ticks = (uint16)16;
                transform_actor->angle[1] = (uint16)angle;
                other_angle = transform_opponent->facing[0].heading;
                delta = (sint16)(other_angle - angle);
                combat_actor->rotation_step = (uint16)(delta / 16);
                goto snap_opponent_position;
            }
            if (state < 0)
                goto face_opponent;
            next = transition_actor->animation;
            next_rec = actor_motion_animation_rec(&next);
            if ((animation_record_field(next_rec, flags) >> 8) & 0x800)
            {
            face_opponent:
                angle = transform_opponent->angle[1];
                transform_actor->facing[0].heading = (uint16)angle;
                transform_actor->angle[1] = (uint16)angle;
            snap_opponent_position:
                x = actor_pose_root[(uint32)(opponent - actor_identity)].word[5];
                transform_actor->pos[0] = (x);
                z = actor_pose_root[(uint32)(opponent - actor_identity)].word[7];
                transform_actor->pos[2] = (z);
            }
            state = (sint16)motion_playback_actor->mode;
            val = motion_playback_actor->mode;
            combat_actor->movement_ticks = (uint16)0;
            combat_actor->movement_step = (uint16)0;
            combat_actor->movement_script_ticks = (uint16)0;
            motion_playback_actor->mode = (uint16)(state < 0 ? 1 : val + 1);
            goto finish_transition;
        case 34:
            if ((sint16)motion_playback_actor->mode >= 0)
            {
                animation = motion_playback_actor->animation;
                animation_rec = actor_motion_animation_rec(&animation);
                val = animation_record_field(animation_rec, command_delay);
                if (val)
                {
                    state = (sint16)motion_playback_actor->frame;
                    extra = animation_record_field(animation_rec, attack_first_frame);
                    if (state < (sint32)extra)
                    {
                        motion_control_actor->counter_pose = (uint8)1;
                        goto recovery_frames;
                    }
                }
                motion_control_actor->counter_pose = (uint8)((sint16)combat_opponent->counter_window_ticks != 0);
            }
        recovery_frames:
            next = transition_actor->animation;
            state = (sint16)motion_playback_actor->mode;
            motion_playback_actor->frame = (uint16)1;
            motion_playback_actor->pose_frame = (uint16)1;
            motion_control_actor->frame_reset = (uint8)1;
            motion_playback_actor->pose_animation = next;
            if (state >= 0)
            {
                angle = transform_actor->facing[0].heading;
                x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
                z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
                angle += 0x8000;
                transform_actor->facing[0].heading = (uint16)angle;
                transform_actor->angle[1] = (uint16)angle;
                transform_actor->pos[0] = (x);
                transform_actor->pos[2] = (z);
                actor_reset_sound_sequence(actor);
            }
            else
            {
                next = transition_actor->animation;
                next_rec = actor_motion_animation_rec(&next);
                if ((animation_record_field(next_rec, flags) >> 8) & 0x800)
                {
                    angle = transform_actor->facing[0].heading;
                    x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
                    z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
                    transform_actor->angle[1] = (uint16)angle;
                    transform_actor->pos[0] = (x);
                    transform_actor->pos[2] = (z);
                }
            }
            state = (sint16)motion_playback_actor->mode;
            val = motion_playback_actor->mode;
            motion_playback_actor->mode = (uint16)(state > 0 ? 0xFFFF : val - 1);
            other_animation = actor_motion_animation_rec(&transition_opponent->animation);
            if (animation_record_field(other_animation, reaction_frames))
            {
                next = transition_actor->animation;
                next_rec = actor_motion_animation_rec(&next);
                val = animation_record_field(other_animation, reaction_frames);
                extra = animation_record_field(next_rec, pose_frames);
                combat_actor->recovery_ticks = (uint16)(val + extra);
            }
            else
            {
                next = transition_actor->animation;
                next_rec = actor_motion_animation_rec(&next);
                val = animation_record_field(other_animation, pose_frames);
                extra = animation_record_field(next_rec, pose_frames);
                delta = (sint32)val - (sint32)extra;
                if (delta > 0)
                    val = animation_record_field(next_rec, pose_frames) + delta;
                else
                    val = animation_record_field(other_animation, pose_frames);
                combat_actor->recovery_ticks = (uint16)val;
                count = (sint16)combat_actor->recovery_ticks;
                if (count < 0)
                {
                    combat_actor->recovery_ticks = (uint16)0;
                    count = (sint16)combat_actor->recovery_ticks;
                }
                if (count >= 301)
                    combat_actor->recovery_ticks = (uint16)300;
            }
            other_animation = actor_motion_animation_rec(&transition_opponent->animation);
            count = animation_record_field(other_animation, command_delay);
            val = (count * 32) / 45 + 34;
            combat_actor->reaction_ticks = (uint16)val;
            if ((sint16)val >= 66)
                combat_actor->reaction_ticks = (uint16)66;
            if ((sint16)combat_actor->reaction_ticks < 35)
                combat_actor->reaction_ticks = (uint16)34;
            combat_actor->movement_ticks = (uint16)0;
            combat_actor->movement_step = (uint16)0;
            combat_actor->movement_script_ticks = (uint16)0;
            goto finish_transition;
        case 35:
            reaction = actor_motion_damage_reaction(transition_actor);
            count = (sint16)reaction[20];
            goto start_recovery_curve;
        case 36:
            x = actor_pose_root[(uint32)(actor - actor_identity)].word[6];
            state = (sint16)motion_control_actor->vertical_mode;
            transform_actor->pos[1] = (x);
            if (!state)
            {
                motion_control_actor->velocity_x = (uint16)0;
                motion_control_actor->velocity_y = (uint16)0;
                motion_control_actor->velocity_z = (uint16)0;
            }
            actor_motion_prepare_reaction(actor);
            frame = transition_actor->start_frame;
            next = transition_actor->animation;
            motion_control_actor->pos_change_kind = (uint8)1;
            motion_control_actor->velocity_active = (uint16)1;
            val = motion_control_actor->vertical_mode;
            motion_playback_actor->mode = (uint16)0;
            motion_playback_actor->frame = (uint16)frame;
            animation = motion_playback_actor->animation;
            animation_rec = actor_motion_animation_rec(&animation);
            motion_playback_actor->pose_frame = (uint16)frame;
            motion_playback_actor->pose_animation = next;
            motion_control_actor->vertical_mode = (uint16)(val + 1);
        set_recovery_height:
            flags = animation_record_field(animation_rec, flags);
            val = 0;
            if (!((flags >> 8) & 0x10))
            {
                count = (sint16)combat_actor->reaction_ticks;
                extra = combat_actor->damage_mag;
                val = extra + count / 2;
            }
            if ((sint16)val >= 66)
                val = 66;
            next = transition_actor->animation;
            next_rec = actor_motion_animation_rec(&next);
            extra = animation_record_field(next_rec, pose_frames);
            combat_actor->reaction_ticks = (uint16)val;
            animation = motion_playback_actor->animation;
            animation_rec = actor_motion_animation_rec(&animation);
            motion_control_actor->turn_mode = (uint8)11;
            combat_actor->recovery_ticks = (uint16)extra;
            flags = animation_record_field(animation_rec, flags);
            if ((flags >> 8) & 0x10)
            {
                reaction = actor_motion_damage_reaction(transition_actor);
                angle = transform_actor->facing[0].movement_heading;
                extra = reaction[14];
                transform_actor->angle[1] = (uint16)(angle + extra);
            }
            else
            {
                transform_actor->angle[1] = (transform_actor->facing[0].movement_heading);
            }
            combat_actor->rotation_ticks = (uint16)0;
            combat_actor->rotation_step = (uint16)0;
            goto snap_and_finish;
        case 37:
        case 38:
        case 39:
        case 40:
        case 41:
        case 42:
        case 43:
            animation = motion_playback_actor->animation;
            animation_rec = actor_motion_animation_rec(&animation);
            flags = animation_record_field(animation_rec, flags);
            val = 0;
            if (!((flags >> 8) & 0x10))
            {
                count = (sint16)combat_actor->reaction_ticks;
                extra = combat_actor->damage_mag;
                val = extra + count / 2;
            }
            if ((sint16)val >= 66)
                val = 66;
            next = transition_actor->animation;
            next_rec = actor_motion_animation_rec(&next);
            reaction = actor_motion_damage_reaction(transition_actor);
            extra = animation_record_field(next_rec, pose_frames);
            combat_actor->reaction_ticks = (uint16)val;
            combat_actor->recovery_ticks = (uint16)extra;
            count = (sint16)reaction[kind == 37 ? 19 : kind == 38 ? 17 : 15];
        start_recovery_curve:
            movement_script = actor_motion_recovery_curve(count);
            combat_actor->movement_script = movement_script;
            if (movement_script)
            {
                val = (uint16)movement_script[0];
                combat_actor->movement_script = movement_script + 1;
                combat_actor->movement_ticks = (uint16)val;
                val = (uint16)movement_script[1];
                combat_actor->movement_script = movement_script + 2;
            }
            else
            {
                combat_actor->movement_ticks = (uint16)0;
                val = 0;
            }
            if (kind >= 39)
            {
                state = (sint16)transition_actor->kind;
                combat_actor->movement_script_ticks = (uint16)(movement_script ? 8 : 0);
                combat_actor->movement_step = (uint16)val;
                reaction = actor_motion_damage_reaction(transition_actor);
                extra = reaction[14];
                angle = (state == 42 ? transform_actor->facing[0].movement_heading : transform_actor->facing[0].axis);
                combat_actor->movement_heading = (uint16)(angle + extra + 0x8000);
                actor_motion_track_recovery_chain(actor);
                next = transition_actor->animation;
                motion_playback_actor->frame = (uint16)1;
                motion_playback_actor->pose_frame = (uint16)1;
                motion_playback_actor->mode = (uint16)0;
                motion_playback_actor->pose_animation = next;
            }
            else
            {
                reaction = actor_motion_damage_reaction(transition_actor);
                combat_actor->movement_script_ticks = (uint16)(movement_script ? 8 : 0);
                combat_actor->movement_step = (uint16)val;
                extra = reaction[kind == 37 ? 18 : 14];
                next = transition_actor->animation;
                motion_playback_actor->frame = (uint16)1;
                motion_playback_actor->pose_frame = (uint16)1;
                angle = transform_actor->facing[0].axis;
                if (kind == 37)
                    combat_actor->reaction_ticks = (uint16)0;
                motion_playback_actor->mode = (uint16)0;
                motion_playback_actor->pose_animation = next;
                combat_actor->movement_heading = (uint16)(angle + extra + 0x8000);
                if (kind != 37)
                {
                    angle = transform_actor->facing[0].movement_heading;
                    motion_control_actor->turn_mode = (uint8)7;
                    combat_actor->rotation_ticks = (uint16)0;
                    combat_actor->rotation_step = (uint16)0;
                    transform_actor->angle[1] = (uint16)angle;
                    goto snap_and_finish;
                }
            }
            angle = transform_actor->facing[0].heading;
            motion_control_actor->turn_mode = (uint8)11;
            combat_actor->rotation_ticks = (uint16)0;
            combat_actor->rotation_step = (uint16)0;
            transform_actor->angle[1] = (uint16)angle;
            goto snap_and_finish;
        default:
            next = transition_actor->animation;
            angle = transform_actor->facing[0].axis;
            motion_playback_actor->frame = (uint16)1;
            motion_playback_actor->pose_frame = (uint16)1;
            motion_playback_actor->pose_animation = next;
            transform_actor->angle[1] = (uint16)angle;
            transform_actor->facing[0].heading = (uint16)angle;
            goto snap_and_finish;
    }
snap_and_finish:
    if (snap_pos)
    {
        x = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
        z = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
        transform_actor->pos[0] = (x);
        transform_actor->pos[2] = (z);
    }
finish_transition:
    next = transition_actor->animation;
    next_rec = actor_motion_animation_rec(&next);
    val = transition_actor->animation_id;
    transition_actor->animation = (ACTOR_ANIMATION_REFERENCE){{(uint32)0}};
    motion_playback_actor->animation = next;
    transition_actor->animation_id = (uint16)0xFFFF;
    motion_control_actor->action = (uint16)val;
    frame = animation_record_field(next_rec, attack_first_frame);
    script = animation_record_field(next_rec, special_script);
    const uint8 *script_header = actor_motion_script_view(animation_resource_payload_input(&next, script), 3);
    val = 0;
    if (frame)
    {
        XASSERT(script_header != NULL);
        if (script_header[2])
            val = 2;
        else if (script_header[0])
            val = 1;
    }
    motion_control_actor->active_seg_count = (uint8)val;
    val = combat_actor->animation_committed ? 1 : motion_playback_actor->frame;
    motion_playback_actor->animation_age = (uint16)val;
    val = transition_actor->kind;
    state = (sint16)motion_playback_actor->mode;
    transition_actor->kind = (uint16)0;
    transition_actor->command_bit7 = (uint16)0;
    transition_actor->command_bit6 = (uint16)0;
    motion_control_actor->script_transition_pending = (uint8)0;
    motion_control_actor->prev_action = (uint16)val;
    count = (sint16)identity_actor->motion_character;
    combat_actor->flagged = (uint8)(state != 0);
    val = 1;
    if (count == 19 && (sint16)motion_playback_actor->frame == 1)
    {
        animation = motion_playback_actor->animation;
        animation_rec = actor_motion_animation_rec(&animation);
        val = animation_record_field(animation_rec, secondary_kind);
        if (val != 1)
            transform_actor->pos[1] = (0);
    }
    return val;
}

static void actor_motion_prepare_reaction(const ACTOR_IDENTITY *actor)
{
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 count, world_height, target_height, initial_height, left, right, sum, radicand, duration, start, difference, next, acceleration, val;
    sint32 amount, level, velocity, state;
    FUNCTION_MARKER(0x8002F074, "SLUS_004.02");
    const ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(actor - actor_identity)];
    animation = actor_motion_animation_rec(&transition_actor->animation);
    transition_actor->start_frame = (uint16)1;
    count = animation_record_field(animation, reaction_frames);
    if (!count)
    {
        animation = actor_motion_animation_rec(&motion_playback_actor->animation);
        count = animation_record_field(animation, pose_frames);
    }
    level = (sint16)motion_control_actor->vertical_mode;
    world_height = actor_pose_root[(uint32)(actor - actor_identity)].word[6];
    target_height = (sint16)motion_control_actor->floor_height;
    amount = (sint16)combat_actor->damage_mag + 7 * (level + 1) + 10;
    state = (sint16)motion_control_actor->launch_mode;
    initial_height = 0 - world_height;
    if (state == 5)
        amount += 10;
    if (amount < 0)
        amount = 0;
    if (amount > 100)
        amount = 100;
    left = actor_contact_state.motion[(uint32)(actor - actor_identity)].root_delta.v[1];
    right = actor_contact_state.motion[(uint32)(actor - actor_identity)].received_delta.v[1];
    level = (sint16)motion_control_actor->vertical_mode;
    motion_control_actor->horizontal_speed = ((uint16)amount);
    sum = left + right;
    val = ((uint32)(sint16)combat_actor->damage_mag << 2) - (uint32)((sint32)sum >> 3) - ((uint32)level * 7 - 40);
    velocity = val;
    if (velocity > 100)
        velocity = 100;
    if (velocity < -100)
        velocity = -100;
    motion_control_actor->velocity_y = ((uint16)(0 - (uint32)velocity));
    radicand = (uint32)(velocity * velocity) + (target_height - initial_height) * 12;
    if ((sint32)radicand < 0)
        radicand = 0 - radicand;
    duration = ((uint32)velocity + geometry_integer_sqrt(radicand)) / 6;
    if ((sint32)duration <= 0)
        duration = 1;
    start = count - duration + 1;
    if ((sint32)start <= 0)
        start = 1;
    if (!(motion_playback_actor->properties & 4) && start != 1)
    {
        duration = duration - 1 + start;
        start = 1;
    }
    else if ((sint16)motion_control_actor->vertical_mode == 0)
    {
        duration += 10;
        start = count - duration + 1;
        if ((sint32)start <= 0)
            start = 1;
    }
    else
    {
        const ACTOR_ANIMATION_RECORD *cur_animation = actor_motion_animation_rec(&motion_playback_actor->animation);
        const ACTOR_ANIMATION_RECORD *next_animation = actor_motion_animation_rec(&transition_actor->animation);
        left = animation_record_field(cur_animation, pose);
        right = animation_record_field(next_animation, pose);
        if (left == right)
        {
            val = (sint16)motion_playback_actor->frame;
            difference = val - start;
            if ((sint32)difference < 0)
                difference = start - val;
            if ((sint32)difference < 10)
            {
                next = (uint32)(sint16)motion_playback_actor->frame - 10;
                if ((sint32)next <= 0)
                    next = 1;
                duration += start - next;
                start = next;
            }
        }
    }
    ++duration;
    acceleration = ((sint32)(duration * (duration * 6)) >> 1);
    val = (uint32)velocity * duration - acceleration + initial_height;
    if ((sint32)val < (sint32)target_height)
    {
        val = target_height - initial_height + acceleration;
        if (!duration)
            val = (sint32)val < 0 ? 1 : 0xFFFFFFFF;
        else
            val = ((sint64)(sint32)val / (sint64)(sint32)duration);
        motion_control_actor->velocity_y = ((uint16)(0 - val));
    }
    combat_actor->movement_script = actor_motion_airborne_steps;
    combat_actor->movement_script_ticks = (uint16)8;
    val = transform_actor->facing[0].axis;
    state = (sint16)motion_control_actor->launch_mode;
    transition_actor->start_frame = ((uint16)start);
    combat_actor->movement_heading = ((uint16)(val - 0x8000));
    if (state == 1)
    {
        animation = actor_motion_animation_rec(&transition_actor->animation);
        motion_control_actor->velocity_y = (uint16)400;
        transition_actor->start_frame = (uint16)6;
        amount = (sint32)animation_record_field(animation, pose_frames) - 6;
        combat_actor->movement_ticks = ((uint16)amount);
        if (amount < 0)
            combat_actor->movement_ticks = (uint16)0;
        val = transform_actor->facing[0].axis;
        combat_actor->movement_step = (uint16)40;
        combat_actor->movement_heading = ((uint16)(val - 0x8000));
    }
    actor_motion.reaction_duration[(uint32)(actor - actor_identity)] = duration;
}

static uint32 actor_motion_select_recovery_pose(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    sint32 action;
    sint32 character;
    sint32 quadrant;
    sint32 speed;
    uint32 active;
    uint32 reaction = 0;
    uint32 pose;
    uint32 first_idx;
    uint32 second_idx;
    uint32 command;
    uint32 val;
    FUNCTION_MARKER(0x8002EE94, "SLUS_004.02");
    const ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(actor - actor_identity)];
    const ACTOR_IDENTITY *identity_opponent = opponent;
    const ACTOR_MOTION_CONTROL *motion_control_opponent = &actor_motion.control[(uint32)(opponent - actor_identity)];
    ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    const ACTOR_MOTION_TRANSITION *transition_opponent = &actor_motion.transition[(uint32)(opponent - actor_identity)];
    ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(actor - actor_identity)];
    action = (sint16)motion_control_actor->action;
    active = action != 0xD62;
    if (action == 0xD63 && (sint16)motion_playback_actor->frame >= 19)
        active = 0;
    action = (sint16)motion_control_actor->action;
    if (action == 0xD64 && (sint16)motion_playback_actor->frame >= 19)
        active = 0;
    if (active)
    {
        character = (sint16)identity_opponent->motion_character;
        if (character == 9)
            reaction = (sint16)motion_control_opponent->action == 0x241;
        if (character == 16 && (sint16)motion_control_opponent->action == 0x14A)
        {
            val = actor_motion_animation_identity(&transition_opponent->animation);
            reaction = 1;
            if (val && transition_opponent->animation_id - 0x848u < 2)
                reaction = 2;
        }
        pose = 1;
        if (reaction != 1 && (reaction == 2 || actor_contact_state.motion[(uint32)(actor - actor_identity)].received_delta.v[1] < 110))
        {
            if ((sint16)motion_control_actor->action == 0xD58)
            {
                pose = 0;
            }
            else
            {
                quadrant = (sint16)transform_actor->facing[0].quadrant;
                pose = quadrant == 1 ? 4 : (quadrant == 3 ? 3 : 0);
            }
        }
    }
    else
    {
        action = (sint16)motion_control_actor->action;
        pose = 2;
        if (action != 0xD62)
        {
            speed = actor_pose_root[(uint32)(actor - actor_identity)].word[6];
            if (speed >= 0)
            {
                speed = (sint16)actor_pose_root[(uint32)(actor - actor_identity)].half[12];
            }
            else
            {
                val = actor_pose_root[(uint32)(actor - actor_identity)].half[12];
                speed = (sint16)(0u - val);
            }
            if (speed >= 1024)
                pose = 0;
        }
    }
    motion_control_actor->launch_mode = ((uint16)pose);
    first_idx = (sint16)motion_control_actor->launch_mode;
    second_idx = (sint16)motion_control_actor->launch_mode;
    command = actor_recovery_poses[first_idx].animation;
    val = actor_recovery_poses[second_idx].parameter;
    transition_actor->animation_id = ((uint16)command);
    motion_control_actor->floor_height = ((uint16)val);
    return val;
}

static uint32 actor_motion_next_attack_window_open(const ACTOR_IDENTITY *object)
{
    uint32 mode;
    ACTOR_ANIMATION_REFERENCE state;
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 threshold;
    uint32 limit;
    sint32 cur;
    FUNCTION_MARKER(0x80031070, "SLUS_004.02");
    const ACTOR_MOTION_CONTROL *motion_control_object = &actor_motion.control[(uint32)(object - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_object = &actor_motion.playback[(uint32)(object - actor_identity)];
    const ACTOR_MOTION_TRANSITION *transition_object = &actor_motion.transition[(uint32)(object - actor_identity)];
    mode = motion_control_object->transition_path;
    state = transition_object->animation;
    if (mode == 3)
        return 0;
    animation = actor_motion_animation_rec(&state);
    threshold = animation_record_field(animation, attack_first_frame);
    if (!threshold)
        return 1;
    if (animation_record_field(animation, pose_frames) < threshold)
        return 0;
    limit = animation_record_field(animation, attack_last_frame);
    cur = (sint16)motion_playback_object->frame;
    return (sint32)limit >= cur;
}

static uint32 actor_motion_track_recovery_chain(const ACTOR_IDENTITY *actor)
{
    uint32 action;
    ACTOR_ANIMATION_REFERENCE rec;
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 val;
    uint32 duration;
    FUNCTION_MARKER(0x80031348, "SLUS_004.02");
    ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    const ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(actor - actor_identity)];
    action = transition_actor->kind;
    if (action - 39 >= 2 && (sint16)action != 43)
        return (sint32)(sint16)action;
    if ((sint16)combat_actor->push_bonus_ticks)
    {
        if ((sint16)combat_actor->recovery_chain_kind == (sint16)action)
        {
            val = combat_actor->push_bonus;
            combat_actor->push_bonus = ((uint16)(val + 1));
        }
    }
    else
    {
        combat_actor->push_bonus = (uint16)0;
    }
    rec = transition_actor->animation;
    action = transition_actor->kind;
    animation = actor_motion_animation_rec(&rec);
    duration = animation_record_field(animation, pose_frames);
    combat_actor->recovery_chain_kind = (uint16)action;
    duration += 10;
    combat_actor->push_bonus_ticks = ((uint16)duration);
    return duration;
}

static uint32 actor_motion_transition_has_attack_window(const ACTOR_IDENTITY *object)
{
    const ACTOR_ANIMATION_RECORD *animation;
    FUNCTION_MARKER(0x80031028, "SLUS_004.02");
    ACTOR_MOTION_TRANSITION *transition_object = &actor_motion.transition[(uint32)(object - actor_identity)];
    animation = actor_motion_animation_rec(&transition_object->animation);
    if (animation_record_field(animation, attack_first_frame))
    {
        sint32 cur = (sint16)transition_object->start_frame;
        uint32 limit = animation_record_field(animation, attack_last_frame);
        if (cur + 1 < (sint32)limit)
            return animation_record_field(animation, pose_frames) >= limit;
    }
    return 0;
}

static uint32 actor_motion_transition_blend_span(sint32 first, sint32 second)
{
    FUNCTION_MARKER(0x800310FC, "SLUS_004.02");
    switch ((sint16)first)
    {
        case 2:
        case 18:
        case 19:
        case 20:
        case 21:
        case 22:
        case 25:
        case 26:
        case 29:
        case 44:
            return (sint32)(sint16)second;
        default:
            return 0;
    }
}

uint32 actor_motion_begin_round(const ACTOR_IDENTITY *object, const ACTOR_IDENTITY *opponent)
{
    ACTOR_ANIMATION_REFERENCE lookup_reference;
    uint32 flags;
    uint32 selection = 1;
    uint32 duration = 1;
    uint32 result;
    FUNCTION_MARKER(0x8002D31C, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_object = object;
    ACTOR_MOTION_PLAYBACK *motion_playback_object = &actor_motion.playback[(uint32)(identity_object - actor_identity)];
    ACTOR_MOTION_TRANSITION *transition_object = &actor_motion.transition[(uint32)(identity_object - actor_identity)];
    if ((uint32)(identity_object - actor_identity))
        flags = pad_input.held[1];
    else
        flags = pad_input.held[0];
    if (round_state.number == 1)
    {
        if (match_control.session.mode != 7)
        {
            if (flags & 0x90)
                selection = 0;
            else if (flags & 0x44)
                selection = 2;
            else
                selection = (randPSX() & 1) ? 0 : 2;
        }
    }
    transition_object->animation_id = (uint16)selection;
    lookup_reference = actor_get_animation(identity_object, transition_object->animation_id);
    motion_playback_object->animation = lookup_reference;
    motion_playback_object->pose_animation = lookup_reference;
    transition_object->animation = lookup_reference;
    if (round_state.number == 1)
    {
        const ACTOR_ANIMATION_RECORD *animation = actor_motion_animation_rec(&motion_playback_object->animation);
        uint32 frames = animation_record_field(animation, pose_frames);
        if (frames >= 151)
            duration = frames - 149;
    }
    motion_playback_object->frame = (uint16)1;
    transition_object->start_frame = (uint16)1;
    transition_object->kind = (uint16)actor_motion_resolve_transition_kind(object, 0);
    transition_object->command_bit7 = (uint16)0;
    transition_object->command_bit6 = (uint16)0;
    result = actor_motion_update(object, opponent);
    motion_playback_object->pose_frame = (uint16)duration;
    motion_playback_object->frame = (uint16)duration;
    return result;
}

uint32 actor_motion_begin_variant_pose(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 variant)
{
    ACTOR_ANIMATION_REFERENCE lookup_reference;
    uint32 buttons, val, remainder;
    sint32 selection;
    FUNCTION_MARKER(0x8002D45C, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(identity_actor - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(identity_actor - actor_identity)];
    ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(identity_actor - actor_identity)];
    buttons = ((uint32)(identity_actor - actor_identity) ? pad_input.held[1] : pad_input.held[0]);
    if (buttons & 0x20)
        variant = 3;
    if (buttons & 0x40)
        variant = 2;
    if (buttons & 0x10)
        variant = 1;
    if (buttons & 0x80)
        variant = 0;
    selection = (sint16)variant;
    if (selection >= 0 && selection <= 3)
        transition_actor->animation_id = (uint16)(0xD67 + selection);
    if ((sint16)identity_actor->model == 38 && (sint16)transition_actor->animation_id == 0xD67)
    {
        remainder = frame_clock.sampled_tick % 3;
        val = remainder == 1 ? 0xD69 : remainder == 2 ? 0xD6A : 0xD68;
        transition_actor->animation_id = (uint16)val;
    }
    lookup_reference = actor_get_animation(identity_actor, transition_actor->animation_id);
    val = actor_motion_animation_identity(&lookup_reference);
    motion_playback_actor->animation = lookup_reference;
    motion_playback_actor->pose_animation = lookup_reference;
    transition_actor->animation = lookup_reference;
    motion_playback_actor->frame = (uint16)1;
    transition_actor->start_frame = (uint16)1;
    val = actor_motion_resolve_transition_kind(actor, 6);
    transition_actor->kind = (uint16)val;
    transition_actor->command_bit7 = (uint16)0;
    transition_actor->command_bit6 = (uint16)0;
    transform_actor->pos[1] = (0);
    return actor_motion_update(actor, opponent);
}

uint32 actor_motion_begin_pose_3436(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    ACTOR_ANIMATION_REFERENCE lookup_reference;
    uint32 val;
    FUNCTION_MARKER(0x8002D5F0, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(identity_actor - actor_identity)];
    ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(identity_actor - actor_identity)];
    transition_actor->animation_id = (uint16)3436;
    lookup_reference = actor_get_animation(identity_actor, 3436);
    val = actor_motion_animation_identity(&lookup_reference);
    motion_playback_actor->animation = lookup_reference;
    motion_playback_actor->pose_animation = lookup_reference;
    transition_actor->animation = lookup_reference;
    motion_playback_actor->frame = (uint16)1;
    transition_actor->start_frame = (uint16)1;
    val = actor_motion_resolve_transition_kind(actor, 6);
    transition_actor->kind = ((uint16)val);
    transition_actor->command_bit7 = (uint16)0;
    transition_actor->command_bit6 = (uint16)0;
    return actor_motion_update(actor, opponent);
}

uint32 actor_motion_begin_pose_3429(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    ACTOR_ANIMATION_REFERENCE lookup_reference;
    uint32 val;
    FUNCTION_MARKER(0x8002D66C, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(identity_actor - actor_identity)];
    ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(identity_actor - actor_identity)];
    transition_actor->animation_id = (uint16)3429;
    lookup_reference = actor_get_animation(identity_actor, 3429);
    val = actor_motion_animation_identity(&lookup_reference);
    motion_playback_actor->animation = lookup_reference;
    motion_playback_actor->pose_animation = lookup_reference;
    transition_actor->animation = lookup_reference;
    motion_playback_actor->frame = (uint16)1;
    transition_actor->start_frame = (uint16)1;
    val = actor_motion_resolve_transition_kind(actor, 6);
    transition_actor->kind = ((uint16)val);
    transition_actor->command_bit7 = (uint16)0;
    transition_actor->command_bit6 = (uint16)0;
    return actor_motion_update(actor, opponent);
}

uint32 actor_motion_begin_pose(const ACTOR_IDENTITY *actor, uint32 animation)
{
    ACTOR_ANIMATION_REFERENCE lookup_reference;
    uint32 val;
    FUNCTION_MARKER(0x8002D6E8, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(identity_actor - actor_identity)];
    ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(identity_actor - actor_identity)];
    transition_actor->animation_id = ((uint16)animation);
    lookup_reference = actor_get_animation(identity_actor, animation);
    val = actor_motion_animation_identity(&lookup_reference);
    motion_playback_actor->animation = lookup_reference;
    motion_playback_actor->pose_animation = lookup_reference;
    transition_actor->animation = lookup_reference;
    motion_playback_actor->frame = (uint16)1;
    transition_actor->start_frame = (uint16)1;
    val = actor_motion_resolve_transition_kind(actor, 0);
    transition_actor->kind = ((uint16)val);
    transition_actor->command_bit7 = (uint16)0;
    transition_actor->command_bit6 = (uint16)0;
    return actor_motion_update(actor, actor);
}

static uint32 actor_motion_copy_partner_transition(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    ACTOR_ANIMATION_REFERENCE lookup_reference;
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 motion, result;
    FUNCTION_MARKER(0x8002D75C, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(identity_actor - actor_identity)];
    ACTOR_MOTION_TRANSITION *transition_opponent = &actor_motion.transition[(uint32)(opponent - actor_identity)];
    ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(identity_actor - actor_identity)];
    animation = actor_motion_animation_rec(&transition_opponent->animation);
    motion = actor_motion_animation_reaction(animation)[0];
    transition_actor->animation_id = ((uint16)motion);
    lookup_reference = actor_get_animation(identity_actor, motion);
    result = actor_motion_animation_identity(&lookup_reference);
    transition_actor->animation = lookup_reference;
    motion_playback_actor->frame = (uint16)1;
    transition_actor->start_frame = (uint16)1;
    result = actor_motion_resolve_transition_kind(actor, 34);
    transition_actor->kind = ((uint16)result);
    result = transition_opponent->command_bit7;
    transition_actor->command_bit7 = ((uint16)result);
    transition_opponent->command_bit7 = (uint16)0;
    transition_actor->command_bit6 = (uint16)0;
    return result;
}

uint32 actor_motion_begin_pose_3430(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    ACTOR_ANIMATION_REFERENCE lookup_reference;
    uint32 val;
    FUNCTION_MARKER(0x8002D82C, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(identity_actor - actor_identity)];
    ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(identity_actor - actor_identity)];
    ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(identity_actor - actor_identity)];
    transition_actor->animation_id = (uint16)3430;
    lookup_reference = actor_get_animation(identity_actor, 3430);
    val = actor_motion_animation_identity(&lookup_reference);
    transition_actor->animation = lookup_reference;
    motion_playback_actor->frame = (uint16)1;
    transition_actor->start_frame = (uint16)1;
    val = actor_motion_resolve_transition_kind(actor, 6);
    transition_actor->kind = ((uint16)val);
    transition_actor->command_bit7 = (uint16)0;
    transition_actor->command_bit6 = (uint16)0;
    combat_actor->guarded = (uint8)0;
    combat_actor->hit = (uint8)1;
    motion_playback_actor->guard_mask = (uint16)0;
    return actor_motion_update(actor, opponent);
}

static uint32 actor_motion_select_hit_command(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 initial_return_sequence)
{
    ACTOR_ANIMATION_REFERENCE lookup_reference;
    ACTOR_ANIMATION_REFERENCE command_src;
    uint32 val;
    const ACTOR_ANIMATION_RECORD *animation;
    const ACTOR_COMMAND_ROW *command;
    uint32 frame;
    uint32 sequence;
    uint32 duration;
    FUNCTION_MARKER(0x8002D8B4, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_opponent = opponent;
    ACTOR_MOTION_CONTROL *motion_control_opponent = &actor_motion.control[(uint32)(opponent - actor_identity)];
    const ACTOR_IDENTITY *identity_actor = actor;
    ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(identity_actor - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_opponent = &actor_motion.playback[(uint32)(opponent - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(identity_actor - actor_identity)];
    ACTOR_COMBAT_STATE *combat_opponent = &actor_combat[(uint32)(opponent - actor_identity)];
    ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(identity_actor - actor_identity)];
    ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(identity_actor - actor_identity)];
    if ((sint16)identity_opponent->character == 17)
        return 17;
    val = combat_actor->contact_pending;
    combat_actor->damage_override = (uint16)0;
    if (!val)
        return val;
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    command_src = motion_playback_actor->animation;
    frame = (sint16)motion_playback_actor->frame;
    sequence = animation_record_field(animation, commands);
    command = actor_input_select_hit_command(command_src, sequence, frame, actor, opponent, initial_return_sequence);
    if (!command || command->input == 0xC000)
        return 0xC000;
    val = command->animation_key;
    transition_actor->animation_id = ((uint16)val);
    lookup_reference = actor_get_animation(identity_actor, val);
    val = actor_motion_animation_identity(&lookup_reference);
    transition_actor->animation = lookup_reference;
    val = command->expansion_count;
    frame = motion_playback_actor->frame;
    transition_actor->start_frame = ((uint16)val);
    val = command->last_frame;
    motion_control_actor->reaction_active = (uint8)0;
    combat_actor->contact_pending = (uint8)0;
    combat_actor->guarded = (uint8)0;
    combat_actor->hit = (uint8)0;
    combat_actor->hit_pause_ticks = (uint16)0;
    motion_playback_actor->frame_offset = ((uint16)(val - frame));
    combat_opponent->attack_connected = (uint8)0;
    motion_control_opponent->attack_seen[0] = (uint8)0;
    motion_control_opponent->attack_seen[1] = (uint8)0;
    motion_control_opponent->attack_seen[2] = (uint8)0;
    motion_control_opponent->attack_registered = (uint8)0;
    val = command->action;
    val = actor_motion_resolve_transition_kind(actor, val & 0x3F);
    transition_actor->kind = ((uint16)val);
    transition_actor->command_bit7 = (uint16)0;
    transition_actor->command_bit6 = (uint16)0;
    actor_contact_state.result[(uint32)(identity_actor - actor_identity)][1].flags[ACTOR_HIT_ACTIVE] = 0;
    actor_contact_state.result[(uint32)(identity_actor - actor_identity)][0].flags[ACTOR_HIT_ACTIVE] = 0;
    duration = motion_playback_opponent->power;
    val = ((sint32)(sint16)duration / 2 + 25);
    combat_actor->damage_override = ((uint16)val);
    return val;
}

uint32 actor_motion_select_script_transition(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 initial_return_sequence)
{
    ACTOR_ANIMATION_REFERENCE lookup_reference;
    ACTOR_ANIMATION_REFERENCE command_src;
    uint32 val;
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 sequence;
    const ACTOR_COMMAND_ROW *command;
    const ACTOR_COMMAND_ROW *following;
    uint32 frame_bits;
    uint32 flags;
    uint32 saved_angle;
    uint32 angle_delta;
    uint32 start;
    uint32 limit;
    uint32 result;
    sint32 frame;
    sint32 dir;
    sint32 next_frame;
    FUNCTION_MARKER(0x8002D9E8, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    ACTOR_INPUT_SAMPLES *samples = &actor_input_state.samples[(uint32)(identity_actor - actor_identity)];
    ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(identity_actor - actor_identity)];
    ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(identity_actor - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(identity_actor - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(identity_actor - actor_identity)];
    ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(identity_actor - actor_identity)];
    val = actor_motion_animation_identity(&transition_actor->animation);
    motion_playback_actor->frame_offset = (uint16)0xFFFF;
    if (val)
        return 0xFFFFFFFF;
    if ((sint16)combat_actor->command_cooldown >= 26)
        return 0;
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    command_src = motion_playback_actor->animation;
    frame = (sint16)motion_playback_actor->frame;
    sequence = animation_record_field(animation, commands);
    command = actor_input_select_script_command(command_src, sequence, frame, identity_actor, opponent, initial_return_sequence);
    if (command->input != 0xC000)
    {
        val = command->animation_key;
        transition_actor->animation_id = ((uint16)val);
        lookup_reference = actor_get_animation(identity_actor, val);
        val = actor_motion_animation_identity(&lookup_reference);
        transition_actor->animation = lookup_reference;
        val = command->last_frame;
        frame_bits = motion_playback_actor->frame;
        motion_playback_actor->frame_offset = ((uint16)(val - frame_bits));
        val = command->action;
        val = actor_motion_resolve_transition_kind(actor, val & 0x3F);
        transition_actor->kind = ((uint16)val);
        flags = command->action;
        transition_actor->command_bit7 = ((uint16)(flags >> 7));
        flags = command->action;
        dir = (sint16)motion_playback_actor->frame_step;
        transition_actor->command_bit6 = ((uint16)((flags >> 6) & 1));
        val = dir < 0 ? command->last_frame : command->expansion_count;
        transition_actor->start_frame = ((uint16)val);
        if ((sint16)transition_actor->start_frame == 255)
        {
            animation = actor_motion_animation_rec(&motion_playback_actor->animation);
            val = animation_record_field(animation, pose_frames);
            transition_actor->start_frame = ((uint16)val);
        }
        motion_control_actor->transition_path = (uint8)2;
        return 2;
    }
    start = command->first_frame;
    frame = (sint16)motion_playback_actor->frame;
    if (frame >= (sint32)start - 5)
    {
        if (frame >= (sint32)start)
            goto check_window;
        if ((sint16)motion_playback_actor->frame_step > 0)
        {
            val = samples->cursor;
            if (samples->frames[val] & 0xF0)
                goto try_transition;
        }
    }
    frame = (sint16)motion_playback_actor->frame;
    start = command->first_frame;
    if (frame < (sint32)start)
        goto check_mode;
    frame = (sint16)motion_playback_actor->frame;
check_window:
    limit = command->last_frame;
    if ((sint32)limit >= frame && (sint16)motion_playback_actor->frame_step > 0)
        goto try_transition;
check_mode:
    if (match_control.session.mode != 7)
        goto fallback;
    const BALL_PLAYER_CONTROL *ball_player = &ball_control.player[(uint32)identity_actor->side];
    val = ball_player->transition_frame;
    if (!val)
        goto fallback;
    frame = (sint16)motion_playback_actor->frame;
    val = ball_player->transition_frame;
    if (frame < (sint32)val || (sint16)motion_playback_actor->frame_step <= 0)
        goto fallback;
try_transition:
    lookup_reference = actor_get_animation(identity_actor, command->animation_key);
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    saved_angle = transform_actor->facing[0].heading;
    angle_delta = animation_record_field(animation, turn_delta);
    animation = actor_motion_animation_rec(&lookup_reference);
    command_src = lookup_reference;
    sequence = animation_record_field(animation, commands);
    transform_actor->facing[0].heading = ((uint16)(saved_angle + angle_delta));
    actor_update_facing(actor, opponent);
    following = actor_input_select_script_command(command_src, sequence, 1, identity_actor, opponent, sequence);
    transform_actor->facing[0].heading = ((uint16)saved_angle);
    actor_update_facing(actor, opponent);
    if (following->input != 0xC000)
    {
        val = following->animation_key;
        transition_actor->animation_id = ((uint16)val);
        lookup_reference = actor_get_animation(identity_actor, val);
        val = actor_motion_animation_identity(&lookup_reference);
        transition_actor->animation = lookup_reference;
        val = command->first_frame;
        transition_actor->start_frame = ((uint16)val);
        flags = command->action;
        frame_bits = motion_playback_actor->frame;
        transition_actor->command_bit6 = ((uint16)((flags >> 6) & 1));
        val = following->last_frame;
        motion_playback_actor->frame_offset = ((uint16)(val - frame_bits));
        val = following->action;
        val = actor_motion_resolve_transition_kind(actor, val & 0x3F);
        transition_actor->kind = ((uint16)val);
        flags = following->action;
        motion_control_actor->script_transition_pending = (uint8)1;
        motion_control_actor->transition_path = (uint8)3;
        transition_actor->command_bit7 = ((uint16)(flags >> 7));
        return 3;
    }
fallback:
    frame = (sint16)motion_playback_actor->frame;
    dir = (sint16)motion_playback_actor->frame_step;
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    next_frame = frame + dir;
    limit = animation_record_field(animation, pose_frames);
    frame_bits = motion_playback_actor->frame;
    result = (sint32)limit < next_frame;
    if (!result && next_frame > 0)
        return result;
    transition_actor->start_frame = ((uint16)frame_bits);
    val = command->animation_key;
    transition_actor->animation_id = ((uint16)val);
    lookup_reference = actor_get_animation(identity_actor, val);
    val = actor_motion_animation_identity(&lookup_reference);
    transition_actor->animation = lookup_reference;
    val = command->action;
    val = actor_motion_resolve_transition_kind(actor, val & 0x3F);
    transition_actor->kind = ((uint16)val);
    flags = command->action;
    transition_actor->command_bit7 = ((uint16)(flags >> 7));
    flags = command->action;
    motion_control_actor->script_transition_pending = (uint8)1;
    motion_control_actor->transition_path = (uint8)4;
    transition_actor->command_bit6 = ((uint16)((flags >> 6) & 1));
    return 4;
}

uint32 actor_motion_select_damage_transition(const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    ACTOR_ANIMATION_REFERENCE lookup_reference;
    uint32 action;
    uint32 offset;
    uint32 val;
    uint32 flags;
    const uint16 *reaction;
    uint32 frame;
    sint32 quadrant;
    FUNCTION_MARKER(0x8002EBA4, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    const ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(identity_actor - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(identity_actor - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(identity_actor - actor_identity)];
    ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(identity_actor - actor_identity)];
    if (combat_actor->guarded)
    {
        action = 35;
        offset = 20;
        goto select_pair;
    }
    val = combat_actor->airborne;
    if (!val)
    {
        const ACTOR_ANIMATION_RECORD *animation = actor_motion_animation_rec(&motion_playback_actor->animation);
        val = animation_record_field(animation, action_flags) & 0x400;
    }
    if (val)
    {
        val = actor_motion_resolve_transition_kind(actor, 36);
        transition_actor->kind = ((uint16)val);
        actor_motion_select_recovery_pose(actor, opponent);
        goto finalize;
    }
    flags = motion_playback_actor->properties;
    if (flags & 0x200)
    {
        val = actor_motion_resolve_transition_kind(actor, 37);
        reaction = actor_motion_damage_reaction(transition_actor);
        transition_actor->kind = ((uint16)val);
        val = reaction[13];
        transition_actor->animation_id = ((uint16)val);
        goto finalize;
    }
    if (flags & 4)
    {
        val = actor_motion_resolve_transition_kind(actor, 37);
        reaction = actor_motion_damage_reaction(transition_actor);
        transition_actor->kind = ((uint16)val);
        val = reaction[12];
        transition_actor->animation_id = ((uint16)val);
        goto finalize;
    }
    if (combat_actor->counter_hit)
    {
        action = 38;
        offset = 4;
        goto select_pair;
    }
    quadrant = (sint16)transform_actor->facing[0].quadrant;
    if (quadrant == 0)
    {
        action = 42;
        offset = 0;
    }
    else if (quadrant == 1)
    {
        action = 39;
        offset = 8;
    }
    else if (quadrant == 2)
    {
        action = 43;
        offset = 16;
    }
    else if (quadrant == 3)
    {
        action = 40;
        offset = 12;
    }
    else
    {
        goto finalize;
    }
select_pair:
    val = actor_motion_resolve_transition_kind(actor, action);
    flags = motion_playback_actor->properties;
    transition_actor->kind = ((uint16)val);
    reaction = actor_motion_damage_reaction(transition_actor);
    val = reaction[offset / 2 + ((flags & 2) ? 0 : 1)];
    transition_actor->animation_id = ((uint16)val);
finalize:
    action = (sint16)transition_actor->animation_id;
    frame = motion_playback_actor->frame;
    transition_actor->command_bit7 = (uint16)0;
    transition_actor->command_bit6 = (uint16)0;
    transition_actor->start_frame = ((uint16)frame);
    lookup_reference = actor_get_animation(identity_actor, action);
    val = actor_motion_animation_identity(&lookup_reference);
    transition_actor->animation = lookup_reference;
    return val;
}

static uint32 actor_motion_resolve_transition_kind(const ACTOR_IDENTITY *object, uint32 mode)
{
    uint32 idx = (sint32)(sint16)(mode - 2);
    FUNCTION_MARKER(0x80030F68, "SLUS_004.02");
    ACTOR_MOTION_TRANSITION *transition_object = &actor_motion.transition[(uint32)(object - actor_identity)];
    if (idx < 24)
    {
        switch (idx)
        {
            case 0:
                if (actor_motion_transition_has_attack_window(object))
                    mode = 20;
                break;
            case 10:
            case 11:
            case 12:
            case 13:
            {
                const ACTOR_ANIMATION_RECORD *animation = actor_motion_animation_rec(&transition_object->animation);
                if (!animation_record_field(animation, attack_first_frame))
                    mode = 11;
                break;
            }
            case 14:
                mode = 16;
                break;
            case 18:
            case 19:
                if (!actor_motion_transition_has_attack_window(object))
                    mode = 11;
                break;
            case 23:
                if (actor_motion_transition_has_attack_window(object))
                    mode = 22;
                break;
            default:
                break;
        }
    }
    return (sint32)(sint16)mode;
}

uint32 actor_motion_get_blend_span(const ACTOR_IDENTITY *object)
{
    sint32 first;
    sint32 second;
    uint32 result;
    FUNCTION_MARKER(0x800310CC, "SLUS_004.02");
    const ACTOR_MOTION_TRANSITION *transition_object = &actor_motion.transition[(uint32)(object - actor_identity)];
    first = (sint16)transition_object->kind;
    second = (sint16)transition_object->start_frame;
    result = actor_motion_transition_blend_span(first, second);
    return (sint32)(sint16)result;
}

uint32 actor_motion_should_hold_pose(const ACTOR_IDENTITY *actor)
{
    const ACTOR_ANIMATION_RECORD *animation;
    FUNCTION_MARKER(0x8003C9B4, "SLUS_004.02");
    const ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    const ACTOR_MOTION_TRANSITION *transition_actor = &actor_motion.transition[(uint32)(actor - actor_identity)];
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    if ((animation_record_field(animation, flags) >> 8) & 2)
        return 1;
    if (motion_control_actor->hold_pose)
        return 1;
    if (transition_actor->command_bit6)
        return 1;
    if ((sint16)motion_control_actor->vertical_mode)
        return 1;
    return combat_actor->airborne && motion_control_actor->reaction_active ? 1 : 0;
}

uint32 actor_motion_frames_until_transition(const ACTOR_IDENTITY *object)
{
    FUNCTION_MARKER(0x8003CA9C, "SLUS_004.02");
    const ACTOR_MOTION_CONTROL *motion_control_object = &actor_motion.control[(uint32)(object - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_object = &actor_motion.playback[(uint32)(object - actor_identity)];
    const ACTOR_MOTION_TRANSITION *transition_object = &actor_motion.transition[(uint32)(object - actor_identity)];
    if (actor_motion_animation_identity(&transition_object->animation))
    {
        sint32 first = (sint16)motion_playback_object->frame;
        sint32 second = (sint16)transition_object->start_frame;
        if (first < second && motion_control_object->transition_path != 3)
        {
            sint32 result = second - first + 1;
            return result < 0 ? 0 : (uint32)result;
        }
    }
    return 0;
}

uint32 actor_motion_frames_until_end(const ACTOR_IDENTITY *object)
{
    const ACTOR_ANIMATION_RECORD *animation;
    ACTOR_ANIMATION_REFERENCE state;
    uint32 limit;
    FUNCTION_MARKER(0x8003CAF0, "SLUS_004.02");
    ACTOR_MOTION_PLAYBACK *motion_playback_object = &actor_motion.playback[(uint32)(object - actor_identity)];
    const ACTOR_MOTION_TRANSITION *transition_object = &actor_motion.transition[(uint32)(object - actor_identity)];
    state = transition_object->animation;
    animation = actor_motion_animation_rec(&motion_playback_object->animation);
    limit = animation_record_field(animation, pose_frames);
    if (!actor_motion_animation_identity(&state))
    {
        sint32 cur = (sint16)motion_playback_object->frame;
        sint32 remaining = (sint32)limit - cur;
        if (remaining < 16)
        {
            sint32 result = remaining + 1;
            if ((sint16)motion_playback_object->frame_step <= 0)
                result = cur;
            return result < 2 ? 0 : (uint32)result;
        }
    }
    return 0;
}

uint32 actor_motion_update_pose_frame(const ACTOR_IDENTITY *object, REPLAY_ACTOR_TRACK track)
{
    const ACTOR_ANIMATION_RECORD *animation;
    ACTOR_ANIMATION_REFERENCE pose_src;
    sint32 frame;
    uint32 data;
    uint32 result;
    FUNCTION_MARKER(0x8003A87C, "SLUS_004.02");
    ACTOR_TRANSFORM *transform_object = &actor_transform[(uint32)(object - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_object = &actor_motion.playback[(uint32)(object - actor_identity)];
    replay_update_actor(object, track);
    actor_motion_update_scale(object);
    animation = actor_motion_pose_rec(object);
    pose_src = motion_playback_object->pose_animation;
    frame = (sint16)motion_playback_object->pose_frame;
    data = animation_record_field(animation, pose);
    actor_pose_decode_root(actor_pose_stream_src(animation_resource_payload_input(&pose_src, data)), actor_pose_decode_workspace.root_translation, frame - 1);
    transform_object->root_offset[0] = (actor_pose_decode_workspace.root_translation[0]);
    transform_object->root_offset[1] = (actor_pose_decode_workspace.root_translation[1]);
    transform_object->root_offset[2] = (actor_pose_decode_workspace.root_translation[2]);
    actor_motion_scale_vector(&transform_object->root_offset[0], &transform_object->root_offset[1], &transform_object->root_offset[2], object);
    animation = actor_motion_animation_rec(&motion_playback_object->animation);
    pose_src = motion_playback_object->animation;
    frame = (sint16)motion_playback_object->frame;
    data = animation_record_field(animation, pose);
    actor_pose_decode_channels(actor_pose_stream_src(animation_resource_payload_input(&pose_src, data)), &actor_pose_decode_workspace.pose, frame - 1);
    actor_motion_apply_root_delta(object);
    if (round_state.replay_step)
    {
        if (!actor_pose_decode_workspace.skip_blend_once)
            actor_pose_update_blend(object);
    }
    actor_pose_decode_workspace.skip_blend_once = 0;
    replay_rec_actor(object, track);
    actor_pose_update_root_transform(object, track);
    actor_render_update_tex_animation(object, track);
    if ((sint16)game_flow.scr != 6)
        actor_render_update_tex_switch(object);
    actor_render_update_pose(object, track);
    result = frame_clock.catch_up_frame;
    if (!result)
        result = actor_render_draw_actor(object);
    return result;
}

static uint32 actor_motion_apply_root_delta(const ACTOR_IDENTITY *actor)
{
    uint16 pos[3];
    const ACTOR_ANIMATION_RECORD *animation;
    ACTOR_ANIMATION_REFERENCE pose_src;
    uint32 result, data, idx, c, s, x, z, product, origin;
    sint32 last, elapsed;
    FUNCTION_MARKER(0x8003A9C8, "SLUS_004.02");
    ACTOR_TRANSFORM *transform_actor = &actor_transform[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    result = motion_control_actor->root_delta_pending;
    if (!result)
        return result;
    last = (sint16)motion_playback_actor->pose_frame;
    elapsed = (sint16)motion_playback_actor->frame_step;
    elapsed = last - elapsed - 1;
    motion_control_actor->root_delta_pending = (uint8)0;
    if (elapsed < 0)
        elapsed = 0;
    animation = actor_motion_pose_rec(actor);
    pose_src = motion_playback_actor->pose_animation;
    data = animation_record_field(animation, pose);
    actor_pose_decode_root(actor_pose_stream_src(animation_resource_payload_input(&pose_src, data)), pos, elapsed);
    actor_motion_scale_vector(pos, pos + 1, pos + 2, actor);
    idx = (sint16)transform_actor->angle[1];
    x = (sint32)(sint16)pos[0];
    idx = ((uint32)((sint32)(0x8000 - idx) >> 3)) & 0x1FFE;
    c = rcos((idx) >> 1);
    product = x * c;
    z = (sint32)(sint16)pos[2];
    s = rsin((idx) >> 1);
    product -= z * s;
    if ((sint32)product < 0)
        product += 4095;
    origin = actor_pose_root[(uint32)(actor - actor_identity)].word[5];
    result = origin - (uint32)((sint32)product >> 12);
    transform_actor->pos[0] = (result);
    s = rsin((idx) >> 1);
    product = x * s;
    c = rcos((idx) >> 1);
    product += z * c;
    if ((sint32)product < 0)
        product += 4095;
    origin = actor_pose_root[(uint32)(actor - actor_identity)].word[7];
    result = origin - (uint32)((sint32)product >> 12);
    transform_actor->pos[2] = (result);
    return result;
}

uint32 actor_motion_adjust_pose_mode(const ACTOR_IDENTITY *object)
{
    uint32 mode;
    const ACTOR_ANIMATION_RECORD *animation;
    uint32 result;
    sint32 cur;
    uint32 limit;
    FUNCTION_MARKER(0x8004096C, "SLUS_004.02");
    ACTOR_MOTION_PLAYBACK *motion_playback_object = &actor_motion.playback[(uint32)(object - actor_identity)];
    mode = motion_playback_object->hit_height;
    if (mode - 1 >= 13)
        return 0x80020000;
    if (mode != 9)
        return 0x800409E0;
    animation = actor_motion_animation_rec(&motion_playback_object->animation);
    result = animation_record_field(animation, secondary_kind);
    if (!result)
        return result;
    cur = (sint16)motion_playback_object->frame;
    limit = animation_record_field(animation, secondary_kind);
    if (cur < (sint32)limit)
        return 1;
    result = motion_playback_object->properties | 4;
    motion_playback_object->properties = (result);
    return result;
}

uint32 actor_motion_should_blend_pose(const ACTOR_IDENTITY *object)
{
    const ACTOR_ANIMATION_RECORD *animation;
    FUNCTION_MARKER(0x8003C87C, "SLUS_004.02");
    const ACTOR_MOTION_CONTROL *motion_control_object = &actor_motion.control[(uint32)(object - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_object = &actor_motion.playback[(uint32)(object - actor_identity)];
    animation = actor_motion_animation_rec(&motion_playback_object->animation);
    if ((animation_record_field(animation, flags) & 0x100) || motion_control_object->blend_trigger || (motion_control_object->guard_retained | motion_control_object->alternate_pose))
        return 1;
    return 0;
}

uint32 actor_motion_blend_window(const ACTOR_IDENTITY *actor)
{
    uint32 prev;
    ACTOR_ANIMATION_REFERENCE animation;
    const ACTOR_ANIMATION_RECORD *rec;
    uint32 len;
    uint32 start;
    sint32 frame;
    sint32 remaining;
    sint32 span;
    FUNCTION_MARKER(0x8003C8F0, "SLUS_004.02");
    const ACTOR_POSE_BLEND *blend_actor = &actor_pose_blend[(uint32)(actor - actor_identity)];
    const ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    const ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    prev = blend_actor->prev_animation_identity;
    animation = motion_playback_actor->animation;
    if (prev == actor_motion_animation_identity(&animation) && motion_control_actor->transition_path != 3)
        return 0;
    if (!combat_actor->animation_committed)
        return 0;
    rec = actor_motion_animation_rec(&animation);
    len = animation_record_field(rec, pose_frames);
    frame = (sint16)motion_playback_actor->frame;
    remaining = (sint32)len - frame;
    if (remaining <= 0)
        return 0;
    start = animation_record_field(rec, attack_first_frame);
    if (start && frame < (sint32)start)
    {
        span = (sint32)start - frame;
        if (span >= 17)
            span = 16;
    }
    else
    {
        span = (sint16)motion_playback_actor->mode < 0 ? 16 : 4;
    }
    if (remaining < span)
        span = remaining;
    return span < 2 ? 0 : (uint32)span;
}

uint32 actor_motion_is_action_six(const ACTOR_IDENTITY *object)
{
    FUNCTION_MARKER(0x80061A44, "SLUS_004.02");
    const ACTOR_MOTION_CONTROL *motion_control_object = &actor_motion.control[(uint32)(object - actor_identity)];
    return (sint16)motion_control_object->action == 6;
}

static void actor_motion_update_scale(const ACTOR_IDENTITY *object)
{
    sint16 result;
    ACTOR_TRANSFORM *transform_object = &actor_transform[(uint32)(object - actor_identity)];
    FUNCTION_MARKER(0x8003890C, "SLUS_004.02");
    const ACTOR_ROUTING *routing_object = &actor_routing[(uint32)(object - actor_identity)];
    const ACTOR_MOTION_PLAYBACK *motion_playback_object = &actor_motion.playback[(uint32)(object - actor_identity)];
    if ((sint16)motion_playback_object->mode < 0)
        result = actor_transform[routing_object->flagged_peer].model_scale;
    else
        result = transform_object->model_scale;
    transform_object->motion_scale = result;
}

void actor_motion_scale_vector(uint16 *first, uint16 *second, uint16 *third, const ACTOR_IDENTITY *object)
{
    sint32 factor;
    sint32 val;
    FUNCTION_MARKER(0x80038970, "SLUS_004.02");
    factor = actor_transform[(uint32)(object - actor_identity)].motion_scale;
    val = ((sint16)*first * factor) >> 12;
    *first = val;
    val = ((sint16)*second * factor) >> 12;
    *second = val;
    val = ((sint16)*third * factor) >> 12;
    *third = val;
}

uint32 actor_motion_update_hit_commands(void)
{
    uint32 first_slot;
    uint32 second_slot;
    const ACTOR_IDENTITY *opponent;
    uint32 initial_return_sequence;
    FUNCTION_MARKER(0x80045104, "SLUS_004.02");
    if (frame_clock.i & 1)
    {
        first_slot = 0;
        second_slot = 1;
    }
    else
    {
        first_slot = 1;
        second_slot = 0;
    }
    opponent = actor_select_peer(&actor_identity[first_slot]);
    initial_return_sequence = 0x800A9228 + (uint32)(opponent - actor_identity) * 6284;
    actor_motion_select_hit_command(&actor_identity[first_slot], opponent, initial_return_sequence);
    opponent = actor_select_peer(&actor_identity[second_slot]);
    initial_return_sequence = 0x800A9228 + (uint32)(opponent - actor_identity) * 6284;
    actor_motion_select_hit_command(&actor_identity[second_slot], opponent, initial_return_sequence);
    if (match_control.session.mode != 8)
        return 8;
    opponent = actor_select_peer(&actor_identity[2]);
    initial_return_sequence = 0x800A9228 + (uint32)(opponent - actor_identity) * 6284;
    return actor_motion_select_hit_command(&actor_identity[2], opponent, initial_return_sequence);
}

uint32 actor_motion_reserved_storage_size(uint32 small)
{
    FUNCTION_MARKER(0x800697B8, "SLUS_004.02");
    return small != 0 ? 0x70800 : 0xEF808;
}

uint32 actor_motion_update_frame(void)
{
    uint32 candidates[3];
    uint32 count = 0;
    uint32 actor_count;
    uint32 idx;
    uint32 first_idx;
    uint32 second_idx;
    uint32 third_idx;
    uint32 third_slot = 3;
    uint32 opponent_idx;
    uint32 mode;
    FUNCTION_MARKER(0x8004559C, "SLUS_004.02");
    actor_count = match_control.session.mode == 8 ? 3 : 2;
    for (idx = 0; idx < actor_count; ++idx)
    {
        uint32 slot = idx;
        const ACTOR_MOTION_TRANSITION *transition = &actor_motion.transition[slot];
        if (actor_motion_animation_identity(&transition->animation) && (sint16)actor_motion.playback[slot].frame >= (sint16)transition->start_frame && (sint16)transition->kind == 33)
            candidates[count++] = idx;
    }
    if (count)
    {
        uint32 sel = candidates[frame_clock.i % count];
        second_idx = sel;
        first_idx = actor_routing[second_idx].flagged_peer;
        third_idx = 3 - (first_idx + second_idx);
    }
    else
    {
        first_idx = 0;
        second_idx = 1;
        third_idx = 2;
    }
    if (match_control.session.mode == 8)
    {
        if (third_idx < 3)
            third_slot = third_idx;
    }
    if (count)
    {
        opponent_idx = actor_routing[first_idx].flagged_peer;
        actor_motion_copy_partner_transition(&actor_identity[first_idx], &actor_identity[opponent_idx]);
        opponent_idx = actor_routing[first_idx].flagged_peer;
        actor_motion_update(&actor_identity[first_idx], &actor_identity[opponent_idx]);
        opponent_idx = actor_routing[second_idx].flagged_peer;
    }
    else
    {
        opponent_idx = actor_identity[first_idx].opponent_slot;
        actor_motion_update(&actor_identity[first_idx], &actor_identity[opponent_idx]);
        opponent_idx = actor_identity[second_idx].opponent_slot;
    }
    actor_motion_update(&actor_identity[second_idx], &actor_identity[opponent_idx]);
    mode = match_control.session.mode;
    if (mode == 8)
    {
        XASSERT(third_slot < 3);
        if (third_slot < 3)
        {
            uint32 slot = third_slot;
            opponent_idx = actor_identity[slot].opponent_slot;
            return actor_motion_update(&actor_identity[slot], &actor_identity[opponent_idx]);
        }
    }
    return mode;
}

uint32 actor_update_animation_events(const ACTOR_IDENTITY *actor)
{
    const ACTOR_ANIMATION_RECORD *animation;
    ACTOR_FRAME_EVENT_INPUT event;
    size_t event_idx = 0;
    ACTOR_ANIMATION_REFERENCE event_src;
    ACTOR_RESOURCE_INPUT input;
    uint32 first, second, script, active, time, command, kind, argument, grp, idx;
    const ACTOR_POSE_MATRIX *bone;
    sint32 frame;

    union
    {
        uint32 words[6];
        uint16 halves[12];
    } payload;

    FUNCTION_MARKER(0x800458C8, "SLUS_004.02");
    const ACTOR_IDENTITY *identity_actor = actor;
    ACTOR_MOTION_CONTROL *motion_control_actor = &actor_motion.control[(uint32)(actor - actor_identity)];
    ACTOR_MOTION_PLAYBACK *motion_playback_actor = &actor_motion.playback[(uint32)(actor - actor_identity)];
    ACTOR_COMBAT_STATE *combat_actor = &actor_combat[(uint32)(actor - actor_identity)];
    animation = actor_motion_animation_rec(&motion_playback_actor->animation);
    event_src = motion_playback_actor->animation;
    first = (uint32)(actor - actor_identity);
    second = identity_actor->opponent_slot;
    script = animation_record_field(animation, frame_events);
    active = combat_actor->active;
    combat_actor->damage_event_kind = (uint8)0;
    if (!active || !script)
        return active;
    input = animation_resource_payload_input(&event_src, script);
    event = actor_frame_events(input, script);
    if (!actor_frame_event_field(event, event_idx, ACTOR_EVENT_FRAME))
        return 0x80020000;
    do
    {
        frame = (sint16)motion_playback_actor->frame;
        time = actor_frame_event_field(event, event_idx, ACTOR_EVENT_FRAME);
        if (frame >= (sint32)time && (sint16)motion_playback_actor->prev_frame < (sint32)time)
        {
            command = actor_frame_event_field(event, event_idx, ACTOR_EVENT_COMMAND);
            argument = command & 0xFF;
            kind = command >> 8;
            if (kind - 6 < 5)
            {
                bone = &actor_pose_hierarchy[(uint32)(actor - actor_identity)].node[argument].world;
                payload.words[0] = bone->word[5];
                payload.words[1] = bone->word[6];
                command = bone->word[7];
                payload.halves[8] = 0;
                payload.halves[9] = 0;
                payload.halves[10] = 0;
                payload.words[2] = command;
                switch (kind)
                {
                    case 6:
                        particles_emit(first, payload.words, 0);
                        pad_queue_animation_rumble(first, 1);
                        break;
                    case 7:
                        particles_emit(second, payload.words, 0);
                        break;
                    case 8:
                        particles_emit_variant(0, payload.words);
                        break;
                    case 9:
                        particles_emit_variant(1, payload.words);
                        break;
                    default:
                        particles_emit_variant(3, payload.words);
                        break;
                }
            }
            else if (kind - 14 < 48)
            {
                motion_control_actor->effect_active = (uint8)1;
                grp = (kind - 14) >> 4;
                if (!grp)
                    grp = 3;
                idx = (kind - 14) & 7;
                if (kind == 20)
                    actor_render_set_tex_target(actor, grp, 0, argument);
                else if (kind == 21)
                {
                    idx = actor_render_default_tex_selector(actor) & 0xFF;
                    actor_render_set_tex_target(actor, grp, idx, argument);
                }
                else
                {
                    argument = actor_frame_event_field(event, event_idx, ACTOR_EVENT_ARGUMENT);
                    actor_render_set_tex_target(actor, grp, idx, argument);
                }
            }
            else
            {
                switch (kind)
                {
                    case 1:
                        camera_start_shake(0);
                        break;
                    case 2:
                        camera_start_shake(1);
                        break;
                    case 3:
                        camera_start_shake(2);
                        break;
                    case 4:
                        ground_effects_emit(&actor_pose_root[(uint32)(actor - actor_identity)].word[5]);
                        pad_queue_animation_rumble(((sint32)identity_actor->side), 2);
                        break;
                    case 11:
                    case 12:
                    case 13:
                        combat_actor->damage_event_kind = ((uint8)(kind - 10));
                        combat_actor->script_damage = ((uint16)argument);
                        break;
                    default:
                        break;
                }
            }
        }
        ++event_idx;
    } while (actor_frame_event_field(event, event_idx, ACTOR_EVENT_FRAME));
    return 0;
}

const ACTOR_ANIMATION_RECORD *actor_motion_pose_rec(const ACTOR_IDENTITY *actor)
{
    return actor_motion_animation_rec(&actor_motion.playback[(uint32)(actor - actor_identity)].pose_animation);
}

ACTOR_ANIMATION_RECORD *actor_motion_animation_rec(ACTOR_ANIMATION_REFERENCE *reference)
{
    ACTOR_ANIMATION_RECORD *rec;
    uint32 encoded;

    if (reference->val.rec)
        return reference->val.rec;
    encoded = reference->val.encoded;
    rec = animation_resource_rec(animation_resource_payload_input(reference, encoded));
    reference->val.rec = rec;
    return rec;
}

uint32 actor_motion_animation_identity(const ACTOR_ANIMATION_REFERENCE *reference)
{
    return reference->val.encoded;
}

uint32 actor_motion_primary_defeat_action(void)
{
    FUNCTION_MARKER(0x8002D204, "SLUS_004.02");
    return 3;
}

uint32 actor_motion_alternate_defeat_action(void)
{
    FUNCTION_MARKER(0x8002D20C, "SLUS_004.02");
    return 40;
}

uint32 actor_motion_is_force_hold_action(uint32 val)
{
    FUNCTION_MARKER(0x8002D254, "SLUS_004.02");
    return ((val - 36) & 0xFFFF) < 4;
}

uint32 actor_motion_animation_action_flags(ACTOR_ANIMATION_REFERENCE animation)
{
    return animation_record_field(actor_motion_animation_view(&animation), action_flags);
}

static void actor_motion_relocate_header(ACTOR_MOTION_RESOURCE_SOURCE src, uint32 section_mask)
{
    uint32 idx;
    for (idx = 0; idx < MOTION_RESOURCE_SECTION_COUNT; ++idx)
    {
        if (section_mask & (1u << idx))
        {
            src.header->wire->sections[idx] += src.encoded_base;
        }
    }
}

ACTOR_FRAME_EVENT_INPUT actor_frame_events(ACTOR_RESOURCE_INPUT input, uint32 address)
{
    uint32 offset = address - input.address;

    XASSERT(input.data != NULL && offset <= input.size && sizeof(ACTOR_FRAME_EVENT) <= input.size - offset);
    return (ACTOR_FRAME_EVENT_INPUT){input.data + offset, input.size - offset};
}

uint32 actor_frame_event_field(ACTOR_FRAME_EVENT_INPUT input, size_t event, ACTOR_FRAME_EVENT_FIELD field)
{
    size_t offset;
    size_t width;
    size_t byte;

    switch (field)
    {
        case ACTOR_EVENT_FRAME:
            offset = 0;
            width = sizeof(uint16);
            break;
        case ACTOR_EVENT_COMMAND:
            offset = offsetof(ACTOR_FRAME_EVENT, command);
            width = sizeof(uint16);
            break;
        case ACTOR_EVENT_ARGUMENT:
            offset = offsetof(ACTOR_FRAME_EVENT, command);
            width = sizeof(uint8);
            break;
        default:
            abort();
    }
    XASSERT(input.events != NULL && event <= input.size / sizeof(ACTOR_FRAME_EVENT));
    byte = event * sizeof(ACTOR_FRAME_EVENT) + offset;
    XASSERT(byte <= input.size && width <= input.size - byte);
    if (field == ACTOR_EVENT_ARGUMENT)
        return input.events[byte];
    return (uint32)input.events[byte] | ((uint32)input.events[byte + 1] << 8);
}

const ACTOR_ANIMATION_RECORD *actor_motion_animation_view(const ACTOR_ANIMATION_REFERENCE *reference)
{
    return reference->val.rec ? reference->val.rec : animation_resource_rec(animation_resource_payload_input(reference, reference->val.encoded));
}

#include <string.h>

#include "actor_ai.h"
#include "game_functions.h"

static uint32 actor_ai_reset_dir_and_choose_input(ACTOR_AI_STATE *object);
static uint32 actor_ai_decode_input_word(uint32 value);
static uint32 actor_ai_load_input_sequence(ACTOR_AI_STATE *output, const uint16 *data);
static uint32 actor_ai_choose_dir_sequence(ACTOR_AI_STATE *output, uint32 selection);
static uint32 actor_ai_set_command(ACTOR_AI_STATE *actor, uint32 command, ACTOR_ANIMATION_REFERENCE context);
static uint32 actor_ai_has_attack_command(ACTOR_AI_STATE *state);

static const ACTOR_COMMAND_ROW *actor_ai_command_workspace[48];

ACTOR_AI_CONTEXT actor_ai_context;
ACTOR_AI_STATE actor_ai_states[2];
ACTOR_AI_SCHEDULER actor_ai_scheduler;

typedef struct ACTOR_AI_CANDIDATE
{
    ACTOR_ANIMATION_REFERENCE animation;
    const ACTOR_COMMAND_ROW *command;
    uint16 flags;
} ACTOR_AI_CANDIDATE;

static ACTOR_AI_CANDIDATE actor_ai_candidates[180];

void actor_ai_init_candidate_pool(void)
{
    const ACTOR_COMMAND_ROW *initial_command = actor_input_command_row((ACTOR_ANIMATION_REFERENCE){{0}}, 0);
    uint32 idx;
    for (idx = 0; idx < sizeof(actor_ai_candidates) / sizeof(actor_ai_candidates[0]); ++idx)
        actor_ai_candidates[idx] = (ACTOR_AI_CANDIDATE){.animation = {{0}}, .command = initial_command, .flags = 0};
}

typedef struct
{
    sint16 threshold;
    sint16 command;
    const uint16 *input;
} ACTOR_AI_RETRY_RULE;

typedef struct
{
    uint32 flags;
    const uint16 *first;
    const uint16 *second;
    const ACTOR_AI_RETRY_RULE *retry;
} ACTOR_AI_INPUT_POLICY;

static const uint16 actor_ai_input_words[117] = {0x0009, 0x0209, 0x0000, 0x0000, 0x0005, 0x0006, 0x0005, 0x0006, 0x0005, 0x0005, 0x0005, 0x0000, 0x0000, 0x0000, 0x0005, 0x0004, 0x0005, 0x0004, 0x0005, 0x0005, 0x0005, 0x0000, 0x0000, 0x0000, 0x0005, 0x0006, 0x0005, 0x0002, 0x0003, 0x0000, 0x0000, 0x0000, 0x0005, 0x0002, 0x0003, 0x0006, 0x0000, 0x0000, 0x0006, 0x0005, 0x0000, 0x0400, 0x003B, 0x2C68, 0x8002, 0x0800, 0x0015, 0x2C58, 0x8002, 0xFFFF, 0xFFFF, 0x0000, 0x0000, 0x0400, 0x003B, 0x2C68, 0x8002, 0xFFFF, 0xFFFF, 0x0000, 0x0000, 0x0400, 0x0015, 0x2C74, 0x8002, 0xFFFF, 0xFFFF, 0x0000, 0x0000, 0x0000, 0x0900, 0x0000, 0x0000, 0x0000, 0x0002, 0x0902, 0x0000, 0x0000, 0x0004, 0x0504, 0x0000, 0x0000, 0x0006, 0x0C06, 0x0000, 0x0000, 0x0002, 0x0302, 0x0000, 0x0000, 0x0300, 0x0000, 0x0000, 0x0000, 0x0004, 0x0C04, 0x0000, 0x0000, 0x0004, 0x0504, 0x0000, 0x0000, 0x0005, 0x0900, 0x0000, 0x0000, 0x0002, 0x0502, 0x0000, 0x0000, 0x0001, 0x0901, 0x0000, 0x0000, 0x0001, 0x0601, 0x0000};

static const uint16 actor_ai_special_input_words[77] = {0x0005, 0x0002, 0x0002, 0x0002, 0x0002, 0x0005, 0x0005, 0x0005, 0x0005, 0x0005, 0x0000, 0x0000, 0x0005, 0x0008, 0x0008, 0x0008, 0x0008, 0x0005, 0x0005, 0x0005, 0x0005, 0x0005, 0x0000, 0x6010, 0x6080, 0x6020, 0x6020, 0x0000, 0x0001, 0x0501, 0x0001, 0x0001, 0x0005, 0x0000, 0x0000, 0x0001, 0x0A01, 0x0001, 0x0001, 0x0005, 0x0000, 0x0000, 0x0002, 0x0A02, 0x0002, 0x0002, 0x0005, 0x0000, 0x0000, 0x0002, 0x0A02, 0x0002, 0x0002, 0x0005, 0x0000, 0x0000, 0x0005, 0x0006, 0x0003, 0x0503, 0x0003, 0x0000, 0x0000, 0x0005, 0x0006, 0x0003, 0x0A03, 0x0003, 0x0000, 0x0000, 0x0005, 0x0006, 0x0003, 0x0303, 0x0003, 0x0000, 0x0000};

static const uint16 actor_ai_turn_input_words[12] = {0x0000, 0x0005, 0x0006, 0x0005, 0x0006, 0x0000, 0x0000, 0x0005, 0x0004, 0x0005, 0x0004, 0x0000};

static const ACTOR_AI_RETRY_RULE actor_ai_retry_generic[2] = {
    {2048, 21, actor_ai_input_words + 23},
    {-1,   -1, 0                        },
};

static const ACTOR_AI_RETRY_RULE actor_ai_retry_character0[2] = {
    {1024, 59, actor_ai_input_words + 31},
    {-1,   -1, 0                        },
};

static const ACTOR_AI_RETRY_RULE actor_ai_retry_character2[2] = {
    {1024, 21, actor_ai_input_words + 37},
    {-1,   -1, 0                        },
};

static const ACTOR_AI_INPUT_POLICY actor_ai_input_policies[21] = {
    {1, 0,                          0,                          actor_ai_retry_character0},
    {0, actor_ai_input_words + 97,  actor_ai_input_words + 105, 0                        },
    {1, 0,                          actor_ai_input_words + 105, actor_ai_retry_character2},
    {1, 0,                          actor_ai_input_words + 113, 0                        },
    {0, 0,                          actor_ai_input_words + 105, 0                        },
    {1, 0,                          actor_ai_input_words + 105, actor_ai_retry_character0},
    {0, 0,                          actor_ai_input_words + 105, actor_ai_retry_generic   },
    {1, actor_ai_input_words + 101, actor_ai_input_words + 109, 0                        },
    {1, 0,                          0,                          0                        },
    {1, 0,                          0,                          actor_ai_retry_generic   },
    {1, 0,                          actor_ai_input_words + 105, 0                        },
    {0, 0,                          0,                          0                        },
    {0, 0,                          actor_ai_input_words + 105, 0                        },
    {0, 0,                          0,                          actor_ai_retry_generic   },
    {1, 0,                          0,                          0                        },
    {0, 0,                          0,                          0                        },
    {1, 0,                          0,                          0                        },
    {1, 0,                          0,                          0                        },
    {1, 0,                          0,                          0                        },
    {1, 0,                          0,                          0                        },
    {1, 0,                          0,                          0                        },
};

static const uint16 *actor_ai_find_input_command(uint32 command);

static const uint16 actor_ai_weighted_masks[6] = {0x0001, 0x0002, 0x0004, 0x0008, 0x0010, 0x0020};
static const uint8 actor_ai_weighted_responses[7] = {5, 3, 5, 4, 3, 4, 3};
static const uint16 actor_ai_guard_choices[4] = {0x6010, 0x6080, 0x6020, 0x6020};
static const uint16 actor_ai_command_priority[9] = {0x0001, 0x0002, 0x0004, 0x0008, 0x0010, 0x0020, 0x0040, 0x0080, 0x0100};
static const uint16 actor_ai_command_directions[10] = {0x0000, 0xC000, 0x4000, 0x6000, 0x8000, 0x0000, 0x2000, 0x9000, 0x1000, 0x3000};
static const uint16 actor_ai_command_buttons[4] = {0x0080, 0x0010, 0x0040, 0x0020};

static uint32 actor_ai_call_policy(uint32 first, ACTOR_AI_STATE *state);
static uint32 actor_ai_set_rejection_filter(ACTOR_AI_STATE *object);

static uint32 actor_ai_set_command_timing(ACTOR_AI_STATE *state, const ACTOR_COMMAND_ROW *command);
static uint32 actor_ai_find_command(uint32 command, ACTOR_AI_STATE *context);

static const ACTOR_AI_FORCE_TIMING actor_ai_force_timings[3][5] = {
    {{180, 60, 4096}, {180, 60, 4096}, {120, 60, 4096}, {100, 60, 4096}, {90, 60, 4096}},
    {{90, 60, 4096},  {90, 40, 2048},  {90, 40, 2048},  {60, 40, 1024},  {60, 30, 1024}},
    {{60, 60, 2048},  {60, 30, 1024},  {60, 20, 1024},  {40, 10, 0},     {0, 0, 0}     },
};

static const uint16 actor_ai_input_directions[16] = {0x0000, 0xC000, 0x4000, 0x6000, 0x8000, 0x0000, 0x2000, 0x9000, 0x1000, 0x3000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000};

static const uint32 actor_ai_distance_masks[2][6] = {
    {0x001C0000, 0x001C0000, 0x000C0000, 0x00100000, 0x00000000, 0x00000000},
    {0x001C0000, 0x001C0000, 0x00180000, 0x00100000, 0x00100000, 0x00000000},
};

static uint32 actor_ai_mark_general_candidates(ACTOR_AI_STATE *state);
static uint32 actor_ai_mark_regular_candidates(ACTOR_AI_STATE *state);
static uint32 actor_ai_mark_short_candidates(ACTOR_AI_STATE *state);
static uint32 actor_ai_mark_attack_categories(ACTOR_AI_STATE *state);
static uint32 actor_ai_mark_input_candidates(ACTOR_AI_STATE *state);
static uint32 actor_ai_mark_input_attacks(ACTOR_AI_STATE *state);
static uint32 actor_ai_mark_simple_commands(ACTOR_AI_STATE *state);
static uint32 actor_ai_mark_fast_candidates(ACTOR_AI_STATE *state);
static uint32 actor_ai_mark_fast_attacks(ACTOR_AI_STATE *state);
static uint32 actor_ai_mark_continuations(ACTOR_AI_STATE *state);
static uint32 actor_ai_mark_default_candidates(ACTOR_AI_STATE *state);

typedef struct
{
    uint32 key_word;
    ACTOR_AI_CALLBACK alternate;
    ACTOR_AI_CALLBACK standard;
} ACTOR_AI_CALLBACK_PROFILE;

static const ACTOR_AI_CALLBACK_PROFILE actor_ai_callback_profiles[10] = {
    {0x00000000, actor_ai_character0_opponent_policy,  0x00000000                },
    {0x00000003, 0x00000000,                           actor_ai_character3_policy},
    {0x00000004, actor_ai_character4_opponent_policy,  actor_ai_character4_policy},
    {0x00000006, 0x00000000,                           actor_ai_character6_policy},
    {0x0000000A, actor_ai_character10_opponent_policy, 0x00000000                },
    {0x0000000D, actor_ai_character13_opponent_policy, 0x00000000                },
    {0x0000000E, actor_ai_character14_opponent_policy, 0x00000000                },
    {0x00000010, actor_ai_character16_opponent_policy, 0x00000000                },
    {0x00000013, actor_ai_character19_opponent_policy, 0x00000000                },
    {0x0000000E, actor_ai_character14_opponent_policy, 0x00000000                },
};

static const ACTOR_AI_CHARACTER_CONFIG actor_ai_character_configs[22] = {
    {
     {1408, 1728, 2304, 3072, 1792, 0},
     },
    {
     {1408, 1728, 2304, 3072, 1792, 0},
     },
    {
     {1408, 1728, 2304, 3072, 1792, 0},
     },
    {
     {1632, 1792, 2592, 3072, 1792, 0},
     },
    {
     {1408, 1728, 2304, 3072, 1792, 0},
     },
    {
     {1408, 1728, 2304, 3072, 1792, 0},
     },
    {
     {1408, 1728, 2304, 3072, 1792, 0},
     },
    {
     {1344, 1664, 2240, 2432, 1792, 0},
     },
    {
     {1408, 1728, 2304, 3072, 1792, 0},
     },
    {
     {1408, 1728, 2304, 3072, 1792, 0},
     },
    {
     {1408, 1728, 2304, 3072, 1792, 0},
     },
    {
     {1920, 2432, 2688, 3072, 1792, 0},
     },
    {
     {1408, 1728, 2304, 3072, 1792, 0},
     },
    {
     {1408, 1728, 2304, 3072, 1792, 0},
     },
    {
     {1408, 1728, 2304, 3072, 1792, 0},
     },
    {
     {1408, 1728, 2304, 3072, 1792, 0},
     },
    {
     {1536, 1920, 2304, 3072, 1792, 0},
     },
    {
     {1280, 1728, 2304, 3072, 1792, 0},
     },
    {
     {1408, 1728, 2304, 3072, 1792, 0},
     },
    {
     {1408, 1728, 2304, 3072, 1792, 0},
     },
    {
     {1536, 1728, 2304, 3072, 1792, 0},
     },
    {
     {1408, 1728, 2304, 3072, 1792, 0},
     },
};

static const uint8 actor_ai_parameter_bytes[3300] = {
    0x05, 0x05, 0x07, 0x07, 0x00, 0x00, 0x96, 0x00, 0xC8, 0x00, 0xC8, 0x00, 0xFA, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x08, 0x01, 0x00, 0xCC, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0x0C, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x05, 0x07, 0x07, 0x00, 0x00, 0x96, 0x00, 0xC8, 0x00, 0xC8, 0x00, 0xC8, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x08, 0x01,
    0x00, 0xCC, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0x0C, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x05, 0x07, 0x07, 0x00, 0x00, 0x64, 0x00, 0x96, 0x00, 0xC8, 0x00, 0xC8, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x08, 0x02, 0x00, 0xCC, 0x04, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0x0C, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x05, 0x05, 0x07, 0x07, 0x00, 0x00, 0x64, 0x00, 0x96, 0x00, 0x96, 0x00, 0xC8, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x08, 0x03, 0x00, 0x33, 0x03, 0xCC, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0x0C, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x05, 0x07, 0x07, 0x00, 0x00, 0x64, 0x00, 0x78, 0x00, 0x96, 0x00, 0xC8, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x08, 0x03,
    0x00, 0xCC, 0x04, 0xCC, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0x7A, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x05, 0x07, 0x07, 0x00, 0x00, 0x64, 0x00, 0x78, 0x00, 0x96, 0x00, 0x96, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x08, 0x03, 0x00, 0x00, 0x08, 0xCC, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0x7A, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x99, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x02, 0x05, 0x05, 0x07, 0x00, 0x00, 0x64, 0x00, 0x64, 0x00, 0x78, 0x00, 0x96, 0x00, 0x03, 0x00, 0x99, 0x01, 0x00, 0x00, 0x00, 0x08, 0x99, 0x01, 0x00, 0x00, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x14, 0x00, 0x66, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x99, 0x09, 0x03, 0x00, 0x00, 0x08, 0x99, 0x01, 0x99, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0x7A, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x02, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x03, 0x05, 0x07, 0x00, 0x00, 0x64, 0x00, 0x64, 0x00, 0x78, 0x00, 0x78, 0x00, 0x05, 0x00, 0x33, 0x03, 0x00, 0x00, 0x00, 0x08, 0xCC, 0x04, 0x00, 0x00, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x14, 0x00, 0x00, 0x04, 0x00, 0x00, 0x0C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x00, 0xCC, 0x00, 0x03, 0x00, 0x33, 0x0B, 0x03,
    0x00, 0x99, 0x09, 0x99, 0x01, 0xCC, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0xCC, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x28, 0x00, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0xCC, 0x04, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x03, 0x05, 0x05, 0x00, 0x00, 0x50, 0x00, 0x64, 0x00, 0x64, 0x00, 0x78, 0x00, 0x05, 0x00, 0x00, 0x04, 0x28, 0x00, 0x00, 0x08, 0xCC, 0x04, 0x00, 0x00, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x28, 0x00, 0x00, 0x04, 0x00, 0x00, 0x0C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0A, 0x00, 0x99, 0x01, 0x03, 0x00, 0xCC, 0x0C, 0x03, 0x00, 0x33, 0x0B, 0x99, 0x01, 0xCC, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0xCC, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x28, 0x00, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0xCC, 0x04, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x02, 0x03, 0x05, 0x00, 0x00, 0x50, 0x00, 0x64, 0x00, 0x64, 0x00, 0x64, 0x00, 0x05, 0x00, 0xCC, 0x04, 0x28, 0x00, 0x00, 0x08, 0xCC, 0x04, 0x00, 0x00, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x28, 0x00, 0x00, 0x04, 0x00, 0x00, 0x0C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x00, 0x33, 0x03, 0x03, 0x00, 0xCC, 0x0C, 0x03, 0x00, 0xCC, 0x0C, 0x99, 0x01, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0xCC, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3D, 0x00, 0x3D, 0x00, 0x00, 0x00, 0x00, 0x00, 0x33, 0x07, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x05, 0x07, 0x07, 0x00, 0x00, 0x96, 0x00, 0x96, 0x00, 0xC8, 0x00, 0xC8, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0xCC, 0x04, 0x01,
    0x00, 0xCC, 0x04, 0x33, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0x0C, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x05, 0x07, 0x07, 0x00, 0x00, 0x96, 0x00, 0x96, 0x00, 0xC8, 0x00, 0xC8, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0xCC, 0x04, 0x01, 0x00, 0xCC, 0x04, 0x33, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0x0C, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x05, 0x05, 0x07, 0x07, 0x00, 0x00, 0x64, 0x00, 0x96, 0x00, 0x96, 0x00, 0xC8, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0xCC, 0x04, 0x01, 0x00, 0xCC, 0x04, 0x33, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0x7A, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x05, 0x07, 0x07, 0x00, 0x00, 0x64, 0x00, 0x96, 0x00, 0x96, 0x00, 0xC8, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x28, 0x00, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x99, 0x01, 0x99, 0x01, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0xCC, 0x04, 0x03,
    0x00, 0xCC, 0x04, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0x7A, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x99, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x05, 0x05, 0x07, 0x00, 0x00, 0x64, 0x00, 0x78, 0x00, 0x96, 0x00, 0xC8, 0x00, 0x03, 0x00, 0x99, 0x01, 0x7A, 0x00, 0x00, 0x08, 0x99, 0x01, 0x00, 0x00, 0x00, 0x00, 0x66, 0x00, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x02, 0x3D, 0x00, 0x3D, 0x00, 0x66, 0x02, 0x66, 0x02, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x08, 0x04, 0x00, 0x00, 0x08, 0x33, 0x0B, 0x99, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0x7A, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x02, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x02, 0x05, 0x05, 0x07, 0x00, 0x00, 0x1E, 0x00, 0x3C, 0x00, 0x64, 0x00, 0x96, 0x00, 0x04, 0x00, 0x66, 0x02, 0x1E, 0x01, 0x00, 0x08, 0x33, 0x03, 0x00, 0x00, 0x00, 0x00, 0x8F, 0x00, 0x8F, 0x00, 0x3D, 0x00, 0x3D, 0x00, 0x33, 0x03, 0x51, 0x00, 0x51, 0x00, 0xCC, 0x04, 0xCC, 0x04, 0x06, 0x00, 0xCC, 0x04, 0x05, 0x00, 0x00, 0x08, 0x05, 0x00, 0x00, 0x08, 0x33, 0x0B, 0x33, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0xCC, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x28, 0x00, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x33, 0x03, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x03, 0x05, 0x07, 0x00, 0x00, 0x1E, 0x00, 0x3C, 0x00, 0x64, 0x00, 0x96, 0x00, 0x05, 0x00, 0x33, 0x03, 0x99, 0x01, 0x00, 0x08, 0xCC, 0x04, 0x28, 0x00, 0x28, 0x00, 0xCC, 0x00, 0xCC, 0x00, 0x51, 0x00, 0x51, 0x00, 0x00, 0x04, 0x51, 0x00, 0x51, 0x00, 0x99, 0x05, 0x99, 0x05, 0x0A, 0x00, 0x99, 0x09, 0x07, 0x00, 0x99, 0x09, 0x07,
    0x00, 0x99, 0x09, 0xCC, 0x0C, 0xCC, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0xCC, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x28, 0x00, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0xCC, 0x04, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x03, 0x05, 0x05, 0x00, 0x00, 0x1E, 0x00, 0x3C, 0x00, 0x5A, 0x00, 0x64, 0x00, 0x05, 0x00, 0x00, 0x04, 0x66, 0x02, 0x00, 0x08, 0x66, 0x06, 0x51, 0x00, 0x51, 0x00, 0xE1, 0x00, 0xE1, 0x00, 0xA3, 0x00, 0xA3, 0x00, 0x00, 0x04, 0x7A, 0x00, 0x7A, 0x00, 0xEB, 0x05, 0xEB, 0x05, 0x0A, 0x00, 0x99, 0x09, 0x0A, 0x00, 0x33, 0x0B, 0x0A, 0x00, 0x33, 0x0B, 0x66, 0x0E, 0x66, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0xCC, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x28, 0x00, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0xCC, 0x04, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x03, 0x05, 0x05, 0x00, 0x00, 0x1E, 0x00, 0x3C, 0x00, 0x5A, 0x00, 0x64, 0x00, 0x05, 0x00, 0x00, 0x04, 0x66, 0x02, 0x00, 0x08, 0x66, 0x06, 0x51, 0x00, 0x51, 0x00, 0xE1, 0x00, 0xE1, 0x00, 0xA3, 0x00, 0xA3, 0x00, 0x00, 0x04, 0x7A, 0x00, 0x7A, 0x00, 0xEB, 0x05, 0xEB, 0x05, 0x0A, 0x00, 0x99, 0x09, 0x0A, 0x00, 0x33, 0x0B, 0x0A, 0x00, 0x33, 0x0B, 0x66, 0x0E, 0x66, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0xCC, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x28, 0x00, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0xCC, 0x04, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x03, 0x03, 0x05, 0x00, 0x00, 0x0A, 0x00, 0x1E, 0x00, 0x3C, 0x00, 0x5A, 0x00, 0x05, 0x00, 0x99, 0x05, 0x66, 0x02, 0x66, 0x0A, 0x00, 0x08, 0x51, 0x00, 0x51, 0x00, 0xF5, 0x00, 0xF5, 0x00, 0xCC, 0x00, 0xCC, 0x00, 0x00, 0x04, 0xA3, 0x00, 0xA3, 0x00, 0x66, 0x06, 0x66, 0x06, 0x0A, 0x00, 0x66, 0x0A, 0x0A, 0x00, 0xCC, 0x0C, 0x0A,
    0x00, 0xCC, 0x0C, 0x33, 0x0F, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0xCC, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3D, 0x00, 0x3D, 0x00, 0x00, 0x00, 0x00, 0x00, 0x33, 0x07, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x05, 0x05, 0x07, 0x00, 0x00, 0x64, 0x00, 0x78, 0x00, 0x96, 0x00, 0xC8, 0x00, 0x03, 0x00, 0x99, 0x01, 0x7A, 0x00, 0x00, 0x08, 0x99, 0x01, 0x00, 0x00, 0x00, 0x00, 0x66, 0x00, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x02, 0x3D, 0x00, 0x3D, 0x00, 0x66, 0x02, 0x66, 0x02, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x08, 0x04, 0x00, 0x00, 0x08, 0x33, 0x0B, 0x99, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0x7A, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x02, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x02, 0x05, 0x05, 0x07, 0x00, 0x00, 0x1E, 0x00, 0x3C, 0x00, 0x64, 0x00, 0x96, 0x00, 0x04, 0x00, 0x66, 0x02, 0x1E, 0x01, 0x00, 0x08, 0x33, 0x03, 0x00, 0x00, 0x00, 0x00, 0x8F, 0x00, 0x8F, 0x00, 0x3D, 0x00, 0x3D, 0x00, 0x33, 0x03, 0x51, 0x00, 0x51, 0x00, 0xCC, 0x04, 0xCC, 0x04, 0x06, 0x00, 0xCC, 0x04, 0x05, 0x00, 0x00, 0x08, 0x05, 0x00, 0x00, 0x08, 0x33, 0x0B, 0x33, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0xCC, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x28, 0x00, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x33, 0x03, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x03, 0x03, 0x05, 0x00, 0x00, 0x0A, 0x00, 0x1E, 0x00, 0x3C, 0x00, 0x5A, 0x00, 0x05, 0x00, 0x99, 0x05, 0x66, 0x02, 0x66, 0x0A, 0x00, 0x08, 0x51, 0x00, 0x51, 0x00, 0xF5, 0x00, 0xF5, 0x00, 0xCC, 0x00, 0xCC, 0x00, 0x00, 0x04, 0xA3, 0x00, 0xA3, 0x00, 0x66, 0x06, 0x66, 0x06, 0x0A, 0x00, 0x66, 0x0A, 0x0A, 0x00, 0xCC, 0x0C, 0x0A,
    0x00, 0xCC, 0x0C, 0x33, 0x0F, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0xCC, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3D, 0x00, 0x3D, 0x00, 0x00, 0x00, 0x00, 0x00, 0x33, 0x07, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x03, 0x03, 0x05, 0x00, 0x00, 0x0A, 0x00, 0x1E, 0x00, 0x3C, 0x00, 0x3C, 0x00, 0x05, 0x00, 0x66, 0x06, 0xE1, 0x02, 0x33, 0x0B, 0x00, 0x08, 0x7A, 0x00, 0x7A, 0x00, 0x0A, 0x01, 0x0A, 0x01, 0x0A, 0x01, 0x0A, 0x01, 0x00, 0x04, 0xCC, 0x00, 0xCC, 0x00, 0x66, 0x06, 0x66, 0x06, 0x0A, 0x00, 0x66, 0x0A, 0x0A, 0x00, 0xCC, 0x0C, 0x0A, 0x00, 0xCC, 0x0C, 0x33, 0x0F, 0xCC, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0xCC, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3D, 0x00, 0x3D, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x03, 0x03, 0x05, 0x00, 0x00, 0x0A, 0x00, 0x1E, 0x00, 0x3C, 0x00, 0x3C, 0x00, 0x05, 0x00, 0x66, 0x06, 0x33, 0x03, 0x33, 0x0B, 0x00, 0x08, 0xA3, 0x00, 0xA3, 0x00, 0x1E, 0x01, 0x1E, 0x01, 0x0A, 0x01, 0x0A, 0x01, 0x00, 0x04, 0xE1, 0x00, 0xE1, 0x00, 0x33, 0x07, 0x33, 0x07, 0x0A, 0x00, 0x66, 0x0A, 0x0A, 0x00, 0xCC, 0x0C, 0x0A, 0x00, 0xCC, 0x0C, 0x33, 0x0F, 0x99, 0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0xCC, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x51, 0x00, 0x51, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x03, 0x03, 0x05, 0x00, 0x00, 0x0A, 0x00, 0x1E, 0x00, 0x3C, 0x00, 0x3C, 0x00, 0x05, 0x00, 0x66, 0x06, 0x00, 0x04, 0x33, 0x0B, 0x00, 0x08, 0xB8, 0x00, 0xB8, 0x00, 0x33, 0x01, 0x33, 0x01, 0x1E, 0x01, 0x1E, 0x01, 0x00, 0x04, 0xF5, 0x00, 0xF5, 0x00, 0x00, 0x08, 0x00, 0x08, 0x0A, 0x00, 0x66, 0x0A, 0x0A, 0x00, 0xCC, 0x0C, 0x0A,
    0x00, 0xCC, 0x0C, 0x33, 0x0F, 0x99, 0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0xCC, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x51, 0x00, 0x51, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x03, 0x03, 0x05, 0x00, 0x00, 0x0A, 0x00, 0x1E, 0x00, 0x1E, 0x00, 0x3C, 0x00, 0x05, 0x00, 0x66, 0x06, 0xCC, 0x04, 0x33, 0x0B, 0x00, 0x08, 0xCC, 0x00, 0xCC, 0x00, 0x47, 0x01, 0x47, 0x01, 0x33, 0x01, 0x33, 0x01, 0x00, 0x04, 0x0A, 0x01, 0x0A, 0x01, 0xCC, 0x08, 0xCC, 0x08, 0x0A, 0x00, 0x66, 0x0A, 0x0A, 0x00, 0xCC, 0x0C, 0x0A, 0x00, 0xCC, 0x0C, 0x33, 0x0F, 0x99, 0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0xF5, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x00, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x03, 0x03, 0x05, 0x00, 0x00, 0x0A, 0x00, 0x1E, 0x00, 0x1E, 0x00, 0x3C, 0x00, 0x05, 0x00, 0x66, 0x06, 0xCC, 0x04, 0x33, 0x0B, 0x00, 0x08, 0xE1, 0x00, 0xE1, 0x00, 0x5C, 0x01, 0x5C, 0x01, 0x47, 0x01, 0x47, 0x01, 0x00, 0x04, 0x1E, 0x01, 0x1E, 0x01, 0x99, 0x09, 0x99, 0x09, 0x0A, 0x00, 0x66, 0x0A, 0x0A, 0x00, 0xCC, 0x0C, 0x0A, 0x00, 0xCC, 0x0C, 0x33, 0x0F, 0x99, 0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0xF5, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x03, 0x03, 0x05, 0x00, 0x00, 0x0A, 0x00, 0x1E, 0x00, 0x1E, 0x00, 0x1E, 0x00, 0x05, 0x00, 0x66, 0x06, 0x99, 0x05, 0x33, 0x0B, 0x00, 0x08, 0xF5, 0x00, 0xF5, 0x00, 0x70, 0x01, 0x70, 0x01, 0x70, 0x01, 0x70, 0x01, 0x00, 0x04, 0x47, 0x01, 0x47, 0x01, 0x66, 0x0A, 0x66, 0x0A, 0x0A, 0x00, 0x66, 0x0A, 0x0A, 0x00, 0xCC, 0x0C, 0x0A,
    0x00, 0xCC, 0x0C, 0x33, 0x0F, 0x99, 0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0xF5, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xA3, 0x00, 0xA3, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x03, 0x03, 0x05, 0x00, 0x00, 0x0A, 0x00, 0x1E, 0x00, 0x1E, 0x00, 0x1E, 0x00, 0x05, 0x00, 0x66, 0x06, 0x99, 0x05, 0x33, 0x0B, 0x00, 0x08, 0x0A, 0x01, 0x0A, 0x01, 0x99, 0x01, 0x99, 0x01, 0x99, 0x01, 0x99, 0x01, 0x00, 0x04, 0x70, 0x01, 0x70, 0x01, 0x33, 0x0B, 0x33, 0x0B, 0x0A, 0x00, 0x66, 0x0A, 0x0A, 0x00, 0xCC, 0x0C, 0x0A, 0x00, 0xCC, 0x0C, 0x33, 0x0F, 0x99, 0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x0E, 0xF5, 0x00, 0x7A, 0x00, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xA3, 0x00, 0xA3, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

static ACTOR_AI_CALLBACK actor_ai_find_callback(uint32 alternate, uint32 key)
{
    uint32 idx;
    FUNCTION_MARKER(0x80062868, "SLUS_004.02");
    for (idx = 0; idx < 10; ++idx)
    {
        if (key == (uint16)actor_ai_callback_profiles[idx].key_word)
            return alternate ? actor_ai_callback_profiles[idx].alternate : actor_ai_callback_profiles[idx].standard;
    }
    return 0;
}

static uint32 actor_ai_apply_parameters(ACTOR_AI_STATE *state, uint32 first, uint32 second, uint32 third)
{
    ACTOR_AI_STATUS *status = &state->status;
    ACTOR_AI_TUNING *owner_tuning;
    ACTOR_AI_TUNING_PROFILE *tuning;
    uint32 scaled;
    uint32 template_src;
    uint32 block;
    const ACTOR_IDENTITY *opponent = 0;
    uint32 values[4];
    uint32 src;
    uint32 result;
    sint32 left;
    sint32 right;
    uint32 left_bits;
    uint32 right_bits;
    FUNCTION_MARKER(0x80061488, "SLUS_004.02");
    owner_tuning = &state->tuning;
    tuning = &owner_tuning->profiles[0];
    if ((sint32)first <= 0)
        first = match_control.difficulty;
    if ((sint32)second <= 0)
        second = match_control.ai_level;
    scaled = match_control.demo_active;
    status->input_policy = ((uint16)third);
    if (scaled)
        second = 4;
    if (first >= 3)
        first = 2;
    if (second >= 10)
        second = 9;
    template_src = first * 1100 + second * 110;
    for (block = 0; block < 2; ++block)
    {
        uint32 word;
        ACTOR_AI_TUNING_PROFILE *profile = &owner_tuning->profiles[block];
        src = block ? 3190 : template_src;
        for (word = 0; word < 4; ++word)
            profile->hold_ticks[word] = actor_ai_parameter_bytes[src + word];
        profile->command_delay = (uint16)(actor_ai_parameter_bytes[src + 4] | (uint16)actor_ai_parameter_bytes[src + 4 + 1] << 8);
        for (word = 0; word < 4; ++word)
            profile->delay_variation[word] = (uint16)(actor_ai_parameter_bytes[src + 6 + word * 2] | (uint16)actor_ai_parameter_bytes[src + 6 + word * 2 + 1] << 8);
        for (word = 0; word < 48; ++word)
            profile->decision_values[word] = (uint16)(actor_ai_parameter_bytes[src + 14 + word * 2] | (uint16)actor_ai_parameter_bytes[src + 14 + word * 2 + 1] << 8);
    }
    for (block = 0; block < 2; ++block)
    {
        uint32 word;
        uint32 character;
        if (!block)
        {
            const ACTOR_IDENTITY *actor = actor_ai_context.actor;
            character = (sint16)actor->character;
            opponent = actor_ai_context.opponent;
        }
        else
        {
            character = (sint16)opponent->character;
        }
        if (character < sizeof(actor_ai_character_configs) / sizeof(actor_ai_character_configs[0]))
        {
            owner_tuning->characters[block] = actor_ai_character_configs[character];
            continue;
        }
        ACTOR_AI_CHARACTER_CONFIG config = camera_actor_ai_config(character);
        for (word = 0; word < 3; ++word)
            values[word] = (uint32)config.distance_values[word * 2] | ((uint32)config.distance_values[word * 2 + 1] << 16);
        for (word = 0; word < 3; ++word)
        {
            owner_tuning->characters[block].distance_values[word * 2] = (uint16)values[word];
            owner_tuning->characters[block].distance_values[word * 2 + 1] = (uint16)(values[word] >> 16);
        }
    }
    left = (sint16)tuning->decision_values[20];
    right = (sint16)tuning->decision_values[18];
    left_bits = tuning->decision_values[20];
    right_bits = tuning->decision_values[18];
    status->attack_pressure_threshold = ((uint16)(left < right ? right_bits : left_bits));
    scaled = match_control.session.mode;
    result = (sint32)second < 3;
    if (scaled == 8)
    {
        if ((sint32)second >= 3)
            second = 3;
        result = 0x80022FA4 + second * 6;
        owner_tuning->force_timing = &actor_ai_force_timings[first & 3][second];
    }
    return result;
}

uint32 actor_ai_reset_actor(const ACTOR_IDENTITY *object, uint32 first, uint32 second, uint32 third)
{
    ACTOR_AI_STATUS *status;
    ACTOR_AI_COMMAND_STATE *commands;
    ACTOR_AI_TIMERS *timers;
    ACTOR_AI_DECISION_MEMORY *memory;
    ACTOR_AI_TUNING_PROFILE *tuning;
    ACTOR_AI_STATE *state;
    uint32 owner;
    ACTOR_AI_CALLBACK callback;
    uint32 health;
    const ACTOR_IDENTITY *opponent;
    const ACTOR_IDENTITY *actor;
    uint32 val;
    uint32 scale;
    uint32 offset;
    uint32 random;
    uint32 sequence;
    sint32 a;
    sint32 b;
    sint32 c;
    sint32 d;
    sint32 e;
    FUNCTION_MARKER(0x800593C8, "SLUS_004.02");
    owner = actor_routing[(uint32)(object - actor_identity)].ai_owner;
    state = &actor_ai_states[owner];
    status = &state->status;
    commands = &state->commands;
    timers = &state->timers;
    memory = &state->memory;
    tuning = &state->tuning.profiles[0];
    health = actor_health[(uint32)(actor_ai_context.actor - actor_identity)].cur;
    status->prev_frame = (uint16)0xFFFF;
    status->candidate_mode = (uint16)0;
    status->actor_basic_posture = (uint16)0;
    status->posture_ticks = (uint16)0xFFFF;
    status->input_repeat_ticks = (uint16)0;
    timers->policy_hold_ticks = (uint16)0xFFFF;
    timers->action_hold_ticks = (uint16)0xFFFF;
    timers->movement_hold_ticks = (uint16)0xFFFF;
    status->movement_mode = (uint16)0;
    commands->last_actor_animation_identity = 0;
    status->sequence_animation_identity = 0;
    timers->damage_response_ticks = (uint16)0xFFFF;
    status->special_posture = (uint16)0;
    timers->attack_followup_ticks = (uint16)0xFFFF;
    timers->attack_pressure_ticks = (uint16)0xFFFF;
    status->prev_animation_frame = (uint16)0xFFFF;
    status->animation_ticks = (uint16)0;
    status->approach_pressure = (uint16)0;
    timers->command_retry_ticks = (uint16)0xFFFF;
    timers->reaction_gate_ticks = (uint16)0xFFFF;
    timers->parameter_boost_ticks = (uint16)0xFFFF;
    commands->reaction_ticks = (uint16)0xFFFF;
    commands->attack_mode = (uint16)0;
    commands->eligible_count = (uint16)0;
    commands->candidate_count = (uint16)0;
    memory->command_pending = (uint16)0;
    memory->command_count = (uint16)0;
    memory->prev_health = (health);
    status->command_scan_complete = (uint16)0;
    memory->attack_pending = (uint16)0;
    memory->attack_count = (uint16)0;
    status->frame_scan_latch = (uint16)0;
    memory->frame_pending = (uint16)0;
    memory->frame_count = (uint16)0;
    status->actor_attack_cycles = (uint16)0;
    status->sequence_phase = (uint16)0;
    status->sequence_wait = (uint16)0xFFFF;
    status->sequence_entry = NULL;
    commands->input_hold_ticks = (uint16)0;
    commands->input_sequence = 0;
    status->opponent_attack_cycles = (uint16)0xFFFF;
    memory->history_next = (uint16)0;
    for (offset = 0; offset < 8; ++offset)
        memory->damage_actions[7 - offset] = 0;
    status->attack_preference = (uint8)0;
    status->next_attack_preference = (uint8)0;
    status->pressure_preference = (uint8)0;
    status->next_pressure_preference = (uint8)0;
    status->defense_decision = (uint8)0;
    status->posture_latch = (uint8)0;
    status->response_decision = (uint8)0;
    actor_ai_apply_parameters(state, first, second, third);
    opponent = actor_ai_context.opponent;
    callback = actor_ai_find_callback(1, ((sint16)opponent->motion_character));
    actor = actor_ai_context.actor;
    state->callbacks.opponent = callback;
    callback = actor_ai_find_callback(0, ((sint16)actor->motion_character));
    scale = match_control.demo_active;
    state->callbacks.actor = callback;
    if (scale)
    {
        a = (sint16)tuning->delay_variation[0];
        e = (sint16)tuning->decision_values[7];
        b = (sint16)tuning->delay_variation[1];
        tuning->delay_variation[0] = ((uint16)(a / 2));
        c = (sint16)tuning->delay_variation[2];
        tuning->delay_variation[1] = ((uint16)(b / 2));
        d = (sint16)tuning->delay_variation[3];
        tuning->delay_variation[2] = ((uint16)(c / 2));
        tuning->delay_variation[3] = ((uint16)(d / 2));
        tuning->decision_values[7] = ((uint16)(e / 4));
    }
    commands->attack_cooldown = (tuning->delay_variation[0]);
    random = randPSX();
    sequence = ai_random_seed;
    random = ((random + sequence) & 0x7FFF) * 30;
    ai_random_seed = sequence * 5 + 3;
    timers->movement_limit_ticks = ((uint16)((random >> 15) + 30));
    val = 0x800A01DC;
    for (offset = 0; offset < 180; ++offset)
    {
        actor_ai_candidates[179 - offset].flags = 0xFFFF;
        val -= 12;
    }
    return val;
}

static sint32 actor_ai_candidate_character_matches(const ACTOR_COMMAND_ROW *row, const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    const ACTOR_IDENTITY *identity_opponent = opponent;
    const ACTOR_IDENTITY *identity_actor = actor;
    uint32 selector = row->character_filter;
    if (!selector)
        return 1;
    if (selector < 24)
        return (sint16)identity_actor->motion_character == (sint32)selector - 1;
    if (selector < 47)
        return (sint16)identity_actor->motion_character != (sint32)selector - 24;
    if (selector < 70)
        return (sint16)identity_opponent->motion_character == (sint32)selector - 47;
    if (selector < 93)
        return (sint16)identity_actor->character == (sint32)selector - 70;
    if (selector < 116)
        return (sint16)identity_actor->character != (sint32)selector - 93;
    return 0;
}

static sint32 actor_ai_candidate_condition_matches(ACTOR_ANIMATION_REFERENCE command_src, const ACTOR_COMMAND_ROW *row, uint32 predicate_row, const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 buttons, sint32 continuation)
{
    uint32 condition = row->predicate;
    if (!condition)
        return 1;
    if (condition == 0x24)
        return (buttons & 1) != 0;
    if (condition == 0x25)
        return (buttons & 2) != 0;
    if (condition == 0x26)
        return continuation || (buttons & 4) != 0;
    if (condition == 0x30)
        return continuation || (buttons & 8) != 0;
    if (condition == 0x27)
        return continuation || (buttons & 16) != 0;
    if (continuation)
        opponent = actor_ai_context.opponent;
    return actor_input_test_command(actor_input_command_row(command_src, predicate_row), actor, opponent) != 0;
}

static uint32 actor_ai_build_candidates(ACTOR_ANIMATION_REFERENCE command_src, ACTOR_AI_STATE *state, uint32 mode, const ACTOR_ANIMATION_RECORD *own_animation)
{
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    uint32 cursor = animation_record_field(own_animation, commands);
    const ACTOR_IDENTITY *opponent = actor_ai_context.opponent;
    ACTOR_MOTION_SECTION_VIEW lookup = commands->animation_table;
    const ACTOR_IDENTITY *actor = actor_ai_context.actor;
    uint32 buttons = commands->condition_flags;
    ACTOR_AI_CANDIDATE *output = actor_ai_candidates;
    uint32 total = 0;
    uint32 overflow = 0;
    uint32 expanded;
    uint32 count;
    uint32 idx;
    uint32 animation;
    ACTOR_AI_CALLBACK callback;
    sint32 frame;
    FUNCTION_MARKER(0x80056764, "SLUS_004.02");
    while (actor_input_command_opcode(command_src, cursor) != 0xC000)
    {
        const ACTOR_COMMAND_ROW *row = actor_input_command_row(command_src, cursor);
        if (row->input == 0xC00C)
        {
            expanded = 0x80017C78 + row->animation_key * 12;
            count = row->expansion_count;
            for (idx = 0; idx < count; ++idx, expanded += 12)
            {
                const ACTOR_COMMAND_ROW *entry = actor_input_command_row(command_src, expanded);
                frame = (sint16)actor_motion.playback[(uint32)(actor - actor_identity)].frame;
                if (frame < entry->first_frame || entry->last_frame < frame)
                    continue;
                if (!actor_ai_candidate_character_matches(entry, actor, actor_ai_context.opponent))
                    continue;
                if (!actor_ai_candidate_condition_matches(command_src, entry, expanded, actor, opponent, buttons, 0))
                    continue;
                if (total >= 180)
                {
                    overflow = 1;
                    break;
                }
                animation = motion_animation_table_entry(lookup, entry->animation_key);
                ++total;
                output->animation = (ACTOR_ANIMATION_REFERENCE){{animation}};
                output->flags = (uint16)0;
                output->command = entry;
                ++output;
            }
            if (overflow)
                goto first_stream_done;
        }
        else
        {
            frame = (sint16)actor_motion.playback[(uint32)(actor - actor_identity)].frame;
            if (frame >= row->first_frame && row->last_frame >= frame && actor_ai_candidate_character_matches(row, actor, actor_ai_context.opponent) && actor_ai_candidate_condition_matches(command_src, row, cursor, actor, opponent, buttons, 0))
            {
                if (total >= 180)
                    goto first_stream_done;
                animation = motion_animation_table_entry(lookup, row->animation_key);
                ++total;
                output->flags = (uint16)0;
                output->command = row;
                output->animation = (ACTOR_ANIMATION_REFERENCE){{animation}};
                ++output;
            }
        }
        cursor += 12;
    }

first_stream_done:
    if (mode)
        return total;
    const ACTOR_COMMAND_ROW *tail = actor_input_command_row(command_src, cursor);
    frame = (sint16)actor_motion.playback[(uint32)(actor - actor_identity)].frame;
    if (frame < tail->first_frame || tail->last_frame < frame)
        goto mark_candidates;
    animation = motion_animation_table_entry(lookup, tail->animation_key);
    if (animation == actor_motion_animation_identity(&actor_motion.playback[(uint32)(actor - actor_identity)].animation))
        goto mark_candidates;
    const ACTOR_ANIMATION_RECORD_WIRE *continuation_wire = animation_resource_rec_view(animation_resource_payload_input(&command_src, animation));
    cursor = continuation_wire ? continuation_wire->commands : (uint32)animation_record_field(actor_motion_animation_view(&(ACTOR_ANIMATION_REFERENCE){{animation}}), commands);
    expanded = cursor;
    while (actor_input_command_opcode(command_src, cursor) != 0xC000)
    {
        const ACTOR_COMMAND_ROW *row = actor_input_command_row(command_src, cursor);
        if (row->input == 0xC00C)
        {
            expanded = 0x80017C78 + row->animation_key * 12;
            count = row->expansion_count;
            for (idx = 0; idx < count; ++idx, expanded += 12)
            {
                const ACTOR_COMMAND_ROW *entry = actor_input_command_row(command_src, expanded);
                if (entry->first_frame >= 2)
                    continue;
                frame = (sint16)actor_motion.playback[(uint32)(actor - actor_identity)].frame;
                if (entry->last_frame < frame)
                    continue;
                if (!actor_ai_candidate_character_matches(entry, actor, actor_ai_context.opponent))
                    continue;
                if (!actor_ai_candidate_condition_matches(command_src, entry, expanded, actor, 0, buttons, 1))
                    continue;
                if (total >= 180)
                {
                    overflow = 1;
                    break;
                }
                animation = motion_animation_table_entry(lookup, entry->animation_key);
                ++total;
                output->animation = (ACTOR_ANIMATION_REFERENCE){{animation}};
                output->flags = (uint16)0;
                output->command = entry;
                ++output;
            }
            if (overflow)
                goto mark_candidates;
        }
        else
        {
            if (row->first_frame < 2)
            {
                frame = (sint16)actor_motion.playback[(uint32)(actor - actor_identity)].frame;
                if (row->last_frame >= frame && actor_ai_candidate_character_matches(row, actor, actor_ai_context.opponent) && actor_ai_candidate_condition_matches(command_src, row, expanded, actor, 0, buttons, 1))
                {
                    if (total >= 180)
                        goto mark_candidates;
                    animation = motion_animation_table_entry(lookup, row->animation_key);
                    ++total;
                    output->flags = (uint16)0;
                    output->command = row;
                    output->animation = (ACTOR_ANIMATION_REFERENCE){{animation}};
                    ++output;
                }
            }
        }
        cursor += 12;
    }

mark_candidates:
    for (idx = 0, output = actor_ai_candidates; idx < total; ++idx, ++output)
    {
        animation = actor_motion_animation_identity(&output->animation);
        /* Remove the original comparison against undefined SP+1C */
        if (actor_motion_animation_action_flags(output->animation) & 0x800000)
            output->flags = (uint16)0xFFFF;
    }
    callback = state->callbacks.filter;
    if (callback)
    {
        commands->candidate_count = (uint16)total;
        callback(state);
    }
    return total;
}

static uint32 actor_ai_select_candidate(ACTOR_AI_STATE *state)
{
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    sint32 total, count, sel, idx, wanted;
    uint32 random_val, seed, flags;
    ACTOR_ANIMATION_REFERENCE command;
    const ACTOR_COMMAND_ROW *sequence;
    ACTOR_AI_CANDIDATE *entry;
    FUNCTION_MARKER(0x80058A84, "SLUS_004.02");
    total = (sint16)commands->eligible_count;
    if (total <= 0)
        return 0xFFFFFFFF;
    random_val = randPSX();
    seed = ai_random_seed;
    wanted = (sint32)((uint32)total * ((random_val + seed) & 0x7FFF)) / 32768;
    ai_random_seed = seed * 5 + 3;
    flags = commands->frame_phase;
    count = (sint16)commands->candidate_count;
    if (flags & 1)
    {
        idx = 0;
        while (idx < count)
        {
            sint32 enabled = (sint16)actor_ai_candidates[idx].flags;
            ++idx;
            if (enabled > 0 && --wanted <= 0)
                break;
        }
        sel = idx - 1;
    }
    else
    {
        idx = count - 1;
        while (idx >= 0)
        {
            sint32 enabled = (sint16)actor_ai_candidates[idx].flags;
            --idx;
            if (enabled > 0 && --wanted < 0)
                break;
        }
        sel = idx + 1;
    }
    if (sel < 0)
        return 0xFFFFFFFF;
    entry = &actor_ai_candidates[(uint32)sel];
    sequence = entry->command;
    command = entry->animation;
    flags = sequence->input;
    actor_ai_set_command(state, flags, command);
    sequence = entry->command;
    actor_ai_set_command_timing(state, sequence);
    return sel;
}

static uint32 actor_ai_reject_flagged_candidates(ACTOR_AI_STATE *state)
{
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    uint32 removed = 0, attributes, total;
    ACTOR_AI_CANDIDATE *entry = actor_ai_candidates;
    sint32 idx = 0;
    FUNCTION_MARKER(0x800613CC, "SLUS_004.02");
    if ((sint16)commands->candidate_count > 0)
    {
        do
        {
            if ((sint16)entry->flags >= 0)
            {
                const ACTOR_ANIMATION_RECORD *action = actor_motion_animation_rec(&entry->animation);
                attributes = animation_record_field(action, action_attributes);
                if ((attributes & 0x10000) || (attributes & 0xFFFF) == 0x10F)
                {
                    if ((sint16)entry->flags > 0)
                        ++removed;
                    entry->flags = (uint16)0xFFFF;
                }
            }
            ++idx;
            ++entry;
        } while (idx < (sint16)commands->candidate_count);
    }
    total = commands->eligible_count;
    commands->eligible_count = (uint16)(total - removed);
    return removed;
}

static uint32 actor_ai_match_character_filter(uint32 condition, const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent)
{
    const ACTOR_IDENTITY *identity_opponent = opponent;
    const ACTOR_IDENTITY *identity_actor = actor;
    if (!condition)
        return 1;
    if (condition < 24)
        return (sint16)identity_actor->motion_character == (sint32)condition - 1;
    if (condition < 47)
        return (sint16)identity_actor->motion_character != (sint32)condition - 24;
    if (condition < 70)
        return (sint16)identity_opponent->motion_character == (sint32)condition - 47;
    if (condition < 93)
        return (sint16)identity_actor->character == (sint32)condition - 70;
    if (condition < 116)
        return (sint16)identity_actor->character != (sint32)condition - 93;
    return 0;
}

static uint32 actor_ai_command_condition(const ACTOR_COMMAND_ROW *row, const ACTOR_IDENTITY *actor, const ACTOR_IDENTITY *opponent, uint32 flags)
{
    uint32 command = row->predicate;
    switch (command)
    {
        case 0:
            return 1;
        case 36:
            return flags & 1;
        case 37:
            return flags & 2;
        case 38:
            return flags & 4;
        case 48:
            return flags & 8;
        case 39:
            return flags & 16;
        default:
            return actor_input_test_command(row, actor, opponent);
    }
}

static uint32 actor_ai_mark_command(ACTOR_AI_STATE *state, uint32 command)
{
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    sint32 limit = (sint16)commands->candidate_count;
    sint32 inspected = 1;
    uint32 added = 0;
    ACTOR_AI_CANDIDATE *entry = actor_ai_candidates;
    uint32 flag;
    uint32 opcode;
    uint32 repeat;
    if (limit <= 0)
        return 0;
    do
    {
        flag = (sint16)entry->flags;
        opcode = entry->command->input;
        if (!flag && opcode == command)
        {
            entry->flags = (uint16)(1);
            ++added;
        }
        repeat = inspected < limit;
        ++inspected;
        ++entry;
    } while (repeat);
    commands->eligible_count = (uint16)(commands->eligible_count + added);
    return added;
}

static uint32 actor_ai_mark_standing(ACTOR_AI_STATE *state)
{
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    sint32 limit = (sint16)commands->candidate_count;
    uint32 row;
    ACTOR_AI_CANDIDATE *entry;
    uint32 flags;
    uint32 start;
    uint32 added = 0;
    if (limit <= 0)
        return 0;
    for (row = 0, entry = actor_ai_candidates; (sint32)row < limit; ++row, ++entry)
    {
        if ((sint16)entry->flags)
            continue;
        const ACTOR_ANIMATION_RECORD *action = actor_motion_animation_rec(&entry->animation);
        flags = animation_record_field(action, action_flags);
        start = animation_record_field(action, attack_first_frame);
        if ((flags & 1) == 1 && !start)
        {
            entry->flags = (uint16)(1);
            ++added;
        }
    }
    commands->eligible_count = (uint16)(commands->eligible_count + added);
    return added;
}

static uint32 actor_ai_mark_n(ACTOR_AI_STATE *state)
{
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    sint32 limit = (sint16)commands->candidate_count;
    uint32 row;
    ACTOR_AI_CANDIDATE *entry;
    uint32 opcode;
    uint32 flags;
    uint32 accepted;
    uint32 added = 0;
    if (limit <= 0)
        return 0;
    for (row = 0, entry = actor_ai_candidates; (sint32)row < limit; ++row, ++entry)
    {
        if ((sint16)entry->flags)
            continue;
        opcode = entry->command->input;
        accepted = 1;
        if (opcode != 0xC001)
        {
            const ACTOR_ANIMATION_RECORD *action = actor_motion_animation_rec(&entry->animation);
            flags = animation_record_field(action, action_flags);
            accepted = (flags & 0xA0000) == 0x80000 && !(flags & 0x600000);
        }
        if (accepted)
        {
            entry->flags = (uint16)(1);
            ++added;
        }
    }
    commands->eligible_count = (uint16)(commands->eligible_count + added);
    return added;
}

uint32 actor_ai_update_input(const ACTOR_IDENTITY *actor_ref, uint16 *held_output, uint16 *pressed_output)
{
    ACTOR_AI_STATUS *status;
    ACTOR_AI_COMMAND_STATE *commands;
    ACTOR_AI_TIMERS *timers;
    ACTOR_AI_DECISION_MEMORY *memory;
    ACTOR_AI_OBSERVATION *observation;
    ACTOR_AI_TUNING *owner_tuning;
    ACTOR_AI_TUNING_PROFILE *tuning;
    ACTOR_AI_CANDIDATE *sel_candidate;
    ACTOR_AI_STATE *state;
    const uint16 *input_cursor;
    const ACTOR_AI_RETRY_RULE *retry_rule;
    const ACTOR_IDENTITY *opponent_ref, *cur_actor_ref, *special_actor_ref;
    const ACTOR_IDENTITY *input_first_ref, *input_second_ref;
    const ACTOR_IDENTITY *force_primary;
    ACTOR_ANIMATION_REFERENCE animation;
    ACTOR_ANIMATION_REFERENCE command_src;
    ACTOR_ANIMATION_REFERENCE opponent_animation;
    const ACTOR_ANIMATION_RECORD *own_rec, *opponent_rec;
    uint32 own_start;
    uint32 own_end;
    sint32 own_frame;
    uint32 opponent_start;
    uint32 opponent_end;
    sint32 opponent_frame;
    uint32 first;
    uint32 second;
    uint32 third;
    uint32 flags;
    uint32 angle;
    uint32 random_val;
    uint32 random_result;
    uint32 distance;
    uint32 adjusted_distance;
    uint32 band;
    uint32 attack;
    uint32 special_attack;
    sint32 counter;
    ACTOR_ANIMATION_REFERENCE cur_animation;
    uint32 stream;
    uint32 entry;
    uint32 opcode;
    uint32 condition;
    uint32 accepted;
    uint32 repeat_count;
    uint32 row;
    uint32 count;
    uint32 stop;
    const ACTOR_COMMAND_ROW *candidates[6];
    uint32 added;
    uint32 selection_mask;
    uint32 sel_mask;
    sint32 limit;
    uint32 handled;
    ACTOR_MOTION_SECTION_VIEW animation_table;
    uint32 category_mask;
    uint32 blocked;
    uint32 action;
    sint32 threshold;
    uint32 decision;
    uint32 action_count;
    const ACTOR_COMMAND_ROW **output_cursor;
    sint32 attack_pressure;
    sint32 preference_threshold;
    uint32 filter_kind;

    FUNCTION_MARKER(0x80059890, "SLUS_004.02");
    const ACTOR_CONTACT_VECTOR *contact_delta;
    const ACTOR_HEALTH_STATE *opponent_health;
    const ACTOR_HEALTH_STATE *cur_health;
    const ACTOR_HEALTH_STATE *health_state;
    state = &actor_ai_states[actor_routing[(uint32)(actor_ref - actor_identity)].ai_owner];
    status = &state->status;
    commands = &state->commands;
    timers = &state->timers;
    memory = &state->memory;
    observation = &state->observation;
    owner_tuning = &state->tuning;
    tuning = &owner_tuning->profiles[0];
    opponent_ref = commands->opponent;
    actor_ai_context.actor = actor_ref;
    actor_ai_context.opponent = opponent_ref;
    if (match_control.session.mode == 7)
        ball_update_ai_proj();
    actor_ref = actor_ai_context.actor;
    commands->command_action_flags = 0;
    commands->command_secondary_kind = 0;
    first = actor_motion.playback[(uint32)(actor_ref - actor_identity)].frame;
    counter = (sint16)actor_motion.playback[(uint32)(actor_ref - actor_identity)].frame;
    second = (sint16)status->prev_frame;
    status->prev_frame = (uint16)first;
    if (counter != (sint32)second)
        commands->frame_phase = (uint16)(commands->frame_phase + 1);

    actor_ref = actor_ai_context.actor;
    opponent_ref = actor_ai_context.opponent;
    animation = actor_motion.playback[(uint32)(actor_ref - actor_identity)].animation;
    opponent_animation = actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation;
    first = actor_transform[(uint32)(actor_ref - actor_identity)].facing[0].mag;
    angle = actor_transform[(uint32)(actor_ref - actor_identity)].facing[0].delta;
    own_rec = actor_motion_animation_rec(&animation);
    command_src = animation;
    observation->actor_animation_properties = animation_record_field(own_rec, action_flags);
    observation->actor_animation_flags = animation_record_field(own_rec, action_attributes);
    observation->actor_animation_kind = (uint16)animation_record_field(own_rec, action_attributes);
    opponent_rec = actor_motion_animation_rec(&opponent_animation);
    observation->opponent_animation_properties = animation_record_field(opponent_rec, action_flags);
    observation->opponent_animation_flags = animation_record_field(opponent_rec, action_attributes);
    observation->opponent_animation_kind = (uint16)animation_record_field(opponent_rec, action_attributes);
    observation->actor_distance = (actor_combat[(uint32)(actor_ref - actor_identity)].contact_distance);
    flags = (sint32)(first << 16) > 0x40000000;
    second = actor_transform[(uint32)(actor_ref - actor_identity)].facing[0].mag;
    status->heading = (uint16)second;
    if (angle - 0x4E38 < 0x31C8)
        flags |= 2;
    if ((uint16)(angle + 0x8000) < 0x31C7)
        flags |= 4;
    if (actor_motion.playback[(uint32)(opponent_ref - actor_identity)].attack_mask == 0x412)
    {
        counter = (sint16)actor_motion.playback[(uint32)(opponent_ref - actor_identity)].frame;
        first = animation_record_field(opponent_rec, attack_last_frame);
        if ((sint32)first >= counter && actor_contact_state.first_actor_distance < 0x700)
            flags |= 8;
    }
    if (!(sint16)actor_transform[(uint32)(actor_ref - actor_identity)].facing[0].quadrant)
        flags |= 16;
    status->opponent_character19_state = (uint8)0;
    status->opponent_character14_state = (uint8)0;
    opponent_ref = actor_ai_context.opponent;
    commands->condition_flags = (flags);
    counter = (sint16)actor_identity[(uint32)(opponent_ref - actor_identity)].motion_character;
    const uint8 *script_header = actor_motion_script_view(animation_resource_payload_input(&opponent_animation, animation_record_field(opponent_rec, special_script)), 1);
    if (counter == 14 || counter == 19)
        XASSERT(script_header != NULL);
    if (counter == 14 && script_header[0] == 24)
    {
        status->opponent_character14_state = (uint8)1;
    }
    else
    {
        opponent_ref = actor_ai_context.opponent;
        if ((sint16)actor_identity[(uint32)(opponent_ref - actor_identity)].motion_character == 19 && script_header[0] == 26)
        {
            status->opponent_character19_state = (uint8)1;
            observation->opponent_animation_flags = (observation->opponent_animation_flags | 0x10000);
        }
    }
    input_cursor = commands->input_sequence;
    if (input_cursor)
    {
        second = input_cursor[0];
        commands->input_sequence = input_cursor + 1;
        if (!(sint16)input_cursor[1])
            commands->input_sequence = 0;
        commands->held_input = (uint16)(actor_ai_decode_input_word(((sint16)second)));
        goto finish;
    }
    counter = (sint16)status->input_policy;
    if (!counter)
    {
        commands->held_input = (uint16)0;
        goto finish;
    }
    if (counter == 1)
    {
        commands->held_input = (uint16)((observation->actor_animation_properties << 10) & 0x1000);
        goto finish;
    }
    if (actor_ai_scheduler.stagger_updates)
    {
        first = state->owner;
        second = frame_clock.i;
        if (second & first & 1)
            goto hold_previous;
    }
    if (match_control.session.mode == 8)
    {
        first = state->owner;
        if ((sint32)actor_ai_scheduler.input_hold[first] > 0)
            goto hold_previous;
    }

    opponent_ref = actor_ai_context.opponent;
    actor_ref = actor_ai_context.actor;
    opponent_animation = actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation;
    animation = actor_motion.playback[(uint32)(actor_ref - actor_identity)].animation;
    own_rec = actor_motion_animation_rec(&animation);
    command_src = animation;
    own_start = animation_record_field(own_rec, attack_first_frame);
    own_end = animation_record_field(own_rec, attack_last_frame);
    own_frame = (sint16)actor_motion.playback[(uint32)(actor_ref - actor_identity)].frame;
    opponent_rec = actor_motion_animation_rec(&opponent_animation);
    opponent_start = animation_record_field(opponent_rec, attack_first_frame);
    opponent_end = animation_record_field(opponent_rec, attack_last_frame);
    opponent_frame = (sint16)actor_motion.playback[(uint32)(opponent_ref - actor_identity)].frame;
    state->callbacks.filter = 0;
    if (!((animation_record_field(own_rec, flags) >> 8) & 0x20))
        status->command_scan_complete = (uint16)0;
    first = status->next_attack_preference;
    second = status->next_pressure_preference;
    status->next_attack_preference = (uint8)0;
    status->next_pressure_preference = (uint8)0;
    status->attack_preference = (uint8)first;
    status->pressure_preference = (uint8)second;
    opponent_ref = actor_ai_context.opponent;
    opponent_health = &actor_health[(uint32)(opponent_ref - actor_identity)];
    first = opponent_health->max;
    second = opponent_health->cur;
    if ((sint32)first / 10 >= (sint32)second)
    {
        tuning->decision_values[5] = (uint16)0;
        tuning->decision_values[6] = (uint16)0;
        tuning->decision_values[9] = (uint16)0;
        tuning->decision_values[10] = (uint16)0;
    }
    random_val = ai_random_seed;
    ai_random_seed = random_val * 5 + 3;
    if ((sint32)(random_val & 0xFFF) >= (sint16)tuning->decision_values[28] && (sint16)status->heading >= 0x2000 && (sint16)actor_transform[(uint32)(actor_ai_context.actor - actor_identity)].facing[1].mag < 0x6001 && (sint32)observation->opponent_distance_band < 3)
        status->attack_preference = (uint8)1;
    first = commands->last_actor_animation_identity;
    second = actor_motion_animation_identity(&animation) != first || own_frame < (sint16)status->prev_animation_frame;
    status->actor_animation_changed = (uint16)second;
    first = status->animation_ticks;
    third = commands->last_actor_animation_identity;
    status->animation_ticks = (uint16)(first + 1);
    if (third != actor_motion_animation_identity(&animation))
    {
        commands->last_actor_animation_identity = actor_motion_animation_identity(&animation);
        status->animation_ticks = (uint16)0;
    }
    first = observation->actor_animation_properties;
    status->prev_animation_frame = (uint16)own_frame;
    if (first & 0x400000)
    {
        timers->movement_limit_ticks = (uint16)40;
        status->movement_mode = (uint16)0;
        timers->movement_hold_ticks = (uint16)0;
        timers->action_hold_ticks = (uint16)0xFFFF;
    }
    if (own_start)
    {
        if ((sint32)own_start == own_frame)
            status->actor_attack_cycles = (uint16)(status->actor_attack_cycles + 1);
    }
    else if (!(observation->actor_animation_flags & 0x80000))
    {
        opponent_ref = actor_ai_context.opponent;
        if (!actor_motion.control[(uint32)(opponent_ref - actor_identity)].reaction_active)
            status->actor_attack_cycles = (uint16)0;
    }
    if (opponent_start)
    {
        if ((sint32)opponent_start == opponent_frame)
        {
            first = status->opponent_attack_cycles + 1;
            status->opponent_attack_cycles = (uint16)first;
            if ((sint16)first >= 11)
                status->opponent_attack_cycles = (uint16)10;
        }
    }
    else if (!(observation->opponent_animation_flags & 0x80000) && !actor_motion.control[(uint32)(actor_ref - actor_identity)].reaction_active)
    {
        status->opponent_attack_cycles = (uint16)0xFFFF;
    }
    distance = observation->actor_distance;
    first = match_control.session.mode;
    if (first == 7)
    {
        first = ball_ai_distance(actor_ai_context.actor);
        if ((sint32)first < (sint32)distance)
            distance = first;
    }
    first = observation->decision_distance;
    second = (sint16)owner_tuning->characters[1].distance_values[5];
    observation->decision_distance = (distance);
    adjusted_distance = distance - second - 128;
    counter = (sint16)owner_tuning->characters[0].distance_values[0];
    observation->distance_delta = (distance - first);
    if ((sint32)adjusted_distance < counter)
    {
        contact_delta = &actor_contact_state.displacement[(uint32)(actor_ref - actor_identity)];
        first = contact_delta->x;
        if (!first)
            first = contact_delta->y;
        if (!first)
            first = contact_delta->z;
        if (!first)
        {
            opponent_ref = actor_ai_context.opponent;
            contact_delta = &actor_contact_state.displacement[(uint32)(opponent_ref - actor_identity)];
            first = contact_delta->x;
            if (!first)
                first = contact_delta->y;
            if (!first)
                first = contact_delta->z;
        }
        if (first)
        {
            counter = (sint16)status->actor_has_attack_window;
            observation->own_distance_band = (0);
            if (!counter)
            {
                commands->attack_cooldown = (uint16)(commands->attack_cooldown - 1);
                if (!(sint16)status->actor_has_attack_window)
                    commands->attack_cooldown = (uint16)(commands->attack_cooldown - 1);
            }
        }
        else
        {
            observation->own_distance_band = (1);
            if (!(sint16)status->actor_has_attack_window)
                commands->attack_cooldown = (uint16)(commands->attack_cooldown - 1);
        }
        status->approach_pressure = (uint16)0;
    }
    else if ((sint32)adjusted_distance < (sint16)owner_tuning->characters[0].distance_values[1])
    {
        observation->own_distance_band = (2);
        status->approach_pressure = (uint16)0;
    }
    else if ((sint32)adjusted_distance < (sint16)owner_tuning->characters[0].distance_values[2])
    {
        observation->own_distance_band = (3);
        status->approach_pressure = (uint16)0;
    }
    else
    {
        band = (sint32)adjusted_distance < (sint16)owner_tuning->characters[0].distance_values[3] ? 4 : 5;
        observation->own_distance_band = (band);
        random_result = randPSX();
        random_val = ai_random_seed;
        first = ((random_result + random_val) & 0x7FFF) * (band == 4 ? 2 : 3);
        ai_random_seed = random_val * 5 + 3;
        second = status->approach_pressure;
        status->approach_pressure = (uint16)(second + band + (first >> 15));
    }
    if (!(sint16)status->actor_has_attack_window)
    {
        commands->attack_cooldown = (uint16)(commands->attack_cooldown - 1);
    }
    else
    {
        opponent_ref = actor_ai_context.opponent;
        if (actor_combat[(uint32)(opponent_ref - actor_identity)].airborne)
            commands->attack_cooldown = (uint16)(commands->attack_cooldown - 1);
    }
    third = (sint16)owner_tuning->characters[0].distance_values[5];
    first = observation->actor_distance;
    second = observation->distance_delta;
    adjusted_distance = first - third;
    if ((sint32)second < 0)
        adjusted_distance += second;
    if ((sint32)adjusted_distance < (sint16)owner_tuning->characters[1].distance_values[0] + 128)
        band = 1;
    else if ((sint32)adjusted_distance < (sint16)owner_tuning->characters[1].distance_values[1] + 256)
        band = 2;
    else if ((sint32)adjusted_distance < (sint16)owner_tuning->characters[1].distance_values[2] + 512)
        band = 3;
    else if ((sint32)adjusted_distance < (sint16)owner_tuning->characters[1].distance_values[3] + 640)
        band = 4;
    else
        band = 5;
    observation->opponent_distance_band = (band);
    if (!opponent_start && (observation->opponent_animation_properties & 0x80000))
    {
        first = status->opponent_attack_transition_ticks;
        opponent_ref = actor_ai_context.opponent;
        status->opponent_attack_transition_ticks = (uint16)(first + 1);
        first = actor_motion_animation_identity(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
        second = animation_record_field(opponent_rec, action_id);
        counter = (sint16)actor_motion.control[(uint32)(opponent_ref - actor_identity)].action;
        if (second == (uint32)counter)
            status->opponent_attack_transition_ticks = (uint16)0;
    }
    else
    {
        status->opponent_attack_transition_ticks = (uint16)0;
    }
    attack = (sint16)status->opponent_attack_transition_ticks > 0 || (opponent_start && (sint32)opponent_end + 1 >= opponent_frame);
    status->opponent_attacking = (uint16)attack;
    if (attack && opponent_frame < (sint32)opponent_start - 3)
        status->opponent_attack_age = (status->opponent_attack_age + 1);
    else
        status->opponent_attack_age = (0);
    if (own_start && (sint32)opponent_end + 1 < opponent_frame)
        status->opponent_recovery_age = (status->opponent_recovery_age + 1);
    else
        status->opponent_recovery_age = (0);
    if ((sint16)status->opponent_attacking)
    {
        counter = (sint16)commands->reaction_ticks;
        first = commands->reaction_ticks;
        if (counter > 0)
            commands->reaction_ticks = (uint16)(first - 1);
    }
    else
    {
        commands->reaction_ticks = (uint16)0xFFFF;
    }
    if (!(sint16)status->opponent_attacking && (observation->opponent_animation_properties & 0x200000))
        status->opponent_attacking = (uint16)1;
    special_attack = (observation->opponent_animation_flags & 0x400000) && (!opponent_start || (sint32)opponent_end >= opponent_frame);
    first = (sint16)status->opponent_attacking;
    status->opponent_special_attack = (uint16)special_attack;
    if (!first && !special_attack)
    {
        status->opponent_attack_start_delta = (uint16)999;
        status->defense_decision = (uint8)0;
    }
    else if (opponent_start)
    {
        if ((sint32)opponent_end < opponent_frame)
        {
            status->opponent_special_attack = (uint16)0;
            status->opponent_attacking = (uint16)0;
            status->opponent_attack_start_delta = (uint16)997;
        }
        else
        {
            first = opponent_start - (uint32)opponent_frame;
            status->opponent_attack_start_delta = (uint16)first;
            if ((sint16)first >= 101)
            {
                status->opponent_special_attack = (uint16)0;
                status->opponent_attacking = (uint16)0;
                status->opponent_attack_start_delta = (uint16)998;
            }
        }
    }
    else
    {
        status->opponent_attack_start_delta = (uint16)10;
        first = animation_record_field(opponent_rec, commands);
        first = actor_input_command_row(opponent_animation, first)->last_frame;
        status->opponent_attack_start_delta = (uint16)(first - (uint32)opponent_frame + 1);
    }
    opponent_ref = actor_ai_context.opponent;
    first = actor_pose_hierarchy[(uint32)(opponent_ref - actor_identity)].node[2].world.word[6];
    input_second_ref = actor_ai_context.actor;
    status->opponent_vertical_offset = (uint16)((sint32)first < -3099);
    if ((sint16)actor_transform[(uint32)(input_second_ref - actor_identity)].facing[1].mag >= 0x3001)
    {
        status->response_decision = (uint8)0;
    }
    else if (!(observation->opponent_animation_properties & 0x200000))
    {
        first = observation->opponent_animation_kind;
        if (first != 0x607 && first != 0x706)
            status->response_decision = (uint8)0;
    }
    if ((sint16)timers->damage_response_ticks >= 0 && (sint32)observation->opponent_distance_band < 2)
    {
        random_val = ai_random_seed;
        ai_random_seed = random_val * 5 + 3;
        if ((sint32)(random_val & 0xFFF) >= (sint16)tuning->decision_values[28])
            status->defense_decision = (uint8)1;
    }
    first = observation->opponent_animation_properties;
    second = 0;
    if ((first & 0x204) && (uint16)first != 0x4C02)
    {
        opponent_ref = actor_ai_context.opponent;
        second = !actor_combat[(uint32)(opponent_ref - actor_identity)].airborne;
    }
    opponent_ref = actor_ai_context.opponent;
    status->opponent_blockable = (uint16)second;
    first = (sint16)actor_identity[(uint32)(opponent_ref - actor_identity)].motion_character == 4 && (sint16)actor_motion.control[(uint32)(opponent_ref - actor_identity)].action == 0x456;
    status->opponent_character4_special = (uint16)first;
    if (first)
        status->opponent_attack_cycles = (uint16)0xFFFF;
    distance = observation->actor_distance;
    first = (uint16)observation->actor_animation_properties;
    second = 0;
    if ((sint32)distance < 2951 && !(sint16)status->opponent_character4_special)
    {
        if ((sint16)status->opponent_special_attack)
        {
            if (observation->opponent_animation_kind != 0x217)
                second = first == 0x2021 || first == 0x2829;
        }
        else if ((sint16)status->opponent_attacking && (sint16)status->heading < 0x3001)
        {
            third = observation->opponent_animation_kind;
            switch (third)
            {
                case 0x412:
                    second = first == 0x2021 || first == 0x2829 || first == 0x1052;
                    break;
                case 0x217:
                    second = first == 0x1052;
                    break;
                case 0x10F:
                    second = first == 0x2829;
                    break;
                case 0x31F:
                    second = first == 0x2829 || first == 0x1052;
                    break;
                case 0x706:
                    second = first == 0x2829 || first == 0x2021;
                    break;
            }
        }
    }
    commands->attack_mode = (uint16)second;
    if (!(observation->actor_animation_properties & 1))
    {
        status->posture_ticks = (uint16)0xFFFF;
    }
    else if ((sint16)status->actor_basic_posture > 0)
    {
        status->posture_ticks = (uint16)(status->posture_ticks - 1);
    }
    else if (!((animation_record_field(own_rec, flags) >> 8) & 0x10))
    {
        first = ai_random_seed;
        second = first * 5 + 3;
        third = second * 5 + 3;
        counter = (first & 7) + (second & 15) + 20 + (third & 7);
        ai_random_seed = third * 5 + 3;
        status->posture_ticks = (uint16)counter;
    }
    status->actor_has_attack_window = (uint16)(own_start != 0);
    special_attack = 0;
    if ((animation_record_field(own_rec, action_flags) & 0x200000) && (animation_record_field(own_rec, action_attributes) & 0x200000))
        special_attack = (sint32)own_end >= own_frame;
    special_actor_ref = actor_ai_context.actor;
    status->actor_special_attack = (uint16)special_attack;
    if (!(sint16)actor_motion.playback[(uint32)(special_actor_ref - actor_identity)].mode)
    {
        status->sequence_animation_identity = 0;
        status->sequence_phase = (uint16)0;
        status->sequence_wait = (uint16)0xFFFF;
        status->sequence_entry = NULL;
        goto ordinary_actions;
    }
    timers->movement_limit_ticks = (uint16)40;
    status->movement_mode = (uint16)0;
    timers->movement_hold_ticks = (uint16)0;
    timers->action_hold_ticks = (uint16)0xFFFF;
    first = status->sequence_animation_identity;
    cur_animation = actor_motion.playback[(uint32)(special_actor_ref - actor_identity)].animation;
    counter = (sint16)actor_motion.playback[(uint32)(special_actor_ref - actor_identity)].mode;
    if (counter > 0)
    {
        if (actor_motion_animation_identity(&cur_animation) != first)
        {
            counter = (sint16)status->sequence_phase;
            if (counter >= 0 && counter < (sint16)tuning->decision_values[0] - 1)
            {
                random_val = ai_random_seed;
                ai_random_seed = random_val * 5 + 3;
                if ((sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[3])
                {
                    count = 0;
                    first = actor_motion_animation_identity(&actor_motion.playback[(uint32)(special_actor_ref - actor_identity)].animation);
                    stream = animation_record_field(own_rec, commands);
                    actor_ref = special_actor_ref;
                    opcode = actor_input_command_opcode(command_src, stream);
                    stop = 0;
                    while (opcode != 0xC000)
                    {
                        repeat_count = 1;
                        if (opcode == 0xC00C)
                        {
                            const ACTOR_COMMAND_ROW *expansion = actor_input_command_row(command_src, stream);
                            first = expansion->animation_key;
                            repeat_count = expansion->expansion_count;
                            entry = 0x80017C78 + 12 * first;
                        }
                        else
                        {
                            entry = stream;
                        }
                        for (row = 0; row < repeat_count; ++row, entry += 12)
                        {
                            const ACTOR_COMMAND_ROW *command_row = actor_input_command_row(command_src, entry);
                            condition = command_row->character_filter;
                            opponent_ref = actor_ai_context.opponent;
                            if (!condition)
                                accepted = 1;
                            else if (condition < 24)
                                accepted = (sint16)actor_identity[(uint32)(actor_ref - actor_identity)].motion_character == (sint32)condition - 1;
                            else if (condition < 47)
                                accepted = (sint16)actor_identity[(uint32)(actor_ref - actor_identity)].motion_character != (sint32)condition - 24;
                            else if (condition < 70)
                                accepted = (sint16)actor_identity[(uint32)(opponent_ref - actor_identity)].motion_character == (sint32)condition - 47;
                            else if (condition < 93)
                                accepted = (sint16)actor_identity[(uint32)(actor_ref - actor_identity)].character == (sint32)condition - 70;
                            else if (condition < 116)
                                accepted = (sint16)actor_identity[(uint32)(actor_ref - actor_identity)].character != (sint32)condition - 93;
                            else
                                accepted = 0;
                            if (!accepted)
                                continue;
                            random_val = ai_random_seed;
                            ai_random_seed = random_val * 5 + 3;
                            random_val &= 0x70;
                            first = command_row->animation_key;
                            accepted = 1;
                            switch (first)
                            {
                                case 0x3A7:
                                    accepted = 0;
                                    break;
                                case 0xD41:
                                    input_first_ref = actor_ai_context.actor;
                                    if ((sint16)input_first_ref->motion_character == 4)
                                        accepted = random_val != 0;
                                    break;
                                case 0xD24:
                                case 0xD32:
                                    input_first_ref = actor_ai_context.actor;
                                    counter = (sint16)input_first_ref->motion_character;
                                    if (!counter || counter == 13)
                                        accepted = !random_val;
                                    break;
                                case 0xDE2:
                                    input_first_ref = actor_ai_context.actor;
                                    if (!(sint16)input_first_ref->motion_character && random_val)
                                        accepted = 0;
                                    break;
                                case 0xD25:
                                case 0xD34:
                                    input_first_ref = actor_ai_context.actor;
                                    counter = (sint16)input_first_ref->motion_character;
                                    if (!counter || counter == 13)
                                        accepted = 0;
                                    break;
                            }
                            if (!accepted)
                                continue;
                            if (command_row->predicate)
                            {
                                opponent_ref = actor_ai_context.opponent;
                                if (!actor_input_test_command(command_row, actor_ref, opponent_ref))
                                    continue;
                            }
                            candidates[count++] = command_row;
                            if (count >= 6)
                            {
                                stop = 1;
                                break;
                            }
                        }
                        stream += 12;
                        opcode = actor_input_command_opcode(command_src, stream);
                        if (stop)
                            break;
                    }
                    if (count)
                    {
                        input_first_ref = actor_ai_context.actor;
                        second = status->sequence_phase;
                        third = actor_motion_animation_identity(&actor_motion.playback[(uint32)(input_first_ref - actor_identity)].animation);
                        status->sequence_phase = (uint16)(second + 1);
                        status->sequence_animation_identity = third;
                        random_result = randPSX();
                        random_val = ai_random_seed;
                        first = count * ((random_result + random_val) & 0x7FFF);
                        ai_random_seed = random_val * 5 + 3;
                        const ACTOR_COMMAND_ROW *sel_row = candidates[first >> 15];
                        status->sequence_wait = (uint16)(sel_row->first_frame + 1);
                        status->sequence_entry = sel_row;
                    }
                    else
                    {
                        status->sequence_phase = (uint16)0xFFFF;
                        status->sequence_wait = (uint16)0xFFFF;
                        status->sequence_entry = NULL;
                    }
                }
            }
        }
        counter = (sint16)status->sequence_wait;
        if ((sint16)actor_motion.playback[(uint32)(special_actor_ref - actor_identity)].frame != counter)
            goto no_input;
        first = actor_routing[(uint32)(special_actor_ref - actor_identity)].ai_owner;
        const ACTOR_COMMAND_ROW *sel_row = status->sequence_entry;
        if (!sel_row)
            sel_row = actor_input_command_row(command_src, 0);
        opcode = sel_row->input;
        second = sel_row->animation_key;
        ACTOR_MOTION_SECTION_VIEW table = actor_ai_states[first].commands.animation_table;
        third = motion_animation_table_entry(table, second);
        actor_ai_set_command(state, opcode, (ACTOR_ANIMATION_REFERENCE){{third}});
        goto finish;
    }
    if (actor_motion_animation_identity(&cur_animation) == first)
        goto no_input;
    status->sequence_phase = (uint16)(status->sequence_phase - 1);
    opponent_ref = actor_ai_context.opponent;
    status->sequence_animation_identity = actor_motion_animation_identity(&cur_animation);
    counter = (sint16)actor_motion.control[(uint32)(opponent_ref - actor_identity)].action;
    first = (sint16)actor_identity[(uint32)(opponent_ref - actor_identity)].motion_character;
    accepted = counter == 0x189 || counter == 0x18E || counter == 0x17F || counter == 0x181 || (first == 9 && counter == 0x172) || (!first && counter == 0x172) || (first == 3 && counter == 0x152);
    if (!accepted)
    {
        random_val = ai_random_seed;
        ai_random_seed = random_val * 5 + 3;
        if ((sint32)(random_val & 0xFFF) >= (sint16)tuning->decision_values[2])
            goto finish;
    }
    input_first_ref = actor_ai_context.actor;
    first = actor_motion_animation_identity(&actor_motion.playback[(uint32)(input_first_ref - actor_identity)].animation);
    count = 0;
    stream = animation_record_field(own_rec, commands);
    opcode = actor_input_command_opcode(command_src, stream);
    stop = 0;
    while (opcode != 0xC000)
    {
        repeat_count = 1;
        if (opcode == 0xC00C)
        {
            const ACTOR_COMMAND_ROW *expansion = actor_input_command_row(command_src, stream);
            first = expansion->animation_key;
            repeat_count = expansion->expansion_count;
            entry = 0x80017C78 + first * 12;
        }
        else
        {
            entry = stream;
        }
        for (row = 0; row < repeat_count; ++row, entry += 12)
        {
            actor_ai_command_workspace[count] = actor_input_command_row(command_src, entry);
            ++count;
            if (count >= 48)
            {
                stop = 1;
                break;
            }
        }
        stream += 12;
        opcode = actor_input_command_opcode(command_src, stream);
        if (stop)
            break;
    }
    opcode = 0;
    if (count)
    {
        random_result = randPSX();
        random_val = ai_random_seed;
        first = count * ((random_result + random_val) & 0x7FFF);
        ai_random_seed = random_val * 5 + 3;
        const ACTOR_COMMAND_ROW *sel_row = actor_ai_command_workspace[first >> 15];
        first = sel_row->predicate;
        if (first == 58)
            opcode = 1;
        else if (first == 59)
            opcode = 2;
        else if (first == 60)
            opcode = 1;
        else
            opcode = sel_row->input;
    }
    if (!opcode)
        goto no_input;
    actor_ai_set_command(state, opcode, (ACTOR_ANIMATION_REFERENCE){{0}});
    goto finish;

ordinary_actions:
    if ((uint16)observation->actor_animation_properties == 0x4C02)
    {
        cur_actor_ref = actor_ai_context.actor;
        first = actor_motion_animation_identity(&actor_motion.playback[(uint32)(cur_actor_ref - actor_identity)].animation);
        if (!animation_record_field(own_rec, attack_first_frame))
        {
            timers->movement_limit_ticks = (uint16)40;
            status->movement_mode = (uint16)0;
            timers->movement_hold_ticks = (uint16)0;
            timers->action_hold_ticks = (uint16)0xFFFF;
            first = actor_motion_animation_identity(&actor_motion.playback[(uint32)(cur_actor_ref - actor_identity)].animation);
            commands->eligible_count = (uint16)0;
            commands->last_actor_animation_identity = actor_motion_animation_identity(&animation);
            first = actor_ai_build_candidates(command_src, state, 1, own_rec);
            commands->candidate_count = (uint16)first;
            if ((sint16)first <= 0)
                goto no_input;
            random_val = ai_random_seed;
            ai_random_seed = random_val * 5 + 3;
            if ((sint32)(random_val & 0xFFF) >= (sint16)tuning->decision_values[42])
                goto no_input;
            added = 0;
            limit = (sint16)commands->candidate_count;
            if (limit > 0)
            {
                for (row = 0; (sint32)row < limit; ++row)
                {
                    ACTOR_AI_CANDIDATE *candidate_entry = &actor_ai_candidates[row];
                    if ((sint16)candidate_entry->flags)
                        continue;
                    first = candidate_entry->command->action;
                    if (first - 28 < 2)
                    {
                        candidate_entry->flags = (uint16)1;
                        ++added;
                    }
                }
                commands->eligible_count = (uint16)(commands->eligible_count + added);
            }
            if (!added)
                goto no_input;
            actor_ai_select_candidate(state);
            goto finish;
        }
    }
    cur_actor_ref = actor_ai_context.actor;
    if (actor_motion_animation_identity(&actor_motion.transition[(uint32)(cur_actor_ref - actor_identity)].animation))
        goto finish;
    if (actor_combat[(uint32)(cur_actor_ref - actor_identity)].airborne || !(observation->actor_animation_properties & 0x404))
    {
        status->candidate_mode = (uint16)0;
        goto ordinary_helpers;
    }
    first = actor_motion_animation_identity(&actor_motion.playback[(uint32)(cur_actor_ref - actor_identity)].animation);
    stream = animation_record_field(own_rec, commands);
    opcode = actor_input_command_opcode(command_src, stream);
    stop = 0;
    while (opcode != 0xC000)
    {
        repeat_count = 1;
        if (opcode == 0xC00C)
        {
            const ACTOR_COMMAND_ROW *expansion = actor_input_command_row(command_src, stream);
            first = expansion->animation_key;
            repeat_count = expansion->expansion_count;
            entry = 0x80017C78 + first * 12;
        }
        else
        {
            entry = stream;
        }
        for (row = 0; row < repeat_count; ++row, entry += 12)
        {
            const ACTOR_COMMAND_ROW *command_row = actor_input_command_row(command_src, entry);
            if (command_row->predicate == 49)
            {
                stop = 1;
                break;
            }
        }
        stream += 12;
        opcode = actor_input_command_opcode(command_src, stream);
    }
    if (stop)
    {
        first = commands->input_hold_ticks;
        status->candidate_mode = (uint16)1;
        first -= 1;
        commands->input_hold_ticks = (uint16)first;
        if ((sint16)first >= 0)
            goto no_input;
        random_val = ai_random_seed;
        first = random_val & 3;
        ai_random_seed = random_val * 5 + 3;
        first = tuning->hold_ticks[first];
        commands->held_input = (uint16)16;
        commands->input_hold_ticks = (uint16)first;
        goto finish;
    }
    cur_actor_ref = actor_ai_context.actor;
    first = actor_motion_animation_identity(&actor_motion.playback[(uint32)(cur_actor_ref - actor_identity)].animation);
    commands->eligible_count = (uint16)0;
    commands->last_actor_animation_identity = actor_motion_animation_identity(&animation);
    first = actor_ai_build_candidates(command_src, state, 1, own_rec);
    commands->candidate_count = (uint16)first;
    if ((sint16)first <= 0)
        goto no_input;
    second = status->opponent_character19_state;
    status->candidate_mode = (uint16)1;
    timers->movement_limit_ticks = (uint16)40;
    timers->action_hold_ticks = (uint16)0xFFFF;
    status->movement_mode = (uint16)0;
    timers->movement_hold_ticks = (uint16)0;
    timers->policy_hold_ticks = (uint16)16;
    if (second)
    {
        cur_actor_ref = actor_ai_context.actor;
        if (actor_motion.playback[(uint32)(cur_actor_ref - actor_identity)].properties & 0x200)
        {
            commands->held_input = (uint16)0x8000;
            goto finish;
        }
    }
    accepted = 0;
    if (observation->opponent_animation_properties & 0x200000)
    {
        opponent_ref = actor_ai_context.opponent;
        first = actor_motion_animation_identity(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
        accepted = !animation_record_field(opponent_rec, attack_first_frame);
    }
    if (!accepted && observation->opponent_animation_kind == 0x607 && !(observation->opponent_animation_flags & 0x10000) && (sint16)status->opponent_attack_start_delta < 29)
        accepted = 1;
    if (accepted)
    {
        opponent_ref = actor_ai_context.opponent;
        first = actor_motion_animation_identity(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
        first = animation_record_field(opponent_rec, attack_last_frame);
        if ((sint16)actor_motion.playback[(uint32)(opponent_ref - actor_identity)].frame < (sint32)first)
            goto no_input;
    }
    opponent_ref = actor_ai_context.opponent;
    first = actor_motion_animation_identity(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
    if (!animation_record_field(opponent_rec, attack_first_frame))
    {
        if ((sint32)observation->own_distance_band < 3)
        {
            selection_mask = 0;
            if (commands->frame_phase & 1)
            {
                counter = (sint16)commands->attack_cooldown;
                status->candidate_mode = (uint16)0;
                if (counter >= 0)
                {
                    selection_mask = 7;
                }
                else
                {
                    random_val = ai_random_seed;
                    ai_random_seed = random_val * 5 + 3;
                    if (random_val & 0x3F)
                    {
                        selection_mask = 7;
                    }
                    else
                    {
                        status->candidate_mode = (uint16)0;
                        selection_mask = 0x38;
                    }
                }
            }
        }
        else
        {
            selection_mask = (sint32)observation->opponent_distance_band < 4 ? 0x3F : 7;
            status->candidate_mode = (uint16)0;
        }
        goto select_input_mask;
    }
    if ((sint16)status->opponent_attack_start_delta >= 12)
        goto distant_attack_mask;
    second = animation_record_field(opponent_rec, attack_last_frame);
    counter = (sint16)actor_motion.playback[(uint32)(opponent_ref - actor_identity)].frame;
    if ((sint32)second < counter)
        goto distant_attack_mask;
    if (observation->opponent_animation_kind == 0x10F || (observation->opponent_animation_flags & 0x10000))
    {
        if (!(commands->frame_phase & 1))
        {
            selection_mask = 0;
            goto select_input_mask;
        }
        random_val = ai_random_seed;
        status->candidate_mode = (uint16)0;
        ai_random_seed = random_val * 5 + 3;
        if (random_val & 2)
        {
            selection_mask = 0x38;
            goto select_input_mask;
        }
        first = actor_motion_animation_identity(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
        if (!animation_record_field(opponent_rec, secondary_kind) && (sint16)status->heading < 0x4001 && !(observation->opponent_animation_properties & 0x200000))
        {
            selection_mask = 4;
            goto select_input_mask;
        }
        random_val = ai_random_seed;
        ai_random_seed = random_val * 5 + 3;
        selection_mask = (random_val & 0x3F) ? 2 : 4;
        goto select_input_mask;
    }
    band = observation->opponent_distance_band;
    if ((sint32)band < 3 && ((sint32)band < 2 || (sint32)observation->distance_delta < 11))
    {
        random_val = ai_random_seed;
        ai_random_seed = random_val * 5 + 3;
        selection_mask = (random_val & 15) ? 0x3F : 0;
    }
    else
    {
        selection_mask = 1;
    }
    status->candidate_mode = (uint16)0;
    goto select_input_mask;

distant_attack_mask:
    selection_mask = 0;
    if ((sint32)observation->own_distance_band < 2)
    {
        selection_mask = observation->opponent_animation_properties & 2 ? 0x38 : 0x28;
        status->candidate_mode = (uint16)0;
    }

select_input_mask:
    if (selection_mask == 0x80)
    {
        commands->held_input = (uint16)0;
        goto ordinary_helpers;
    }
    if (!selection_mask)
        goto no_input;
    do
    {
        random_result = randPSX();
        random_val = ai_random_seed;
        first = ((random_result + random_val) & 0x7FFF) * 6;
        ai_random_seed = random_val * 5 + 3;
        sel_mask = actor_ai_weighted_masks[first >> 15];
    } while (!(selection_mask & sel_mask));
    switch (sel_mask)
    {
        case 1:
            commands->held_input = (uint16)0x1000;
            goto finish;
        case 2:
            first = (commands->frame_phase & 7) ? 0x80 : 0x4080;
            commands->held_input = (uint16)first;
            goto finish;
        case 4:
            cur_actor_ref = actor_ai_context.actor;
            first = (sint16)actor_identity[(uint32)(cur_actor_ref - actor_identity)].motion_character == 18 ? 0x2000 : 0x8000;
            commands->held_input = (uint16)first;
            goto finish;
        case 8:
            actor_ai_mark_general_candidates(state);
            break;
        case 16:
            limit = (sint16)commands->candidate_count;
            if (limit > 0)
            {
                added = 0;
                for (row = 0; (sint32)row < limit; ++row)
                {
                    ACTOR_AI_CANDIDATE *candidate_entry = &actor_ai_candidates[row];
                    if ((sint16)candidate_entry->flags)
                        continue;
                    first = actor_motion_animation_identity(&candidate_entry->animation);
                    const ACTOR_ANIMATION_RECORD_WIRE *candidate_wire = animation_resource_rec_view(animation_resource_payload_input(&command_src, first));
                    first = candidate_wire ? candidate_wire->action_attributes : (uint32)animation_record_field(actor_motion_animation_view(&(ACTOR_ANIMATION_REFERENCE){{first}}), action_attributes);
                    if ((first & 0x10000) || (uint16)first == 0x10F)
                    {
                        candidate_entry->flags = (uint16)1;
                        ++added;
                    }
                }
                commands->eligible_count = (uint16)(commands->eligible_count + added);
            }
            break;
        case 32:
            limit = (sint16)commands->candidate_count;
            if (limit > 0)
            {
                added = 0;
                for (row = 0; (sint32)row < limit; ++row)
                {
                    ACTOR_AI_CANDIDATE *candidate_entry = &actor_ai_candidates[row];
                    if ((sint16)candidate_entry->flags)
                        continue;
                    opcode = candidate_entry->command->input;
                    first = actor_motion_animation_identity(&candidate_entry->animation);
                    accepted = 1;
                    if (opcode != 0xC001)
                    {
                        first = actor_motion_animation_action_flags(candidate_entry->animation);
                        accepted = (first & 0xA0000) == 0x80000 && !(first & 0x600000);
                    }
                    if (accepted)
                    {
                        candidate_entry->flags = (uint16)1;
                        ++added;
                    }
                }
                commands->eligible_count = (uint16)(commands->eligible_count + added);
            }
            break;
    }
    if ((sint16)commands->eligible_count > 0)
        actor_ai_select_candidate(state);
    goto finish;

ordinary_helpers:
    if (actor_ai_call_policy(0, state))
        goto finish;
    if (actor_ai_call_policy(1, state))
        goto finish;
    first = match_control.difficulty;
    second = (sint16)status->opponent_attack_cycles;
    second *= first * 30;
    opponent_ref = actor_ai_context.opponent;
    third = (sint16)tuning->decision_values[9];
    accepted = 0;
    first = actor_combat[(uint32)(opponent_ref - actor_identity)].attack_missed;
    second += third;
    if (first)
    {
        random_val = ai_random_seed;
        ai_random_seed = random_val * 5 + 3;
        if ((sint32)(random_val & 0xFFF) < (sint32)second)
        {
            status->attack_preference = (uint8)1;
            accepted = 1;
        }
    }
    if (!accepted)
    {
        accepted = (sint16)commands->reaction_ticks >= 0;
        if (!accepted)
        {
            opponent_ref = actor_ai_context.opponent;
            first = actor_motion_animation_identity(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
            first = animation_record_field(opponent_rec, attack_first_frame);
            accepted = !first;
            if (!accepted)
                accepted = (sint32)first - 30 < (sint16)actor_motion.playback[(uint32)(opponent_ref - actor_identity)].frame;
        }
        if (accepted && (sint16)commands->attack_mode)
            goto hold_previous;
    }
    counter = (sint16)status->actor_animation_changed;
    commands->eligible_count = (uint16)0;
    commands->candidate_count = (uint16)0;
    handled = 0;
    if (counter)
    {
        cur_actor_ref = actor_ai_context.actor;
        counter = (sint16)memory->command_pending;
        first = actor_motion_animation_identity(&actor_motion.playback[(uint32)(cur_actor_ref - actor_identity)].animation);
        commands->last_actor_animation_identity = actor_motion_animation_identity(&animation);
        status->prev_animation_frame = (actor_motion.playback[(uint32)(cur_actor_ref - actor_identity)].frame);
        if (counter > 0)
        {
            first = commands->last_actor_animation_identity;
            stream = animation_record_field(own_rec, commands);
            count = 0;
            opcode = actor_input_command_opcode(command_src, stream);
            stop = 0;
            while (opcode != 0xC000)
            {
                repeat_count = 1;
                if (opcode == 0xC00C)
                {
                    const ACTOR_COMMAND_ROW *expansion = actor_input_command_row(command_src, stream);
                    first = expansion->animation_key;
                    repeat_count = expansion->expansion_count;
                    entry = 0x80017C78 + 12 * first;
                }
                else
                {
                    entry = stream;
                }
                for (row = 0; row < repeat_count; ++row, entry += 12)
                {
                    const ACTOR_COMMAND_ROW *command_row = actor_input_command_row(command_src, entry);
                    condition = command_row->character_filter;
                    cur_actor_ref = actor_ai_context.actor;
                    opponent_ref = actor_ai_context.opponent;
                    if (!actor_ai_match_character_filter(condition, cur_actor_ref, opponent_ref))
                        continue;
                    cur_actor_ref = actor_ai_context.actor;
                    first = actor_routing[(uint32)(cur_actor_ref - actor_identity)].ai_owner;
                    second = command_row->animation_key;
                    ACTOR_MOTION_SECTION_VIEW table = actor_ai_states[first].commands.animation_table;
                    action = motion_animation_table_entry(table, second);
                    const ACTOR_ANIMATION_RECORD *action_rec = actor_motion_animation_view(&(ACTOR_ANIMATION_REFERENCE){{action}});
                    if (!((animation_record_field(action_rec, flags) >> 8) & 0x20))
                        continue;
                    memory->command_entries[count] = command_row;
                    ++count;
                    if (count >= 4)
                    {
                        stop = 1;
                        break;
                    }
                }
                stream += 12;
                opcode = actor_input_command_opcode(command_src, stream);
                if (stop)
                    break;
            }
            memory->command_count = (uint16)count;
            handled = 1;
            if (count)
            {
                commands->held_input = (uint16)(commands->prev_input & 0xF000);
            }
            else
            {
                memory->command_count = (uint16)0;
                memory->command_pending = (uint16)0;
            }
        }
        else if ((sint16)memory->attack_pending > 0)
        {
            count = 0;
            first = commands->last_actor_animation_identity;
            random_val = ai_random_seed;
            animation_table = commands->animation_table;
            blocked = (sint16)status->opponent_blockable;
            threshold = (sint16)tuning->decision_values[4];
            stream = animation_record_field(own_rec, commands);
            ai_random_seed = random_val * 5 + 3;
            first = observation->own_distance_band;
            opcode = actor_input_command_opcode(command_src, stream);
            category_mask = actor_ai_distance_masks[0][first];
            stop = 0;
            while (opcode != 0xC000)
            {
                repeat_count = 1;
                if (opcode == 0xC00C)
                {
                    const ACTOR_COMMAND_ROW *expansion = actor_input_command_row(command_src, stream);
                    first = expansion->animation_key;
                    repeat_count = expansion->expansion_count;
                    entry = 0x80017C78 + first * 12;
                }
                else
                {
                    entry = stream;
                }
                for (row = 0; row < repeat_count; ++row, entry += 12)
                {
                    const ACTOR_COMMAND_ROW *command_row = actor_input_command_row(command_src, entry);
                    condition = command_row->character_filter;
                    cur_actor_ref = actor_ai_context.actor;
                    opponent_ref = actor_ai_context.opponent;
                    if (!actor_ai_match_character_filter(condition, cur_actor_ref, opponent_ref))
                        continue;
                    first = command_row->animation_key;
                    action = motion_animation_table_entry(animation_table, first);
                    const ACTOR_ANIMATION_RECORD *action_rec = actor_motion_animation_view(&(ACTOR_ANIMATION_REFERENCE){{action}});
                    if (blocked && (animation_record_field(action_rec, action_attributes) & 0x400000))
                        continue;
                    flags = animation_record_field(action_rec, action_flags);
                    if (flags & 0x20000)
                        continue;
                    first = animation_record_field(action_rec, action_attributes);
                    if (!(first & 0x200000) && !(flags & 0x80000))
                    {
                        if (!(first & 0x400000))
                            continue;
                        random_val = ai_random_seed;
                        ai_random_seed = random_val * 5 + 3;
                        if (threshold >= (sint32)(random_val & 0x7FFF))
                            continue;
                        first = animation_record_field(action_rec, action_attributes);
                    }
                    first &= 0xFFFF0000;
                    if (!(first & 0x1C0000))
                        first |= 0xC0000;
                    if (!(first & category_mask))
                        continue;
                    memory->attack_entries[count] = command_row;
                    ++count;
                    if (count >= 48)
                    {
                        stop = 1;
                        break;
                    }
                }
                stream += 12;
                opcode = actor_input_command_opcode(command_src, stream);
                if (stop)
                    break;
            }
            memory->attack_count = (uint16)count;
            handled = 1;
            if (count)
            {
                commands->held_input = (uint16)(commands->prev_input & 0xF000);
            }
            else
            {
                memory->attack_count = (uint16)0;
                memory->attack_pending = (uint16)0;
            }
        }
        else if (!(sint16)status->actor_special_attack)
        {
            first = actor_motion_animation_identity(&actor_motion.playback[(uint32)(cur_actor_ref - actor_identity)].animation);
            count = 0;
            if (!animation_record_field(own_rec, attack_first_frame))
            {
                memory->frame_count = (uint16)0;
                memory->attack_count = (uint16)0;
                memory->command_count = (uint16)0;
                memory->frame_pending = (uint16)0;
                memory->attack_pending = (uint16)0;
                memory->command_pending = (uint16)0;
            }
            else
            {
                first = (sint16)status->frame_scan_latch;
                threshold = (sint16)tuning->decision_values[28];
                if (first)
                {
                    status->frame_scan_latch = (uint16)0;
                }
                else
                {
                    first = commands->last_actor_animation_identity;
                    status->frame_scan_limit = (uint16)0;
                    stream = animation_record_field(own_rec, commands);
                    opcode = actor_input_command_opcode(command_src, stream);
                    stop = 0;
                    special_actor_ref = cur_actor_ref;
                    while (opcode != 0xC000)
                    {
                        repeat_count = 1;
                        if (opcode == 0xC00C)
                        {
                            const ACTOR_COMMAND_ROW *expansion = actor_input_command_row(command_src, stream);
                            first = expansion->animation_key;
                            repeat_count = expansion->expansion_count;
                            entry = 0x80017C78 + first * 12;
                        }
                        else
                        {
                            entry = stream;
                        }
                        for (row = 0; row < repeat_count; ++row, entry += 12)
                        {
                            const ACTOR_COMMAND_ROW *command_row = actor_input_command_row(command_src, entry);
                            if (command_row->first_frame != 1)
                                continue;
                            first = command_row->last_frame;
                            second = command_row->expansion_count;
                            if (first != second)
                                continue;
                            condition = command_row->character_filter;
                            cur_actor_ref = actor_ai_context.actor;
                            opponent_ref = actor_ai_context.opponent;
                            if (!actor_ai_match_character_filter(condition, cur_actor_ref, opponent_ref))
                                continue;
                            first = actor_routing[(uint32)(special_actor_ref - actor_identity)].ai_owner;
                            second = command_row->animation_key;
                            ACTOR_MOTION_SECTION_VIEW table = actor_ai_states[first].commands.animation_table;
                            action = motion_animation_table_entry(table, second);
                            const ACTOR_ANIMATION_RECORD *action_rec = actor_motion_animation_view(&(ACTOR_ANIMATION_REFERENCE){{action}});
                            if ((animation_record_field(action_rec, flags) >> 8) & 0x20)
                            {
                                random_val = ai_random_seed;
                                ai_random_seed = random_val * 5 + 3;
                                if ((sint32)(random_val & 0xFFF) < threshold)
                                    continue;
                            }
                            memory->frame_entries[count] = command_row;
                            if (command_row->last_frame < 60)
                            {
                                counter = (sint16)status->frame_scan_limit;
                                first = command_row->last_frame;
                                if (counter < (sint32)first)
                                    status->frame_scan_limit = (command_row->last_frame);
                            }
                            ++count;
                            if (count >= 10)
                            {
                                stop = 1;
                                break;
                            }
                        }
                        stream += 12;
                        opcode = actor_input_command_opcode(command_src, stream);
                        if (stop)
                            break;
                    }
                    memory->frame_count = (uint16)count;
                }
                handled = 1;
                if (count)
                {
                    first = commands->prev_input;
                    second = memory->frame_pending;
                    commands->held_input = (uint16)(first & 0xF000);
                    memory->frame_pending = (uint16)(second + 1);
                }
                else
                {
                    memory->frame_count = (uint16)0;
                    memory->frame_pending = (uint16)0;
                }
            }
        }
    }
    cur_actor_ref = actor_ai_context.actor;
    status->prev_animation_frame = (actor_motion.playback[(uint32)(cur_actor_ref - actor_identity)].frame);
    if (handled)
        goto finish;
    first = actor_ai_build_candidates(command_src, state, 0, own_rec);
    counter = (sint16)status->animation_ticks;
    commands->candidate_count = (uint16)first;
    if (counter >= 221)
    {
        added = 0;
        limit = (sint16)first;
        for (row = 0; (sint32)row < limit; ++row)
        {
            ACTOR_AI_CANDIDATE *candidate_entry = &actor_ai_candidates[row];
            if (!(sint16)candidate_entry->flags)
            {
                candidate_entry->flags = (uint16)1;
                ++added;
            }
        }
        commands->eligible_count = (uint16)(commands->eligible_count + added);
        if (added)
        {
            actor_ai_select_candidate(state);
            goto finish;
        }
    }
    if (match_control.session.mode == 7 && ball_ai_check_outside(state))
        goto finish;
    if ((sint16)status->actor_special_attack && (sint16)commands->candidate_count && !status->opponent_character14_state)
    {
        cur_actor_ref = actor_ai_context.actor;
        first = actor_motion_animation_identity(&actor_motion.playback[(uint32)(cur_actor_ref - actor_identity)].animation);
        counter = (sint16)actor_motion.playback[(uint32)(cur_actor_ref - actor_identity)].frame;
        first = animation_record_field(own_rec, attack_first_frame);
        second = (sint16)status->opponent_attack_start_delta;
        first -= (uint32)counter;
        if ((sint32)second < (sint32)first || (sint32)observation->own_distance_band >= 3 || (sint16)actor_transform[(uint32)(cur_actor_ref - actor_identity)].facing[0].quadrant == 2)
        {
            added = 0;
            limit = (sint16)commands->candidate_count;
            for (row = 0; (sint32)row < limit; ++row)
            {
                ACTOR_AI_CANDIDATE *candidate_entry = &actor_ai_candidates[row];
                if (!(sint16)candidate_entry->flags)
                {
                    candidate_entry->flags = (uint16)1;
                    ++added;
                }
            }
            commands->eligible_count = (uint16)(commands->eligible_count + added);
            if (added && (sint32)actor_ai_select_candidate(state) >= 0)
                commands->attack_cooldown = (uint16)0xFFFF;
        }
        goto finish;
    }
    if ((sint16)status->opponent_attacking && (sint16)status->opponent_attack_cycles >= 0 && (sint32)observation->opponent_distance_band < 4)
    {
        accepted = status->attack_preference != 0;
        if (!accepted)
        {
            random_val = ai_random_seed;
            ai_random_seed = random_val * 5 + 3;
            accepted = (sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[12];
        }
        if (accepted)
        {
            counter = (sint16)status->opponent_attack_start_delta;
            if (counter < 30 && counter >= 2)
            {
                first = counter > 0 ? actor_ai_mark_fast_candidates(state) : actor_ai_mark_short_candidates(state);
                if ((sint32)first > 0 && (sint32)actor_ai_select_candidate(state) >= 0)
                    goto finish;
            }
        }
        accepted = 0;
        if (!(sint16)status->actor_has_attack_window)
        {
            first = (uint16)observation->opponent_animation_flags;
            accepted = first && first != 0x607;
            if (!accepted)
                accepted = (sint16)status->opponent_attack_transition_ticks > 0;
            if (accepted)
            {
                accepted = status->defense_decision != 0;
                if (!accepted)
                {
                    random_val = ai_random_seed;
                    ai_random_seed = random_val * 5 + 3;
                    accepted = (sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[14];
                }
            }
        }
        if (accepted)
        {
            cur_actor_ref = actor_ai_context.actor;
            first = 0;
            if (!(sint16)actor_transform[(uint32)(cur_actor_ref - actor_identity)].facing[0].quadrant)
            {
                second = observation->opponent_animation_kind;
                timers->movement_limit_ticks = (uint16)40;
                timers->action_hold_ticks = (uint16)0xFFFF;
                status->movement_mode = (uint16)0;
                timers->movement_hold_ticks = (uint16)0;
                first = second == 0x217 ? 0x8000 : 0xC000;
            }
            commands->held_input = (uint16)first;
            goto finish;
        }
        random_val = ai_random_seed;
        ai_random_seed = random_val * 5 + 3;
        if ((sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[11])
        {
            second = status->opponent_attack_start_delta;
            second -= 9;
            if (second < 3 && (sint16)status->heading < 0x4000 && !(observation->actor_animation_properties & 0x400000) && (sint32)observation->opponent_distance_band >= 2)
            {
                actor_ai_choose_dir_sequence(state, 0xFFFFFFFF);
                commands->attack_cooldown = (uint16)(commands->attack_cooldown - 10);
                goto finish;
            }
        }
    }
    handled = 0;
    action_count = 0;
    decision = 0;
    if ((sint16)status->opponent_attack_cycles >= 0 || (sint16)status->opponent_character4_special)
        goto action_dispatch;
    if (!(sint16)commands->reaction_ticks && !(sint16)status->actor_has_attack_window)
    {
        decision = 2;
        goto action_dispatch;
    }
    if (!status->response_decision)
    {
        if (!(sint16)status->opponent_attacking || (sint32)observation->opponent_distance_band >= 4)
            goto action_dispatch;
    }
    opponent_ref = actor_ai_context.opponent;
    action = actor_motion_animation_identity(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
    const ACTOR_ANIMATION_RECORD *opponent_action = actor_motion_animation_rec(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
    accepted = 0;
    if (animation_record_field(opponent_action, attack_first_frame))
    {
        first = animation_record_field(opponent_action, attack_last_frame);
        counter = (sint16)actor_motion.playback[(uint32)(opponent_ref - actor_identity)].frame;
        accepted = (sint32)first < counter;
    }
    if (!accepted)
    {
        cur_actor_ref = actor_ai_context.actor;
        accepted = (sint16)actor_transform[(uint32)(cur_actor_ref - actor_identity)].facing[1].quadrant == 2;
    }
    if (accepted)
        status->response_decision = (uint8)2;
    if (!status->response_decision)
    {
        first = observation->opponent_animation_kind;
        if (first == 0x607 || first == 0x706 || (observation->opponent_animation_properties & 0x200000))
        {
            random_val = ai_random_seed;
            ai_random_seed = random_val * 5 + 3;
            if ((sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[22])
                status->response_decision = (uint8)1;
        }
    }
    if ((sint16)timers->reaction_gate_ticks < 0)
    {
        first = status->response_decision;
        if (first != 2 && first)
        {
            decision = 3;
            goto action_dispatch;
        }
    }
    first = status->opponent_attack_start_delta;
    first -= 8;
    if (first < 2 && !observation->actor_animation_kind)
    {
        cur_actor_ref = actor_ai_context.actor;
        if (!actor_combat[(uint32)(cur_actor_ref - actor_identity)].airborne)
        {
            first = (sint16)actor_identity[(uint32)(cur_actor_ref - actor_identity)].motion_character;
            if ((sint16)actor_ai_input_policies[first].flags)
            {
                opponent_ref = actor_ai_context.opponent;
                action = actor_motion_animation_identity(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
                const ACTOR_ANIMATION_RECORD *opponent_action = actor_motion_animation_rec(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
                if (!((animation_record_field(opponent_action, flags) >> 8) & 8) && !actor_combat[(uint32)(opponent_ref - actor_identity)].airborne)
                {
                    accepted = 0;
                    if ((sint16)status->opponent_attacking && !(sint16)commands->attack_mode && (sint16)actor_transform[(uint32)(cur_actor_ref - actor_identity)].facing[1].mag < 0x5000 && (sint32)observation->actor_distance < 2951)
                    {
                        first = animation_record_field(opponent_action, action_attributes) & 0xFFFF0000;
                        second = observation->opponent_distance_band;
                        if (!(first & 0x1C0000))
                            first |= 0xC0000;
                        accepted = (first & actor_ai_distance_masks[0][second]) != 0;
                    }
                    if (accepted)
                    {
                        random_val = ai_random_seed;
                        ai_random_seed = random_val * 5 + 3;
                        if ((sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[38])
                        {
                            decision = 5;
                            goto action_dispatch;
                        }
                    }
                }
            }
        }
    }
    cur_actor_ref = actor_ai_context.actor;
    if ((sint16)actor_identity[(uint32)(cur_actor_ref - actor_identity)].motion_character == 9)
    {
        counter = (sint16)status->opponent_attack_start_delta;
        if (counter < 27 && counter >= 22 && !observation->actor_animation_kind && !actor_combat[(uint32)(cur_actor_ref - actor_identity)].airborne)
        {
            accepted = 0;
            if ((sint16)status->opponent_attacking && !(sint16)commands->attack_mode && (sint16)actor_transform[(uint32)(cur_actor_ref - actor_identity)].facing[1].mag < 0x5000 && (sint32)observation->actor_distance < 2951)
            {
                opponent_ref = actor_ai_context.opponent;
                first = actor_motion_animation_identity(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
                first = animation_record_field(opponent_rec, action_attributes) & 0xFFFF0000;
                second = observation->opponent_distance_band;
                if (!(first & 0x1C0000))
                    first |= 0xC0000;
                accepted = (first & actor_ai_distance_masks[0][second]) != 0;
            }
            if (accepted)
            {
                random_val = ai_random_seed;
                ai_random_seed = random_val * 5 + 3;
                if ((sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[38])
                {
                    decision = 6;
                    goto action_dispatch;
                }
            }
        }
    }
    first = status->opponent_attack_start_delta;
    first -= 4;
    if (first < 7 && !observation->actor_animation_kind)
    {
        cur_actor_ref = actor_ai_context.actor;
        if (!actor_combat[(uint32)(cur_actor_ref - actor_identity)].airborne)
        {
            opponent_ref = actor_ai_context.opponent;
            if (!actor_combat[(uint32)(opponent_ref - actor_identity)].airborne)
            {
                accepted = 0;
                if ((sint16)status->opponent_attacking && !(sint16)commands->attack_mode && (sint16)actor_transform[(uint32)(cur_actor_ref - actor_identity)].facing[1].mag < 0x5000 && (sint32)observation->actor_distance < 2951)
                {
                    first = actor_motion_animation_identity(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
                    first = animation_record_field(opponent_rec, action_attributes) & 0xFFFF0000;
                    second = observation->opponent_distance_band;
                    if (!(first & 0x1C0000))
                        first |= 0xC0000;
                    accepted = (first & actor_ai_distance_masks[0][second]) != 0;
                }
                if (accepted)
                {
                    random_val = ai_random_seed;
                    ai_random_seed = random_val * 5 + 3;
                    if ((sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[38])
                    {
                        first = observation->opponent_animation_kind;
                        if (first == 0x412 || first == 0x217 || first == 0x607 || first == 0x706)
                        {
                            cur_actor_ref = actor_ai_context.actor;
                            first = (sint16)actor_identity[(uint32)(cur_actor_ref - actor_identity)].motion_character;
                            if (actor_ai_input_policies[first].first)
                            {
                                decision = 7;
                                goto action_dispatch;
                            }
                            first = observation->opponent_animation_kind;
                        }
                        if (first == 0x10F)
                        {
                            cur_actor_ref = actor_ai_context.actor;
                            first = (sint16)actor_identity[(uint32)(cur_actor_ref - actor_identity)].motion_character;
                            if (actor_ai_input_policies[first].second)
                            {
                                decision = 8;
                                goto action_dispatch;
                            }
                        }
                    }
                }
            }
        }
    }
    if (observation->opponent_animation_flags & 0x400000)
    {
        opponent_ref = actor_ai_context.opponent;
        counter = (sint16)actor_motion.control[(uint32)(opponent_ref - actor_identity)].action;
        first = (sint16)actor_identity[(uint32)(opponent_ref - actor_identity)].motion_character;
        accepted = counter == 0x189 || counter == 0x18E || counter == 0x17F || counter == 0x181 || (first == 9 && counter == 0x172) || (!first && counter == 0x172) || (first == 3 && counter == 0x152);
        if (accepted)
        {
            random_val = ai_random_seed;
            ai_random_seed = random_val * 5 + 3;
            if ((sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[22])
            {
                decision = 1;
                goto action_dispatch;
            }
        }
        if ((observation->opponent_animation_flags & 0x400000) && (sint16)status->opponent_attack_start_delta < 30)
        {
            random_val = ai_random_seed;
            ai_random_seed = random_val * 5 + 3;
            if ((sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[40])
            {
                status->defense_decision = (uint8)2;
                decision = 2;
                goto action_dispatch;
            }
        }
    }
    first = (uint16)observation->opponent_animation_flags;
    accepted = first && first != 0x607;
    if (!accepted)
        accepted = (sint16)status->opponent_attack_transition_ticks > 0;
    if (accepted)
    {
        if ((sint16)commands->attack_mode || (sint16)status->actor_has_attack_window)
            goto action_dispatch;
        if (status->defense_decision)
        {
            decision = 2;
            goto action_dispatch;
        }
        random_val = ai_random_seed;
        first = random_val * 5 + 3;
        counter = (sint16)tuning->decision_values[7];
        ai_random_seed = first;
        accepted = (sint32)(random_val & 0xFFF) < counter;
        if (!accepted && (sint16)status->opponent_attack_transition_ticks >= 31)
        {
            counter = (sint16)tuning->decision_values[8];
            ai_random_seed = first * 5 + 3;
            accepted = (sint32)(first & 0xFFF) < counter;
        }
        if (accepted)
        {
            status->defense_decision = (uint8)5;
            decision = 2;
            goto action_dispatch;
        }
    }
    if ((sint16)commands->reaction_ticks >= 9)
    {
        random_val = ai_random_seed;
        ai_random_seed = random_val * 5 + 3;
        if (!(random_val & 31))
        {
            decision = 1;
            goto action_dispatch;
        }
    }
    if ((sint16)memory->repeated_damage)
    {
        random_val = ai_random_seed;
        ai_random_seed = random_val * 5 + 3;
        if (!(random_val & 15))
        {
            decision = 1;
            goto action_dispatch;
        }
    }
    opponent_ref = actor_ai_context.opponent;
    first = actor_motion_animation_identity(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
    second = memory->damage_actions[0];
    if (first == second)
    {
        if ((sint16)status->opponent_character4_special)
            goto sustained_attack_choice;
        random_val = ai_random_seed;
        ai_random_seed = random_val * 5 + 3;
        if ((sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[10])
        {
            decision = 1;
            goto action_dispatch;
        }
    }
    if (!(sint16)status->opponent_character4_special)
    {
        random_val = ai_random_seed;
        first = random_val * 5 + 3;
        counter = (sint16)tuning->decision_values[9];
        ai_random_seed = first;
        if ((sint32)(random_val & 0xFFF) < counter)
            goto choose_standing_counter;
    }

sustained_attack_choice:
    if ((sint16)status->opponent_attack_transition_ticks >= 31)
    {
        random_val = ai_random_seed;
        first = random_val * 5 + 3;
        counter = (sint16)tuning->decision_values[10];
        ai_random_seed = first;
        if ((sint32)(random_val & 0xFFF) < counter)
            goto choose_standing_counter;
    }
    first = status->opponent_attack_start_delta;
    first -= 9;
    if (first >= 3 || (sint16)status->heading >= 0x4000 || (observation->actor_animation_properties & 0x400000))
        goto action_dispatch;
    if (observation->opponent_distance_band != 2 || (observation->actor_animation_properties & 1))
        goto action_dispatch;
    cur_actor_ref = actor_ai_context.actor;
    if (actor_combat[(uint32)(cur_actor_ref - actor_identity)].airborne || (sint16)status->actor_has_attack_window || observation->opponent_animation_kind != 0x412)
        goto action_dispatch;
    random_val = ai_random_seed;
    ai_random_seed = random_val * 5 + 3;
    if ((sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[11])
        decision = 4;
    goto action_dispatch;

choose_standing_counter:
    decision = 1;
    if (observation->opponent_animation_kind == 0x412)
    {
        ai_random_seed = first * 5 + 3;
        if (!(first & 0x3F))
            decision = 9;
    }

action_dispatch:
    switch (decision)
    {
        case 0:
            break;
        case 1:
            if (!(sint16)status->opponent_attacking)
            {
                action_count = actor_ai_mark_short_candidates(state);
            }
            else
            {
                first = observation->opponent_animation_kind;
                if (first == 0x607 || first == 0x706 || (observation->opponent_animation_properties & 0x200001))
                    action_count = actor_ai_mark_fast_attacks(state);
                else
                    action_count = actor_ai_mark_fast_candidates(state);
            }
            if (observation->opponent_animation_kind == 0x412)
            {
                added = 0;
                limit = (sint16)commands->candidate_count;
                if (limit > 0)
                {
                    for (row = 0; (sint32)row < limit; ++row)
                    {
                        ACTOR_AI_CANDIDATE *candidate_entry = &actor_ai_candidates[row];
                        if ((sint16)candidate_entry->flags)
                            continue;
                        const ACTOR_ANIMATION_RECORD *candidate_action = actor_motion_animation_rec(&candidate_entry->animation);
                        first = animation_record_field(candidate_action, attack_first_frame);
                        flags = animation_record_field(candidate_action, action_flags);
                        if (!first || (flags & 0x20001) != 1)
                            continue;
                        first = animation_record_field(candidate_action, action_attributes);
                        second = observation->own_distance_band;
                        first &= 0xFFFF0000;
                        if (!(first & 0x1C0000))
                            first |= 0xC0000;
                        if (!(first & actor_ai_distance_masks[0][second]))
                            continue;
                        candidate_entry->flags = (uint16)1;
                        ++added;
                    }
                    commands->eligible_count = (uint16)(commands->eligible_count + added);
                }
                action_count += added;
            }
            if ((sint32)action_count > 0)
                handled = 1;
            break;
        case 2:
            action_count = actor_ai_mark_continuations(state);
            handled = 1;
            if ((sint32)action_count > 0)
                break;
            cur_actor_ref = actor_ai_context.actor;
            first = 0;
            if (!(sint16)actor_transform[(uint32)(cur_actor_ref - actor_identity)].facing[0].quadrant)
            {
                second = observation->opponent_animation_kind;
                timers->movement_limit_ticks = (uint16)40;
                timers->action_hold_ticks = (uint16)0xFFFF;
                status->movement_mode = (uint16)0;
                timers->movement_hold_ticks = (uint16)0;
                first = second == 0x217 ? 0x8000 : 0xC000;
            }
            commands->held_input = (uint16)first;
            goto finish;
        case 3:
            if ((sint16)status->opponent_vertical_offset)
                goto action_decision_done;
            first = status->response_decision;
            distance = observation->actor_distance;
            if (first == 1)
            {
                accepted = (sint32)observation->own_distance_band >= 3;
                if (!accepted)
                {
                    random_val = ai_random_seed;
                    ai_random_seed = random_val * 5 + 3;
                    accepted = (sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[28];
                }
                first = 3;
                if (accepted)
                {
                    random_result = randPSX();
                    random_val = ai_random_seed;
                    first = ((random_result + random_val) & 0x7FFF) * 7;
                    ai_random_seed = random_val * 5 + 3;
                    first = actor_ai_weighted_responses[first >> 15];
                }
                status->response_decision = (uint8)first;
            }
            opponent_ref = actor_ai_context.opponent;
            if ((sint16)actor_identity[(uint32)(opponent_ref - actor_identity)].motion_character == 4)
                distance -= 300;
            first = status->response_decision;
            first -= 1;
            if (first >= 2 && (sint32)distance >= 2951)
            {
                status->response_decision = (uint8)0;
                commands->held_input = (uint16)0;
                handled = 1;
                goto action_decision_done;
            }
            switch (status->response_decision)
            {
                case 3:
                    timers->movement_limit_ticks = (uint16)40;
                    opponent_ref = actor_ai_context.opponent;
                    status->movement_mode = (uint16)0;
                    timers->movement_hold_ticks = (uint16)0;
                    timers->action_hold_ticks = (uint16)0xFFFF;
                    action = actor_motion_animation_identity(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
                    const ACTOR_ANIMATION_RECORD *opponent_action = actor_motion_animation_rec(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
                    if (animation_record_field(opponent_action, attack_first_frame))
                    {
                        counter = (sint16)actor_motion.playback[(uint32)(opponent_ref - actor_identity)].frame;
                        first = animation_record_field(opponent_action, attack_last_frame);
                        if ((sint32)first < counter)
                        {
                            handled = 0;
                            break;
                        }
                    }
                    counter = (sint16)status->opponent_attack_start_delta;
                    if (counter >= 29)
                    {
                        if ((sint32)observation->own_distance_band >= 3)
                        {
                            first = actor_ai_reset_dir_and_choose_input(state);
                            random_val = ai_random_seed;
                            commands->held_input = (uint16)first;
                            ai_random_seed = random_val * 5 + 3;
                            commands->attack_cooldown = (uint16)(random_val & 15);
                            handled = 1;
                        }
                        else
                        {
                            handled = (sint32)actor_ai_mark_regular_candidates(state) <= 0;
                        }
                    }
                    else if (counter >= 9)
                    {
                        if ((sint32)distance >= 2951)
                        {
                            commands->held_input = (uint16)0;
                            handled = 1;
                        }
                        else if ((sint32)observation->own_distance_band < 3)
                        {
                            first = actor_ai_mark_regular_candidates(state);
                            handled = 1;
                            if ((sint32)first > 0)
                            {
                                commands->attack_cooldown = (uint16)0xFFFF;
                                handled = 0;
                            }
                        }
                        else
                        {
                            cur_actor_ref = actor_ai_context.actor;
                            handled = 0;
                            if ((sint16)actor_transform[(uint32)(cur_actor_ref - actor_identity)].facing[1].mag < 0x4000)
                            {
                                status->response_decision = (uint8)4;
                                commands->held_input = (uint16)0x8000;
                                handled = 1;
                            }
                        }
                    }
                    else
                    {
                        first = 0;
                        if ((sint32)distance < 2951)
                        {
                            cur_actor_ref = actor_ai_context.actor;
                            if ((sint16)actor_transform[(uint32)(cur_actor_ref - actor_identity)].facing[1].mag < 0x4000)
                                first = 0x8000;
                        }
                        commands->held_input = (uint16)first;
                        handled = 1;
                    }
                    break;
                case 4:
                    timers->movement_limit_ticks = (uint16)40;
                    cur_actor_ref = actor_ai_context.actor;
                    status->movement_mode = (uint16)0;
                    timers->movement_hold_ticks = (uint16)0;
                    timers->action_hold_ticks = (uint16)0xFFFF;
                    handled = 1;
                    if ((sint16)actor_transform[(uint32)(cur_actor_ref - actor_identity)].facing[1].mag >= 0x4001 && (sint32)observation->opponent_distance_band >= 2)
                    {
                        commands->held_input = (uint16)0x2000;
                    }
                    else if ((sint32)distance >= 2951)
                    {
                        commands->held_input = (uint16)0;
                    }
                    else if ((sint16)status->opponent_attack_start_delta >= 9 && (sint32)observation->own_distance_band < 2)
                    {
                        if ((sint32)actor_ai_mark_regular_candidates(state) > 0)
                        {
                            commands->attack_cooldown = (uint16)0xFFFF;
                            handled = 0;
                        }
                    }
                    else
                    {
                        actor_ai_load_input_sequence(state, actor_ai_input_words + 14);
                    }
                    break;
                case 5:
                    accepted = (observation->actor_animation_properties & 0x400000) != 0;
                    if (!accepted)
                    {
                        random_val = ai_random_seed;
                        ai_random_seed = random_val * 5 + 3;
                        accepted = (random_val & 7) != 0;
                    }
                    if (!accepted)
                        accepted = (sint16)status->opponent_attack_start_delta < 7;
                    if (accepted)
                    {
                        commands->held_input = (uint16)0x2000;
                        handled = 0;
                    }
                    else
                    {
                        cur_actor_ref = actor_ai_context.actor;
                        if ((sint16)actor_transform[(uint32)(cur_actor_ref - actor_identity)].facing[1].mag >= 0x4000)
                            status->response_decision = (uint8)3;
                        actor_ai_choose_dir_sequence(state, 0xFFFFFFFF);
                        handled = 1;
                    }
                    break;
                case 6:
                    timers->movement_limit_ticks = (uint16)40;
                    timers->action_hold_ticks = (uint16)0xFFFF;
                    status->movement_mode = (uint16)0;
                    timers->movement_hold_ticks = (uint16)0;
                    handled = 1;
                    if ((sint32)distance >= 2951)
                    {
                        commands->held_input = (uint16)0;
                    }
                    else
                    {
                        counter = (sint16)status->opponent_attack_start_delta;
                        if (counter >= 29)
                        {
                            commands->held_input = (uint16)((sint32)observation->opponent_distance_band > 0 ? 0x8000 : 0);
                        }
                        else if ((sint32)observation->opponent_distance_band < 2 && counter >= 8)
                        {
                            commands->held_input = (uint16)0x3000;
                            timers->action_hold_ticks = (uint16)20;
                        }
                        else
                        {
                            actor_ai_load_input_sequence(state, actor_ai_input_words + 14);
                        }
                    }
                    break;
                default:
                    handled = 0;
                    break;
            }
            goto action_decision_done;
        case 4:
            actor_ai_choose_dir_sequence(state, 0xFFFFFFFF);
            commands->attack_cooldown = (uint16)(commands->attack_cooldown - 10);
            goto finish;
        case 5:
        case 6:
            added = 0;
            limit = (sint16)commands->candidate_count;
            if (limit > 0)
            {
                for (row = 0; (sint32)row < limit; ++row)
                {
                    ACTOR_AI_CANDIDATE *candidate_entry = &actor_ai_candidates[row];
                    if ((sint16)candidate_entry->flags)
                        continue;
                    opcode = candidate_entry->command->animation_key;
                    if (decision == 5 ? opcode == 0x1EE || opcode == 0x6A3 : opcode == 0x22C)
                    {
                        candidate_entry->flags = (uint16)1;
                        ++added;
                    }
                }
                commands->eligible_count = (uint16)(commands->eligible_count + added);
            }
            action_count = added;
            if ((sint32)action_count > 0)
                handled = 1;
            break;
        case 7:
        case 8:
            cur_actor_ref = actor_ai_context.actor;
            first = (sint16)actor_identity[(uint32)(cur_actor_ref - actor_identity)].motion_character;
            actor_ai_load_input_sequence(state, decision == 7 ? actor_ai_input_policies[first].first : actor_ai_input_policies[first].second);
            goto finish;
        case 9:
            added = 0;
            limit = (sint16)commands->candidate_count;
            if (limit > 0)
            {
                for (row = 0; (sint32)row < limit; ++row)
                {
                    ACTOR_AI_CANDIDATE *candidate_entry = &actor_ai_candidates[row];
                    if ((sint16)candidate_entry->flags)
                        continue;
                    const ACTOR_ANIMATION_RECORD *candidate_action = actor_motion_animation_rec(&candidate_entry->animation);
                    first = animation_record_field(candidate_action, action_flags);
                    second = animation_record_field(candidate_action, attack_first_frame);
                    if ((first & 1) == 1 && !second)
                    {
                        candidate_entry->flags = (uint16)1;
                        ++added;
                    }
                }
                commands->eligible_count = (uint16)(commands->eligible_count + added);
            }
            action_count = added;
            if ((sint32)action_count > 0)
            {
                handled = 1;
                status->next_attack_preference = (uint8)1;
                commands->attack_cooldown = (uint16)0xFFFF;
            }
            break;
    }
    if (handled && (sint32)action_count > 0)
    {
        if ((sint32)actor_ai_select_candidate(state) >= 0)
        {
            timers->movement_limit_ticks = (uint16)40;
            status->movement_mode = (uint16)0;
            timers->movement_hold_ticks = (uint16)0;
            timers->action_hold_ticks = (uint16)0xFFFF;
        }
    }

action_decision_done:
    if (handled)
        goto finish;
    output_cursor = actor_ai_command_workspace;
    cur_actor_ref = actor_ai_context.actor;
    opponent_ref = actor_ai_context.opponent;
    counter = (sint16)memory->command_pending;
    flags = commands->condition_flags;
    if (counter > 0)
    {
        for (row = 0; (sint32)row < (sint16)memory->command_count; ++row)
        {
            const ACTOR_COMMAND_ROW *command_row = memory->command_entries[row];
            counter = (sint16)actor_motion.playback[(uint32)(cur_actor_ref - actor_identity)].frame;
            first = command_row->first_frame;
            if (counter < (sint32)first || (sint32)command_row->last_frame < counter)
                continue;
            condition = command_row->character_filter;
            if (!actor_ai_match_character_filter(condition, cur_actor_ref, opponent_ref))
                continue;
            if (actor_ai_command_condition(command_row, cur_actor_ref, opponent_ref, flags))
            {
                *output_cursor = command_row;
                ++output_cursor;
            }
        }
        /* The original candidate count stays zero on every reachable loop path */
        memory->command_pending = (uint16)0;
        memory->command_count = (uint16)0;
        status->command_scan_complete = (uint16)1;
    }
    output_cursor = actor_ai_command_workspace;
    cur_actor_ref = actor_ai_context.actor;
    opponent_ref = actor_ai_context.opponent;
    counter = (sint16)memory->attack_pending;
    flags = commands->condition_flags;
    if (counter > 0)
    {
        for (row = 0; (sint32)row < (sint16)memory->attack_count; ++row)
        {
            const ACTOR_COMMAND_ROW *command_row = memory->attack_entries[row];
            counter = (sint16)actor_motion.playback[(uint32)(cur_actor_ref - actor_identity)].frame;
            first = command_row->first_frame;
            if (counter < (sint32)first || (sint32)command_row->last_frame < counter)
                continue;
            condition = command_row->character_filter;
            if (!actor_ai_match_character_filter(condition, cur_actor_ref, opponent_ref))
                continue;
            if (actor_ai_command_condition(command_row, cur_actor_ref, opponent_ref, flags))
            {
                *output_cursor = memory->attack_entries[row];
                ++output_cursor;
            }
        }
        memory->attack_pending = (uint16)0;
        memory->attack_count = (uint16)0;
    }
    cur_actor_ref = actor_ai_context.actor;
    opponent_ref = actor_ai_context.opponent;
    counter = (sint16)memory->frame_pending;
    flags = commands->condition_flags;
    if (counter >= 0)
    {
        for (row = 0; (sint32)row < (sint16)memory->frame_count; ++row)
        {
            const ACTOR_COMMAND_ROW *command_row = memory->frame_entries[row];
            counter = (sint16)actor_motion.playback[(uint32)(cur_actor_ref - actor_identity)].frame;
            first = command_row->first_frame;
            if (counter < (sint32)first || (sint32)command_row->last_frame < counter)
                continue;
            condition = command_row->character_filter;
            if (!actor_ai_match_character_filter(condition, cur_actor_ref, opponent_ref))
                continue;
            if (actor_ai_command_condition(command_row, cur_actor_ref, opponent_ref, flags))
            {
                actor_ai_command_workspace[0] = memory->frame_entries[row];
            }
        }
        memory->frame_pending = (uint16)0;
        memory->frame_count = (uint16)0;
    }
    if (!(sint16)status->actor_has_attack_window)
    {
        opponent_ref = actor_ai_context.opponent;
        action = actor_motion_animation_identity(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
        const ACTOR_ANIMATION_RECORD *opponent_action = actor_motion_animation_rec(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
        if (animation_record_field(opponent_action, secondary_kind) && (sint32)observation->opponent_distance_band < 2)
        {
            random_val = ai_random_seed;
            ai_random_seed = random_val * 5 + 3;
            if ((sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[29])
            {
                if ((sint16)status->heading < 0x4000 && (sint32)observation->distance_delta < -10)
                {
                    commands->held_input = (uint16)0x6000;
                    goto finish;
                }
                opponent_ref = actor_ai_context.opponent;
                first = actor_motion_animation_identity(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
                counter = (sint16)actor_motion.playback[(uint32)(opponent_ref - actor_identity)].frame;
                first = animation_record_field(opponent_rec, airborne_last_frame);
                if ((sint32)(first - (uint32)counter) >= 21 && (sint16)status->heading >= 0x4001)
                {
                    commands->held_input = (uint16)0x2000;
                    goto finish;
                }
            }
        }
        if ((sint16)status->heading >= 0x6001 && (sint32)observation->opponent_distance_band < 2)
        {
            opponent_ref = actor_ai_context.opponent;
            if (actor_combat[(uint32)(opponent_ref - actor_identity)].airborne)
                goto no_input;
            if ((sint16)status->opponent_blockable)
            {
                first = commands->frame_phase & 1 ? 0x4040 : 0x4020;
                commands->held_input = (uint16)first;
                goto finish;
            }
            random_val = ai_random_seed;
            ai_random_seed = random_val * 5 + 3;
            if ((sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[28])
            {
                cur_actor_ref = actor_ai_context.actor;
                first = 0x2000;
                if ((sint16)actor_identity[(uint32)(cur_actor_ref - actor_identity)].motion_character == 7)
                    first = (sint16)status->heading < 0x4000 ? 0x2000 : 0x8000;
                commands->held_input = (uint16)first;
                goto finish;
            }
            commands->attack_cooldown = (uint16)0xFFFE;
            goto directional_defense_done;
        }
        if ((sint16)status->heading >= 0x1001)
        {
            random_val = ai_random_seed;
            first = random_val * 5 + 3;
            counter = (sint16)status->heading;
            ai_random_seed = first;
            if ((sint32)(random_val & 0x7FFF) >= counter)
                goto directional_defense_done;
            threshold = (sint16)tuning->decision_values[28];
            ai_random_seed = first * 5 + 3;
            if ((sint32)(first & 0xFFF) < threshold)
                goto directional_defense_done;
            timers->movement_hold_ticks = (uint16)8;
            cur_actor_ref = actor_ai_context.actor;
            status->movement_mode = (uint16)0;
            timers->movement_limit_ticks = (uint16)48;
            if ((sint16)actor_identity[(uint32)(cur_actor_ref - actor_identity)].motion_character == 7)
            {
                first = (sint16)status->heading < 0x4000 ? 0x2000 : 0x8000;
                commands->held_input = (uint16)first;
                goto finish;
            }
            if ((sint16)status->opponent_attacking)
            {
                random_val = ai_random_seed;
                ai_random_seed = random_val * 5 + 3;
                if (!(random_val & 7))
                {
                    cur_actor_ref = actor_ai_context.actor;
                    first = 0;
                    if (!(sint16)actor_transform[(uint32)(cur_actor_ref - actor_identity)].facing[0].quadrant)
                    {
                        second = observation->opponent_animation_kind;
                        timers->movement_limit_ticks = (uint16)40;
                        timers->action_hold_ticks = (uint16)0xFFFF;
                        status->movement_mode = (uint16)0;
                        timers->movement_hold_ticks = (uint16)0;
                        first = second == 0x217 ? 0x8000 : 0xC000;
                    }
                    commands->held_input = (uint16)first;
                    goto finish;
                }
            }
            first = 0x2000;
            if ((sint32)observation->opponent_distance_band < 3 && (commands->frame_phase & 1))
                first = 0x8000;
            commands->held_input = (uint16)first;
            goto finish;
        }
    }

directional_defense_done:
    if (match_control.session.mode == 8)
    {
        first = state->owner;
        if ((sint32)actor_ai_scheduler.attack_hold[first] > 0)
        {
            handled = 0;
            goto attack_selection_done;
        }
        force_primary = force_primary_actor();
        cur_actor_ref = actor_ai_context.actor;
        second = force_primary->opponent_slot;
        first = (uint32)(cur_actor_ref - actor_identity);
        if (second != first)
        {
            const ACTOR_AI_FORCE_TIMING *force_timing;
            random_val = ai_random_seed;
            force_timing = owner_tuning->force_timing;
            ai_random_seed = random_val * 5 + 3;
            if ((sint32)(random_val & 0xFFF) < (sint16)force_timing->attack_threshold)
            {
                handled = 0;
                goto attack_selection_done;
            }
        }
    }
    counter = (sint16)status->input_repeat_ticks;
    first = status->input_repeat_ticks;
    if (counter > 0)
    {
        second = commands->prev_input;
        status->input_repeat_ticks = (uint16)(first - 1);
        commands->held_input = (uint16)(second & 0xF000);
        handled = 1;
        goto attack_selection_done;
    }
    if ((sint16)timers->attack_pressure_ticks >= 5)
    {
        commands->held_input = (uint16)(commands->prev_input & 0xF000);
        handled = 1;
        goto attack_selection_done;
    }
    band = observation->own_distance_band;
    if ((sint32)band >= 4 || (sint16)status->opponent_vertical_offset)
    {
        handled = 0;
        goto attack_selection_done;
    }
    counter = (sint16)status->actor_attack_cycles;
    threshold = (sint16)status->attack_pressure_threshold;
    if (counter >= threshold)
    {
        handled = 0;
        goto attack_selection_done;
    }
    if ((sint32)band >= 3)
    {
        random_result = randPSX();
        random_val = ai_random_seed;
        first = ((random_result + random_val) & 0x7FFF) * 12;
        ai_random_seed = random_val * 5 + 3;
        if (first >> 15)
        {
            handled = 0;
            goto attack_selection_done;
        }
    }
    if ((sint32)observation->own_distance_band >= 2)
    {
        random_result = randPSX();
        random_val = ai_random_seed;
        first = ((random_result + random_val) & 0x7FFF) * 8;
        ai_random_seed = random_val * 5 + 3;
        if (!(first >> 15))
        {
            handled = 0;
            goto attack_selection_done;
        }
    }
    if ((sint16)status->movement_mode)
    {
        if ((sint16)commands->reaction_ticks > 0 || ((sint16)status->opponent_attacking && (sint32)observation->opponent_distance_band < 4))
        {
            commands->held_input = (uint16)0x8000;
            handled = 1;
            goto attack_selection_done;
        }
        if (observation->opponent_animation_properties & 4)
        {
            random_result = randPSX();
            random_val = ai_random_seed;
            first = ((random_result + random_val) & 0x7FFF) * 4096;
            ai_random_seed = random_val * 5 + 3;
            if ((first >> 15) < 256)
            {
                handled = 0;
                goto attack_selection_done;
            }
        }
    }
    attack_pressure = (sint16)commands->attack_cooldown;
    first = (sint16)status->command_scan_complete;
    preference_threshold = (sint16)tuning->decision_values[1];
    action_count = 0;
    if (first)
    {
        added = 0;
        for (row = 0; (sint32)row < (sint16)commands->candidate_count; ++row)
        {
            ACTOR_AI_CANDIDATE *candidate_entry = &actor_ai_candidates[row];
            counter = (sint16)candidate_entry->flags;
            if (counter < 0)
                continue;
            const ACTOR_ANIMATION_RECORD *candidate_action = actor_motion_animation_rec(&candidate_entry->animation);
            if (!((animation_record_field(candidate_action, flags) >> 8) & 0x20))
                continue;
            if (counter > 0)
                ++added;
            candidate_entry->flags = (uint16)0xFFFF;
        }
        commands->eligible_count = (uint16)(commands->eligible_count - added);
    }
    accepted = 0;
    if ((sint32)status->opponent_attack_age >= 26)
    {
        counter = (sint16)commands->reaction_ticks;
        if (counter >= 0)
        {
            accepted = 1;
        }
        else if (!(sint16)commands->attack_mode)
        {
            random_val = ai_random_seed;
            counter = (sint16)status->opponent_attack_start_delta;
            counter -= (sint32)(random_val & 7) + 4;
            ai_random_seed = random_val * 5 + 3;
            if (counter < 3)
                counter = 3;
            commands->reaction_ticks = (uint16)counter;
        }
    }
    if (!accepted)
        counter = (sint16)commands->reaction_ticks;
    if (counter > 0)
    {
        action_count = 0;
        goto attack_candidates_ready;
    }
    accepted = status->attack_preference != 0 || status->pressure_preference != 0;
    if (!accepted && (sint32)status->opponent_attack_age >= 26)
    {
        random_val = ai_random_seed;
        ai_random_seed = random_val * 5 + 3;
        first = tuning->decision_values[28];
        threshold = (sint16)first / 2;
        accepted = (sint32)(random_val & 0xFFF) >= threshold;
    }
    if (!accepted)
    {
        first = status->opponent_recovery_age - 1;
        if (first < 19)
        {
            random_val = ai_random_seed;
            ai_random_seed = random_val * 5 + 3;
            accepted = (sint32)(random_val & 0xFFF) >= (sint16)tuning->decision_values[28];
        }
    }
    if (accepted)
        attack_pressure = -1;
    random_val = ai_random_seed;
    ai_random_seed = random_val * 5 + 3;
    if ((sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[29])
    {
        opponent_ref = actor_ai_context.opponent;
        if (actor_combat[(uint32)(opponent_ref - actor_identity)].airborne && (uint16)observation->opponent_animation_properties != 0x4C02)
        {
            action = actor_motion_animation_identity(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
            const ACTOR_ANIMATION_RECORD *opponent_action = actor_motion_animation_rec(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
            first = animation_record_field(opponent_action, airborne_last_frame);
            second = animation_record_field(opponent_action, secondary_kind);
            counter = (sint16)actor_motion.playback[(uint32)(opponent_ref - actor_identity)].frame;
            threshold = (sint32)second + ((sint32)first - (sint32)second) / 2;
            if (counter >= threshold && (sint32)first >= counter && (sint16)status->heading < 0x4001 && observation->own_distance_band == 2)
                commands->attack_cooldown = (uint16)0xFFFF;
        }
    }
    opponent_ref = actor_ai_context.opponent;
    if (actor_motion_is_action_six(opponent_ref) && (sint32)observation->own_distance_band < 3)
    {
        random_val = ai_random_seed;
        ai_random_seed = random_val * 5 + 3;
        if ((sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[9])
            commands->attack_cooldown = (uint16)(commands->attack_cooldown - 2);
    }
    accepted = (observation->opponent_animation_properties & 0x605) != 0;
    if (!accepted)
    {
        opponent_ref = actor_ai_context.opponent;
        accepted = actor_combat[(uint32)(opponent_ref - actor_identity)].airborne || actor_combat[(uint32)(opponent_ref - actor_identity)].reaction_locked || (sint16)actor_identity[(uint32)(opponent_ref - actor_identity)].motion_character == 19 || (sint16)status->opponent_attack_start_delta < 10;
    }
    if (accepted)
    {
        preference_threshold = 0;
        status->pressure_preference = (uint8)0;
    }
    if (match_control.session.mode == 7)
    {
        first = ball_ai_check_far_outside(state);
        if ((sint32)first > 0)
            goto select_default_attack;
    }
    if ((sint16)status->opponent_blockable && !(sint16)status->opponent_character4_special)
    {
        if ((sint16)status->actor_has_attack_window)
        {
            action_count = 0;
            goto attack_candidates_ready;
        }
        random_val = ai_random_seed;
        first = random_val * 5 + 3;
        threshold = (sint16)tuning->decision_values[28];
        ai_random_seed = first;
        if ((sint32)(random_val & 0xFFF) >= threshold)
            attack_pressure = -1;
        filter_kind = 0;
        if ((sint16)status->heading >= 0x4001)
        {
            ai_random_seed = first * 5 + 3;
            if (!(first & 15))
                filter_kind = 6;
        }
        if (!filter_kind)
        {
            if (attack_pressure >= 0)
            {
                action_count = 0;
                goto attack_candidates_ready;
            }
            random_val = ai_random_seed;
            ai_random_seed = random_val * 5 + 3;
            first = random_val & 0xFFF;
            if (first < 0x334)
            {
                filter_kind = 1;
            }
            else if (first < 0x3AF)
            {
                actor_ai_choose_dir_sequence(state, random_val & 1);
                action_count = 0xFFFFFFFF;
                goto attack_candidates_ready;
            }
            else if (first < 0x6E2)
            {
                filter_kind = 2;
            }
            else if (first < 0x75D && !(observation->actor_animation_properties & 1))
            {
                filter_kind = 3;
            }
            else if (first < 0x829)
            {
                filter_kind = 4;
            }
            else
            {
                second = observation->own_distance_band - 2;
                if (second < 2 && first < 0x9C3)
                {
                    actor_ai_load_input_sequence(state, actor_ai_input_words + 0);
                    action_count = 0xFFFFFFFF;
                    goto attack_candidates_ready;
                }
                filter_kind = 5;
            }
        }
        added = 0;
        limit = (sint16)commands->candidate_count;
        if (limit > 0)
        {
            if (filter_kind == 4)
            {
                counter = 1;
                ACTOR_AI_CANDIDATE *candidate_entry = actor_ai_candidates;
                do
                {
                    first = (sint16)candidate_entry->flags;
                    opcode = candidate_entry->command->input;
                    if (!first && opcode == 0xC002)
                    {
                        candidate_entry->flags = (uint16)1;
                        ++added;
                    }
                    accepted = counter < limit;
                    ++counter;
                    ++candidate_entry;
                } while (accepted);
            }
            else
            {
                for (row = 0; (sint32)row < limit; ++row)
                {
                    ACTOR_AI_CANDIDATE *candidate_entry = &actor_ai_candidates[row];
                    if ((sint16)candidate_entry->flags)
                        continue;
                    accepted = 0;
                    switch (filter_kind)
                    {
                        case 1:
                        {
                            const ACTOR_ANIMATION_RECORD *rec = actor_motion_animation_rec(&candidate_entry->animation);
                            first = animation_record_field(rec, commands);
                            if (actor_input_command_row(candidate_entry->animation, first)->predicate == 0x35)
                                accepted = !(animation_record_field(rec, action_attributes) & 0x400000);
                            break;
                        }
                        case 2:
                        case 5:
                        {
                            const ACTOR_ANIMATION_RECORD *rec = actor_motion_animation_rec(&candidate_entry->animation);
                            first = animation_record_field(rec, attack_first_frame);
                            flags = animation_record_field(rec, action_attributes);
                            if (first < 81 && ((flags & 0x10000) || (uint16)flags == 0x51F || (filter_kind == 5 && (uint16)flags == 0x10F)))
                                accepted = !(flags & 0x400000);
                            break;
                        }
                        case 3:
                        {
                            const ACTOR_ANIMATION_RECORD *rec = actor_motion_animation_rec(&candidate_entry->animation);
                            flags = animation_record_field(rec, action_flags);
                            first = animation_record_field(rec, attack_first_frame);
                            accepted = (flags & 1) == 1 && !first;
                            break;
                        }
                        case 6:
                        {
                            const ACTOR_ANIMATION_RECORD *rec = actor_motion_animation_rec(&candidate_entry->animation);
                            accepted = (animation_record_field(rec, action_flags) & 0x20000) != 0;
                            break;
                        }
                    }
                    if (accepted)
                    {
                        candidate_entry->flags = (uint16)1;
                        ++added;
                    }
                }
            }
            commands->eligible_count = (uint16)(commands->eligible_count + added);
        }
        action_count = added;
        goto attack_candidates_ready;
    }
    if ((uint16)observation->opponent_animation_properties == 0x4C02)
    {
        random_val = ai_random_seed;
        first = random_val * 5 + 3;
        threshold = (sint16)tuning->decision_values[23];
        ai_random_seed = first;
        if ((sint32)(random_val & 0xFFF) < threshold)
        {
            band = observation->own_distance_band;
            action_count = 0;
            filter_kind = 0;
            if ((sint32)band >= 3)
            {
                accepted = 1;
                if ((sint32)observation->distance_delta < 51)
                {
                    ai_random_seed = first * 5 + 3;
                    accepted = (first & 7) != 0;
                }
                filter_kind = accepted ? 7 : 8;
            }
            else if ((sint32)band >= 2)
            {
                ai_random_seed = first * 5 + 3;
                filter_kind = (first & 15) ? 8 : 7;
            }
            if (filter_kind == 7)
            {
                action_count = actor_ai_mark_command(state, 0xC001);
                if ((sint32)band >= 3 && (sint32)action_count > 0)
                {
                    status->movement_mode = (uint16)2;
                    timers->movement_hold_ticks = (uint16)250;
                    timers->movement_limit_ticks = (uint16)310;
                }
            }
            else if (filter_kind == 8)
            {
                added = 0;
                limit = (sint16)commands->candidate_count;
                if (limit > 0)
                {
                    for (row = 0; (sint32)row < limit; ++row)
                    {
                        ACTOR_AI_CANDIDATE *candidate_entry = &actor_ai_candidates[row];
                        if ((sint16)candidate_entry->flags)
                            continue;
                        const ACTOR_ANIMATION_RECORD *candidate_action = actor_motion_animation_rec(&candidate_entry->animation);
                        if ((animation_record_field(candidate_action, action_attributes) & 0x10000) && !animation_record_field(candidate_action, attack_first_frame) && !animation_record_field(candidate_action, secondary_kind))
                        {
                            candidate_entry->flags = (uint16)1;
                            ++added;
                        }
                    }
                    commands->eligible_count = (uint16)(commands->eligible_count + added);
                }
                action_count = added;
            }
            if ((sint32)observation->own_distance_band >= 4 || (sint16)status->opponent_vertical_offset)
                goto attack_candidates_ready;
            random_val = ai_random_seed;
            first = random_val * 5 + 3;
            threshold = (sint16)tuning->decision_values[28];
            ai_random_seed = first;
            if ((sint32)(random_val & 0xFFF) < threshold)
                goto attack_candidates_ready;
            opponent_ref = actor_ai_context.opponent;
            commands->attack_cooldown = (uint16)0xFFFF;
            accepted = 0;
            if (!actor_combat[(uint32)(opponent_ref - actor_identity)].airborne)
            {
                ai_random_seed = first * 5 + 3;
                if ((first & 0x3F) < 32 && !state->callbacks.filter)
                    accepted = 1;
            }
            if (accepted)
                action_count += actor_ai_mark_input_attacks(state);
            else
                action_count += actor_ai_mark_input_candidates(state);
            goto attack_candidates_ready;
        }
    }
    if ((sint16)timers->attack_followup_ticks >= 0)
    {
        added = 0;
        limit = (sint16)commands->candidate_count;
        if (limit > 0)
        {
            for (row = 0; (sint32)row < limit; ++row)
            {
                ACTOR_AI_CANDIDATE *candidate_entry = &actor_ai_candidates[row];
                if ((sint16)candidate_entry->flags)
                    continue;
                const ACTOR_ANIMATION_RECORD *candidate_action = actor_motion_animation_rec(&candidate_entry->animation);
                if (!animation_record_field(candidate_action, attack_first_frame))
                    continue;
                flags = animation_record_field(candidate_action, action_flags);
                accepted = (flags & 0x80000) != 0;
                if (!accepted)
                    accepted = (animation_record_field(candidate_action, action_attributes) & 0x200000) != 0;
                if (accepted && !(flags & 0x20000))
                {
                    candidate_entry->flags = (uint16)1;
                    ++added;
                }
            }
            commands->eligible_count = (uint16)(commands->eligible_count + added);
        }
        action_count = added;
        if ((sint32)action_count > 0)
            timers->attack_followup_ticks = (uint16)0xFFFF;
        goto attack_candidates_ready;
    }
    accepted = (sint16)status->opponent_attack_transition_ticks != 0;
    if (!accepted && ((sint16)status->opponent_attacking || (sint16)status->opponent_special_attack))
        accepted = !(sint16)status->opponent_character4_special;
    if (accepted)
    {
        accepted = status->attack_preference != 0;
        if (!accepted)
        {
            random_val = ai_random_seed;
            ai_random_seed = random_val * 5 + 3;
            accepted = (sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[9];
        }
        if (accepted)
        {
            action_count = actor_ai_mark_default_candidates(state);
            goto attack_candidates_ready;
        }
        if (attack_pressure > 0)
            goto attack_candidates_ready;
        if (observation->opponent_animation_properties & 1)
        {
            action_count = actor_ai_mark_regular_candidates(state);
            goto attack_candidates_ready;
        }
        goto select_default_attack;
    }
    if (attack_pressure > 0)
    {
        action_count = 0;
        if ((sint32)observation->own_distance_band >= 3 || (observation->actor_animation_properties & 1))
            goto attack_candidates_ready;
        random_val = ai_random_seed;
        ai_random_seed = random_val * 5 + 3;
        if ((random_val & 0xFFF) >= 4)
            goto attack_candidates_ready;
        added = 0;
        limit = (sint16)commands->candidate_count;
        if (limit > 0)
        {
            for (row = 0; (sint32)row < limit; ++row)
            {
                ACTOR_AI_CANDIDATE *candidate_entry = &actor_ai_candidates[row];
                if ((sint16)candidate_entry->flags)
                    continue;
                const ACTOR_ANIMATION_RECORD *candidate_action = actor_motion_animation_rec(&candidate_entry->animation);
                flags = animation_record_field(candidate_action, action_flags);
                first = animation_record_field(candidate_action, attack_first_frame);
                if ((flags & 1) == 1 && !first)
                {
                    candidate_entry->flags = (uint16)1;
                    ++added;
                }
            }
            commands->eligible_count = (uint16)(commands->eligible_count + added);
        }
        action_count = added;
        if ((sint32)action_count > 0)
            goto attack_result_selected;
        goto attack_candidates_ready;
    }
    goto pressure_attack_choices;

select_default_attack:
    action_count = actor_ai_mark_general_candidates(state);
    goto attack_candidates_ready;

pressure_attack_choices:
    if ((sint16)timers->attack_pressure_ticks >= 0)
    {
        added = 0;
        limit = (sint16)commands->candidate_count;
        if (limit > 0)
        {
            for (row = 0; (sint32)row < limit; ++row)
            {
                ACTOR_AI_CANDIDATE *candidate_entry = &actor_ai_candidates[row];
                if ((sint16)candidate_entry->flags)
                    continue;
                const ACTOR_ANIMATION_RECORD *candidate_action = actor_motion_animation_rec(&candidate_entry->animation);
                if ((animation_record_field(candidate_action, action_flags) & 0xA0000) == 0x80000 && !animation_record_field(candidate_action, secondary_kind))
                {
                    candidate_entry->flags = (uint16)1;
                    ++added;
                }
            }
            commands->eligible_count = (uint16)(commands->eligible_count + added);
        }
        action_count = added;
        timers->attack_pressure_ticks = (uint16)0xFFFF;
        goto attack_candidates_ready;
    }
    accepted = status->pressure_preference != 0;
    if (!accepted)
    {
        random_val = ai_random_seed;
        ai_random_seed = random_val * 5 + 3;
        accepted = (sint32)(random_val & 0xFFF) < preference_threshold;
    }
    if (accepted && (sint32)observation->own_distance_band < 2)
    {
        opponent_ref = actor_ai_context.opponent;
        if ((sint16)actor_identity[(uint32)(opponent_ref - actor_identity)].motion_character != 19)
        {
            random_val = ai_random_seed;
            ai_random_seed = random_val * 5 + 3;
            accepted = (sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[4];
            action_count = 0;
            if (accepted)
            {
                added = 0;
                limit = (sint16)commands->candidate_count;
                if (limit > 0)
                {
                    for (row = 0; (sint32)row < limit; ++row)
                    {
                        ACTOR_AI_CANDIDATE *candidate_entry = &actor_ai_candidates[row];
                        if ((sint16)candidate_entry->flags)
                            continue;
                        const ACTOR_ANIMATION_RECORD *candidate_action = actor_motion_animation_rec(&candidate_entry->animation);
                        if (!(animation_record_field(candidate_action, action_attributes) & 0x400000))
                            continue;
                        if ((candidate_entry->command->input & 0xC200) != 0x200)
                        {
                            candidate_entry->flags = (uint16)1;
                            ++added;
                        }
                    }
                    commands->eligible_count = (uint16)(commands->eligible_count + added);
                }
                action_count = added;
                if ((sint32)action_count > 0 || (sint32)observation->own_distance_band >= 2)
                    goto preferred_attack_filtered;
            }
            else if ((sint32)observation->own_distance_band >= 2)
            {
                goto preferred_attack_filtered;
            }
            added = 0;
            limit = (sint16)commands->candidate_count;
            if (limit > 0)
            {
                for (row = 0; (sint32)row < limit; ++row)
                {
                    ACTOR_AI_CANDIDATE *candidate_entry = &actor_ai_candidates[row];
                    if ((sint16)candidate_entry->flags)
                        continue;
                    const ACTOR_ANIMATION_RECORD *candidate_action = actor_motion_animation_rec(&candidate_entry->animation);
                    if (!(animation_record_field(candidate_action, action_attributes) & 0x400000))
                        continue;
                    if (!(candidate_entry->command->input & 0xFFE0))
                    {
                        candidate_entry->flags = (uint16)1;
                        ++added;
                    }
                }
                commands->eligible_count = (uint16)(commands->eligible_count + added);
            }
            action_count = added;
        preferred_attack_filtered:
            if ((sint32)action_count > 0)
                goto attack_candidates_ready;
        }
    }
    cur_actor_ref = actor_ai_context.actor;
    first = (sint16)actor_identity[(uint32)(cur_actor_ref - actor_identity)].motion_character;
    counter = (sint16)timers->command_retry_ticks;
    retry_rule = actor_ai_input_policies[first].retry;
    if (counter < 0 && retry_rule && !(sint16)status->actor_has_attack_window && !(observation->actor_animation_properties & 1))
    {
        counter = (sint16)actor_motion.control[(uint32)(cur_actor_ref - actor_identity)].action;
        threshold = retry_rule->command;
        if (counter != threshold && (sint16)status->heading < 0x2001 && !actor_combat[(uint32)(cur_actor_ref - actor_identity)].airborne && (sint32)observation->own_distance_band < 3 && !(sint16)status->opponent_blockable)
        {
            random_val = ai_random_seed;
            ai_random_seed = random_val * 5 + 3;
            first = random_val & 0xFFF;
            threshold = retry_rule->threshold;
            accepted = 1;
            if (threshold < (sint32)first)
            {
                do
                {
                    ++retry_rule;
                    threshold = retry_rule->threshold;
                    if (threshold < 0)
                    {
                        accepted = 0;
                        break;
                    }
                } while (threshold < (sint32)first);
            }
            if (accepted)
            {
                first = (sint32)retry_rule->command;
                if (actor_ai_find_command(first, state))
                {
                    actor_ai_load_input_sequence(state, retry_rule->input + 1);
                    random_val = ai_random_seed;
                    memory->attack_pending = (uint16)1;
                    ai_random_seed = random_val * 5 + 3;
                    timers->command_retry_ticks = (uint16)((random_val & 15) + 28);
                    action_count = 0xFFFFFFFF;
                    goto attack_candidates_ready;
                }
            }
        }
    }
    if ((sint32)observation->own_distance_band < 3)
    {
        cur_actor_ref = actor_ai_context.actor;
        if (!actor_combat[(uint32)(cur_actor_ref - actor_identity)].airborne && !(observation->actor_animation_properties & 1))
        {
            random_val = ai_random_seed;
            ai_random_seed = random_val * 5 + 3;
            if ((random_val & 0x3F) < 14)
            {
                action_count = actor_ai_mark_standing(state);
                goto attack_candidates_ready;
            }
        }
    }
    random_val = ai_random_seed;
    first = random_val * 5 + 3;
    ai_random_seed = first;
    if ((random_val & 0x3F) < 32)
    {
        ai_random_seed = first * 5 + 3;
        if (first & 1)
            action_count = actor_ai_mark_n(state);
        else
            action_count = actor_ai_mark_input_candidates(state);
        goto attack_candidates_ready;
    }
    if ((sint16)timers->attack_pressure_ticks < 0 && (sint16)timers->attack_followup_ticks < 0 && !(observation->actor_animation_properties & 1))
    {
        cur_actor_ref = actor_ai_context.actor;
        if (!actor_combat[(uint32)(cur_actor_ref - actor_identity)].airborne)
        {
            ai_random_seed = first * 5 + 3;
            if ((first & 0xFFF) < 512)
            {
                action_count = actor_ai_mark_standing(state);
                if ((sint32)action_count > 0)
                {
                    timers->attack_pressure_ticks = (uint16)18;
                    commands->attack_cooldown = (uint16)0xFFFF;
                    goto attack_candidates_ready;
                }
            }
        }
    }
    action_count = actor_ai_mark_n(state);
    random_val = ai_random_seed;
    first = random_val * 5 + 3;
    threshold = (sint16)tuning->decision_values[5];
    ai_random_seed = first;
    if ((sint32)(random_val & 0xFFF) < threshold)
    {
        action_count += actor_ai_mark_attack_categories(state);
        goto attack_candidates_ready;
    }
    second = first * 5 + 3;
    threshold = (sint16)tuning->decision_values[6];
    ai_random_seed = second;
    if ((sint32)(first & 0xFFF) < threshold)
    {
        action_count += actor_ai_mark_short_candidates(state);
        goto attack_candidates_ready;
    }
    if (observation->opponent_animation_properties & 1)
    {
        threshold = (sint16)tuning->decision_values[28];
        ai_random_seed = second * 5 + 3;
        if ((sint32)(second & 0xFFF) >= threshold)
        {
            action_count += actor_ai_mark_regular_candidates(state);
            goto attack_candidates_ready;
        }
    }
    random_val = ai_random_seed;
    ai_random_seed = random_val * 5 + 3;
    if ((random_val & 0x3F) < 10)
    {
        action_count += actor_ai_mark_simple_commands(state);
        goto attack_candidates_ready;
    }
    cur_actor_ref = actor_ai_context.actor;
    if (!actor_combat[(uint32)(cur_actor_ref - actor_identity)].airborne && (sint16)timers->attack_followup_ticks < 0)
    {
        random_result = randPSX();
        random_val = ai_random_seed;
        first = ((random_result + random_val) & 0x7FFF) * 4096;
        ai_random_seed = random_val * 5 + 3;
        if ((first >> 15) < 512)
        {
            added = 0;
            limit = (sint16)commands->candidate_count;
            if (limit > 0)
            {
                for (row = 0; (sint32)row < limit; ++row)
                {
                    ACTOR_AI_CANDIDATE *candidate_entry = &actor_ai_candidates[row];
                    if ((sint16)candidate_entry->flags)
                        continue;
                    const ACTOR_ANIMATION_RECORD *candidate_action = actor_motion_animation_rec(&candidate_entry->animation);
                    if (!animation_record_field(candidate_action, secondary_kind))
                        continue;
                    flags = animation_record_field(candidate_action, action_flags);
                    if (flags & 0x20000)
                        continue;
                    accepted = (flags & 0x80000) != 0;
                    if (!accepted)
                        accepted = (animation_record_field(candidate_action, action_attributes) & 0x200000) != 0;
                    if (accepted)
                    {
                        candidate_entry->flags = (uint16)1;
                        ++added;
                    }
                }
                commands->eligible_count = (uint16)(commands->eligible_count + added);
            }
            action_count = added;
            if ((sint32)action_count > 0)
            {
                timers->attack_followup_ticks = (uint16)4;
                count = 0;
                for (row = 0; row < 3; ++row)
                {
                    random_result = randPSX();
                    random_val = ai_random_seed;
                    first = ((random_result + random_val) & 0x7FFF) * 4;
                    ai_random_seed = random_val * 5 + 3;
                    count += first >> 15;
                }
                timers->attack_followup_ticks = (uint16)(count + 1);
                goto attack_candidates_ready;
            }
        }
    }
    random_result = randPSX();
    random_val = ai_random_seed;
    first = ((random_result + random_val) & 0x7FFF) * 4096;
    ai_random_seed = random_val * 5 + 3;
    if ((first >> 15) < 10)
    {
        added = 0;
        limit = (sint16)commands->candidate_count;
        if (limit > 0)
        {
            for (row = 0; (sint32)row < limit; ++row)
            {
                ACTOR_AI_CANDIDATE *candidate_entry = &actor_ai_candidates[row];
                if ((sint16)candidate_entry->flags)
                    continue;
                const ACTOR_ANIMATION_RECORD *candidate_action = actor_motion_animation_rec(&candidate_entry->animation);
                if (animation_record_field(candidate_action, attack_first_frame) || animation_record_field(candidate_action, secondary_kind) || (animation_record_field(candidate_action, action_flags) & 0x20000))
                    continue;
                opcode = candidate_entry->command->animation_key;
                if (opcode != 0x1EE && opcode != 0x6A3)
                {
                    candidate_entry->flags = (uint16)1;
                    ++added;
                }
            }
            commands->eligible_count = (uint16)(commands->eligible_count + added);
        }
        action_count += added;
    }
    else
    {
        action_count += actor_ai_mark_general_candidates(state);
    }

attack_candidates_ready:
    if (!action_count && (sint32)observation->opponent_distance_band >= 3)
    {
        cur_actor_ref = actor_ai_context.actor;
        if (!(sint16)actor_combat[(uint32)(cur_actor_ref - actor_identity)].counter_window_ticks)
        {
            cur_health = &actor_health[(uint32)(cur_actor_ref - actor_identity)];
            first = cur_health->max;
            second = cur_health->cur;
            if ((sint32)first / 10 >= (sint32)second)
            {
                random_val = ai_random_seed;
                first = random_val * 5 + 3;
                ai_random_seed = first;
                if (!(random_val & 3))
                {
                    threshold = (sint16)tuning->decision_values[9];
                    ai_random_seed = first * 5 + 3;
                    if ((sint32)(first & 0xFFF) < threshold)
                    {
                        added = 0;
                        limit = (sint16)commands->candidate_count;
                        if (limit > 0)
                        {
                            for (row = 0; (sint32)row < limit; ++row)
                            {
                                ACTOR_AI_CANDIDATE *candidate_entry = &actor_ai_candidates[row];
                                if ((sint16)candidate_entry->flags)
                                    continue;
                                const ACTOR_ANIMATION_RECORD *candidate_action = actor_motion_animation_rec(&candidate_entry->animation);
                                if ((animation_record_field(candidate_action, flags) >> 8) & 0x100)
                                {
                                    candidate_entry->flags = (uint16)1;
                                    ++added;
                                }
                            }
                            commands->eligible_count = (uint16)(commands->eligible_count + added);
                            action_count = added;
                        }
                    }
                }
            }
        }
    }
    if ((sint32)action_count < 0)
    {
        timers->movement_limit_ticks = (uint16)40;
        status->movement_mode = (uint16)0;
        timers->movement_hold_ticks = (uint16)0;
        timers->action_hold_ticks = (uint16)0xFFFF;
        handled = 1;
        goto attack_selection_done;
    }

attack_result_selected:
    first = actor_ai_select_candidate(state);
    if ((sint32)first < 0)
    {
        handled = 0;
        goto attack_selection_done;
    }
    timers->movement_limit_ticks = (uint16)40;
    timers->action_hold_ticks = (uint16)0xFFFF;
    sel_candidate = &actor_ai_candidates[first];
    second = match_control.demo_active;
    status->movement_mode = (uint16)0;
    timers->movement_hold_ticks = (uint16)0;
    action = actor_motion_animation_identity(&sel_candidate->animation);
    const ACTOR_ANIMATION_RECORD *sel_action = actor_motion_animation_rec(&sel_candidate->animation);
    if (!second && ((animation_record_field(sel_action, flags) >> 8) & 0x20))
    {
        memory->command_pending = (uint16)1;
    }
    else
    {
        accepted = 0;
        if (observation->actor_animation_properties & 0x80000)
        {
            random_val = ai_random_seed;
            ai_random_seed = random_val * 5 + 3;
            accepted = (random_val & 0x3F) < 32;
        }
        if (!accepted && (animation_record_field(sel_action, action_flags) & 0x80000))
        {
            random_val = ai_random_seed;
            ai_random_seed = random_val * 5 + 3;
            accepted = (random_val & 0x3F) < 48;
        }
        if (accepted)
            memory->attack_pending = (uint16)1;
    }
    second = commands->command_action_flags;
    if (second == 0x2021 || second == 0x2829)
        status->input_repeat_ticks = (uint16)12;
    handled = 1;

attack_selection_done:
    if (handled)
        goto finish;

    handled = 0;
    if ((sint16)timers->policy_hold_ticks >= 0)
        goto direction_decision_done;
    if ((sint16)timers->movement_hold_ticks >= 0)
    {
        if (status->opponent_character14_state && (sint32)observation->actor_distance < 7001)
            goto reset_direction_timers;
        if ((sint32)observation->own_distance_band <= 0)
            goto reset_direction_timers;
        random_val = ai_random_seed;
        ai_random_seed = random_val * 5 + 3;
        if ((sint32)(random_val & 0xFFF) >= (sint16)tuning->decision_values[28])
        {
            accepted = 0;
            if ((sint16)status->opponent_attacking && !(sint16)commands->attack_mode && (sint16)actor_transform[(uint32)(actor_ai_context.actor - actor_identity)].facing[1].mag < 0x5000 && (sint32)observation->actor_distance < 2951)
            {
                first = animation_record_field(opponent_rec, action_attributes) & 0xFFFF0000;
                band = observation->opponent_distance_band;
                if (!(first & 0x1C0000))
                    first |= 0xC0000;
                accepted = (first & actor_ai_distance_masks[1][band]) != 0;
            }
            if (accepted)
                goto reset_direction_timers;
        }
        if ((sint16)status->movement_mode == 2)
        {
            accepted = status->opponent_character14_state && (sint32)observation->actor_distance < 7001;
            if (!accepted && (sint32)observation->opponent_distance_band < 3)
            {
                random_val = ai_random_seed;
                ai_random_seed = random_val * 5 + 3;
                accepted = (random_val & 0xFFF) < 32;
            }
            if (accepted)
            {
                timers->movement_limit_ticks = (uint16)40;
                timers->action_hold_ticks = (uint16)0xFFFF;
                status->movement_mode = (uint16)0;
                timers->movement_hold_ticks = (uint16)0;
                commands->held_input = (uint16)0x8000;
            }
            else
            {
                commands->held_input = (uint16)0x2000;
            }
            handled = 1;
            goto direction_decision_done;
        }
        if ((sint16)commands->attack_cooldown < 36 && observation->opponent_distance_band == 2)
        {
            random_val = ai_random_seed;
            ai_random_seed = random_val * 5 + 3;
            if (!(random_val & 0xF) && (sint32)actor_ai_mark_command(state, 0xC001) > 0 && (sint32)actor_ai_select_candidate(state) >= 0)
            {
                status->movement_mode = (uint16)0;
                timers->movement_hold_ticks = (uint16)0;
                timers->movement_limit_ticks = (uint16)40;
                handled = 1;
                goto direction_decision_done;
            }
        }
        commands->held_input = (uint16)(commands->prev_input & 0xF000);
        handled = 1;
        goto direction_decision_done;
    }
    if ((sint16)status->actor_has_attack_window || (sint16)status->posture_ticks >= 0 || (sint16)timers->action_hold_ticks >= 0 || (sint16)timers->attack_followup_ticks >= 0)
        goto direction_decision_done;
    goto choose_direction;

reset_direction_timers:
    timers->movement_limit_ticks = (uint16)40;
    status->movement_mode = (uint16)0;
    timers->movement_hold_ticks = (uint16)0;
    timers->action_hold_ticks = (uint16)0xFFFF;

choose_direction:
    handled = 0;
    if ((sint16)timers->movement_limit_ticks >= 0 || (sint16)timers->action_hold_ticks >= 0)
        goto direction_decision_done;
    decision = 0;
    random_result = randPSX();
    random_val = ai_random_seed;
    first = ((random_result + random_val) & 0x7FFF) * 4096;
    ai_random_seed = random_val * 5 + 3;
    threshold = (sint32)first / 32768;
    if (!status->opponent_character14_state)
    {
        if ((sint16)commands->attack_cooldown < 36)
        {
            switch (observation->own_distance_band)
            {
                case 0:
                case 1:
                    if (threshold < 20)
                        decision = 3;
                    break;
                case 2:
                    if (threshold < 122)
                        decision = 5;
                    else if (threshold < 491)
                        decision = 1;
                    else if (threshold < 532)
                        decision = 3;
                    else if (threshold < (sint16)tuning->decision_values[11] * 4096 / 1000)
                        decision = 8;
                    break;
                case 3:
                    if (threshold < 1638)
                        decision = 2;
                    else if (threshold < 2867)
                        decision = 1;
                    break;
                case 4:
                    if (threshold < 204)
                        decision = 2;
                    else if (threshold < 1433)
                        decision = 4;
                    else
                        decision = 1;
                    break;
                case 5:
                    decision = 4;
                    if ((sint16)status->approach_pressure < 721 && !(sint16)status->opponent_blockable && threshold >= 286)
                        decision = 1;
                    break;
                default:
                    break;
            }
        }
        else
        {
            switch (observation->opponent_distance_band)
            {
                case 0:
                case 1:
                    if (threshold < 409)
                        decision = 6;
                    else if (threshold < 819)
                        decision = 3;
                    break;
                case 2:
                    if (threshold < 40)
                        decision = 2;
                    else if (threshold < 368)
                        decision = 3;
                    break;
                case 3:
                    if (threshold < 491)
                        decision = 2;
                    else if (threshold < 532)
                        decision = 5;
                    else if (threshold < 536)
                        decision = 3;
                    else if (threshold < 557)
                        decision = 1;
                    else if (threshold < 577 && (observation->actor_animation_properties & 2))
                        decision = 8;
                    break;
                case 4:
                    if (threshold < 128)
                        decision = 2;
                    else if (threshold < 144)
                        decision = 5;
                    else if (threshold < 192)
                        decision = 8;
                    else if (threshold < 960)
                        decision = 1;
                    break;
                case 5:
                    if ((sint16)status->approach_pressure >= 721 || (sint16)status->opponent_blockable || threshold < 81)
                        decision = 4;
                    else if (threshold < 204)
                        decision = 2;
                    else if (threshold < 1024)
                        decision = 1;
                    else if (threshold < 1515)
                        decision = 5;
                    break;
                default:
                    break;
            }
            if (decision == 3 || decision == 6)
            {
                random_val = ai_random_seed;
                ai_random_seed = random_val * 5 + 3;
                if ((sint32)(random_val & 0xFFF) >= (sint16)tuning->decision_values[31])
                    decision = 0;
            }
        }
        if ((decision == 3 || decision == 6) && ((observation->opponent_animation_properties & 0x80000) || observation->opponent_animation_kind))
        {
            random_val = ai_random_seed;
            ai_random_seed = random_val * 5 + 3;
            if ((sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[28])
                decision = 0;
        }
    }
    switch (decision)
    {
        case 0:
            handled = 0;
            goto direction_decision_done;
        case 1:
            if ((sint32)actor_ai_mark_command(state, 0xC001) > 0)
            {
                status->movement_mode = (uint16)0;
                timers->movement_hold_ticks = (uint16)0;
                timers->movement_limit_ticks = (uint16)40;
                goto select_direction_action;
            }
            /* Fall through */
        case 2:
            band = observation->own_distance_band;
            random_result = randPSX();
            random_val = ai_random_seed;
            if ((sint32)band >= 0 && (sint32)band < 3)
            {
                first = ((random_result + random_val) & 0x7FFF) * 8 / 32768;
                second = first + 4;
                first += 44;
            }
            else if (band == 3)
            {
                first = ((random_result + random_val) & 0x7FFF) * 10 / 32768;
                second = first + 10;
                first += 50;
            }
            else
            {
                first = ((random_result + random_val) & 0x7FFF) * 15 / 32768;
                second = first + 15;
                first += 55;
            }
            ai_random_seed = random_val * 5 + 3;
            status->movement_mode = (uint16)0;
            timers->movement_hold_ticks = (uint16)second;
            timers->movement_limit_ticks = (uint16)first;
            commands->held_input = (uint16)((sint16)status->actor_basic_posture > 0 ? 0x6000 : 0x2000);
            handled = 1;
            goto direction_decision_done;
        case 4:
            if ((sint32)actor_ai_mark_command(state, 0xC001) > 0)
            {
                status->movement_mode = (uint16)2;
                timers->movement_hold_ticks = (uint16)250;
                timers->movement_limit_ticks = (uint16)310;
                goto select_direction_action;
            }
            /* Fall through */
        case 5:
            random_result = randPSX();
            random_val = ai_random_seed;
            first = ((random_result + random_val) & 0x7FFF) * 20 / 32768;
            ai_random_seed = random_val * 5 + 3;
            timers->movement_hold_ticks = (uint16)(first + 40);
            second = (sint16)status->actor_basic_posture;
            status->movement_mode = (uint16)0;
            timers->movement_limit_ticks = (uint16)(first + 80);
            commands->held_input = (uint16)((sint32)second > 0 ? 0x6000 : 0x2000);
            handled = 1;
            goto direction_decision_done;
        case 6:
            if ((sint32)actor_ai_mark_command(state, 0xC002) > 0)
            {
                timers->movement_limit_ticks = (uint16)60;
                goto select_direction_action;
            }
            /* Fall through */
        case 3:
            random_result = randPSX();
            random_val = ai_random_seed;
            first = ((random_result + random_val) & 0x7FFF) * 5 / 32768;
            ai_random_seed = random_val * 5 + 3;
            timers->movement_hold_ticks = (uint16)(first + 20);
            second = (sint16)status->actor_basic_posture;
            status->movement_mode = (uint16)0;
            timers->movement_limit_ticks = (uint16)(first + 60);
            commands->held_input = (uint16)((sint32)second > 0 ? 0xC000 : 0x8000);
            handled = 1;
            goto direction_decision_done;
        case 8:
            if ((sint32)observation->opponent_distance_band >= 3 || (sint16)status->opponent_attack_start_delta >= 11)
                actor_ai_choose_dir_sequence(state, 0xFFFFFFFF);
            goto select_direction_action;
    }

select_direction_action:
    handled = (sint32)actor_ai_select_candidate(state) >= 0;

direction_decision_done:
    if (handled)
        goto finish;
    if ((sint16)status->posture_ticks >= 0)
    {
        commands->held_input = (uint16)0x4000;
        goto finish;
    }
    if ((sint16)timers->action_hold_ticks >= 0)
        goto hold_previous;
    goto no_input;

hold_previous:
    commands->held_input = (uint16)(commands->prev_input & 0xF000);
    goto finish;

no_input:
    commands->held_input = (uint16)0;

finish:
    flags = observation->actor_animation_properties;
    opponent_ref = actor_ai_context.opponent;
    status->actor_basic_posture = (uint16)((flags & 0x205) == 1);
    actor_ref = actor_ai_context.actor;
    if ((sint16)timers->action_hold_ticks < 0 && commands->command_secondary_kind)
        timers->action_hold_ticks = commands->command_secondary_kind;
    {
        uint16 *countdowns[8] = {&timers->action_hold_ticks, &timers->movement_hold_ticks, &timers->movement_limit_ticks, &timers->damage_response_ticks, &timers->attack_followup_ticks, &timers->attack_pressure_ticks, &timers->command_retry_ticks, &timers->policy_hold_ticks};
        for (row = 0; row < 8; ++row)
        {
            counter = (sint16)*countdowns[row];
            if (counter >= 0)
                --counter;
            *countdowns[row] = counter;
        }
    }
    counter = (sint16)timers->reaction_gate_ticks;
    if (counter >= 0)
        --counter;
    first = (sint16)timers->parameter_boost_ticks;
    timers->reaction_gate_ticks = (uint16)counter;
    if (!first)
        actor_ai_apply_parameters(state, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF);
    counter = (sint16)timers->parameter_boost_ticks;
    if (counter >= 0)
        --counter;
    timers->parameter_boost_ticks = (uint16)counter;
    if (match_control.session.mode == 8)
    {
        entry = state->owner;
        first = actor_ai_scheduler.attack_hold[entry];
        if ((sint32)first >= 0)
            --first;
        actor_ai_scheduler.attack_hold[entry] = first;
        entry = state->owner;
        first = actor_ai_scheduler.input_hold[entry];
        if ((sint32)first >= 0)
            --first;
        actor_ai_scheduler.input_hold[entry] = first;
    }
    second = (sint16)status->special_posture;
    flags &= 0xFFFF;
    accepted = flags == 0x1052 || flags == 0x2829;
    status->special_posture = (uint16)accepted;
    if (!second || (!accepted && status->posture_latch))
        status->posture_latch = (uint8)0;
    if (actor_combat[(uint32)(actor_ref - actor_identity)].contact_pending)
    {
        timers->movement_limit_ticks = (uint16)40;
        status->movement_mode = (uint16)0;
        timers->movement_hold_ticks = (uint16)0;
        timers->action_hold_ticks = (uint16)0xFFFF;
        memory->attack_pending = (uint16)0;
        memory->command_pending = (uint16)0;
        memory->frame_pending = (uint16)0;
    }
    if (actor_combat[(uint32)(actor_ref - actor_identity)].attack_missed && (sint32)observation->opponent_distance_band < 3)
        timers->damage_response_ticks = (uint16)30;
    if (actor_combat[(uint32)(opponent_ref - actor_identity)].attack_missed && (sint32)observation->own_distance_band < 2)
    {
        random_val = ai_random_seed;
        ai_random_seed = random_val * 5 + 3;
        if ((sint32)(random_val & 0xFFF) < (sint16)tuning->decision_values[9])
            commands->attack_cooldown = (uint16)(commands->attack_cooldown - 3);
    }
    first = memory->prev_health;
    health_state = &actor_health[(uint32)(actor_ref - actor_identity)];
    second = health_state->cur;
    if ((sint32)second < (sint32)first)
    {
        random_val = ai_random_seed;
        ai_random_seed = random_val * 5 + 3;
        if ((sint32)(random_val & 0xFFF) >= (sint16)tuning->decision_values[28])
        {
            commands->attack_cooldown = (uint16)(commands->attack_cooldown - 3);
            first = actor_ai_scheduler.stagger_updates;
            action = actor_motion_animation_identity(&actor_motion.playback[(uint32)(opponent_ref - actor_identity)].animation);
            if (!first)
            {
                count = 0;
                memory->repeated_damage = (uint16)0;
                for (row = 0; row < 8; ++row)
                {
                    if (memory->damage_actions[row] == action)
                        ++count;
                }
                if (count >= 2)
                {
                    if ((sint16)timers->parameter_boost_ticks <= 0)
                        actor_ai_apply_parameters(state, 0, 9, 0xFFFFFFFF);
                    timers->parameter_boost_ticks = (uint16)600;
                    memory->repeated_damage = (uint16)1;
                }
                memory->damage_actions[memory->history_next] = action;
                memory->history_next = (uint16)((memory->history_next + 1) & 7);
            }
        }
    }
    memory->prev_health = (health_state->cur);
    if (actor_combat[(uint32)(actor_ref - actor_identity)].contact_pending && !match_control.demo_active)
    {
        timers->movement_limit_ticks = (uint16)40;
        first = tuning->decision_values[7];
        timers->action_hold_ticks = (uint16)0xFFFF;
        threshold = (sint16)tuning->decision_values[8];
        status->movement_mode = (uint16)0;
        timers->movement_hold_ticks = (uint16)0;
        first += 10;
        tuning->decision_values[7] = (uint16)first;
        second = tuning->decision_values[9];
        counter = (sint16)tuning->decision_values[7];
        second += 10;
        tuning->decision_values[9] = (uint16)second;
        third = tuning->decision_values[8];
        if (threshold < counter)
            first = third;
        second = tuning->decision_values[9];
        counter = (sint16)tuning->decision_values[9];
        threshold = (sint16)tuning->decision_values[10];
        tuning->decision_values[7] = (uint16)first;
        third = tuning->decision_values[10];
        if (threshold < counter)
            second = third;
        counter = (sint16)status->opponent_attack_cycles;
        tuning->decision_values[9] = (uint16)second;
        if (counter > 0)
        {
            first = tuning->decision_values[14];
            threshold = (sint16)tuning->decision_values[15];
            first += 40;
            tuning->decision_values[14] = (uint16)first;
            second = tuning->decision_values[12];
            counter = (sint16)tuning->decision_values[14];
            second += 20;
            tuning->decision_values[12] = (uint16)second;
            third = tuning->decision_values[15];
            if (threshold < counter)
                first = third;
            second = tuning->decision_values[12];
            counter = (sint16)tuning->decision_values[12];
            threshold = (sint16)tuning->decision_values[13];
            tuning->decision_values[14] = (uint16)first;
            third = tuning->decision_values[13];
            if (threshold < counter)
                second = third;
            tuning->decision_values[12] = (uint16)second;
        }
    }
    first = commands->held_input;
    second = commands->prev_input;
    second = first & (first ^ second);
    *pressed_output = second;
    commands->prev_input = (uint16)first;
    *held_output = first;
    return second;
}

uint32 actor_ai_assign_pads(void)
{
    sint32 owners[3];
    sint32 opponents[3];
    uint32 active;
    uint32 row;
    FUNCTION_MARKER(0x80059654, "SLUS_004.02");
    active = match_control.demo_active != 0;
    if (!active)
        active = match_control.session.mode == 8;
    actor_ai_scheduler.stagger_updates = active;
    actor_ai_scheduler.attack_hold[1] = 0xFFFFFFFF;
    actor_ai_scheduler.attack_hold[0] = 0xFFFFFFFF;
    actor_ai_scheduler.input_hold[1] = 0xFFFFFFFF;
    actor_ai_scheduler.input_hold[0] = 0xFFFFFFFF;
    if (match_control.session.mode != 8)
    {
        owners[0] = 0;
        owners[1] = 1;
        owners[2] = -1;
        opponents[0] = 1;
        opponents[1] = 0;
        opponents[2] = -1;
    }
    else
    {
        uint32 pad = match_control.input_mask;
        if (pad == 1)
        {
            owners[0] = -1;
            owners[1] = 0;
            owners[2] = 1;
            opponents[0] = -1;
            opponents[1] = 0;
            opponents[2] = 0;
        }
        else if (pad == 2)
        {
            owners[0] = 0;
            owners[1] = -1;
            owners[2] = 1;
            opponents[0] = 1;
            opponents[1] = -1;
            opponents[2] = 1;
        }
        else
        {
            return 2;
        }
    }
    for (row = 0; row < 3; ++row)
    {
        actor_routing[row].ai_owner = (uint8)owners[row];
        actor_routing[row].opponent_slot = (uint8)opponents[row];
        if (owners[row] >= 0)
        {
            uint32 owner = owners[row];
            ACTOR_AI_STATE *state = &actor_ai_states[owner];
            ACTOR_AI_COMMAND_STATE *commands = &state->commands;
            const ACTOR_IDENTITY *opponent = &actor_identity[(uint32)opponents[row]];
            ACTOR_MOTION_SECTION_VIEW resource;
            commands->frame_phase = ((uint16)owner);
            state->owner = (uint16)owner;
            commands->opponent = opponent;
            actor_ai_context.actor = &actor_identity[row];
            actor_ai_context.opponent = &actor_identity[(uint32)opponents[row]];
            resource = actor_motion_get_table(owner);
            commands->animation_table = resource;
            resource = actor_motion_get_table(owner);
            commands->prev_input = (uint16)0;
            commands->held_input = (uint16)0;
            actor_ai_reset_actor(&actor_identity[row], 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF);
        }
    }
    return 0;
}

static uint32 actor_ai_mark_general_candidates(ACTOR_AI_STATE *state)
{
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    ACTOR_AI_OBSERVATION *observation;
    sint32 count;
    sint32 idx;
    uint32 sel = 0;
    ACTOR_AI_CANDIDATE *entry;
    uint32 flags;
    uint32 attributes;
    uint32 kind;
    uint32 high;
    uint32 selector;
    uint32 mask;
    uint32 eligible;
    uint32 total;
    FUNCTION_MARKER(0x800572A4, "SLUS_004.02");
    observation = &state->observation;
    count = (sint16)commands->candidate_count;
    if (count <= 0)
        return 0;
    for (idx = 0; idx < count; ++idx)
    {
        entry = &actor_ai_candidates[(uint32)idx];
        if ((sint16)entry->flags)
            continue;
        const ACTOR_ANIMATION_RECORD *action = actor_motion_animation_rec(&entry->animation);
        flags = animation_record_field(action, action_flags);
        kind = animation_record_field(action, secondary_kind);
        attributes = animation_record_field(action, action_attributes);
        eligible = 0;
        if (!kind || (flags & 0x80000) || (attributes & 0x200000))
        {
            if (entry->command->input == 0xC001 || (flags & 0x80000))
            {
                eligible = 1;
            }
            else if (animation_record_field(action, attack_first_frame) && !(attributes & 0x400000) && !(flags & 0x20000))
            {
                high = animation_record_field(action, action_attributes);
                selector = observation->own_distance_band;
                high &= 0xFFFF0000;
                if (!(high & 0x1C0000))
                    high |= 0xC0000;
                mask = actor_ai_distance_masks[0][selector];
                eligible = (high & mask) != 0 || (flags & 0x10000) != 0;
            }
        }
        if (eligible)
        {
            entry->flags = (uint16)1;
            ++sel;
        }
    }
    total = commands->eligible_count;
    commands->eligible_count = ((uint16)(total + sel));
    return sel;
}

static uint32 actor_ai_mark_regular_candidates(ACTOR_AI_STATE *state)
{
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    ACTOR_AI_OBSERVATION *observation;
    sint32 count;
    sint32 idx;
    uint32 sel = 0;
    ACTOR_AI_CANDIDATE *entry;
    uint32 flags;
    uint32 attributes;
    uint32 kind;
    uint32 high;
    uint32 selector;
    uint32 mask;
    uint32 eligible;
    uint32 total;
    FUNCTION_MARKER(0x800573F4, "SLUS_004.02");
    observation = &state->observation;
    count = (sint16)commands->candidate_count;
    if (count <= 0)
        return 0;
    for (idx = 0; idx < count; ++idx)
    {
        entry = &actor_ai_candidates[(uint32)idx];
        if ((sint16)entry->flags)
            continue;
        const ACTOR_ANIMATION_RECORD *action = actor_motion_animation_rec(&entry->animation);
        flags = animation_record_field(action, action_flags);
        kind = animation_record_field(action, secondary_kind);
        attributes = animation_record_field(action, action_attributes);
        eligible = 0;
        if (!kind || (flags & 0x80000) || (attributes & 0x200000))
        {
            if (animation_record_field(action, attack_first_frame) && (attributes & 0xFFFF) != 0x412 && (attributes & 0xFFFF) != 0x706 && !(attributes & 0x400000) && !(flags & 0x20000))
            {
                high = animation_record_field(action, action_attributes);
                selector = observation->own_distance_band;
                high &= 0xFFFF0000;
                if (!(high & 0x1C0000))
                    high |= 0xC0000;
                mask = actor_ai_distance_masks[0][selector];
                eligible = (high & mask) != 0 || (flags & 0x10000) != 0;
            }
        }
        if (eligible)
        {
            entry->flags = (uint16)1;
            ++sel;
        }
    }
    total = commands->eligible_count;
    commands->eligible_count = ((uint16)(total + sel));
    return sel;
}

static uint32 actor_ai_mark_short_candidates(ACTOR_AI_STATE *state)
{
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    ACTOR_AI_OBSERVATION *observation;
    sint32 count, idx, len;
    uint32 flags, kind, attributes, required, category, total, sel = 0;
    ACTOR_AI_CANDIDATE *entry;
    FUNCTION_MARKER(0x80057538, "SLUS_004.02");
    observation = &state->observation;
    count = (sint16)commands->candidate_count;
    if (count <= 0)
        return 0;
    for (idx = 0; idx < count; ++idx)
    {
        entry = &actor_ai_candidates[(uint32)idx];
        if ((sint16)entry->flags)
            continue;
        const ACTOR_ANIMATION_RECORD *action = actor_motion_animation_rec(&entry->animation);
        len = animation_record_field(action, command_delay);
        flags = animation_record_field(action, action_flags);
        if (len <= 0)
            continue;
        kind = animation_record_field(action, attack_first_frame);
        if (!kind || animation_record_field(action, secondary_kind))
            continue;
        attributes = animation_record_field(action, action_attributes);
        if ((attributes & 0x400000) || kind >= 14 || (flags & 0x20000))
            continue;
        required = attributes & 0xFFFF0000;
        category = observation->own_distance_band;
        if (!(required & 0x1C0000))
            required |= 0xC0000;
        if ((required & actor_ai_distance_masks[0][category]) || (flags & 0x10000))
        {
            entry->flags = (uint16)1;
            ++sel;
        }
    }
    total = commands->eligible_count;
    commands->eligible_count = (uint16)(total + sel);
    return sel;
}

static uint32 actor_ai_mark_attack_categories(ACTOR_AI_STATE *state)
{
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    ACTOR_AI_OBSERVATION *observation;
    sint32 count, i;
    uint32 flags, attributes, mask, category, selection, kind, sel;
    ACTOR_AI_CANDIDATE *entry;
    FUNCTION_MARKER(0x8005766C, "SLUS_004.02");
    observation = &state->observation;
    count = (sint16)commands->candidate_count;
    sel = 0;
    if (count <= 0)
        return 0;
    entry = actor_ai_candidates;
    for (i = 0; i < count; ++i, ++entry)
    {
        if ((sint16)entry->flags != 0)
            continue;
        const ACTOR_ANIMATION_RECORD *action = actor_motion_animation_rec(&entry->animation);
        flags = animation_record_field(action, action_flags);
        attributes = animation_record_field(action, action_attributes);
        if (flags & 0x20000)
            continue;
        if (animation_record_field(action, attack_first_frame) == 0)
            continue;
        if (attributes & 0x400000)
            continue;
        if (animation_record_field(action, secondary_kind) != 0)
            continue;
        if (animation_record_field(action, command_delay) < 0)
            continue;
        mask = attributes & 0xFFFF0000;
        category = observation->own_distance_band;
        if ((mask & 0x1C0000) == 0)
            mask |= 0xC0000;
        if ((mask & actor_ai_distance_masks[0][category]) == 0)
            continue;
        selection = observation->opponent_animation_properties;
        kind = attributes & 0xFFFF;
        if (selection & 2)
        {
            if (kind == 0x412)
                continue;
        }
        else if (selection & 1)
        {
            if (kind == 0x412 || kind == 0x10F)
                continue;
        }
        else if (selection & 4)
        {
            if (kind == 0x412 || kind == 0x217)
                continue;
        }
        entry->flags = (uint16)1;
        sel += 1;
    }
    commands->eligible_count = (uint16)(commands->eligible_count + sel);
    return sel;
}

static uint32 actor_ai_mark_input_candidates(ACTOR_AI_STATE *state)
{
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    ACTOR_AI_OBSERVATION *observation;
    sint32 count, row;
    uint32 added = 0, attributes, flags, mask, category, input, accepted;
    ACTOR_AI_CANDIDATE *entry;
    FUNCTION_MARKER(0x800577DC, "SLUS_004.02");
    observation = &state->observation;
    count = (sint16)commands->candidate_count;
    if (count <= 0)
        return 0;
    entry = actor_ai_candidates;
    for (row = 0; row < count; ++row, ++entry)
    {
        if ((sint16)entry->flags)
            continue;
        const ACTOR_ANIMATION_RECORD *action = actor_motion_animation_rec(&entry->animation);
        if (!animation_record_field(action, attack_first_frame))
            continue;
        if (animation_record_field(action, secondary_kind))
            continue;
        attributes = animation_record_field(action, action_attributes);
        if (attributes & 0x400000)
            continue;
        if (animation_record_field(action, action_flags) & 0x20000)
            continue;
        mask = attributes & 0xFFFF0000;
        category = observation->own_distance_band;
        if (!(mask & 0x1C0000))
            mask |= 0xC0000;
        flags = actor_ai_distance_masks[0][category];
        if (!(flags & mask))
            continue;
        input = observation->opponent_animation_properties;
        flags = attributes & 0xFFFF;
        if ((input & 0xFFFF) == 0x4C02)
            accepted = 1;
        else if (input & 0x400)
            accepted = flags == 0x412 || flags == 0x217 || flags == 0x31F;
        else if (input & 4)
            accepted = flags == 0x10F || flags == 0x51F;
        else if (input & 1)
            accepted = flags == 0x217 || flags == 0x10F;
        else if (input & 2)
            accepted = flags == 0x10F || flags == 0x217 || flags == 0x412;
        else
            accepted = 0;
        if (accepted)
        {
            entry->flags = (uint16)1;
            ++added;
        }
    }
    flags = commands->eligible_count;
    commands->eligible_count = ((uint16)(flags + added));
    return added;
}

static uint32 actor_ai_mark_input_attacks(ACTOR_AI_STATE *state)
{
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    ACTOR_AI_OBSERVATION *observation;
    sint32 count, row;
    uint32 attributes, kind, mask, category, input, accepted, sel;
    ACTOR_AI_CANDIDATE *entry;
    FUNCTION_MARKER(0x800579A0, "SLUS_004.02");
    observation = &state->observation;
    count = (sint16)commands->candidate_count;
    sel = 0;
    if (count <= 0)
        return 0;
    entry = actor_ai_candidates;
    for (row = 0; row < count; ++row, ++entry)
    {
        if ((sint16)entry->flags != 0)
            continue;
        const ACTOR_ANIMATION_RECORD *action = actor_motion_animation_rec(&entry->animation);
        if (animation_record_field(action, attack_first_frame) == 0)
            continue;
        if (animation_record_field(action, secondary_kind) != 0)
            continue;
        attributes = animation_record_field(action, action_attributes);
        kind = attributes & 0xFFFF;
        if (kind == 0x412 || (attributes & 0x400000))
            continue;
        if (animation_record_field(action, action_flags) & 0x20000)
            continue;
        mask = attributes & 0xFFFF0000;
        category = observation->own_distance_band;
        if ((mask & 0x1C0000) == 0)
            mask |= 0xC0000;
        if ((mask & actor_ai_distance_masks[0][category]) == 0)
            continue;
        input = observation->opponent_animation_properties;
        if ((input & 0xFFFF) == 0x4C02)
            accepted = 1;
        else if (input & 0x400)
            accepted = kind == 0x217 || kind == 0x31F;
        else if (input & 4)
            accepted = kind == 0x10F || kind == 0x51F;
        else if (input & 1)
            accepted = kind == 0x217 || kind == 0x10F;
        else if (input & 2)
            accepted = kind == 0x10F || kind == 0x217 || kind == 0x412;
        else
            accepted = 0;
        if (accepted)
        {
            entry->flags = (uint16)1;
            sel += 1;
        }
    }
    commands->eligible_count = (uint16)(commands->eligible_count + sel);
    return sel;
}

static uint32 actor_ai_mark_simple_commands(ACTOR_AI_STATE *state)
{
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    ACTOR_AI_OBSERVATION *observation;
    sint32 count;
    sint32 idx;
    uint32 sel = 0;
    ACTOR_AI_CANDIDATE *entry;
    uint32 attributes;
    uint32 high;
    uint32 selector;
    uint32 mask;
    uint32 total;
    FUNCTION_MARKER(0x80057B60, "SLUS_004.02");
    observation = &state->observation;
    count = (sint16)commands->candidate_count;
    if (count <= 0)
        return 0;
    for (idx = 0; idx < count; ++idx)
    {
        entry = &actor_ai_candidates[(uint32)idx];
        if ((sint16)entry->flags)
            continue;
        const ACTOR_ANIMATION_RECORD *action = actor_motion_animation_rec(&entry->animation);
        if (!animation_record_field(action, attack_first_frame))
            continue;
        if (entry->command->input & 0x3FE0)
            continue;
        if (animation_record_field(action, action_flags) & 0x20000)
            continue;
        if (animation_record_field(action, command_delay) < 0)
            continue;
        attributes = animation_record_field(action, action_attributes);
        if (attributes & 0x400000)
            continue;
        if (animation_record_field(action, secondary_kind))
            continue;
        high = attributes & 0xFFFF0000;
        selector = observation->own_distance_band;
        if (!(high & 0x1C0000))
            high |= 0xC0000;
        mask = actor_ai_distance_masks[0][selector];
        if (high & mask)
        {
            entry->flags = (uint16)1;
            ++sel;
        }
    }
    total = commands->eligible_count;
    commands->eligible_count = ((uint16)(total + sel));
    return sel;
}

static uint32 actor_ai_mark_fast_candidates(ACTOR_AI_STATE *state)
{
    ACTOR_AI_STATUS *status = &state->status;
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    ACTOR_AI_OBSERVATION *observation;
    sint32 count, idx;
    uint32 attributes, kind, required, category, total, sel = 0;
    ACTOR_AI_CANDIDATE *entry;
    FUNCTION_MARKER(0x80057D58, "SLUS_004.02");
    observation = &state->observation;
    count = (sint16)commands->candidate_count;
    if (count <= 0)
        return 0;
    for (idx = 0; idx < count; ++idx)
    {
        entry = &actor_ai_candidates[(uint32)idx];
        if ((sint16)entry->flags)
            continue;
        const ACTOR_ANIMATION_RECORD *action = actor_motion_animation_rec(&entry->animation);
        attributes = animation_record_field(action, action_attributes);
        kind = animation_record_field(action, attack_first_frame);
        if ((attributes & 0x400000) || animation_record_field(action, command_delay) <= 0 || !kind)
            continue;
        if (animation_record_field(action, secondary_kind) && !(animation_record_field(action, action_flags) & 0x80000))
            continue;
        if ((sint32)kind >= (sint16)status->opponent_attack_start_delta)
            continue;
        if (animation_record_field(action, action_flags) & 0x20000)
            continue;
        required = attributes & 0xFFFF0000;
        category = observation->own_distance_band;
        if (!(required & 0x1C0000))
            required |= 0xC0000;
        if (required & actor_ai_distance_masks[0][category])
        {
            entry->flags = (uint16)1;
            ++sel;
        }
    }
    total = commands->eligible_count;
    commands->eligible_count = (uint16)(total + sel);
    return sel;
}

static uint32 actor_ai_mark_fast_attacks(ACTOR_AI_STATE *state)
{
    ACTOR_AI_STATUS *status = &state->status;
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    ACTOR_AI_OBSERVATION *observation;
    sint32 count, idx;
    uint32 attributes, required, kind, sel = 0, total;
    ACTOR_AI_CANDIDATE *entry;
    FUNCTION_MARKER(0x80057E94, "SLUS_004.02");
    observation = &state->observation;
    count = (sint16)commands->candidate_count;
    if (count <= 0)
        return 0;
    for (idx = 0; idx < count; ++idx)
    {
        entry = &actor_ai_candidates[(uint32)idx];
        if ((sint16)entry->flags)
            continue;
        const ACTOR_ANIMATION_RECORD *action = actor_motion_animation_rec(&entry->animation);
        attributes = animation_record_field(action, action_attributes);
        kind = animation_record_field(action, attack_first_frame);
        if ((attributes & 0x400000) || animation_record_field(action, command_delay) <= 0 || !kind)
            continue;
        if ((sint32)kind >= (sint16)status->opponent_attack_start_delta || (attributes & 0xFFFF) == 0x412)
            continue;
        if (animation_record_field(action, action_flags) & 0x20000)
            continue;
        required = attributes & 0xFFFF0000;
        kind = observation->own_distance_band;
        if (!(required & 0x1C0000))
            required |= 0xC0000;
        if (required & actor_ai_distance_masks[0][kind])
        {
            entry->flags = (uint16)1;
            ++sel;
        }
    }
    total = commands->eligible_count;
    commands->eligible_count = (uint16)(total + sel);
    return sel;
}

static uint32 actor_ai_mark_continuations(ACTOR_AI_STATE *state)
{
    ACTOR_AI_STATUS *status = &state->status;
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    ACTOR_AI_OBSERVATION *observation;
    uint32 total = 0;
    uint32 sel = 0;
    uint32 code;
    uint32 selection_kind;
    uint32 continuation;
    uint32 finish_mode;
    ACTOR_AI_CANDIDATE *entry;
    uint32 idx;
    sint32 count;
    FUNCTION_MARKER(0x80057FB8, "SLUS_004.02");
    observation = &state->observation;
    if ((sint32)observation->actor_distance >= 2951)
        return 0;
    if ((sint16)status->opponent_special_attack)
    {
        code = observation->opponent_animation_kind;
        if (code == 535)
            goto active_extra;
        selection_kind = 0;
        continuation = 0;
    }
    else
    {
        if (!(sint16)status->opponent_attacking)
            goto final_filter;
        code = observation->opponent_animation_kind;
        switch (code)
        {
            case 271:
                selection_kind = 2;
                continuation = 3;
                break;
            case 535:
                selection_kind = 1;
                continuation = 1;
                break;
            case 799:
                selection_kind = 3;
                continuation = 1;
                break;
            case 1042:
                code = (uint16)actor_motion.playback[(uint32)(actor_ai_context.actor - actor_identity)].properties;
                if (code == 0x2021 || code == 0x2829)
                {
                    selection_kind = 0;
                    continuation = 1;
                }
                else
                {
                    selection_kind = 1;
                    continuation = 2;
                }
                break;
            case 1798:
                selection_kind = 0;
                continuation = 3;
                break;
            default:
                goto final_filter;
        }
    }
    count = (sint16)commands->candidate_count;
    for (idx = 0; (sint32)idx < count; ++idx)
    {
        uint32 accept = 0;
        entry = &actor_ai_candidates[idx];
        if (!(sint16)entry->flags)
        {
            if (selection_kind == 0)
            {
                const ACTOR_ANIMATION_RECORD *animation = actor_motion_animation_rec(&entry->animation);
                uint32 flags = animation_record_field(animation, action_flags);
                uint32 frame = animation_record_field(animation, attack_first_frame);
                accept = (flags & 1) && frame == 0;
            }
            else if (selection_kind == 1)
            {
                uint32 opcode = entry->command->input;
                const ACTOR_ANIMATION_RECORD *animation = actor_motion_animation_rec(&entry->animation);
                uint32 flags = animation_record_field(animation, action_flags);
                accept = opcode != 0xC002 && (flags & 65535) == 0x1052;
            }
            else if (selection_kind == 2)
            {
                const ACTOR_ANIMATION_RECORD *animation = actor_motion_animation_rec(&entry->animation);
                accept = (uint16)animation_record_field(animation, action_flags) == 0x2829;
            }
            else
            {
                uint32 opcode = entry->command->input;
                if (opcode != 0xC002)
                {
                    const ACTOR_ANIMATION_RECORD *animation = actor_motion_animation_rec(&entry->animation);
                    uint32 flags = animation_record_field(animation, action_flags);
                    accept = !(flags & 256) && ((flags & 65535) == 0x1052 || (flags & 65535) == 0x2829);
                }
            }
            if (accept)
            {
                entry->flags = (uint16)1;
                ++sel;
            }
        }
    }
    if (count > 0)
    {
        uint32 accumulated = commands->eligible_count;
        total = sel;
        commands->eligible_count = (uint16)(accumulated + total);
    }
    if (continuation == 0)
        goto active_extra;
    if (continuation == 1)
        goto final_filter;
    if (continuation == 2)
    {
        uint32 seed = ai_random_seed;
        uint32 random = seed & 4095;
        ai_random_seed = seed * 5 + 3;
        if (random % 50 == 0)
        {
            sel = 0;
            count = (sint16)commands->candidate_count;
            for (idx = 0; (sint32)idx < count; ++idx)
            {
                entry = &actor_ai_candidates[idx];
                if (!(sint16)entry->flags)
                {
                    const ACTOR_ANIMATION_RECORD *animation = actor_motion_animation_rec(&entry->animation);
                    uint32 flags = animation_record_field(animation, action_flags);
                    uint32 frame = animation_record_field(animation, attack_first_frame);
                    if ((flags & 1) && !frame)
                    {
                        entry->flags = (uint16)1;
                        ++sel;
                    }
                }
            }
            if (count > 0)
                commands->eligible_count = (uint16)(commands->eligible_count + sel);
            total += sel;
        }
    }
    if ((sint32)observation->opponent_distance_band < 3)
        goto final_filter;
    finish_mode = 1;
    goto filter_commands;

active_extra:
    if ((sint32)observation->opponent_distance_band < 3)
        return total;
    finish_mode = 0;
    goto filter_commands;

final_filter:
    if ((sint32)observation->distance_delta >= -70 || (sint32)observation->opponent_distance_band >= 3)
        return total;
    finish_mode = 2;

filter_commands:
    sel = 0;
    count = (sint16)commands->candidate_count;
    for (idx = 0; (sint32)idx < count; ++idx)
    {
        sint32 status;
        uint32 opcode;
        entry = &actor_ai_candidates[idx];
        status = (sint16)entry->flags;
        opcode = entry->command->input;
        if (!status && opcode == 0xC002)
        {
            entry->flags = (uint16)1;
            ++sel;
        }
    }
    if (count > 0)
        commands->eligible_count = (uint16)(commands->eligible_count + sel);
    if (finish_mode == 2)
        return sel;
    total += sel;
    if (finish_mode == 1)
        goto final_filter;
    return total;
}

static uint32 actor_ai_mark_default_candidates(ACTOR_AI_STATE *state)
{
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    ACTOR_AI_OBSERVATION *observation;
    uint32 seed, random, category, code, sel;
    ACTOR_AI_CANDIDATE *entry;
    sint32 count, ordinal, flag;
    FUNCTION_MARKER(0x800587D8, "SLUS_004.02");
    observation = &state->observation;
    seed = ai_random_seed;
    random = (seed >> 1) & 0xFFF;
    ai_random_seed = seed * 5 + 3;
    category = observation->own_distance_band;
    sel = 0;
    if ((category == 2 && random < 32) || (category == 3 && random < 1024))
    {
        count = (sint16)commands->candidate_count;
        if (count > 0)
        {
            entry = actor_ai_candidates;
            for (ordinal = 1; ordinal <= count; ++ordinal, ++entry)
            {
                flag = (sint16)entry->flags;
                code = entry->command->input;
                if (flag == 0 && code == 0xC001)
                {
                    entry->flags = (uint16)1;
                    sel += 1;
                }
            }
            commands->eligible_count = (uint16)(commands->eligible_count + sel);
        }
    }
    if (observation->opponent_animation_properties & 1)
        return sel + actor_ai_mark_fast_attacks(state);
    return sel + actor_ai_mark_fast_candidates(state);
}

static uint32 actor_ai_set_command_timing(ACTOR_AI_STATE *state, const ACTOR_COMMAND_ROW *command)
{
    ACTOR_AI_STATUS *status = &state->status;
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    ACTOR_AI_TIMERS *timers;
    ACTOR_AI_TUNING *owner_tuning;
    ACTOR_AI_TUNING_PROFILE *tuning;
    const ACTOR_IDENTITY *actor;
    uint32 owner;
    uint32 action;
    uint32 idx;
    ACTOR_MOTION_SECTION_VIEW table;
    uint32 val;
    uint32 sequence;
    uint32 base;
    uint32 adjust;
    const ACTOR_AI_FORCE_TIMING *parameters;
    uint32 rec;
    uint32 side;
    sint32 prev;
    sint32 dir;
    FUNCTION_MARKER(0x80058958, "SLUS_004.02");
    timers = &state->timers;
    owner_tuning = &state->tuning;
    tuning = &owner_tuning->profiles[0];
    actor = actor_ai_context.actor;
    owner = actor_routing[(uint32)(actor - actor_identity)].ai_owner;
    idx = command->animation_key;
    table = actor_ai_states[owner].commands.animation_table;
    action = motion_animation_table_entry(table, idx);
    const ACTOR_ANIMATION_RECORD *action_rec = actor_motion_animation_view(&(ACTOR_ANIMATION_REFERENCE){{action}});
    if (animation_record_field(action_rec, action_attributes) & 0x400000)
    {
        val = status->sequence_phase;
        status->sequence_phase = ((uint16)(val + 1));
    }
    val = animation_record_field(action_rec, attack_first_frame);
    if (!val)
        return val;
    sequence = ai_random_seed;
    base = (sint16)tuning->command_delay;
    adjust = (sint16)tuning->delay_variation[sequence & 3];
    ai_random_seed = sequence * 5 + 3;
    commands->attack_cooldown = ((uint16)(base + adjust));
    if (match_control.session.mode == 8)
    {
        actor = actor_ai_context.actor;
        parameters = owner_tuning->force_timing;
        side = (uint32)(actor - actor_identity);
        rec = 2 - side;
        val = (sint16)parameters->attack_hold_ticks;
        prev = actor_ai_scheduler.input_hold[rec];
        actor_ai_scheduler.attack_hold[rec] = val;
        if (prev < 0)
        {
            parameters = owner_tuning->force_timing;
            val = (sint16)parameters->input_hold_ticks;
            actor_ai_scheduler.input_hold[rec] = val;
        }
    }
    dir = (sint16)timers->attack_followup_ticks;
    timers->attack_pressure_ticks = (uint16)0xFFFF;
    if (dir > 0)
        timers->attack_followup_ticks = (uint16)0xFFFF;
    status->movement_mode = (uint16)0;
    timers->movement_hold_ticks = (uint16)0;
    timers->movement_limit_ticks = (uint16)40;
    timers->action_hold_ticks = (uint16)0xFFFF;
    return 40;
}

static uint32 actor_ai_find_command(uint32 command, ACTOR_AI_STATE *context)
{
    ACTOR_AI_COMMAND_STATE *commands = &context->commands;
    const ACTOR_IDENTITY *actor, *opponent;
    ACTOR_ANIMATION_REFERENCE cur_animation;
    uint32 animation, outer, marker, flags, entry, count, row, phase, found = 0, idx, bank, candidate, type, accepted, val;
    sint32 wanted, frame;
    FUNCTION_MARKER(0x80058BE8, "SLUS_004.02");
    actor = actor_ai_context.actor;
    animation = actor_motion_animation_identity(&actor_motion.playback[(uint32)(actor - actor_identity)].animation);
    cur_animation = actor_motion.playback[(uint32)(actor - actor_identity)].animation;
    outer = animation_record_field(actor_motion_animation_rec(&cur_animation), commands);
    opponent = actor_ai_context.opponent;
    marker = actor_input_command_opcode(cur_animation, outer);
    flags = commands->condition_flags;
    entry = outer;
    wanted = (sint16)command;
    for (phase = 0; phase < 2; ++phase)
    {
        while (marker != 0xC000)
        {
            count = 1;
            if (marker == 0xC00C)
            {
                const ACTOR_COMMAND_ROW *expansion = actor_input_command_row(cur_animation, outer);
                idx = expansion->animation_key;
                count = expansion->expansion_count;
                entry = 0x80017C78 + idx * 12;
            }
            else
            {
                entry = outer;
            }
            for (row = 0; row < count; ++row, entry += 12)
            {
                const ACTOR_COMMAND_ROW *command_row = actor_input_command_row(cur_animation, entry);
                if ((sint32)command_row->animation_key != wanted)
                    continue;
                if (phase && command_row->first_frame != 1)
                    continue;
                frame = (sint16)actor_motion.playback[(uint32)(actor - actor_identity)].frame;
                val = command_row->first_frame;
                if (frame < (sint32)val)
                    continue;
                val = command_row->last_frame;
                if ((sint32)val < frame)
                    continue;
                type = command_row->character_filter;
                if (!type)
                    accepted = 1;
                else if (type < 24)
                    accepted = (sint16)actor_identity[(uint32)(actor - actor_identity)].motion_character == (sint32)type - 1;
                else if (type < 47)
                    accepted = (sint16)actor_identity[(uint32)(actor - actor_identity)].motion_character != (sint32)type - 24;
                else if (type < 70)
                    accepted = (sint16)actor_identity[(uint32)(opponent - actor_identity)].motion_character == (sint32)type - 47;
                else if (type < 93)
                    accepted = (sint16)actor_identity[(uint32)(actor - actor_identity)].character == (sint32)type - 70;
                else if (type < 116)
                    accepted = (sint16)actor_identity[(uint32)(actor - actor_identity)].character != (sint32)type - 93;
                else
                    accepted = 0;
                if (!accepted)
                    continue;
                type = command_row->predicate;
                switch (type)
                {
                    case 0:
                        accepted = 1;
                        break;
                    case 0x24:
                        accepted = flags & 1;
                        break;
                    case 0x25:
                        accepted = flags & 2;
                        break;
                    case 0x26:
                        accepted = flags & 4;
                        break;
                    case 0x30:
                        accepted = flags & 8;
                        break;
                    case 0x27:
                        accepted = flags & 16;
                        break;
                    default:
                        accepted = actor_input_test_command(command_row, actor, opponent);
                        break;
                }
                if (accepted)
                {
                    found = 1;
                    break;
                }
            }
            outer += 12;
            marker = actor_input_command_opcode(cur_animation, outer);
        }
        if (phase || found)
            return found;
        bank = actor_routing[(uint32)(actor - actor_identity)].ai_owner;
        const ACTOR_COMMAND_ROW *continuation = actor_input_command_row(cur_animation, entry);
        idx = continuation->animation_key;
        ACTOR_MOTION_SECTION_VIEW table = actor_ai_states[bank].commands.animation_table;
        candidate = motion_animation_table_entry(table, idx);
        animation = actor_motion_animation_identity(&actor_motion.playback[(uint32)(actor - actor_identity)].animation);
        if (candidate == animation)
            return 0;
        val = continuation->first_frame;
        frame = (sint16)actor_motion.playback[(uint32)(actor - actor_identity)].frame;
        if (frame < (sint32)val)
            return 0;
        if ((sint32)continuation->last_frame < frame)
            return 0;
        const ACTOR_ANIMATION_RECORD_WIRE *candidate_wire = animation_resource_rec_view(animation_resource_payload_input(&cur_animation, candidate));
        outer = candidate_wire ? candidate_wire->commands : (uint32)animation_record_field(actor_motion_animation_view(&(ACTOR_ANIMATION_REFERENCE){{candidate}}), commands);
        marker = actor_input_command_opcode(cur_animation, outer);
    }
    return found;
}

uint32 actor_ai_character4_opponent_policy(ACTOR_AI_STATE *state)
{
    ACTOR_AI_STATUS *status = &state->status;
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    ACTOR_AI_TIMERS *timers;
    ACTOR_AI_OBSERVATION *observation;
    const ACTOR_IDENTITY *opponent, *actor;
    uint32 distance, frame_bits, code_bits, heading_bits, choice;
    const ACTOR_ANIMATION_RECORD *animation;
    sint32 age, code, frame, heading, level;
    FUNCTION_MARKER(0x80061B88, "SLUS_004.02");
    timers = &state->timers;
    observation = &state->observation;
    opponent = actor_ai_context.opponent;
    distance = observation->actor_distance;
    age = (sint16)status->opponent_attack_start_delta;
    frame_bits = actor_motion.playback[(uint32)(opponent - actor_identity)].frame;
    code = (sint16)actor_motion.control[(uint32)(opponent - actor_identity)].action;
    actor = actor_ai_context.actor;
    code_bits = actor_motion.control[(uint32)(opponent - actor_identity)].action;
    heading_bits = actor_transform[(uint32)(actor - actor_identity)].facing[1].mag;
    frame = (sint16)frame_bits;
    heading = (sint16)heading_bits;
    if (code == 0x16F)
    {
        if ((sint32)observation->opponent_distance_band < 3)
            commands->attack_cooldown = (uint16)(-1);
        return 0xFFFFFFFF;
    }
    if (code == 0x456)
    {
        if ((sint32)observation->opponent_distance_band >= 3)
            return 0x2000;
        timers->reaction_gate_ticks = (uint16)4;
        actor_ai_set_rejection_filter(state);
        commands->attack_cooldown = (uint16)(-1);
        return 0xFFFFFFFF;
    }
    if (code_bits - 0x459 < 3)
    {
        level = observation->own_distance_band;
        if (level <= 0)
        {
            animation = actor_motion_animation_rec(&actor_motion.playback[(uint32)(opponent - actor_identity)].animation);
            if (frame >= animation_record_field(animation, attack_first_frame) && animation_record_field(animation, attack_last_frame) >= frame)
                return 0;
            actor_ai_set_rejection_filter(state);
            commands->attack_cooldown = (uint16)(-1);
            timers->reaction_gate_ticks = (uint16)4;
            return 0xFFFFFFFE;
        }
        if ((uint32)actor_transform[(uint32)(opponent - actor_identity)].facing[0].mag - 0x2000 < 0x4001)
        {
            level = observation->own_distance_band;
            timers->reaction_gate_ticks = (uint16)20;
            if (level < 2)
            {
                actor_ai_set_rejection_filter(state);
                commands->attack_cooldown = (uint16)(-1);
                return 0xFFFFFFFF;
            }
            return level > 1 ? 0x2000 : 0xFFFFFFFF;
        }
        if (level >= 3)
        {
            level = observation->own_distance_band;
            timers->reaction_gate_ticks = (uint16)10;
            return level > 2 ? 0x2000 : 0xFFFFFFFF;
        }
        if ((uint32)randPSX() & 7)
            return 0;
        if (observation->actor_animation_properties & 0x400001)
            return 0;
        actor_ai_choose_dir_sequence(state, 0xFFFFFFFF);
        return 0xFFFFFFFE;
    }
    if (code == 0x472)
        return 0xFFFFFFFF;
    if (code == 0x16A || code == 0x43A)
    {
        animation = actor_motion_animation_rec(&actor_motion.playback[(uint32)(opponent - actor_identity)].animation);
        if (animation_record_field(animation, attack_first_frame) && animation_record_field(animation, attack_last_frame) < frame)
        {
            commands->attack_cooldown = (uint16)(-1);
            return 0;
        }
        if (heading > 4096)
            return (sint32)observation->opponent_distance_band < 2 ? 0xFFFFFFFF : 0x2000;
        if ((sint32)observation->opponent_distance_band >= 3 && distance < 0xA8D)
        {
            actor_ai_load_default_sequence(state);
            return 0xFFFFFFFE;
        }
        if ((sint32)observation->opponent_distance_band < 2 && age >= 11)
            return 0xFFFFFFFF;
        if ((sint32)observation->opponent_distance_band >= 3 || age < 11)
            return 0;
        choice = (uint32)randPSX() & 1;
        actor_ai_choose_dir_sequence(state, choice);
        return 0xFFFFFFFE;
    }
    if (code != 0x458 && code != 0x49C && code != 0x49D && code != 0x49E)
        return 0xFFFFFFFF;
    if (heading >= 0x4000)
    {
        if ((sint32)observation->own_distance_band < 2)
            commands->attack_cooldown = (uint16)(-1);
        return 0xFFFFFFFF;
    }
    level = observation->own_distance_band;
    if (level < 2)
    {
        commands->attack_cooldown = (uint16)1;
        return 0;
    }
    if (level >= 3)
        return 0x2000;
    actor_ai_set_rejection_filter(state);
    commands->attack_cooldown = (uint16)(-1);
    return 0xFFFFFFFF;
}

uint32 actor_ai_character14_opponent_policy(ACTOR_AI_STATE *state)
{
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    ACTOR_AI_TIMERS *timers;
    ACTOR_AI_OBSERVATION *observation;
    const ACTOR_IDENTITY *opponent;
    const ACTOR_IDENTITY *actor;
    ACTOR_ANIMATION_REFERENCE animation;
    const ACTOR_ANIMATION_RECORD *rec;
    uint32 dir;
    uint32 flags;
    uint32 angle;
    sint32 code;
    sint32 frame;
    sint32 end;
    sint32 level;
    sint32 height;
    sint32 actor_height;
    sint32 opponent_height;
    int failed_dir_reads_actor;
    FUNCTION_MARKER(0x80061EF0, "SLUS_004.02");
    timers = &state->timers;
    observation = &state->observation;
    opponent = actor_ai_context.opponent;
    actor = actor_ai_context.actor;
    animation = actor_motion.playback[(uint32)(opponent - actor_identity)].animation;
    code = (sint16)actor_motion.control[(uint32)(opponent - actor_identity)].action;
    frame = (sint16)actor_motion.playback[(uint32)(opponent - actor_identity)].frame;
    if (code == 3556)
    {
        timers->reaction_gate_ticks = (uint16)8;
        if ((uint32)(frame - 9) < 5 && (sint32)observation->own_distance_band < 2 && !((uint32)randPSX() & 31))
        {
            actor_ai_set_rejection_filter(state);
            goto reset_cooldown;
        }
        rec = actor_motion_animation_rec(&animation);
        end = animation_record_field(rec, attack_first_frame);
        if (frame < end - 30)
        {
            level = observation->own_distance_band;
            if (level < 2)
                goto reset_cooldown;
            if (level < 3)
            {
                commands->attack_cooldown = (uint16)(commands->attack_cooldown - 4);
                return 0x2000;
            }
            actor = actor_ai_context.actor;
            height = (sint16)actor_transform[(uint32)(actor - actor_identity)].facing[0].mag;
            failed_dir_reads_actor = 0;
            goto choose_direction;
        }
        if (frame < end - 20)
        {
            actor = actor_ai_context.actor;
            height = (sint16)actor_transform[(uint32)(actor - actor_identity)].facing[0].mag;
            if (height >= 14336)
            {
                if ((sint32)observation->own_distance_band < 3)
                    return 0x2000;
                failed_dir_reads_actor = 0;
                goto choose_direction;
            }
            level = observation->own_distance_band;
            if (level < 3)
                return 0;
            if (level < 4)
                return 0x2000;
            goto random_guard;
        }
        end = animation_record_field(rec, attack_last_frame);
        if (frame < end)
        {
            actor = actor_ai_context.actor;
            height = (sint16)actor_transform[(uint32)(actor - actor_identity)].facing[0].mag;
            if (height >= 24576)
            {
                commands->attack_cooldown = (uint16)8;
                return 0x8000;
            }
            if (height >= 14336)
            {
                if ((sint32)observation->own_distance_band >= 2)
                    return 0x2000;
                commands->attack_cooldown = (uint16)8;
                return 0;
            }
            failed_dir_reads_actor = 1;
            goto choose_direction;
        }
        if (frame < end + 40)
        {
            if ((sint32)observation->own_distance_band < 2)
                goto reset_cooldown;
        }
        else if ((sint32)observation->own_distance_band < 3)
        {
            goto reset_cooldown;
        }
        goto random_guard;
    }
    if (code != 366)
        return 0xFFFFFFFF;
    timers->reaction_gate_ticks = (uint16)8;
    rec = actor_motion_animation_rec(&animation);
    if (frame < (sint32)animation_record_field(rec, attack_first_frame) - 8)
    {
        angle = actor_transform[(uint32)(actor - actor_identity)].facing[0].delta;
        actor_height = (sint16)actor_render_state.actor[(uint32)(actor - actor_identity)].scr.x;
        opponent_height = (sint16)actor_render_state.actor[(uint32)(opponent - actor_identity)].scr.x;
        dir = 0xFFFFFFFF;
        if (((angle + 8192) & 65535) < 16385 && !(animation_record_field(((const ACTOR_ANIMATION_RECORD *)actor_motion_animation_rec(&actor_motion.playback[(uint32)(actor - actor_identity)].animation)), action_flags) & 0x400000))
        {
            uint32 distance = observation->actor_distance;
            dir = actor_height < opponent_height;
            if (distance >= 7001)
                dir = 0xFFFFFFFF;
        }
        level = observation->own_distance_band;
        if (level <= 0)
            goto reset_cooldown;
        if (level < 3)
            return 0x2000;
        if (!((uint32)randPSX() & 7) && !(sint16)actor_transform[(uint32)(actor_ai_context.actor - actor_identity)].facing[0].quadrant && dir < 2)
        {
            actor_ai_choose_dir_sequence(state, dir);
            return 0xFFFFFFFE;
        }
        goto random_guard;
    }
    if (frame >= (sint32)animation_record_field(rec, attack_last_frame))
        return 0xFFFFFFFF;
    if (!(sint16)actor_transform[(uint32)(actor - actor_identity)].facing[0].quadrant)
    {
        if ((sint32)observation->actor_distance >= 7001)
            return 0;
        return 0x6000;
    }
    level = observation->own_distance_band;
    if (level < 2)
    {
        uint32 choice = (uint32)randPSX() & 3;
        return actor_ai_guard_choices[choice];
    }
    if (level < 3)
        return 0x6000;
    goto random_guard;

choose_direction:
    opponent = actor_ai_context.opponent;
    actor_height = (sint16)actor_render_state.actor[(uint32)(actor - actor_identity)].scr.x;
    opponent_height = (sint16)actor_render_state.actor[(uint32)(opponent - actor_identity)].scr.x;
    animation = actor_motion.playback[(uint32)(actor - actor_identity)].animation;
    rec = actor_motion_animation_rec(&animation);
    flags = animation_record_field(rec, action_flags);
    angle = actor_transform[(uint32)(actor - actor_identity)].facing[1].delta;
    if (!(flags & 0x400000) && observation->actor_distance < 7001)
    {
        dir = 0;
        if (angle - 257 >= 32511)
        {
            dir = 1;
            if (((angle + 32767) & 65535) >= 32510)
                goto direction_failed;
        }
        if (opponent_height < actor_height)
            dir = 1 - dir;
        actor_ai_choose_dir_sequence(state, dir);
        actor_ai_choose_dir_sequence(state, dir);
        return 0xFFFFFFFE;
    }
direction_failed:
    if (failed_dir_reads_actor)
        return (uint32)((sint16)actor_transform[(uint32)(actor_ai_context.actor - actor_identity)].facing[0].quadrant == 0) << 13;
    return 0x2000;

reset_cooldown:
    commands->attack_cooldown = (uint16)65535;
    return 0x2000;

random_guard:
    return (uint32)(((uint32)randPSX() & 7) == 0) << 13;
}

uint32 actor_ai_character3_policy(ACTOR_AI_STATE *state)
{
    ACTOR_AI_STATUS *status = &state->status;
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    ACTOR_AI_DECISION_MEMORY *memory;
    ACTOR_AI_OBSERVATION *observation;
    ACTOR_AI_TUNING_PROFILE *tuning;
    const ACTOR_IDENTITY *actor, *opponent;
    uint32 seed, eligible, random;
    sint32 threshold, cooldown, posture;
    FUNCTION_MARKER(0x8006251C, "SLUS_004.02");
    memory = &state->memory;
    observation = &state->observation;
    tuning = &state->tuning.profiles[0];
    seed = ai_random_seed;
    ai_random_seed = seed * 5 + 3;
    threshold = (sint16)tuning->decision_values[4];
    actor = actor_ai_context.actor;
    eligible = (sint32)(seed & 0xFFF) < threshold;
    cooldown = (sint16)commands->attack_cooldown;
    opponent = actor_ai_context.opponent;
    if (cooldown > 0 || !eligible)
        return 0xFFFFFFFF;
    if ((sint16)actor_identity[(uint32)(opponent - actor_identity)].motion_character != 19 && (observation->opponent_animation_properties & 2) && (sint32)observation->own_distance_band < 3 && !actor_combat[(uint32)(opponent - actor_identity)].airborne && !actor_combat[(uint32)(opponent - actor_identity)].reaction_locked && !animation_record_field(actor_motion_animation_rec(&actor_motion.playback[(uint32)(actor - actor_identity)].animation), attack_first_frame) && (sint16)status->opponent_attack_start_delta >= 9 && !(sint16)actor_transform[(uint32)(actor - actor_identity)].facing[0].quadrant && !(sint16)actor_transform[(uint32)(actor - actor_identity)].facing[1].quadrant && !((uint32)randPSX() & 7) && actor_ai_find_command(21, state))
    {
        random = (uint32)randPSX() & 0xFFF;
        actor_ai_load_input_sequence(state, actor_ai_special_input_words + 56 + (random % 3) * 7);
        memory->attack_pending = (uint16)1;
        return 0xFFFFFFFE;
    }
    if ((observation->opponent_animation_properties & 1) && (sint32)observation->own_distance_band < 2 && !actor_combat[(uint32)(actor_ai_context.opponent - actor_identity)].reaction_locked && !animation_record_field(actor_motion_animation_rec(&actor_motion.playback[(uint32)(actor - actor_identity)].animation), attack_first_frame) && (sint16)status->opponent_attack_start_delta >= 9 && !(sint16)actor_transform[(uint32)(actor - actor_identity)].facing[0].quadrant && !(sint16)actor_transform[(uint32)(actor - actor_identity)].facing[1].quadrant && actor_ai_has_attack_command(state))
    {
        random = (uint32)randPSX() & 1;
        actor_ai_load_input_sequence(state, actor_ai_special_input_words + 42 + random * 7);
        return 0xFFFFFFFE;
    }
    if (!(sint16)status->opponent_blockable || (sint32)observation->own_distance_band >= 2)
        return 0xFFFFFFFF;
    posture = (sint16)actor_transform[(uint32)(actor - actor_identity)].facing[1].quadrant;
    if (posture && posture != 2)
        return 0xFFFFFFFF;
    if ((sint16)actor_transform[(uint32)(actor - actor_identity)].facing[0].quadrant || actor_combat[(uint32)(actor_ai_context.opponent - actor_identity)].reaction_locked || animation_record_field(actor_motion_animation_rec(&actor_motion.playback[(uint32)(actor - actor_identity)].animation), attack_first_frame) || (sint16)status->opponent_attack_start_delta < 9 || (sint16)status->opponent_character4_special || !actor_ai_has_attack_command(state))
        return 0xFFFFFFFF;
    random = (uint32)randPSX() & 1;
    actor_ai_load_input_sequence(state, actor_ai_special_input_words + 28 + random * 7);
    return 0xFFFFFFFE;
}

uint32 actor_ai_character0_opponent_policy(ACTOR_AI_STATE *object)
{
    ACTOR_AI_COMMAND_STATE *commands = &object->commands;
    ACTOR_AI_OBSERVATION *observation;
    const ACTOR_IDENTITY *context;
    uint32 frame;
    sint32 animation;
    FUNCTION_MARKER(0x800628C4, "SLUS_004.02");
    observation = &object->observation;
    context = actor_ai_context.opponent;
    frame = actor_motion.playback[(uint32)(context - actor_identity)].frame;
    animation = (sint16)actor_motion.control[(uint32)(context - actor_identity)].action;
    if (animation == 0x2C7 && (sint32)observation->opponent_distance_band < 3)
    {
        if ((sint16)frame >= 16)
            return 0x8000;
        commands->attack_cooldown = (uint16)0xFFFF;
    }
    return 0xFFFFFFFF;
}

uint32 actor_ai_character10_opponent_policy(ACTOR_AI_STATE *state)
{
    FUNCTION_MARKER(0x80062928, "SLUS_004.02");
    return 0xFFFFFFFF;
}

uint32 actor_ai_character13_opponent_policy(ACTOR_AI_STATE *state)
{
    FUNCTION_MARKER(0x80062930, "SLUS_004.02");
    return 0xFFFFFFFF;
}

uint32 actor_ai_character16_opponent_policy(ACTOR_AI_STATE *state)
{
    FUNCTION_MARKER(0x80062938, "SLUS_004.02");
    return 0xFFFFFFFF;
}

uint32 actor_ai_character19_opponent_policy(ACTOR_AI_STATE *state)
{
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    ACTOR_AI_OBSERVATION *observation;
    sint32 phase;

    FUNCTION_MARKER(0x80062940, "SLUS_004.02");
    observation = &state->observation;
    if ((sint16)actor_motion.control[(uint32)(actor_ai_context.opponent - actor_identity)].action != 0x137)
        return 0xFFFFFFFF;
    phase = (sint32)observation->opponent_distance_band;
    if (phase < 2)
    {
        commands->attack_cooldown = (uint16)(0xFFFF);
        return 0xFFFFFFFE;
    }
    return phase < 4 ? 0xFFFFFFFF : 0x8000;
}

uint32 actor_ai_character4_policy(ACTOR_AI_STATE *state)
{
    FUNCTION_MARKER(0x80062994, "SLUS_004.02");
    return 0xFFFFFFFF;
}

uint32 actor_ai_character6_policy(ACTOR_AI_STATE *object)
{
    ACTOR_AI_STATUS *status = &object->status;
    const ACTOR_IDENTITY *actor;
    uint32 frame;
    FUNCTION_MARKER(0x8006299C, "SLUS_004.02");
    actor = actor_ai_context.actor;
    if ((sint16)actor_motion.control[(uint32)(actor - actor_identity)].action != 0xDE3)
        return 0xFFFFFFFF;
    frame = actor_motion.playback[(uint32)(actor - actor_identity)].frame;
    if (frame - 13 < 5 && (sint16)status->opponent_attack_start_delta < 10)
        return 0xFFFFFFFF;
    return (randPSX() & 15) ? 0x2000 : 0xFFFFFFFF;
}

static uint32 actor_ai_call_policy(uint32 first, ACTOR_AI_STATE *state)
{
    ACTOR_AI_STATUS *status = &state->status;
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    ACTOR_AI_TIMERS *timers;
    ACTOR_AI_TUNING_PROFILE *tuning;
    uint32 random_val;
    ACTOR_AI_CALLBACK callback;
    uint32 result;
    FUNCTION_MARKER(0x800591DC, "SLUS_004.02");
    timers = &state->timers;
    tuning = &state->tuning.profiles[0];
    if ((sint16)timers->policy_hold_ticks >= 0)
        return 0;
    random_val = ai_random_seed;
    ai_random_seed = random_val * 5 + 3;
    if ((sint32)(random_val & 0xFFF) >= (sint16)tuning->decision_values[22])
        return 0;
    callback = first ? state->callbacks.actor : state->callbacks.opponent;
    if (!callback)
        return 0;
    result = callback(state);
    if (result == 0xFFFFFFFE)
        return 1;
    if (result == 0xFFFFFFFF)
        return 0;
    if (result == 0xFFFFFFFD)
    {
        if ((sint16)commands->eligible_count <= 0)
            return 0;
        return (sint32)actor_ai_select_candidate(state) >= 0;
    }
    if (result == 0x2000 || result == 0x8000)
    {
        timers->movement_hold_ticks = (uint16)16;
        status->movement_mode = (uint16)0;
        timers->movement_limit_ticks = (uint16)56;
    }
    commands->held_input = (uint16)result;
    return 1;
}

static uint32 actor_ai_set_rejection_filter(ACTOR_AI_STATE *object)
{
    FUNCTION_MARKER(0x80059394, "SLUS_004.02");
    object->callbacks.filter = actor_ai_reject_flagged_candidates;
    return 0x800613CC;
}

static uint32 actor_ai_reset_dir_timing(ACTOR_AI_STATE *object)
{
    ACTOR_AI_STATUS *status = &object->status;
    ACTOR_AI_TIMERS *timers;
    FUNCTION_MARKER(0x80056748, "SLUS_004.02");
    timers = &object->timers;
    timers->movement_limit_ticks = (uint16)40;
    status->movement_mode = (uint16)0;
    timers->movement_hold_ticks = (uint16)0;
    timers->action_hold_ticks = (uint16)0xFFFF;
    return 0xFFFFFFFF;
}

static uint32 actor_ai_reset_dir_and_choose_input(ACTOR_AI_STATE *object)
{
    ACTOR_AI_STATUS *status = &object->status;
    ACTOR_AI_COMMAND_STATE *commands = &object->commands;
    ACTOR_AI_TIMERS *timers;
    uint32 flags;
    FUNCTION_MARKER(0x800592FC, "SLUS_004.02");
    timers = &object->timers;
    timers->movement_limit_ticks = (uint16)40;
    flags = commands->frame_phase;
    status->movement_mode = (uint16)0;
    timers->movement_hold_ticks = (uint16)0;
    timers->action_hold_ticks = (uint16)0xFFFF;
    return ((flags & 1) == 0) << 13;
}

static uint32 actor_ai_decode_input_word(uint32 val)
{
    uint32 result = (val & 0x100) ? 128 : 0;
    FUNCTION_MARKER(0x800617DC, "SLUS_004.02");
    if (val & 0x200)
        result |= 16;
    if (val & 0x400)
        result |= 64;
    if (val & 0x800)
        result |= 32;
    return (result | actor_ai_input_directions[val & 15]) & 0xFFFF;
}

static uint32 actor_ai_load_input_sequence(ACTOR_AI_STATE *output, const uint16 *data)
{
    ACTOR_AI_COMMAND_STATE *commands = &output->commands;
    uint32 header;
    uint32 flags;
    uint32 val;
    FUNCTION_MARKER(0x8006183C, "SLUS_004.02");
    header = data[0];
    ++data;
    if ((sint16)data[0])
        commands->input_sequence = data;
    else
        commands->input_sequence = 0;
    flags = header & 0x100 ? 128 : 0;
    if (header & 0x200)
        flags |= 16;
    if (header & 0x400)
        flags |= 64;
    if (header & 0x800)
        flags |= 32;
    val = actor_ai_input_directions[header & 15] | flags;
    commands->held_input = ((uint16)val);
    return val;
}

static uint32 actor_ai_choose_dir_sequence(ACTOR_AI_STATE *output, uint32 selection)
{
    ACTOR_AI_COMMAND_STATE *commands = &output->commands;
    const ACTOR_IDENTITY *actor;
    const ACTOR_IDENTITY *opponent;
    uint32 dir;
    const uint16 *table;
    uint32 header;
    uint32 flags;
    uint32 val;
    sint32 first_height;
    sint32 second_height;
    FUNCTION_MARKER(0x80061A58, "SLUS_004.02");
    if (selection == 0xFFFFFFFF)
    {
        actor = actor_ai_context.actor;
        opponent = actor_ai_context.opponent;
        first_height = (sint16)actor_render_state.actor[(uint32)(actor - actor_identity)].scr.x;
        second_height = (sint16)actor_render_state.actor[(uint32)(opponent - actor_identity)].scr.x;
        dir = actor_transform[(uint32)(actor - actor_identity)].facing[1].delta;
        selection = 0;
        if (dir - 257 >= 0x7EFF)
        {
            selection = 1;
            if (((dir + 0x7FFF) & 0xFFFF) >= 0x7EFE)
                selection = ((uint32)randPSX() >> 4) & 1;
        }
        if (second_height < first_height)
            selection = 1 - selection;
    }
    table = actor_ai_special_input_words + selection * 12;
    header = table[0];
    if ((sint16)table[1])
        commands->input_sequence = table + 1;
    else
        commands->input_sequence = 0;
    flags = header & 0x100 ? 128 : 0;
    if (header & 0x200)
        flags |= 16;
    if (header & 0x400)
        flags |= 64;
    if (header & 0x800)
        flags |= 32;
    val = actor_ai_input_directions[header & 15] | flags;
    commands->held_input = ((uint16)val);
    return actor_ai_reset_dir_timing(output);
}

static uint32 actor_ai_set_command(ACTOR_AI_STATE *actor, uint32 command, ACTOR_ANIMATION_REFERENCE context)
{
    ACTOR_AI_COMMAND_STATE *commands = &actor->commands;
    uint32 category = command & 0xC000, present, flags, bits, result, row;
    const uint16 *sequence;
    FUNCTION_MARKER(0x800618C0, "SLUS_004.02");
    if (category)
    {
        sequence = actor_ai_find_input_command(command & 0xFFFF);
        if (!sequence || category != 0xC000)
            return 0;
        present = (sint32)(sint16)sequence[2];
        flags = sequence[1];
        commands->input_sequence = present ? sequence + 2 : 0;
        bits = (flags & 0x100) ? 128 : 0;
        if (flags & 0x200)
            bits |= 16;
        if (flags & 0x400)
            bits |= 64;
        if (flags & 0x800)
            bits |= 32;
        bits |= actor_ai_input_directions[flags & 15];
        commands->held_input = ((uint16)bits);
        result = 0xFFFFFFFF;
    }
    else
    {
        flags = (command >> 5) & 0x1FF;
        row = 9;
        do
        {
            if (actor_ai_command_priority[row - 1] & flags)
                break;
            --row;
        } while (row > 0);
        bits = actor_ai_command_directions[row];
        flags = 0;
        for (row = 0; row < 4; ++row)
        {
            if (command & 1)
                flags = (flags & 0xFFFF) | actor_ai_command_buttons[row];
            else
                flags &= 0xFFFF;
            command = (command & 0xFFFF) >> 1;
        }
        commands->held_input = ((uint16)(bits | flags));
        result = commands->held_input;
    }
    const ACTOR_ANIMATION_RECORD *animation = actor_motion_animation_identity(&context) ? actor_motion_animation_rec(&context) : NULL;
    commands->command_action_flags = animation ? (uint16)animation_record_field(animation, action_flags) : 0;
    commands->command_secondary_kind = animation ? animation_record_field(animation, secondary_kind) : 0;
    return result;
}

uint32 actor_ai_load_default_sequence(ACTOR_AI_STATE *object)
{
    FUNCTION_MARKER(0x800593A4, "SLUS_004.02");
    return actor_ai_load_input_sequence(object, actor_ai_input_words + 14);
}

static uint32 actor_ai_has_attack_command(ACTOR_AI_STATE *state)
{
    ACTOR_AI_COMMAND_STATE *commands = &state->commands;
    const ACTOR_IDENTITY *actor, *opponent;
    ACTOR_ANIMATION_REFERENCE cur_animation;
    uint32 entries, buttons, kind, count, rec, idx, code, result = 0, accepted;
    ACTOR_MOTION_SECTION_VIEW animations;
    sint32 frame;
    FUNCTION_MARKER(0x80057018, "SLUS_004.02");
    actor = actor_ai_context.actor;
    cur_animation = actor_motion.playback[(uint32)(actor - actor_identity)].animation;
    entries = animation_record_field(actor_motion_animation_rec(&cur_animation), commands);
    opponent = actor_ai_context.opponent;
    animations = commands->animation_table;
    kind = actor_input_command_opcode(cur_animation, entries);
    buttons = commands->condition_flags;
    while (kind != 0xC000)
    {
        count = 1;
        if (kind == 0xC00C)
        {
            const ACTOR_COMMAND_ROW *expansion = actor_input_command_row(cur_animation, entries);
            idx = expansion->animation_key;
            count = expansion->expansion_count;
            rec = 0x80017C78 + idx * 12;
        }
        else
            rec = entries;
        for (idx = 0; idx < count; ++idx, rec += 12)
        {
            const ACTOR_COMMAND_ROW *command_row = actor_input_command_row(cur_animation, rec);
            frame = (sint16)actor_motion.playback[(uint32)(actor - actor_identity)].frame;
            if (frame < command_row->first_frame)
                continue;
            if (command_row->last_frame < frame)
                continue;
            code = command_row->character_filter;
            if (code == 0)
                accepted = 1;
            else if (code < 24)
                accepted = (uint32)(sint16)actor_identity[(uint32)(actor - actor_identity)].motion_character == code - 1;
            else if (code < 47)
                accepted = (uint32)(sint16)actor_identity[(uint32)(actor - actor_identity)].motion_character != code - 24;
            else if (code < 70)
                accepted = (uint32)(sint16)actor_identity[(uint32)(opponent - actor_identity)].motion_character == code - 47;
            else if (code < 93)
                accepted = (uint32)(sint16)actor_identity[(uint32)(actor - actor_identity)].character == code - 70;
            else if (code < 116)
                accepted = (uint32)(sint16)actor_identity[(uint32)(actor - actor_identity)].character != code - 93;
            else
                accepted = 0;
            if (!accepted)
                continue;
            code = command_row->predicate;
            switch (code)
            {
                case 0:
                    accepted = 1;
                    break;
                case 0x24:
                    accepted = buttons & 1;
                    break;
                case 0x25:
                    accepted = buttons & 2;
                    break;
                case 0x26:
                    accepted = buttons & 4;
                    break;
                case 0x30:
                    accepted = buttons & 8;
                    break;
                case 0x27:
                    accepted = buttons & 16;
                    break;
                default:
                    accepted = actor_input_test_command(command_row, actor, opponent);
                    break;
            }
            if (accepted)
            {
                const ACTOR_ANIMATION_RECORD_WIRE *candidate_wire = animation_resource_rec_view(animation_resource_payload_input(&cur_animation, motion_animation_table_entry(animations, command_row->animation_key)));
                if ((candidate_wire ? candidate_wire->action_attributes : (uint32)animation_record_field(actor_motion_animation_view(&(ACTOR_ANIMATION_REFERENCE){{motion_animation_table_entry(animations, command_row->animation_key)}}), action_attributes)) & 0x400000)
                {
                    result = 1;
                    break;
                }
            }
        }
        entries += 12;
        kind = actor_input_command_opcode(cur_animation, entries);
    }
    return result;
}

static const uint16 *actor_ai_find_input_command(uint32 command)
{
    uint32 idx;
    const uint16 *const *table;
    FUNCTION_MARKER(0x8002CD7C, "SLUS_004.02");
    command &= 0xFFFF;
    if (command <= 0xC00D)
    {
        if (command == 0xC001)
            return actor_ai_turn_input_words;
        if (command == 0xC002)
            return actor_ai_turn_input_words + 6;
        return 0;
    }
    if (command <= 0xC7FE)
    {
        idx = command - 0xC00E;
        if (idx >= 63)
            return 0;
        table = actor_input_short_patterns;
    }
    else
    {
        idx = command - 0xC7FF;
        if (idx >= 41)
            return 0;
        table = actor_input_long_patterns;
    }
    return table[idx];
}

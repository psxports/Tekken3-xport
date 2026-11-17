#include "render_scratch.h"
#include "psx.h"
#include "random.h"

uint32 effect_random_seed;
uint32 ai_random_seed;
uint32 simulation_random_seed;

uint32 random_next_effect(void)
{
    uint32 seed;

    FUNCTION_MARKER(0x8004CE54, "SLUS_004.02");
    seed = effect_random_seed * 5 + 1;
    effect_random_seed = seed;
    return seed;
}

uint32 random_seed_simulation(uint32 seed)
{
    const uint32 *workspace = render_workspace.words;
    uint32 idx;
    uint32 checksum = seed;
    FUNCTION_MARKER(0x800B07E4, "SLUS_004.02");
    for (idx = 0; idx < 256; ++idx)
        checksum += workspace[idx];
    srandPSX(checksum);
    simulation_random_seed = checksum;
    return 0x800B0000;
}

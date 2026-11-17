#include "game_functions.h"

uint32 game_sort_val_pairs(GAME_VALUE_PAIR *pairs, uint32 count, uint32 dir)
{
    uint32 idx;
    uint32 pos;
    uint32 left;
    uint32 right;
    uint32 left_val;
    uint32 left_key;

    FUNCTION_MARKER(0x8004CD80, "SLUS_004.02");
    if ((sint32)count < 2)
        return 1;
    for (idx = 0; idx < count - 1; ++idx) {
        pos = idx + 1;
        while (pos) {
            left = pos - 1;
            right = pos;
            if (dir ? pairs[right].val >= pairs[left].val
                          : pairs[left].val >= pairs[right].val)
                break;
            left_val = pairs[left].val;
            left_key = pairs[left].key;
            pairs[left].val = pairs[right].val;
            pairs[left].key = pairs[right].key;
            pairs[right].val = left_val;
            pairs[right].key = left_key;
            --pos;
        }
    }
    return 0;
}

uint32 game_count_set_bits(uint32 val)
{
    uint32 count = 0;

    FUNCTION_MARKER(0x8004CCAC, "SLUS_004.02");
    while (val != 0)
    {
        if ((val & 1) != 0)
            ++count;
        val >>= 1;
    }
    return count;
}

uint32 game_wrap_val(sint32 minimum, uint32 val, sint32 maximum)
{
    FUNCTION_MARKER(0x8004CC80, "SLUS_004.02");
    if ((sint32)val < minimum)
        return maximum;
    if (maximum < (sint32)val)
        return minimum;
    return val;
}

uint32 game_ratio_per_thousand(uint32 numerator, uint32 denominator)
{
    FUNCTION_MARKER(0x8004CD20, "SLUS_004.02");
    if (denominator < numerator)
        return 1000;
    while (denominator > 0x3FFFFF) {
        denominator >>= 1;
        numerator >>= 1;
    }
    if (!denominator)
        return 0;
    return numerator * 1000 / denominator;
}

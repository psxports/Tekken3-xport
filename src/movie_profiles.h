#ifndef MOVIE_PROFILES_H
#define MOVIE_PROFILES_H

#include "xport.h"

typedef struct MOVIE_PROFILE
{
    uint16 width, height, flags;
    uint8 volume;
    uint32 first_sector, last_sector;
} MOVIE_PROFILE;

extern const MOVIE_PROFILE movie_profiles_tekken1[12];
extern const MOVIE_PROFILE movie_profiles_tekken2[28];
extern const MOVIE_PROFILE movie_profiles_tekken3[25];

#endif

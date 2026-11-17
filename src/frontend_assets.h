#ifndef FRONTEND_ASSETS_H
#define FRONTEND_ASSETS_H

#include "xport.h"

typedef struct FRONTEND_RESOURCE
{
    const uint8 *data;
    uint32 bytes;
} FRONTEND_RESOURCE;

extern const FRONTEND_RESOURCE frontend_menu_texs;
extern const FRONTEND_RESOURCE frontend_default_tex;
extern const FRONTEND_RESOURCE frontend_alternate_tex;
extern const FRONTEND_RESOURCE frontend_options_texs;
extern const FRONTEND_RESOURCE intro_transition_texs;
extern const FRONTEND_RESOURCE intro_showcase_texs;
extern const FRONTEND_RESOURCE intro_stage_cfg;
extern const FRONTEND_RESOURCE force_result_texs;
extern const FRONTEND_RESOURCE time_result_texs;

extern const FRONTEND_RESOURCE selection_texs;
extern const FRONTEND_RESOURCE selection_portrait_assets[22];
extern const FRONTEND_RESOURCE score_tex_assets[3];

extern const FRONTEND_RESOURCE force_hud_texs[3];

#endif

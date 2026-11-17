#include <string.h>

#include "game_functions.h"
#include "psx_gpu.h"
#include "movie_paths.h"
#include "audio.h"
#include "movie_profiles.h"

const MOVIE_PROFILE movie_profiles_tekken1[12] = {
    {320, 240, 0, 127, 0, 10000},
    {256, 240, 0, 127, 0, 10000},
    {320, 240, 0, 127, 0, 10000},
    {256, 240, 0, 127, 0, 10000},
    {320, 240, 0, 127, 0, 10000},
    {320, 240, 0, 127, 0, 10000},
    {320, 240, 0, 127, 0, 10000},
    {320, 240, 0, 127, 0, 10000},
    {320, 240, 0, 127, 0, 10000},
    {320, 240, 0, 127, 0, 10000},
    {320, 240, 0, 127, 0, 10000},
    {320, 240, 0, 127, 0, 10000},
};

const MOVIE_PROFILE movie_profiles_tekken2[28] = {
    {256, 240, 3, 127, 152048, 155047},
    {256, 240, 3, 127, 155048, 158047},
    {320, 240, 0, 127, 158048, 172347},
    {320, 240, 0, 127, 172348, 180397},
    {320, 240, 0, 127, 180398, 184047},
    {320, 240, 0, 127, 184048, 188597},
    {320, 240, 0, 127, 188598, 191807},
    {320, 240, 0, 127, 191808, 197867},
    {320, 240, 0, 127, 197868, 201507},
    {320, 240, 0, 127, 201508, 204767},
    {320, 240, 0, 127, 204768, 209477},
    {320, 240, 0, 127, 209478, 215077},
    {320, 240, 0, 127, 215078, 218287},
    {320, 240, 0, 127, 218288, 221587},
    {320, 240, 0, 127, 221588, 225647},
    {320, 240, 0, 127, 225648, 230667},
    {320, 240, 0, 127, 230668, 237167},
    {320, 240, 0, 127, 237168, 241117},
    {320, 240, 0, 127, 241118, 243417},
    {320, 240, 0, 127, 243418, 247967},
    {320, 240, 0, 127, 247968, 252477},
    {320, 240, 0, 127, 252478, 256987},
    {320, 240, 0, 127, 256988, 261537},
    {320, 240, 0, 127, 261538, 270467},
    {320, 240, 0, 127, 270468, 274527},
    {320, 240, 0, 127, 274528, 279227},
    {320, 240, 0, 127, 279228, 283518},
    {320, 240, 0, 127, 283518, 287167},
};

const MOVIE_PROFILE movie_profiles_tekken3[25] = {
    {256, 224, 3, 112, 231752, 246487},
    {320, 240, 11, 127, 246488, 249551},
    {320, 240, 11, 127, 246488, 249551},
    {256, 224, 0, 127, 122000, 126859},
    {256, 224, 0, 127, 126860, 130301},
    {256, 224, 0, 127, 130302, 136481},
    {256, 192, 0, 127, 136482, 141678},
    {256, 224, 0, 127, 141679, 145638},
    {256, 224, 512, 127, 145639, 151248},
    {256, 224, 0, 127, 151249, 156738},
    {256, 224, 256, 127, 156739, 163682},
    {256, 176, 768, 127, 163683, 169742},
    {256, 224, 0, 127, 169743, 175929},
    {256, 224, 0, 127, 175930, 182168},
    {256, 224, 1280, 127, 182169, 186748},
    {256, 224, 0, 127, 186749, 191923},
    {256, 224, 0, 127, 191924, 196783},
    {256, 224, 0, 127, 196784, 202205},
    {256, 224, 0, 127, 202206, 207684},
    {256, 224, 1024, 127, 207685, 214704},
    {256, 224, 4, 127, 218912, 226486},
    {256, 192, 0, 127, 214705, 218911},
    {256, 224, 0, 127, 226487, 231751},
    {256, 224, 1280, 127, 182169, 186748},
    {256, 224, 1024, 127, 207685, 214704},
};

typedef struct MOVIE_PLAYBACK_STATE
{
    uint32 kind;
    uint32 selection;
    uint32 first_sector;
    uint32 last_sector;
    DISPENV last_disp;
    sint32 last_disp_valid;
    uint16 disp_page;
    uint16 frame_number;
    uint16 audio_continuation;
    uint16 completed;
    uint16 repeat;
    uint16 caption_bank;
    uint16 finish_mode;
    uint16 resume_audio;
    uint16 clear_frames;
    uint16 restore_flags;
    uint16 result;
    uint16 phase;
    uint16 preroll_frames;
    uint16 caption_bottom_band;
    uint16 disp_width;
    uint16 disp_height;
    uint16 movie_width;
    uint16 movie_height;
    uint32 prev_frame;
    uint32 frame_discontinuity;
} MOVIE_PLAYBACK_STATE;

static MOVIE_PLAYBACK_STATE movie_playback;

static uint32 movie_pix[115200];

static sint32 movie_tick(void *context)
{
    MOVIE_PLAYBACK_STATE *movie = (MOVIE_PLAYBACK_STATE *)context;

    music_update();
    if (xport_fmv_ready())
        movie->last_disp_valid = gpu_get_display_env(&movie->last_disp);
    return 1;
}

static sint32 movie_update_frame(void *context, uint32 number)
{
    uint32 prev;

    movie_playback.frame_number = (uint16)(number);
    prev = movie_playback.prev_frame;
    movie_playback.frame_discontinuity = (uint32)(prev + 1 != number);
    movie_playback.prev_frame = (uint32)(number);
    return 1;
}

static sint32 movie_finish_frame(void *context, uint32 step)
{
    MOVIE_PLAYBACK_STATE *movie = (MOVIE_PLAYBACK_STATE *)context;

    movie->last_disp_valid = gpu_get_display_env(&movie->last_disp);
    return movie->last_disp_valid ? 0 : -1;
}

// Configure the game presentation without copying the original playback loop
static sint32 movie_initialize_presentation(XportFmvPresentation *presentation, uint32 width, uint32 height, uint32 flags)
{
    uint32 canvas_width;

    if (!presentation || width == 0 || width > 320 || (width & 15) != 0 ||
        height == 0 || height > 240 || (height & 15) != 0)
        return 0;
    canvas_width = width <= 256 ? 256 : 320;
    memset(presentation, 0, sizeof(*presentation));
    presentation->width = canvas_width;
    presentation->height = 240;
    presentation->video_x = (sint32)(canvas_width - width) / 2;
    presentation->video_y = (sint32)(240 - height) / 2;
    presentation->bottom_rows = ((flags >> 8) & 15) == 3 ? 32 : 0;
    presentation->screen_x = (sint8)game_settings.scr_x;
    presentation->screen_y = (sint8)game_settings.scr_y;
    presentation->screen_width = 256;
    presentation->screen_height = 240;
    presentation->interlace = 1;
    presentation->controllers = 3;
    presentation->skip_buttons = 0x800;
    presentation->skip_held = 1;
    return 1;
}

static void movie_clear(uint32 white)
{
    uint32 *pix;
    uint32 row;
    uint32 column;
    uint32 color;
    sint32 top;
    PSX_RECT rect = {0, 0, 480, 480};
    DISPENV disp;

    FUNCTION_MARKER(0x800E0DFC, "SLUS_004.02-BNS-logical-05");
    pix = movie_pix;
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
    LoadImagePSX(&rect, movie_pix);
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
    pix = movie_pix;
    for (row = 0; row < 480; ++row)
    {
        color = 0;
        if (white != 0)
        {
            top = render_viewport.y;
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
    LoadImagePSX(&rect, movie_pix);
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

// Select an EOF-delimited gallery asset without a second player loop
static sint32 movie_play_tekken3(uint32 selection, sint32 repeat, const XportFmvPresentation *presentation)
{
    static const char *const paths[] = {
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_021_F01942.STR",
        "DATA/TEKKEN3/MOVIE/XAS_022.STR",
        "DATA/TEKKEN3/MOVIE/XAS_022.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_001_F00640.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_002_F00451.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_003_F00816.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_004_F00686.STR",
        "DATA/TEKKEN3/MOVIE/XAS_005.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_006_F00741.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_007_F00724.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_008_F00673.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_009_F00800.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_010_F00817.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_011_F00824.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_012_F00388.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_013_F00682.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_014_F00640.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_015_F00716.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_016_F00540.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_017_F00818.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_019_F01002.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_018_F00553.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_020_F00694.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_012_F00450.STR",
        "DATA/TEKKEN3/MOVIE/CLIPS/XAS_017_F00928.STR"
    };

    sint32 result;
    uint32 first;
    uint32 end;
    PsxVsyncCallbacks vsync_callback;

    if (selection >= sizeof(paths) / sizeof(paths[0]))
        return -1;
    file_audio_stop();
    vsync_callback = psx_bios_vsync_exchange((PsxVsyncCallbacks){NULL, 0});
    if (!repeat && !presentation)
        result = xport_fmv_play(paths[selection]);
    else
        result = xport_fmv_play_presented(paths[selection], 0, repeat, presentation);
    psx_bios_vsync_exchange(vsync_callback);
    if (result == 1 && !repeat && selection < 3)
    {
        first = movie_profiles_tekken3[selection].first_sector;
        end = movie_profiles_tekken3[selection].last_sector + 1;
        if (!file_audio_resume_fmv("DATA/TEKKEN3/TEKKEN3.XAS", first, end, 1))
        {
            xport_fmv_discard_audio();
            return -1;
        }
        music_set_range(first, end - 1);
    }
    else
        xport_fmv_discard_audio();
    return result;
}

// Delegate every supported series to the shared fullscreen player
sint32 movie_play_series(uint32 kind, uint32 selection, sint32 repeat, const XportFmvPresentation *presentation)
{
    const char *path;
    uint32 count;
    uint32 first;
    sint32 result;
    PsxVsyncCallbacks vsync_callback;

    if (kind == 3)
        return movie_play_tekken3(selection, repeat, presentation);
    if (kind != 1 && kind != 2)
        return -1;
    count = kind == 1 ? 12 : 28;
    if (selection >= count)
        return -1;
    path = optional_movie_paths[kind - 1][selection];
    file_audio_stop();
    vsync_callback = psx_bios_vsync_exchange((PsxVsyncCallbacks){NULL, 0});
    if (!repeat && !presentation)
        result = xport_fmv_play(path);
    else
        result = xport_fmv_play_presented(path, 0, repeat, presentation);
    psx_bios_vsync_exchange(vsync_callback);
    if (result == 1 && !repeat && kind == 2 && selection < 2)
    {
        first = movie_profiles_tekken2[selection].first_sector;
        if (!file_audio_resume_fmv("DATA/TEKKEN2/TEKKEN2.XAS", first, movie_profiles_tekken2[selection].last_sector + 1, -1))
        {
            xport_fmv_discard_audio();
            return -1;
        }
        music_set_range(first, movie_profiles_tekken2[selection].last_sector);
    }
    else
        xport_fmv_discard_audio();
    return result;
}

uint32 movie_prepare(uint32 selection)
{
    uint32 kind;
    const MOVIE_PROFILE *profiles;
    const MOVIE_PROFILE *profile;
    uint32 val;
    DISPENV disp;

    FUNCTION_MARKER(0x800E1048, "SLUS_004.02-BNS-logical-05");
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
    profile = &profiles[selection];
    movie_playback.kind = kind;
    movie_playback.selection = selection;
    movie_playback.last_sector = profile->last_sector;
    movie_playback.first_sector = profile->first_sector;
    movie_playback.last_disp_valid = 0;
    movie_playback.repeat = (uint16)(profile->flags & 4);
    movie_playback.caption_bank = (uint16)((profile->flags >> 8) & 15);
    movie_playback.finish_mode = (uint16)(profile->flags & 3);
    movie_playback.restore_flags = (uint16)(profile->flags & 8);
    music_volume_set_scale(profile->volume);
    val = music_volume_set_master(-1);
    music_volume_set_master(val);
    music_volume_fade(127, -1);
    music_volume_update();
    movie_playback.caption_bottom_band = (uint16)(((sint16)movie_playback.caption_bank) == 3);
    if (((sint16)movie_playback.finish_mode) == 3)
    {
        movie_playback.finish_mode = (uint16)0;
        movie_playback.resume_audio = (uint16)1;
    }
    else
        movie_playback.resume_audio = (uint16)0;
    val = (sint16)profile->width < 257 ? 256 : 320;
    movie_playback.disp_width = (uint16)val;
    movie_playback.disp_height = (uint16)240;
    movie_playback.movie_width = (profile->width);
    val = profile->height;
    movie_playback.frame_number = (uint16)1;
    movie_playback.audio_continuation = (uint16)0;
    movie_playback.movie_height = (uint16)val;
    music_stop(0);
    media_set_io_mode(5);
    movie_playback.prev_frame = (0);
    movie_playback.completed = (uint16)0;
    SetDispMask(0);
    movie_playback.phase = (uint16)1;
    movie_playback.preroll_frames = (uint16)3;
    SetDefDispEnv(&disp, 0, 0, 384, 240);
    disp.isinter = 1;
    disp.screen.x = (sint8)game_settings.scr_x;
    disp.screen.w = 258;
    disp.screen.h = 240;
    disp.screen.y = (sint8)game_settings.scr_y;
    pad_update(0);
    VSync(0);
    PutDispEnv(&disp);
    movie_playback.result = (uint16)0;
    movie_playback.disp_page = (uint16)0;
    media_set_io_mode(5);
    movie_playback.clear_frames = (uint16)1;
    return 0;
}

uint32 movie_poll(void)
{
    XportFmvPresentation presentation;
    uint32 phase;
    uint32 val;
    sint32 result;

    FUNCTION_MARKER(0x800E1374, "SLUS_004.02-BNS-logical-05");
    music_update();
    if (media_is_render_held() == 0)
        return 0xFFFFFFFF;
    if (((sint16)movie_playback.clear_frames) > 0)
    {
        PSX_RECT rect = {0, 0, 480, 480};
        ClearImage(&rect, 0, 0, 0);
        movie_playback.clear_frames = (uint16)(movie_playback.clear_frames - 1);
    }
    phase = ((sint16)movie_playback.phase);
    if (phase == 1)
    {
        val = (uint16)(movie_playback.preroll_frames - 1);
        movie_playback.preroll_frames = (uint16)val;
        if (val == 0)
        {
            pad_update(0);
            VSync(0);
            movie_playback.phase = (uint16)2;
        }
        pad_update(0);
        VSync(0);
        return 0;
    }
    if (phase == 2)
    {
        result = -1;
        if (movie_initialize_presentation(&presentation,
            movie_playback.movie_width, movie_playback.movie_height, (uint32)movie_playback.caption_bank << 8))
        {
            presentation.context = &movie_playback;
            presentation.tick = movie_tick;
            presentation.frame = movie_update_frame;
            presentation.finish = movie_finish_frame;
            result = movie_play_series(movie_playback.kind, movie_playback.selection,
                movie_playback.repeat != 0, &presentation);
        }
        if (result == 1 && !movie_playback.last_disp_valid)
            result = -1;
        if (movie_playback.last_disp_valid)
        {
            PutDispEnv(&movie_playback.last_disp);
            SetDispMask(1);
        }
        if (result == 1)
        {
            movie_playback.completed = (uint16)1;
            movie_playback.phase = (uint16)3;
            return 0;
        }
        music_volume_fade(0, -1);
        if (((sint16)movie_playback.audio_continuation) == 0)
            file_audio_stop();
        if (result != 2)
            movie_clear(0);
        movie_playback.phase = (uint16)5;
        movie_playback.resume_audio = (uint16)0;
        movie_playback.finish_mode = (uint16)0;
        movie_playback.result = (uint16)(result == 2 ? 0xFFFE : 0xFFFF);
        return 0;
    }
    if (phase == 3)
    {
        if ((uint32)movie_playback.finish_mode - 1 < 2)
            return 0;
        if (((sint16)movie_playback.resume_audio) == 0)
        {
            music_volume_fade(0, -1);
            if (((sint16)movie_playback.audio_continuation) == 0)
                file_audio_stop();
        }
        movie_playback.phase = (uint16)5;
        movie_playback.result = (uint16)1;
        return 0;
    }
    if (phase == 5)
    {
        movie_clear(movie_playback.restore_flags);
        val = ((sint16)movie_playback.resume_audio);
        movie_playback.phase = (uint16)0;
        if (val != 0)
        {
            music_set_range(movie_playback.first_sector, movie_playback.last_sector);
            media_set_io_mode(7);
        }
        else
            media_set_io_mode(1);
        return ((sint16)movie_playback.result);
    }
    game_exit(1);
    return 0;
}

// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// TIE Fighter (1995): the start and the frame loop of OpenTIE's src/tie_app
// (application.c, frame_loop.c, hotkeys.c), without its settings pages,
// window and GPU.
#include "sw_embedded.h"
#include "sw_internal.h"
#include "sw_page.h"
#include "tie/tie.h"
#include "tie_app/config/app_config.h"
#include "tie_app/setup/installation.h"
#include "tie_runtime/audio/output.h"
#include "tie_runtime/display/classic_display.h"
#include "tie_runtime/display/classic_framebuffer.h"
#include "tie_runtime/flight_assets/service.h"
#include "tie_runtime/hooks/axis_input.h"
#include "tie_runtime/input/controller_mapping.h"
#include "tie_runtime/input/input.h"
#include "tie_runtime/input/keyboard_mapping.h"
#include "tie_runtime/input/mouse_flight.h"
#include "tie_runtime/presentation/classic_layer.h"
#include "tie_runtime/presentation/presentation.h"
#include "tie_runtime/runtime/inflight_state.h"
#include "tie_runtime/runtime/runtime.h"
#include "tie_runtime/snapshot/snapshot.h"

void           shipext_Set_Mission_Name(const char*);
void           xerror_Set_Landru_Exit(int16_t);
extern int32_t f_res;

static const char*       state = "start";
static TieAppConfigState config;
static bool              paused;

const char* sw_state(void) { return state; }

static bool in_flight(void) {
    const TieSnapshot* s = TieSnapshot_Current();
    return s != NULL && s->scene_kind == TIE_SCENE_FLIGHT;
}
// The map, the goals, the damage and so on: Escape leaves them.
bool sw_engine_has_way_back(void) { return in_flight() && TieSnapshot_Current()->flight_screen != TIE_FLIGHT_SCREEN_NORMAL; }
uint16_t __real_TieKeyboardMapping_ReadButtons(void);
uint16_t __wrap_TieKeyboardMapping_ReadButtons(void) {
    const uint16_t now = __real_TieKeyboardMapping_ReadButtons();
    sw_input_looked(now);
    return now;
}
bool sw_engine_flying(void) { return in_flight() && !sw_page_is_open(); }

bool TieAudioOutput_Start(int rate, int channels, TieAudioRenderFunc render, void* user) {
    return channels == 2 && sw_sound_start(rate, (sw_render_fn)render, user);
}
void TieAudioOutput_Stop(void) { sw_sound_stop(); }

enum { NO_TARGET = 0xffff };
int sw_game_target(void) { return !sw_engine_flying() || pstate.target_obj_idx == NO_TARGET ? -1 : pstate.target_obj_idx; }

static void fly_safe(void);

bool sw_game_command(const char* line) {
    int n;
    if (strncmp(line, "mission ", 8) == 0) {
        shipext_Set_Mission_Name(line + 8);
    } else if (sscanf(line, "scene %d", &n) == 1) {
        xerror_Set_Landru_Exit((int16_t)n);
    } else if (strcmp(line, "safe") == 0) {
        fly_safe();
    } else if (strcmp(line, "target none") == 0) {
        pstate.target_obj_idx = NO_TARGET;
    } else {
        return false;
    }
    return true;
}

// ---- the settings page, in place of OpenTIE's ----

static int music, effects, speech, safe, endless, collisions, large;

static const char* const off_on[]     = {"off", "on"};
static const char* const up_down[]    = {"normal", "swapped"};
static const char* const armour[]     = {"normal", "never lost"};
static const char* const ammo[]       = {"limited", "unlimited"};
static const char* const pictures[]   = {"320x200", "640x480"};
static const sw_item_t   page_lines[] = {
    {.name = "Back to the game"},
    {0},
    {.name = "Speaker volume", .value = &sw_settings.volume, .most = 100, .step = 5},
    {.name = "Music", .value = &music, .most = 16, .step = 1},
    {.name = "Sound effects", .value = &effects, .most = 16, .step = 1},
    {.name = "Speech", .value = &speech, .most = 16, .step = 1},
    {0},
    {.name = "Steering", .value = &sw_settings.sensitivity, .least = 10, .most = 300, .step = 10},
    {.name = "Up and down", .value = &sw_settings.invert, .most = 1, .step = 1, .words = up_down},
    {.name = "Next flight in", .value = &large, .most = 1, .step = 1, .words = pictures},
    {0},
    {.name = "Spacecraft", .value = &safe, .most = 1, .step = 1, .words = armour},
    {.name = "Ammunition", .value = &endless, .most = 1, .step = 1, .words = ammo},
    {.name = "Collision damage", .value = &collisions, .most = 1, .step = 1, .words = off_on},
    {0},
    {.name = "Leave the game", .action = sw_engine_quit},
};

static void page_opens(void) {
    TieInflightOptions o;
    TieInflightOptions_Get(&o);
    music      = o.music_volume;
    effects    = o.sound_effects_volume;
    speech     = o.speech_volume;
    safe       = o.player_invulnerable;
    endless    = o.unlimited_ammunition;
    collisions = o.starfighter_collision_damage;
    large      = sw_settings.large;
    sw_page_open("TIE Fighter", page_lines, sizeof(page_lines) / sizeof(page_lines[0]));
}

static void page_closes(void) {
    TieInflightOptions o;
    char               error[200] = "";
    TieInflightOptions_Get(&o);
    o.music_volume                 = (uint8_t)music;
    o.sound_effects_volume         = (uint8_t)effects;
    o.speech_volume                = (uint8_t)speech;
    o.player_invulnerable          = safe;
    o.unlimited_ammunition         = endless;
    o.starfighter_collision_damage = collisions;
    sw_settings.large              = large;
    if (!TieInflightOptions_Set(&o) || !TieInflightOptions_Flush(error, sizeof(error))) {
        Aeron_LogWarn("port", "The settings were not saved: %s", error);
    }
    sw_settings_changed();
    sw_settings_flush();
    sw_page_close();
}

/// As the settings page does it, for a script.
static void fly_safe(void) {
    page_opens();
    safe = 1;
    page_closes();
}

static bool shortcut(const AeronInputSnapshot* in, TieKeyboardShortcut wanted) {
    for (int i = 0; i < in->key_event_count; i++) {
        const AeronKeyEvent* e = &in->key_events[i];
        if (e->down && !e->repeat && TieKeyboardMapping_Shortcut(e->chord) == wanted) {
            TieInput_SuppressKey(e->chord.key);
            return true;
        }
    }
    return false;
}

static void hotkeys(const AeronInputSnapshot* in, int32_t delta) {
    if (sw_page_is_open()) {
        if (!sw_page_frame(delta)) { page_closes(); }
        return;
    }
    // Outside a flight Escape is the game's own key.
    const bool start = (in->controllers[0].gamepad_pressed_buttons & (1u << AERON_GAMEPAD_BUTTON_START)) != 0;
    if (sw_engine_has_way_back()) {
        if (shortcut(in, TIE_KEYBOARD_SHORTCUT_SETTINGS)) { TieInput_EnqueueKey(27); }
        return;
    }
    if (in_flight() ? shortcut(in, TIE_KEYBOARD_SHORTCUT_SETTINGS) : start) {
        page_opens();
    } else if (shortcut(in, TIE_KEYBOARD_SHORTCUT_PAUSE)) {
        paused = !paused;
        TieInput_ResetThrottle();
    }
}

// The engine leaves the pointer of the menus to its host. This one is our own.
static void draw_pointer(void) {
    enum { WIDTH = 9, HEIGHT = 13 };
    static const char    shape[HEIGHT][WIDTH + 1] = {
        "##       ", "#.#      ", "#..#     ", "#...#    ", "#....#   ", "#.....#  ", "#......# ",
        "#.......#", "#....####", "#..#.#   ", "#.# #.#  ", "##  #.#  ", "     ##  "};
    static uint8_t       pixels[HEIGHT][WIDTH][4];
    const TieSnapshot*   s = TieSnapshot_Current();
    const TieFramebuffer* f = TieClassicFramebuffer_Current();
    if (s == NULL || f == NULL || s->scene_kind == TIE_SCENE_FLIGHT || !s->cursor.visible || s->cursor.kind == TIE_CURSOR_NONE) { return; }
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            const char c = shape[y][x];
            memset(pixels[y][x], c == '.' ? 255 : 0, 3);
            pixels[y][x][3] = c == ' ' ? 0 : 255;
        }
    }
    const AeronPixelLayerDesc layer = {
        .frame        = {.pixels = pixels, .width = WIDTH, .height = HEIGHT, .pitch = WIDTH * 4, .bpp = 32,
                         .format = AERON_PIXEL_FORMAT_RGBA8888, .generation = 1},
        .logical_rect = {s->cursor.x * g_aeron.logical_width / f->width, s->cursor.y * g_aeron.logical_height / f->height,
                         WIDTH * g_aeron.logical_width / f->width, HEIGHT * g_aeron.logical_height / f->height},
        .blend_mode   = AERON_LAYER_BLEND_PREMULTIPLIED,
    };
    Aeron_SubmitPixelLayer(&layer);
}

// ---- the game ----

bool sw_engine_run(const char* folder, char* error, size_t size) {
    static TieInstallation installation;
    char                   path[160];
    if (!sw_files_start(folder)) {
        snprintf(error, size, "Not enough memory.");
        return false;
    }
    snprintf(path, sizeof(path), "%s/game.gog", folder);
    FILE* image = fopen(path, "rb");
    if (image != NULL) { fclose(image); }
    if (image == NULL && sw_files_count() < 20) {  // the game lies not loose in the folder either
        snprintf(error, size, "There is no game data in %s. Copy game.gog and game.ins of the CD-ROM edition of TIE Fighter into it.", folder);
        return false;
    }
    for (size_t i = 0; i < sizeof(sw_embedded) / sizeof(sw_embedded[0]); i++) {
        snprintf(path, sizeof(path), "/app/%s", sw_embedded[i].path);
        sw_files_embed(path, sw_embedded[i].text, strlen(sw_embedded[i].text));
    }
    Aeron_LogInfo("port", "%d files in %s", sw_files_count(), folder);

    const AeronConfig aeron = {.org_name = "x", .app_name = "x", .resource_root = "/app", .asset_root = folder,
                               .logical_width = 640, .logical_height = 480};
    Aeron_Init(&aeron);
    AeronVfs* vfs = Aeron_GetVfs();
    TieKeyboardMapping_SetPolicy(TIE_KEYBOARD_PLATFORM_OTHER, false);
    if (!TieInstallation_Open(&installation, TIE_GAME_VERSION_TIE95, folder, "/app", error, size) ||
        !TieAppConfig_Load(vfs, &config, error, size)) {
        return false;
    }
    TieKeyboardMapping_Install(&config.requested.keyboard);
    TieControllerMapping_SetOptions(&config.requested.controller);
    TieMouseFlight_SetOptions(&config.requested.mouse);
    TieAxisInputHook_SetEnabled(config.requested.fix_axis_input_bias);
    TieLaunchConfig launch = {0};
    if (!TieAppConfig_ResolveLaunch(&config.requested, true, false, &launch, error, size)) { return false; }
    TieProfile_SetFrontend((TieFrontendProfileId)launch.frontend_version);
    TieProfile_SetFlight(&launch.flight_profile);
    const TieRuntimeConfig runtime = {
        .storage = {.application_vfs  = vfs,
                    .tie95_vfs        = installation.vfs,
                    .frontend_version = launch.frontend_version,
                    .flight_version   = launch.flight_profile.version},
        .flight_assets    = {.tie95_vfs = installation.vfs,
                             .source    = {.profile                          = launch.flight_profile,
                                           .smooth_angle_degrees             = 90,
                                           .opt_emissive_strength            = 1,
                                           .opt_projectile_emissive_strength = 1}},
        .frontend_profile = (TieFrontendProfileId)launch.frontend_version,
        .flight_profile   = launch.flight_profile,
        .audio            = {.midi_backend                 = {.kind = TIE_MIDI_BACKEND_FM4_OPL3},
                             .prefer_tie95_frontend_voices = true,
                             .music_source                 = TIE_MUSIC_IMUSE,
                             .music_ducking_volume_percent = config.requested.music_ducking_volume_percent},
    };
    if (!TieRuntime_Init(&runtime, error, size)) { return false; }
    if (!TiePresentation_Init(TieFlightAssets_CurrentSource()->presentation_aspect)) {
        snprintf(error, size, "The game did not start.");
        return false;
    }
    TieInput_SetClassicLayout(&TiePresentation_Layout()->frame, &TiePresentation_Layout()->classic);
    TieClassicLayer_Init();
    while (TieRuntime_IsActive() && !TieRuntime_ShouldExit() && !g_aeron.fatal_error_requested) {
        const int32_t delta = sw_frame_begin();
        if (g_aeron.quit_requested) { TieRuntime_RequestExit(); }
        AeronInputSnapshot* in = &g_aeron.input;
        TieControllerMapping_InitializeGamepads(&config.requested.controller, &config.gamepad_defaults, in, error, size);
        TieControllerMapping_SetOptions(&config.requested.controller);
        TieRuntime_SetWindowActive(true);
        if ((TiePresentation_BeginFrame(in, delta) & TIE_PRESENTATION_CHANGE_LAYOUT) != 0) {
            TieInput_SetClassicLayout(&TiePresentation_Layout()->frame, &TiePresentation_Layout()->classic);
        }
        hotkeys(in, delta);
        const bool page = sw_page_is_open();
        TieInput_UpdateCapture(TieSnapshot_Current(), page);
        TieClassicLayer_SyncInputExtent();
        TieInput_UpdateKeyboard(in, page || paused);
        if (!page) { TieInput_BeginFrame(delta); }
        if (!page && !paused) { TieRuntime_Tick(delta); }
        if (TieRuntime_FlightResourceReleaseRequested()) { TieRuntime_CompleteFlightResourceRelease(); }
        if (TieRuntime_ConsumeSettingsMenuRequest() && !page) { page_opens(); }
        TieClassicLayer_SyncInputExtent();
        const TieSnapshot* shown = TieSnapshot_Current();
        if (shown != NULL) { TieInput_UpdateCursor(false, shown->cursor.x, shown->cursor.y); }
        if (TieClassicDisplay_OutputKind() == TIE_CLASSIC_OUTPUT_INDEXED_FRAMEBUFFER) {
            TieClassicLayer_Submit(TieClassicFramebuffer_Current());
            draw_pointer();
        }
        const bool now = in_flight();
        if (!now) {
            paused = false;
            f_res  = sw_settings.large;
        }
        state = now ? "flight" : "menu";
        const uint64_t wake = page || paused ? 16667 : TieRuntime_NextWakeDelayUs();
        sw_frame_end(wake < 16667 ? wake : 16667);
    }
    state = "end";
    error[0] = 0;
    const bool good = !g_aeron.fatal_error_requested;
    TieClassicLayer_Shutdown();
    TieRuntime_Shutdown();
    TieInstallation_Close(&installation);
    Aeron_Shutdown();
    if (!good) { snprintf(error, size, "The game stopped with an error."); }
    return good;
}

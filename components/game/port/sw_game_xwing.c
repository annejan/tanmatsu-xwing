// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// X-Wing (1994): the start and the frame loop of OpenXW's
// src/xw_app/application.c, without its settings pages, window and GPU.
#include "sw_embedded.h"
#include "sw_internal.h"
#include "sw_page.h"
#include "xw/flight/player/user.h"
#include "xw/flight/shell_flight.h"
#include "xw/frontend/shellext.h"
#include "xw/frontend/shipext.h"
#include "xw_app/installation.h"
#include "xw_runtime/audio/output.h"
#include "xw_runtime/config/config.h"
#include "xw_runtime/config/preference_apply.h"
#include "xw_runtime/input/capture.h"
#include "xw_runtime/input/input_bridge.h"
#include "xw_runtime/input/keyboard_mapping.h"
#include "xw_runtime/runtime/flight_loading.h"
#include "xw_runtime/runtime/flight_sim.h"
#include "xw_runtime/runtime/frontend_task.h"
#include "xw_runtime/runtime/port.h"
#include "xw_runtime/runtime/presentation.h"
#include "xw_runtime/storage/storage.h"

extern char g_shellMissionName[];

static const char* state = "start";

const char* sw_state(void) { return state; }

uint16_t __real_XwControllerMapping_Modifiers(void);
uint16_t __wrap_XwControllerMapping_Modifiers(void) {
    const uint16_t now = __real_XwControllerMapping_Modifiers();
    sw_input_looked(now);
    return now;
}
bool sw_engine_flying(void) { return XwFlightSim_IsActive() && XwInput_GameplayActive(); }

bool XwAudioOutput_Start(int rate, int channels, XwAudioRenderFunc render, void* user) {
    return channels == 2 && sw_sound_start(rate, (sw_render_fn)render, user);
}
void XwAudioOutput_Stop(void) { sw_sound_stop(); }

int sw_game_target(void) {
    const uint16_t t = g_playerFlightState.currentTargetObjectIdx;
    return !sw_engine_flying() || t == XW_PLAYER_NO_TARGET ? -1 : t;
}

static void fly_safe(void);

bool sw_game_command(const char* line) {
    if (strncmp(line, "mission ", 8) == 0) {
        Aeron_LogInfo("script", "mission %s in place of %s", line + 8, g_shellMissionName);
        strcpy(g_shellMissionName, line + 8);
        return true;
    }
    if (strcmp(line, "target none") == 0) {
        g_playerFlightState.currentTargetObjectIdx = XW_PLAYER_NO_TARGET;
        return true;
    }
    if (strcmp(line, "safe") == 0) {
        fly_safe();
        return true;
    }
    int level;
    if (sscanf(line, "level %d", &level) == 1) {  // in the training room
        shipext_Set_Train_Level((int16_t)(level - 1));
        return true;
    }
    return false;
}

// ---- the settings page, in place of OpenXW's ----

static XwSettings draft;
static int        music, effects, talk, scenes;

static const char* const off_on[]    = {"off", "on"};
static const char* const up_down[]   = {"normal", "swapped"};
static const char* const armour[]    = {"normal", "never lost"};
static const char* const ammo[]      = {"limited", "unlimited"};
static const sw_item_t   page_lines[] = {
    {.name = "Back to the game"},
    {0},
    {.name = "Speaker volume", .value = &sw_settings.volume, .most = 100, .step = 5},
    {.name = "Music", .value = &music, .most = 16, .step = 1},
    {.name = "Sound effects", .value = &effects, .most = 16, .step = 1},
    {0},
    {.name = "Steering", .value = &sw_settings.sensitivity, .least = 10, .most = 300, .step = 10},
    {.name = "Up and down", .value = &sw_settings.invert, .most = 1, .step = 1, .words = up_down},
    {0},
    {.name = "Spacecraft", .value = &draft.player_invulnerable, .most = 1, .step = 1, .words = armour},
    {.name = "Ammunition", .value = &draft.unlimited_ammunition, .most = 1, .step = 1, .words = ammo},
    {.name = "Collision damage", .value = &draft.starfighter_collision_damage, .most = 1, .step = 1, .words = off_on},
    {0},
    {.name = "Speech as text", .value = &talk, .most = 1, .step = 1, .words = off_on},
    {.name = "Scenes between", .value = &scenes, .most = 1, .step = 1, .words = off_on},
    {.name = "Skip the intro", .value = &draft.skip_intro, .most = 1, .step = 1, .words = off_on},
    {.name = "Leave the game", .action = sw_engine_quit},
};

static void page_opens(void) {
    draft               = *XwConfig_Settings();
    XwShellPreferences* p = &draft.game.preferences;
    music               = p->musicEnabled ? p->musicVolume : 0;
    effects             = p->sfxEnabled ? p->sfxVolume : 0;
    talk                = p->spokenTextEnabled != 0;
    scenes              = p->transitionsEnabled != 0;
    sw_page_open("X-Wing", page_lines, sizeof(page_lines) / sizeof(page_lines[0]));
}

static void page_closes(void) {
    char                error[300] = "";
    AeronConfigFile*    file       = NULL;
    AeronConfigError    detail;
    XwShellPreferences* p = &draft.game.preferences;
    p->musicEnabled       = music != 0;
    p->sfxEnabled         = effects != 0;
    if (music != 0) { p->musicVolume = (int16_t)music; }
    if (effects != 0) { p->sfxVolume = (int16_t)effects; }
    p->spokenTextEnabled  = (int16_t)talk;
    p->transitionsEnabled = (int16_t)scenes;
    if (!AeronConfigFile_Clone(XwConfig_UserDocument(), &file, &detail) ||
        !XwSettings_WriteDocument(file, &draft, XwConfig_Settings(), XwConfig_DefaultSettings(), error, sizeof(error)) ||
        !XwConfig_UpdateUser(file, 1, error, sizeof(error))) {
        Aeron_LogWarn("port", "The settings were not saved: %s", error);
    }
    AeronConfigFile_Destroy(file);
    XwPreferences_ApplyPending();
    sw_settings_changed();
    sw_settings_flush();
    sw_page_close();
}

/// As the settings page does it, for a script.
static void fly_safe(void) {
    page_opens();
    draft.player_invulnerable = 1;
    page_closes();
}

bool sw_engine_has_way_back(void) {
    const int scene = XwFrontend_IsActive() ? shellext_Get_Cur_Scene() : 0;
    return scene >= XW_SCENE_INFLIGHT_MAP && scene <= XW_SCENE_INFLIGHT_OPTIONS;
}

/// Escape, where the player types no name; Start on a controller in the menus.
static bool page_wanted(void) {
    const AeronInputSnapshot* in = &g_aeron.input;
    if (!XwInput_SettingsShortcutAllowed()) { return false; }
    const int key = XwKeyboardMapping_Trigger(in, XW_KEYBOARD_SHORTCUT_SETTINGS);
    if (key >= 0 && !XwInput_KeyBlocked(key)) {
        XwInput_SuppressKey(key);
        // The map, the briefing and the damage in flight have one way out.
        if (sw_engine_has_way_back()) {
            sw_input_click(580, 460);
            return false;
        }
        return true;
    }
    return !XwFlightSim_IsActive() && (in->controllers[0].gamepad_pressed_buttons & (1u << AERON_GAMEPAD_BUTTON_START)) != 0;
}

static void settings_page(int32_t delta) {
    if (sw_page_is_open()) {
        if (!sw_page_frame(delta)) { page_closes(); }
    } else if (XwPort_ConsumeSettingsRequest() || page_wanted()) {
        page_opens();
    }
    XwPort_SetSettingsOpen(sw_page_is_open());
}

bool sw_engine_run(const char* folder, char* error, size_t size) {
    static XwInstallation installation;
    char path[160];
    if (!sw_files_start(folder)) {
        snprintf(error, size, "Not enough memory.");
        return false;
    }
    snprintf(path, sizeof(path), "%s/game.gog", folder);
    FILE* image = fopen(path, "rb");
    if (image != NULL) { fclose(image); }
    if (image == NULL && sw_files_count() < 20) {  // the game lies not loose in the folder either
        snprintf(error, size, "There is no game data in %s. Copy game.gog and game.ins of the CD-ROM edition of X-Wing into it.", folder);
        return false;
    }
    for (size_t i = 0; i < sizeof(sw_embedded) / sizeof(sw_embedded[0]); i++) {
        snprintf(path, sizeof(path), "/app/%s", sw_embedded[i].path);
        sw_files_embed(path, sw_embedded[i].text, strlen(sw_embedded[i].text));
    }
    Aeron_LogInfo("port", "%d files in %s", sw_files_count(), folder);

    const AeronConfig config = {.org_name = "x", .app_name = "x", .resource_root = "/app", .asset_root = folder,
                                .logical_width = 640, .logical_height = 480};
    Aeron_Init(&config);
    XwStorage_Bind(Aeron_GetVfs());
    if (!XwInstallation_Open(&installation, XW_GAME_VERSION_94, folder, error, size)) { return false; }
    if (!XwConfig_Load(XwStorage_Vfs(), error, size)) { return false; }
    XwStorage_BindInstallations(NULL, installation.vfs, NULL);
    XwPort_SetSkipIntro(sw_script_active() || XwConfig_Settings()->skip_intro);
    if (!XwPort_Init(0)) {
        snprintf(error, size, "The game did not start.");
        return false;
    }
    while (!XwPort_ShouldQuit()) {
        const int32_t delta = sw_frame_begin();
        if (XwPort_ShouldQuit()) { break; }
        // The screen that waits for the GPU's textures.
        if (XwFlightLoading_Active()) { XwFlightLoading_End(); }
        AeronInputSnapshot* input = &g_aeron.input;
        settings_page(delta);
        XwPresentation_MapHostPointer(input);
        XwPort_Tick(delta);
        XwPresentation_SubmitCursor();
        state = XwFlightSim_IsActive() ? "flight" : "menu";
        const uint64_t wake = XwPort_NextWakeDelayUs();
        sw_frame_end(wake < 16667 ? wake : 16667);
    }
    state = "end";
    const int code = XwPort_GetExitCode();
    XwPort_Shutdown();
    XwInstallation_Close(&installation);
    XwConfig_Shutdown();
    XwStorage_Bind(NULL);
    Aeron_Shutdown();
    if (code != 0) { snprintf(error, size, "The game stopped with an error."); }
    return code == 0;
}

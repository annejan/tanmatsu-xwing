// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// X-Wing (1994): the start and the frame loop of OpenXW's
// src/xw_app/application.c, without its settings pages, window and GPU.
#include "sw_embedded.h"
#include "sw_internal.h"
#include "xw/flight/shell_flight.h"
#include "xw/frontend/shipext.h"
#include "xw_app/installation.h"
#include "xw_runtime/audio/output.h"
#include "xw_runtime/config/config.h"
#include "xw_runtime/input/input_bridge.h"
#include "xw_runtime/runtime/flight_loading.h"
#include "xw_runtime/runtime/flight_sim.h"
#include "xw_runtime/runtime/port.h"
#include "xw_runtime/runtime/presentation.h"
#include "xw_runtime/storage/storage.h"

extern char g_shellMissionName[];

static const char* state = "start";

const char* sw_state(void) { return state; }

bool sw_engine_flying(void) { return XwFlightSim_IsActive() && XwInput_GameplayActive(); }

bool XwAudioOutput_Start(int rate, int channels, XwAudioRenderFunc render, void* user) {
    return channels == 2 && sw_sound_start(rate, (sw_render_fn)render, user);
}
void XwAudioOutput_Stop(void) { sw_sound_stop(); }

bool sw_game_command(const char* line) {
    if (strncmp(line, "mission ", 8) == 0) {
        Aeron_LogInfo("script", "mission %s in place of %s", line + 8, g_shellMissionName);
        strcpy(g_shellMissionName, line + 8);
        return true;
    }
    return false;
}

// The engine's own settings page is not here: Escape in flight pauses, and
// the second time goes on.
static bool page_open;

static void settings_page(const AeronInputSnapshot* input) {
    if (XwPort_ConsumeSettingsRequest()) {
        page_open = !page_open;
    } else if (page_open && (input->key_pressed[AERON_KEY_ESCAPE] || input->key_pressed[AERON_KEY_RETURN] ||
                             input->mouse.pressed_buttons != 0)) {
        page_open = false;
    }
    XwPort_SetSettingsOpen(page_open);
}

bool sw_engine_run(const char* folder, char* error, size_t size) {
    static XwInstallation installation;
    char path[160];
    if (!sw_files_start(folder)) {
        snprintf(error, size, "Not enough memory.");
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
        settings_page(input);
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

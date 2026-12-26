/* The start and the frame loop of tie_app (application.c, frame_loop.c) without settings pages, GPU and window. */
#include "headless.h"
#include "aeron/aeron.h"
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
#include "tie_runtime/runtime/runtime.h"
#include "tie_runtime/snapshot/snapshot.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern uint64_t hl_picture, hl_set_bytes, hl_copy_bytes;
void shipext_Set_Mission_Name(const char*);
void xerror_Set_Landru_Exit(int16_t);
bool TieAudioOutput_Start(int rate, int channels, TieAudioRenderFunc render, void* user) {
	(void)channels; hl_render = (void*)render; hl_render_user = user; hl_render_rate = rate;
	printf("[audio] %d Hz\n", rate); return true;
}
void TieAudioOutput_Stop(void) { hl_render = NULL; }
static int hook(const char* l) {
	if (!strncmp(l, "mission ", 8)) { printf("[mission] %s\n", l + 8); shipext_Set_Mission_Name(l + 8); return 1; }
	if (!strcmp(l, "vga")) { extern int32_t f_res; f_res = 0; return 1; }
	if (!strncmp(l, "scene ", 6)) { xerror_Set_Landru_Exit(atoi(l + 6)); return 1; }
	return 0;
}
static int die(const char* what, const char* e) { fprintf(stderr, "%s: %s\n", what, e); return 1; }

int main(int argc, char** argv) {
	if (argc < 5) { fprintf(stderr, "usage: tie <data95> <resources> <userdir> <script> [csv]\n"); return 2; }
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (getenv("HL_DT")) hl_dt_us = atoi(getenv("HL_DT"));
	setenv("XDG_DATA_HOME", argv[3], 1);
	hl_init(argv[4]); hl_custom = hook;
	FILE* csv = argc > 5 ? fopen(argv[5], "w") : NULL;
	AeronConfig c = { .org_name = "scout", .app_name = "tie", .resource_root = argv[2], .logical_width = 1440, .logical_height = 1080 };
	char error[1024] = "";
	hl_instructions();
	Aeron_Init(&c);
	AeronVfs* vfs = Aeron_GetVfs();
	AeronVfs_SetRootOptions(vfs, AERON_VFS_ROOT_USER, AERON_VFS_ROOT_OPTION_CASE_INSENSITIVE_LOOKUP);
	AeronVfs_SetRootOptions(vfs, AERON_VFS_ROOT_TEMP, AERON_VFS_ROOT_OPTION_CASE_INSENSITIVE_LOOKUP);
	TieKeyboardMapping_SetPolicy(TIE_KEYBOARD_PLATFORM_OTHER, false);
	static TieAppConfigState cfg;
	if (!TieAppConfig_Load(vfs, &cfg, error, sizeof error)) return die("config", error);
	TieKeyboardMapping_Install(&cfg.requested.keyboard);
	TieControllerMapping_SetOptions(&cfg.requested.controller);
	TieMouseFlight_SetOptions(&cfg.requested.mouse);
	TieAxisInputHook_SetEnabled(cfg.requested.fix_axis_input_bias);
	static TieInstallation tie95;
	if (!TieInstallation_Open(&tie95, TIE_GAME_VERSION_TIE95, argv[1], argv[2], error, sizeof error)) return die("data", error);
	TieLaunchConfig launch = { 0 };
	if (!TieAppConfig_ResolveLaunch(&cfg.requested, true, false, &launch, error, sizeof error)) return die("launch", error);
	TieProfile_SetFrontend((TieFrontendProfileId)launch.frontend_version);
	TieProfile_SetFlight(&launch.flight_profile);
	hl_heap_report("config read");
	TieRuntimeConfig rc = {
		.storage = { .application_vfs = vfs, .tie95_vfs = tie95.vfs, .frontend_version = launch.frontend_version, .flight_version = launch.flight_profile.version },
		.flight_assets = { .tie95_vfs = tie95.vfs, .source = { .profile = launch.flight_profile, .smooth_angle_degrees = 90, .opt_emissive_strength = 1, .opt_projectile_emissive_strength = 1 } },
		.frontend_profile = (TieFrontendProfileId)launch.frontend_version, .flight_profile = launch.flight_profile,
		.audio = { .midi_backend = { .kind = TIE_MIDI_BACKEND_FM4_OPL3 }, .prefer_tie95_frontend_voices = true, .music_source = TIE_MUSIC_IMUSE,
				   .music_ducking_volume_percent = cfg.requested.music_ducking_volume_percent },
	};
	if (!TieRuntime_Init(&rc, error, sizeof error)) return die("runtime", error);
	if (!TiePresentation_Init(TieFlightAssets_CurrentSource()->presentation_aspect)) return die("presentation", "");
	hl_heap_report("runtime init");
	const TiePresentationLayout* p = TiePresentation_Layout();
	TieInput_SetClassicLayout(&p->frame, &p->classic);
	TieClassicLayer_Init();
	while (TieRuntime_IsActive() && !TieRuntime_ShouldExit() && !Aeron_FatalErrorRequested() && hl_script()) {
		const AeronInputSnapshot* in = Aeron_InputSnapshot();
		TieRuntime_SetWindowActive(true);
		if (TiePresentation_BeginFrame(in, hl_dt_us) & TIE_PRESENTATION_CHANGE_LAYOUT) TieInput_SetClassicLayout(&TiePresentation_Layout()->frame, &TiePresentation_Layout()->classic);
		TieInput_UpdateCapture(TieSnapshot_Current(), false);
		TieClassicLayer_SyncInputExtent();
		uint64_t a = hl_instructions();
		TieInput_UpdateKeyboard(in, false);
		TieInput_BeginFrame(hl_dt_us);
		TieRuntime_Tick(hl_dt_us);
		uint64_t b = hl_instructions();
		if (TieRuntime_FlightResourceReleaseRequested()) TieRuntime_CompleteFlightResourceRelease();
		TieRuntime_ConsumeSettingsMenuRequest();
		hl_audio(hl_dt_us);
		TieClassicLayer_SyncInputExtent();
		if (TieClassicDisplay_OutputKind() == TIE_CLASSIC_OUTPUT_INDEXED_FRAMEBUFFER) TieClassicLayer_Submit(TieClassicFramebuffer_Current());
		if (csv) fprintf(csv, "%d,%s,%llu,%llu\n", hl_frame, hl_label, (unsigned long long)(b - a), (unsigned long long)hl_audio_instr);
		hl_present();
	}
	if (csv) fclose(csv);
	printf("[pictures] %016llx; memset %.1f MB, memcpy %.1f MB\n", (unsigned long long)hl_picture, hl_set_bytes / 1e6, hl_copy_bytes / 1e6);
	return Aeron_FatalErrorRequested();
}

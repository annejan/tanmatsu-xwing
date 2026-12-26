/* The frame loop of xw_app/application.c without settings pages, GPU and window. */
#include "headless.h"
#include "xw_app/installation.h"
#include "xw_runtime/audio/output.h"
#include "xw_runtime/config/config.h"
#include "xw_runtime/runtime/port.h"
#include "xw_runtime/runtime/flight_loading.h"
#include "xw_runtime/runtime/presentation.h"
#include "xw_runtime/snapshot/render_snapshot.h"
#include "xw_runtime/storage/storage.h"
#include <aeron/aeron.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool XwAudioOutput_Start(int rate, int channels, XwAudioRenderFunc render, void* user) {
	(void)channels; hl_render = (void*)render; hl_render_user = user; hl_render_rate = rate;
	printf("[audio] %d Hz\n", rate); return true;
}
void XwAudioOutput_Stop(void) { hl_render = NULL; }

extern uint64_t hl_picture, hl_set_bytes, hl_copy_bytes;
int xw_hook(const char*);
int main(int argc, char** argv) {
	if (argc < 5) { fprintf(stderr, "usage: xw <data94> <resources> <userdir> <script> [csv]\n"); return 2; }
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (getenv("HL_DT")) hl_dt_us = atoi(getenv("HL_DT"));
	setenv("XDG_DATA_HOME", argv[3], 1);
	hl_init(argv[4]);
	hl_custom = xw_hook;
	FILE* csv = argc > 5 ? fopen(argv[5], "w") : NULL;
	AeronConfig c = { .org_name = "scout", .app_name = "xw", .resource_root = argv[2], .logical_width = 640, .logical_height = 480 };
	char error[1024] = "";
	hl_instructions();
	Aeron_Init(&c);
	XwStorage_Bind(Aeron_GetVfs());
	if (!XwConfig_Load(XwStorage_Vfs(), error, sizeof error)) { fprintf(stderr, "config: %s\n", error); return 1; }
	XwInstallation xw94 = { 0 };
	if (!XwInstallation_Open(&xw94, XW_GAME_VERSION_94, argv[1], error, sizeof error)) { fprintf(stderr, "data: %s\n", error); return 1; }
	XwStorage_BindInstallations(NULL, xw94.vfs, NULL);
	hl_heap_report("config read");
	XwRenderSnapshot_Init();
	XwPort_SetSkipIntro(getenv("HL_INTRO") == NULL);
	if (!XwPort_Init(0)) { fprintf(stderr, "port init failed\n"); return 1; }
	hl_heap_report("port init");
	while (!XwPort_ShouldQuit() && hl_script()) {
		if (XwFlightLoading_Active()) XwFlightLoading_End(); /* nothing to upload to a GPU */
		XwPresentation_MapHostPointer((AeronInputSnapshot*)Aeron_InputSnapshot());
		uint64_t a = hl_instructions();
		XwPort_Tick(hl_dt_us);
		uint64_t b = hl_instructions();
		hl_audio(hl_dt_us);
		XwPresentation_SubmitCursor();
		if (csv) fprintf(csv, "%d,%s,%llu,%llu\n", hl_frame, hl_label, (unsigned long long)(b - a), (unsigned long long)hl_audio_instr);
		hl_present();
	}
	if (csv) fclose(csv);
	printf("[pictures] %016llx; memset %.1f MB, memcpy %.1f MB\n", (unsigned long long)hl_picture, hl_set_bytes / 1e6, hl_copy_bytes / 1e6);
	return XwPort_GetExitCode();
}

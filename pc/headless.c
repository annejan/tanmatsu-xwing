#include "headless.h"
#include "internal.h"
#include <linux/perf_event.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>

AeronRuntime g_aeron;
int hl_frame, hl_dt_us = 33333;
uint64_t hl_audio_instr;
const char* hl_label = "start";
int (*hl_custom)(const char*);
void (*hl_render)(void*, int16_t*, int);
void* hl_render_user;
int hl_render_rate = 48000;

/* ---- instruction counter ---- */
static int perf_fd = -1;
uint64_t hl_instructions(void) {
	uint64_t v = 0;
	if (perf_fd < 0) {
		struct perf_event_attr a = { .type = PERF_TYPE_HARDWARE, .size = sizeof a, .config = PERF_COUNT_HW_INSTRUCTIONS,
									 .exclude_kernel = 1, .exclude_hv = 1 };
		perf_fd = (int)syscall(SYS_perf_event_open, &a, 0, -1, -1, 0);
		if (perf_fd < 0) { perror("perf_event_open"); return 0; }
	}
	if (read(perf_fd, &v, 8) != 8) return 0;
	return v;
}

/* ---- heap: peak of live bytes, by wrapping the allocator ---- */
static size_t live, peak, count;
size_t hl_peak_reset(void) { size_t p = peak; peak = live; return p; }
void* __real_malloc(size_t); void* __real_calloc(size_t, size_t); void* __real_realloc(void*, size_t); void __real_free(void*);
static void grow(void* p) { if (p) { size_t now = __atomic_add_fetch(&live, malloc_usable_size(p), __ATOMIC_RELAXED); if (now > peak) peak = now; ++count; } }
static void* big(void* p, size_t n) { if (p && n >= 200000 && getenv("HL_BIG")) fprintf(stderr, "[big] frame %d %zu from %p %p\n", hl_frame, n, __builtin_return_address(1), __builtin_return_address(2)); return p; }
void* __wrap_malloc(size_t n) { void* p = __real_malloc(n); grow(p); return big(p, n); }
void* __wrap_calloc(size_t a, size_t b) { void* p = __real_calloc(a, b); grow(p); return big(p, a * b); }
void* __wrap_realloc(void* o, size_t n) { size_t was = o ? malloc_usable_size(o) : 0; void* p = __real_realloc(o, n); if (p) { live -= was; grow(p); } return p; }
void __wrap_free(void* p) { if (p) { live -= malloc_usable_size(p); --count; } __real_free(p); }
void hl_heap_report(const char* what) {
	printf("[heap] frame %d %s: live %.2f MB, peak since last %.2f MB, blocks %zu\n", hl_frame, what, live / 1048576.0, peak / 1048576.0, count);
	hl_peak_reset();
}

/* ---- the clock ---- */
static uint64_t clock_us;
uint64_t Aeron_NowUs(void) { return clock_us; }
double Aeron_DisplayRefreshRate(void) { return 60; }
double Aeron_PresentationRate(void) { return 1e6 / hl_dt_us; }
int Aeron_SetPresentationVsyncDivisor(int d) { (void)d; return 1; }
int Aeron_PresentationVsyncDivisor(void) { return 1; }
void Aeron_WaitForNextFrame(uint64_t us) { (void)us; }
void Aeron_RefreshPresentationTiming(void) {}
uint64_t Aeron_TimeFrameStartUs(void) { return clock_us; }

/* ---- lifetime ---- */
void Aeron_CopyString(char* d, size_t n, const char* s) { if (n) snprintf(d, n, "%s", s ? s : ""); }
int Aeron_Init(const AeronConfig* c) {
	memset(&g_aeron, 0, sizeof g_aeron);
	Aeron_InitVfs(c);
	g_aeron.initialized = 1;
	g_aeron.logical_width = 640; g_aeron.logical_height = 480;
	g_aeron.input.has_focus = 1; g_aeron.input.window_width = 640; g_aeron.input.window_height = 480;
	return 1;
}
void Aeron_Shutdown(void) {}
void Aeron_RequestQuit(void) { g_aeron.quit_requested = 1; }
int Aeron_QuitRequested(void) { return g_aeron.quit_requested; }
void Aeron_RequestFatalRendererError(const char* o) { Aeron_RequestFatalError("renderer", o); }
const char* Aeron_RenderLastError(void) { return "no GPU"; }
AeronVfs* Aeron_GetVfs(void) { return &g_aeron.vfs; }
int Aeron_SetLogicalSize(int w, int h) { g_aeron.logical_width = w; g_aeron.logical_height = h; return 1; }
int Aeron_GetLogicalSize(int* w, int* h) { *w = g_aeron.logical_width; *h = g_aeron.logical_height; return 1; }
int Aeron_GetWindowSize(int* w, int* h) { *w = 640; *h = 480; return 1; }
int Aeron_GetPresentationPixelSize(int* w, int* h) { *w = 640; *h = 480; return 1; }
int Aeron_SetFullscreen(int f) { (void)f; return 1; }
int Aeron_Fullscreen(void) { return 0; }
void Aeron_RaiseWindow(void) {}
void Aeron_PumpEvents(void) {}
int Aeron_SetHostCursorVisible(int v) { (void)v; return 1; }
int Aeron_SetRelativeMouseMode(int e) { g_aeron.relative_mouse_enabled = e; return 1; }
int Aeron_RelativeMouseMode(void) { return g_aeron.relative_mouse_enabled; }
int Aeron_WarpMouseLogical(int x, int y) { g_aeron.input.mouse.x = g_aeron.input.mouse.raw_x = x; g_aeron.input.mouse.y = g_aeron.input.mouse.raw_y = y; return 1; }
int Aeron_ShowMessageBox(const AeronMessageBoxOptions* o, int* b) { (void)o; if (b) *b = 0; return 0; }
int Aeron_OutputSupportsHdr(void) { return 0; }
int Aeron_SetOutputHdr(int e) { (void)e; return 1; }
int Aeron_OutputHdrEnabled(void) { return 0; }

/* ---- script: "<frame> <command>", frames counted from the previous line with "+n" ---- */
static char* lines[4096]; static int line_frame[4096], line_count, line_next;
void hl_init(const char* path) {
	FILE* f = fopen(path, "r"); char buf[256]; int at = 0;
	if (!f) { perror(path); exit(2); }
	while (fgets(buf, sizeof buf, f)) {
		char* p = buf; buf[strcspn(buf, "\n#")] = 0;
		if (!*p) continue;
		at = *p == '+' ? at + atoi(p + 1) : atoi(p);
		p = strchr(p, ' '); if (!p) continue;
		line_frame[line_count] = at; lines[line_count++] = strdup(p + 1);
	}
	fclose(f);
}
static struct { int key, until; } held[16]; static char shot[128];
static void event(int key, int down) {
	AeronInputSnapshot* in = &g_aeron.input;
	uint8_t mod = AeronKey_Modifier(key), mods = 0;
	in->key_down[key] = down;
	if (down) { in->key_pressed[key] = 1; ++in->key_typed[key]; } else in->key_released[key] = 1;
	for (int k = AERON_KEY_LCTRL; k <= AERON_KEY_RGUI; ++k) if (in->key_down[k]) mods |= AeronKey_Modifier(k);
	if (down && (mods & AERON_KEY_MOD_ALT) && !mod) ++in->key_alt_typed[key];
	if (in->key_event_count < AERON_KEY_EVENT_CAPACITY)
		in->key_events[in->key_event_count++] = (AeronKeyEvent) { .chord = { key, mods }, .down = down };
}
static void hold(const char* name, int frames) {
	AeronKey k; char n[64]; snprintf(n, sizeof n, "%s", name); for (char* c = n; *c; ++c) if (*c == '_') *c = ' ';
	if (!AeronKey_FromName(n, &k)) { fprintf(stderr, "no key %s\n", n); return; }
	event(k, 1);
	for (int i = 0; i < 16; ++i) if (!held[i].key) { held[i].key = k; held[i].until = hl_frame + frames; return; }
}
int hl_script(void) {
	AeronInputSnapshot* in = &g_aeron.input;
	++hl_frame; clock_us += hl_dt_us; g_aeron.last_frame_us = clock_us;
	Aeron_BeginInputFrame(in);
	g_aeron.render_layer_count = 0;
	for (int i = 0; i < 16; ++i) if (held[i].key && hl_frame >= held[i].until) { event(held[i].key, 0); held[i].key = 0; }
	static int up; if (up) { in->mouse.buttons &= ~up; in->mouse.released_buttons |= up; up = 0; }
	while (line_next < line_count && line_frame[line_next] <= hl_frame) {
		char* l = lines[line_next++]; char a[64] = "", b[64] = ""; int x, y, n = 3;
		if (sscanf(l, "key %63s %d", a, &n) >= 1) {
			char* plus = strchr(a, '+');
			if (plus) { *plus = 0; hold(a, n + 1); hold(plus + 1, n); } else hold(a, n);
		} else if (!strncmp(l, "type ", 5)) {
			snprintf(in->text, sizeof in->text, "%s", l + 5); in->text_length = strlen(in->text);
			for (char* c = l + 5; *c; ++c) { char s[2] = { *c, 0 }; hold(s, 2); }
		} else if (sscanf(l, "mouse %d %d", &x, &y) == 2) { Aeron_WarpMouseLogical(x * g_aeron.logical_height / 480, y * g_aeron.logical_height / 480); in->mouse.inside_content = 1;
		} else if (sscanf(l, "move %d %d", &x, &y) == 2) { in->mouse.relative_x = x; in->mouse.relative_y = y;
		} else if (!strcmp(l, "click")) { in->mouse.buttons |= 1; in->mouse.pressed_buttons |= 1; up = 1;
		} else if (sscanf(l, "shot %127s", shot) == 1) {
		} else if (!strncmp(l, "label ", 6)) { hl_label = l + 6; hl_heap_report(l + 6);
		} else if (!strcmp(l, "quit")) { hl_heap_report("quit"); g_aeron.quit_requested = 1; return 0;
		} else if (!hl_custom || !hl_custom(l)) fprintf(stderr, "script: %s?\n", l);
	}
	return 1;
}

/* ---- layers ---- */
static AeronPixelLayerDesc layer[64];
AeronRenderSubmission Aeron_SubmitPixelLayer(const AeronPixelLayerDesc* d) {
	if (g_aeron.render_layer_count < 64) layer[g_aeron.render_layer_count++] = *d;
	return 1;
}
static uint8_t screen[480][640][3];
static int texel(const AeronPixelLayerDesc* l, int x, int y, uint8_t* o) {
	const uint8_t* row = (const uint8_t*)l->frame.pixels + (size_t)y * l->frame.pitch;
	switch (l->frame.format) {
		case AERON_PIXEL_FORMAT_INDEX8: { AeronPaletteEntry p = l->frame.palette[row[x]]; o[0] = p.r; o[1] = p.g; o[2] = p.b; return 1; }
		case AERON_PIXEL_FORMAT_RGB565: { uint16_t v = ((const uint16_t*)row)[x]; o[0] = v >> 11 << 3; o[1] = (v >> 5 & 63) << 2; o[2] = (v & 31) << 3; return 1; }
		case AERON_PIXEL_FORMAT_RGBA8888: memcpy(o, row + 4 * x, 3); return row[4 * x + 3] > 127;
		case AERON_PIXEL_FORMAT_XRGB8888: case AERON_PIXEL_FORMAT_ARGB8888: case AERON_PIXEL_FORMAT_BGRA8888:
			o[0] = row[4 * x + 2]; o[1] = row[4 * x + 1]; o[2] = row[4 * x]; return 1;
		default: return 0;
	}
}
uint64_t hl_picture = 14695981039346656037ull; /* FNV-1a over every 8-bit layer of every frame */
static void hash(const uint8_t* p, size_t n) { while (n--) hl_picture = (hl_picture ^ *p++) * 1099511628211ull; }
int hl_present(void) {
	for (int i = 0; i < g_aeron.render_layer_count; ++i) if (layer[i].frame.bpp == 8 || layer[i].frame.width == 320) hash(layer[i].frame.pixels, (size_t)layer[i].frame.width * layer[i].frame.height);
	if (!shot[0]) return 1;
	memset(screen, 0, sizeof screen);
	int H = g_aeron.logical_height, off = (g_aeron.logical_width * 480 / H - 640) / 2;
	for (int i = 0; i < g_aeron.render_layer_count; ++i) {
		const AeronPixelLayerDesc* l = &layer[i]; AeronRectI r = l->logical_rect;
		r.x = r.x * 480 / H; r.y = r.y * 480 / H; r.width = r.width * 480 / H; r.height = r.height * 480 / H;
		for (int y = 0; y < r.height; ++y) for (int x = 0; x < r.width; ++x) {
			int X = r.x + x - off, Y = r.y + y; uint8_t c[3];
			if (X < 0 || Y < 0 || X >= 640 || Y >= 480) continue;
			if (texel(l, x * l->frame.width / r.width, y * l->frame.height / r.height, c)) memcpy(screen[Y][X], c, 3);
		}
		printf("[layer] %s: %dx%d format %d\n", shot, l->frame.width, l->frame.height, l->frame.format);
	}
	FILE* f = fopen(shot, "wb");
	if (f) { fprintf(f, "P6 640 480 255\n"); fwrite(screen, 1, sizeof screen, f); fclose(f); }
	shot[0] = 0;
	return 1;
}
void hl_audio(int32_t us) {
	static int64_t owed; static int16_t buf[256 * 2]; static FILE* wav;
	if (!hl_render) return;
	owed += (int64_t)us * hl_render_rate / 1000;
	uint64_t t = hl_instructions();
	while (owed >= 256000) {
		hl_render(hl_render_user, buf, 256); owed -= 256000;
		if (getenv("HL_PCM")) { if (!wav) wav = fopen(getenv("HL_PCM"), "wb"); fwrite(buf, 4, 256, wav); }
	}
	hl_audio_instr = hl_instructions() - t;
}

/* ---- small parts that the settings reader needs ---- */
int AeronSceneSettings_Load() { return 1; }	   /* settings of the GPU renderer */
int AeronSceneSettings_Overlay() { return 1; }
int Aeron_FatalErrorRequested(void) { return g_aeron.fatal_error_requested; }
/* Never a window on the desktop. */
bool SDL_ShowSimpleMessageBox(SDL_MessageBoxFlags f, const char* t, const char* m, SDL_Window* w) { (void)f; (void)w; fprintf(stderr, "[message box] %s: %s\n", t, m); return true; }

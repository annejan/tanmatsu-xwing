// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// The host that the games expect (aeron/include/aeron/*.h), without a window
// and a GPU. The games hand over one 8-bit picture with 256 colours in each
// frame, and at times a small pointer above it. Here they become one RGB565
// picture for the panel.
#include <string.h>

#include "sw_internal.h"
#include "sw_page.h"

AeronRuntime g_aeron;
sw_settings_t sw_settings = {.volume = 70, .sensitivity = 100, .invert = 0};

uint64_t sw_picture_hash = 14695981039346656037ull;
bool     sw_hash_pictures;

static uint64_t frame_start;
static sw_stats_t stats;

// ---- start and end ----

void Aeron_CopyString(char* to, size_t size, const char* from) {
    if (size != 0) { snprintf(to, size, "%s", from != NULL ? from : ""); }
}

int Aeron_Init(const AeronConfig* config) {
    memset(&g_aeron, 0, sizeof(g_aeron));
    Aeron_InitVfs(config);
    g_aeron.initialized         = 1;
    g_aeron.logical_width       = config->logical_width;
    g_aeron.logical_height      = config->logical_height;
    g_aeron.input.has_focus     = 1;
    g_aeron.input.window_width  = config->logical_width;
    g_aeron.input.window_height = config->logical_height;
    frame_start                 = sw_time_us();
    return 1;
}
void Aeron_Shutdown(void) { AeronVfs_DeinitInternal(&g_aeron.vfs); }
void Aeron_RequestQuit(void) { g_aeron.quit_requested = 1; }
int  Aeron_QuitRequested(void) { return g_aeron.quit_requested; }
int  Aeron_FatalErrorRequested(void) { return g_aeron.fatal_error_requested; }
void Aeron_RequestFatalRendererError(const char* what) { Aeron_RequestFatalError("Picture", what); }
const char* Aeron_RenderLastError(void) { return "There is no GPU."; }
AeronVfs*   Aeron_GetVfs(void) { return &g_aeron.vfs; }
int Aeron_ShowMessageBox(const AeronMessageBoxOptions* options, int* button) {
    (void)options;
    if (button != NULL) { *button = 0; }
    return 0;
}

// ---- window: as large as the game's own coordinates ----

int Aeron_SetLogicalSize(int w, int h) {
    g_aeron.logical_width = g_aeron.input.window_width = w;
    g_aeron.logical_height = g_aeron.input.window_height = h;
    return 1;
}
int Aeron_GetLogicalSize(int* w, int* h) { *w = g_aeron.logical_width; *h = g_aeron.logical_height; return 1; }
int Aeron_GetWindowSize(int* w, int* h) { return Aeron_GetLogicalSize(w, h); }
// The size of the picture: the pointer is drawn once, at this size.
int Aeron_GetPresentationPixelSize(int* w, int* h) { *w = 320; *h = 200; return 1; }
int Aeron_SetFullscreen(int on) { (void)on; return 1; }
int Aeron_Fullscreen(void) { return 1; }
void Aeron_RaiseWindow(void) {}
void Aeron_PumpEvents(void) {}
int Aeron_SetHostCursorVisible(int on) { (void)on; return 1; }
int Aeron_SetRelativeMouseMode(int on) { g_aeron.relative_mouse_enabled = on; return 1; }
int Aeron_RelativeMouseMode(void) { return g_aeron.relative_mouse_enabled; }
int Aeron_WarpMouseLogical(int x, int y) {
    g_aeron.input.mouse.x = g_aeron.input.mouse.raw_x = x;
    g_aeron.input.mouse.y = g_aeron.input.mouse.raw_y = y;
    return 1;
}
int Aeron_OutputSupportsHdr(void) { return 0; }
int Aeron_SetOutputHdr(int on) { (void)on; return 1; }
int Aeron_OutputHdrEnabled(void) { return 0; }

// ---- time ----

uint64_t Aeron_NowUs(void) { return sw_time_us(); }
double   Aeron_DisplayRefreshRate(void) { return 60; }
double   Aeron_PresentationRate(void) { return 60; }
int      Aeron_SetPresentationVsyncDivisor(int divisor) { (void)divisor; return 1; }
int      Aeron_PresentationVsyncDivisor(void) { return 1; }

int32_t sw_frame_begin(void) {
    const uint64_t now   = sw_time_us();
    int64_t        delta = (int64_t)(now - frame_start);
    frame_start          = now;
    if (delta > AERON_MAX_DELTA_US) { delta = AERON_MAX_DELTA_US; }
    if (sw_fixed_step_us != 0) { delta = sw_fixed_step_us; }
    g_aeron.last_frame_us      = now;
    g_aeron.render_layer_count = 0;
    Aeron_BeginInputFrame(&g_aeron.input);
    sw_platform_input();
    sw_script_frame((int32_t)delta);
    sw_input_frame(&g_aeron.input, (int32_t)delta);
    return (int32_t)delta;
}

// ---- pictures ----

AeronRenderSubmission Aeron_SubmitPixelLayer(const AeronPixelLayerDesc* desc) {
    if (g_aeron.render_layer_count < AERON_MAX_RENDER_LAYERS) {
        g_aeron.render_layers[g_aeron.render_layer_count].u.pixel = *desc;
        return (AeronRenderSubmission)++g_aeron.render_layer_count;
    }
    return 1;
}

static uint16_t lut[256];

static inline uint16_t rgb565(unsigned r, unsigned g, unsigned b) {
    return (uint16_t)((r & 0xf8) << 8 | (g & 0xfc) << 3 | b >> 3);
}

// `n` is a multiple of 4.
static void SW_FAST convert(uint16_t* restrict to, const uint8_t* restrict from, uint32_t n, const uint16_t* restrict colors) {
    const uint32_t* s = (const uint32_t*)from;
    uint32_t*       d = (uint32_t*)to;
    for (uint32_t i = 0; i < n / 4; i++) {
        const uint32_t p = s[i];
        d[2 * i]         = colors[p & 0xff] | (uint32_t)colors[(p >> 8) & 0xff] << 16;
        d[2 * i + 1]     = colors[(p >> 16) & 0xff] | (uint32_t)colors[p >> 24] << 16;
    }
}

/// A picture of RGBA bytes, multiplied by its opacity, over the other one.
static void overlay(uint16_t* picture, int width, int height, const AeronPixelLayerDesc* l) {
    const int lw = g_aeron.logical_width, lh = g_aeron.logical_height;
    const int x0 = l->logical_rect.x * width / lw, y0 = l->logical_rect.y * height / lh;
    const int w = l->logical_rect.width * width / lw, h = l->logical_rect.height * height / lh;
    for (int y = 0; y < h; y++) {
        const int py = y0 + y;
        if (py < 0 || py >= height) { continue; }
        const uint8_t* row = (const uint8_t*)l->frame.pixels + (size_t)(y * l->frame.height / h) * l->frame.pitch;
        for (int x = 0; x < w; x++) {
            const int px = x0 + x;
            if (px < 0 || px >= width) { continue; }
            const uint8_t* s = row + (size_t)(x * l->frame.width / w) * 4;
            const unsigned a = 255u - s[3];
            if (a == 255) { continue; }
            uint16_t*      d = &picture[py * width + px];
            const unsigned r = s[0] + (*d >> 11 << 3) * a / 255, g = s[1] + (*d >> 5 & 63) * 4 * a / 255,
                           b = s[2] + (*d & 31) * 8 * a / 255;
            *d = rgb565(r > 255 ? 255 : r, g > 255 ? 255 : g, b > 255 ? 255 : b);
        }
    }
}

static void write_shot(const uint16_t* picture, int w, int h) {
    FILE* f = fopen(sw_shot_path, "wb");
    if (f != NULL) {
        fprintf(f, "P6 %d %d 255\n", w, h);
        for (int y = 0; y < h; y++) {
            uint8_t row[640 * 3];
            for (int x = 0; x < w; x++) {
                const uint16_t p = picture[y * w + x];
                row[3 * x]       = (uint8_t)(p >> 11 << 3);
                row[3 * x + 1]   = (uint8_t)((p >> 5 & 63) << 2);
                row[3 * x + 2]   = (uint8_t)((p & 31) << 3);
            }
            fwrite(row, 3, (size_t)w, f);
        }
        fclose(f);
    }
    sw_shot_path[0] = 0;
}

static void show(void) {
    static struct { uint32_t generation; const void* pixels; int count, x, y; unsigned page; } before;
    const AeronPixelLayerDesc* base = NULL;
    const AeronPixelLayerDesc* top  = NULL;
    const int                  n    = g_aeron.render_layer_count;
    for (int i = 0; i < n; i++) {
        const AeronPixelLayerDesc* l = &g_aeron.render_layers[i].u.pixel;
        if (l->frame.format == AERON_PIXEL_FORMAT_INDEX8 && l->frame.palette != NULL && l->frame.width <= 640) {
            base = l;
            top  = NULL;
        } else if (l->frame.format == AERON_PIXEL_FORMAT_RGBA8888) {
            top = l;
        }
    }
    if (base == NULL) { return; }  // the last picture stays while the game loads
    if (sw_hash_pictures) {
        const uint8_t* p = base->frame.pixels;
        for (int i = 0; i < base->frame.width * base->frame.height; i++) { sw_picture_hash = (sw_picture_hash ^ p[i]) * 1099511628211ull; }
    }
    if (sw_shot_path[0] == 0 && base->frame.generation == before.generation && base->frame.pixels == before.pixels &&
        n == before.count && before.page == sw_page_generation() && (top == NULL || (top->logical_rect.x == before.x && top->logical_rect.y == before.y))) {
        return;
    }
    before.generation = base->frame.generation;
    before.pixels     = base->frame.pixels;
    before.count      = n;
    before.page       = sw_page_generation();
    before.x          = top != NULL ? top->logical_rect.x : 0;
    before.y          = top != NULL ? top->logical_rect.y : 0;

    const int w = base->frame.width, h = base->frame.height;
    for (int i = 0; i < 256; i++) { lut[i] = rgb565(base->frame.palette[i].r, base->frame.palette[i].g, base->frame.palette[i].b); }
    const uint64_t started = sw_time_us();
    uint16_t*      picture = sw_video_begin(w, h);
    stats.wait_us += (uint32_t)(sw_time_us() - started);
    if (base->frame.pitch == w) {
        convert(picture, base->frame.pixels, (uint32_t)(w * h), lut);
    } else {
        for (int y = 0; y < h; y++) { convert(picture + y * w, (const uint8_t*)base->frame.pixels + (size_t)y * base->frame.pitch, (uint32_t)w, lut); }
    }
    if (top != NULL) { overlay(picture, w, h, top); }
    sw_page_draw(picture, w, h);
    if (sw_shot_path[0] != 0) { write_shot(picture, w, h); }
    sw_video_show(picture, w, h);
    stats.shown++;
}

void sw_frame_end(uint64_t wait_us) {
    show();
    const uint32_t spent = (uint32_t)(sw_time_us() - frame_start);
    stats.frames++;
    stats.work_us += spent;
    if (spent > stats.longest_us) { stats.longest_us = spent; }
    sw_platform_frame();
    if (sw_fixed_step_us == 0 && wait_us > spent) { sw_sleep_us((uint32_t)(wait_us - spent)); }
}

void sw_stats_take(sw_stats_t* out) {
    *out = stats;
    memset(&stats, 0, sizeof(stats));
    sw_files_stats(&out->read_kb, &out->read_us);
}

void sw_engine_quit(void) { g_aeron.quit_requested = 1; }

// ---- small parts ----

int Aeron_RandomBytes(void* data, size_t size) {
    for (size_t i = 0; i < size; i++) { ((uint8_t*)data)[i] = (uint8_t)sw_random(); }
    return 1;
}
// Settings of the GPU's renderer
int AeronSceneSettings_Load() { return 1; }
int AeronSceneSettings_Overlay() { return 1; }
int Aeron_RumbleController(uint32_t id, uint16_t low, uint16_t high, uint32_t ms) { (void)id; (void)low; (void)high; (void)ms; return 0; }
int Aeron_ControllerHasRumble(uint32_t id) { (void)id; return 0; }

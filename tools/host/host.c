// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// The platform's side of port/sw_port.h on a PC: no window, no sound device.
// The sound is made, 1/60 of a second in each frame, and thrown away or
// written to a file (SW_PCM=<file>).
#define _GNU_SOURCE
#include <linux/perf_event.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#include "sw_port.h"

static pthread_mutex_t audio = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;
static sw_render_fn    render;
static void*           render_user;
static int             render_rate;
static uint16_t*       picture;
extern int             sw_fixed_step_us;

uint64_t sw_time_us(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u;
}
void     sw_sleep_us(uint32_t us) { usleep(us); }
void*    sw_alloc_card(size_t bytes) { return malloc(bytes); }
uint32_t sw_random(void) { return (uint32_t)rand(); }

// Instructions of this process, without the kernel's; 0 where that is not allowed.
static uint64_t instructions(void) {
    static int fd = -2;
    uint64_t   count = 0;
    if (fd == -2) {
        struct perf_event_attr a = {.type = PERF_TYPE_HARDWARE, .size = sizeof(a), .config = PERF_COUNT_HW_INSTRUCTIONS,
                                    .exclude_kernel = 1, .exclude_hv = 1};
        fd = (int)syscall(SYS_perf_event_open, &a, 0, -1, -1, 0);
    }
    return fd >= 0 && read(fd, &count, 8) == 8 ? count : 0;
}

static uint64_t sound_instructions;

void sw_log_line(int level, const char* text) {
    static uint64_t before, sound_before;
    printf("%c %s\n", "IWE"[level], text);
    if (strstr(text, "pictures ") != NULL) {  // a label of the script
        const uint64_t now = instructions();
        printf("  %.1f million instructions since the last label, %.1f of them for sound\n", (double)(now - before) / 1e6,
               (double)(sound_instructions - sound_before) / 1e6);
        before       = now;
        sound_before = sound_instructions;
    }
}

uint16_t* sw_video_begin(int w, int h) {
    (void)w; (void)h;
    if (picture == NULL) { picture = malloc(640 * 480 * 2); }
    return picture;
}
void sw_video_show(uint16_t* p, int w, int h) { (void)p; (void)w; (void)h; }

bool sw_sound_start(int rate, sw_render_fn fn, void* user) {
    render_user = user;
    render_rate = rate;
    render      = fn;
    printf("I sound at %d Hz\n", rate);
    return true;
}
void sw_sound_stop(void) { render = NULL; }
void sw_audio_lock(void) { pthread_mutex_lock(&audio); }
void sw_audio_unlock(void) { pthread_mutex_unlock(&audio); }

void sw_platform_input(void) {}
void sw_platform_frame(void) {
    static int64_t owed;
    static FILE*   pcm;
    static int16_t block[256 * 2];
    if (render == NULL) { return; }
    const uint64_t start = instructions();
    for (owed += (int64_t)render_rate * (sw_fixed_step_us != 0 ? sw_fixed_step_us : 16667); owed >= 256000000; owed -= 256000000) {
        render(render_user, block, 256);
        if (getenv("SW_PCM") != NULL) {
            if (pcm == NULL) { pcm = fopen(getenv("SW_PCM"), "wb"); }
            fwrite(block, 4, 256, pcm);
        }
    }
    sound_instructions += instructions() - start;
}
void sw_platform_fatal(const char* message) {
    printf("E fatal: %s\n", message);
    exit(3);
}

int main(int argc, char** argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: game <folder with the game> <script>\n");
        return 2;
    }
    instructions();
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (!sw_script_load(argv[2])) { perror(argv[2]); return 2; }
    char* folder = realpath(argv[1], NULL);
    if (folder == NULL) { perror(argv[1]); return 2; }
    sw_settings_load(folder);
    char       error[1024] = "";
    const bool good        = sw_engine_run(folder, error, sizeof(error));
    sw_settings_flush();
    sw_stats_t s;
    sw_stats_take(&s);
    printf("%s: %u frames, %u shown, longest %u us, %s\n", good ? "end" : "error", (unsigned)s.frames, (unsigned)s.shown,
           (unsigned)s.longest_us, error);
    return good ? 0 : 1;
}

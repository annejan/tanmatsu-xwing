// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// The audio task (tpk_audio, second core) calls the game's mixer.

#include <string.h>

#include "sdkconfig.h"
#include "sw_port.h"
#include "sw_tanmatsu.h"
#include "bsp/audio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "tpk_audio.h"

static StaticSemaphore_t lock_memory;
static SemaphoreHandle_t sound_lock;
static bool              running;
static sw_render_fn      render;
static void*             render_user;
static volatile uint32_t total_us, longest_us;
static sw_sound_stats_t  counters;  // written by the audio task, read by the heartbeat

static void __attribute__((constructor)) make_lock(void) {
    sound_lock = xSemaphoreCreateRecursiveMutexStatic(&lock_memory);
}

void sw_audio_lock(void) { xSemaphoreTakeRecursive(sound_lock, portMAX_DELAY); }
void sw_audio_unlock(void) { xSemaphoreGiveRecursive(sound_lock); }

static void fill(int16_t* samples, int frames) {
    const int64_t start = esp_timer_get_time();
    render(render_user, samples, (size_t)frames);
    const uint32_t spent = (uint32_t)(esp_timer_get_time() - start);
    total_us             = total_us + spent;
    if (spent > longest_us) {
        longest_us = spent;
    }
#ifndef SW_RELEASE
    static int64_t before;
    const uint32_t gap = before != 0 ? (uint32_t)(start - before) : 0;
    before             = start;
    if (gap > counters.longest_gap_us) { counters.longest_gap_us = gap; }
    if (spent > (uint32_t)frames * 1000000u / CONFIG_TPK_AUDIO_SAMPLE_RATE) { counters.slow++; }
    counters.blocks++;
    for (int i = 0; i < frames * 2; i += 8) {
        const int v = samples[i] < 0 ? -samples[i] : samples[i];
        if (v > counters.peak) { counters.peak = v; }
    }
#ifdef SW_AUTORUN
    memset(samples, 0, (size_t)frames * 4);  // people may sleep beside the badge
#endif
    if ((counters.blocks & 255) == 1) { counters.stack = uxTaskGetStackHighWaterMark(NULL); }
#endif
}

bool sw_sound_start(int rate, sw_render_fn fn, void* user) {
    if (!running) {
        if (rate != CONFIG_TPK_AUDIO_SAMPLE_RATE) {
            return false;
        }
        render      = fn;
        render_user = user;
        tpk_audio_set_volume(sw_settings.volume);  // first: the start must not be louder
        running = tpk_audio_start(fill) == ESP_OK;
#ifdef SW_AUTORUN
        bsp_audio_set_amplifier(false);
#endif
    }
    return running;
}

void sw_sound_stop(void) {
    if (running) {
        running = false;
        tpk_audio_stop();
    }
}

void sw_sound_take_stats(uint32_t* total, uint32_t* longest) {
    *total     = total_us;
    *longest   = longest_us;
    total_us   = 0;
    longest_us = 0;
}

void sw_sound_take_counters(sw_sound_stats_t* out) {
    *out                    = counters;
    counters.peak           = 0;
    counters.longest_gap_us = 0;
}

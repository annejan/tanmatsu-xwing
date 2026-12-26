// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// The audio task (tpk_audio, second core) calls the game's mixer.

#include "sdkconfig.h"
#include "sw_port.h"
#include "sw_tanmatsu.h"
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
}

bool sw_sound_start(int rate, sw_render_fn fn, void* user) {
    if (!running) {
        if (rate != CONFIG_TPK_AUDIO_SAMPLE_RATE) {
            return false;
        }
        render      = fn;
        render_user = user;
        running = tpk_audio_start(fill) == ESP_OK;
        tpk_audio_set_volume(sw_settings.volume);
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

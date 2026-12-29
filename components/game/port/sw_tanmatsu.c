// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// Runs the game on a task of its own and gives it a way out: leaving the
// game and the power button go back to the launcher. After
// tanmatsu-darkforces.

#include "sw_tanmatsu.h"

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "bsp/device.h"
#include "sw_port.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"
#include "tpk_audio.h"
#include "tpk_crashlog.h"
#include "tpk_display.h"
#include "tpk_profiler.h"
#include "tpk_sdlog.h"

static const char TAG[] = "game";

#define GAME_STACK       (256 * 1024)  // in PSRAM
#define LEAVE_TIMEOUT_MS 6000          // for the game to stop and write its files
#define SAVE_TIMEOUT_MS  2000          // for those files alone

static TaskHandle_t game_task_handle;
static sw_fatal_fn  show_error;

// Who has the way out: the game that writes its files, or a second press of
// the power button that does not wait for a game that hangs.
enum { RUNNING, SAVING, SAVED, LEAVING };
static atomic_int stage = RUNNING;

void sw_platform_saving(void) {
    int expected = RUNNING;
    if (!atomic_compare_exchange_strong(&stage, &expected, SAVING)) {
        for (;;) {
            vTaskDelay(portMAX_DELAY);
        }
    }
}

// Where every way out ends.
static void __attribute__((noreturn)) quit_to_launcher(const char* error) {
    static atomic_flag quitting = ATOMIC_FLAG_INIT;
    if (atomic_flag_test_and_set(&quitting)) {
        for (;;) {
            vTaskDelay(portMAX_DELAY);
        }
    }
    tpk_crashlog_pause(true);
    int expected = RUNNING;
    if (!atomic_compare_exchange_strong(&stage, &expected, LEAVING)) {
        for (int ms = 0; ms < SAVE_TIMEOUT_MS && atomic_load(&stage) == SAVING; ms += 10) {
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }
    ESP_LOGI(TAG, "Quitting to the launcher");
#ifdef SW_AUTORUN
    sw_refresh_log();
    ESP_LOGI(TAG, "AUTORUN done");
    if (error != NULL) {
        ESP_LOGE(TAG, "BAD: %s", error);
        error = NULL;  // nobody is there to press a key
    }
#endif
#if !defined(SW_RELEASE) && !defined(SW_AUTORUN)
    tpk_profiler_stop(SW_GAME_DIR "/profile.bin");
#endif
    // Nothing may run on that could hold the badge on a blank screen.
    sw_sound_stop();
    sw_video_stop();
    sw_keys_stop();
    sw_usb_stop();
    tpk_sdlog_flush();
    if (error != NULL && show_error != NULL) {
        show_error(error);  // waits for a key and goes to the launcher
    }
    tpk_sdlog_stop();
    bsp_device_restart_to_launcher();
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}

// exit() from anywhere in the engine.
void __wrap_exit(int status) {
    ESP_LOGI(TAG, "exit(%d)", status);
    quit_to_launcher(NULL);
}

static void leave_task(void* arg) {
    (void)arg;
    // A second press wakes this task early.
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(LEAVE_TIMEOUT_MS));
    ESP_LOGW(TAG, "Leaving without waiting for the game");
    quit_to_launcher(NULL);
}

void sw_tanmatsu_leave(void) {
    static TaskHandle_t leaving;
    if (leaving != NULL) {
        xTaskNotifyGive(leaving);
        return;
    }
    ESP_LOGI(TAG, "Power button: the game stops");
    sw_engine_quit();
    // 8 KB: the quit flushes files and stops USB on this stack.
    xTaskCreatePinnedToCore(leave_task, "sw-leave", 8192, NULL, 7, &leaving, 1);
}

void sw_platform_note(char* text, size_t size) {
    static tpk_display_stats_t before;
    tpk_display_stats_t        now;
    tpk_display_get_stats(&now);
    const int n = snprintf(text, size, "panel got %u, %u replaced, %u without a signal", (unsigned)(now.presented - before.presented),
                           (unsigned)(now.replaced - before.replaced), (unsigned)(now.signal_timeouts - before.signal_timeouts));
    before = now;
#ifdef SW_AUTORUN
    if (n > 0 && (size_t)n + 2 < size) {
        strcpy(text + n, "; ");
        sw_refresh_note(text + n + 2, size - (size_t)n - 2);
    }
#else
    (void)n;
#endif
}

uint32_t sw_random(void) { return esp_random(); }

uint64_t sw_time_us(void) { return (uint64_t)esp_timer_get_time(); }

// 128: a line of the L2 cache. A buffer that is not aligned to one goes
// through the driver's own few sectors.
void* sw_alloc_card(size_t bytes) { return heap_caps_aligned_alloc(128, bytes, MALLOC_CAP_SPIRAM); }

// To the nearest tick; the game's clock evens it out.
void sw_sleep_us(uint32_t us) {
    const TickType_t ticks = pdMS_TO_TICKS((us + 500) / 1000);
    if (ticks != 0) { vTaskDelay(ticks); }
}

void sw_log_line(int level, const char* line) {
    if (level >= 2) {
        ESP_LOGE("sw", "%s", line);
    } else if (level == 1) {
        ESP_LOGW("sw", "%s", line);
    } else {
        ESP_LOGI("sw", "%s", line);
    }
}

void sw_platform_input(void) {
    sw_keys_pump();
    sw_usb_pump();
}

void sw_platform_frame(void) {
    static int volume = -1;
    if (volume != sw_settings.volume) {  // the settings page or the volume keys
        volume = sw_settings.volume;
        tpk_audio_set_volume(volume);
    }
    sw_settings_tick();
    tpk_crashlog_progress();
}

void sw_platform_fatal(const char* message) {
    ESP_LOGE(TAG, "%s", message);
    quit_to_launcher(message);
}

static void game_task(void* arg) {
    (void)arg;
    static char error[400];
#ifdef SW_AUTORUN
    extern const char script[] asm("_binary_sw_autorun_start");
    sw_files_user_folder(SW_WRITE_DIR);
    if (!sw_script_text(script, SW_WRITE_DIR)) { quit_to_launcher("No script."); }
    ESP_LOGI(TAG, "AUTORUN start");
#elif !defined(SW_RELEASE)
    // A run with nobody at the keys. Renamed, so that the next start is a
    // normal one.
    if (sw_script_load(SW_GAME_DIR "/autorun.txt")) {
        remove(SW_GAME_DIR "/autorun-done.txt");
        rename(SW_GAME_DIR "/autorun.txt", SW_GAME_DIR "/autorun-done.txt");
        ESP_LOGI(TAG, "Running autorun.txt");
    }
#endif
    sw_settings_load(SW_WRITE_DIR);
#ifdef SW_AUTORUN
    sw_settings.volume = 0;  // and no sound at all: sw_sound.c
#endif
    const bool ok = sw_engine_run(SW_GAME_DIR, error, sizeof(error));
    sw_settings_flush();
    atomic_store(&stage, SAVED);
    ESP_LOGI(TAG, "The game ended: %s", ok ? "as asked" : error);
    quit_to_launcher(ok ? NULL : error);
}

// A failed allocation is logged at once, at most 5 lines a second.
static void alloc_failed(size_t size, uint32_t caps, const char* function) {
    static int64_t window;
    static int     lines;
    const int64_t  now = esp_timer_get_time();
    if (now - window > 1000000) {
        window = now;
        lines  = 0;
    }
    if (++lines <= 5) {
        ESP_LOGW(TAG, "Allocation of %u bytes (caps 0x%x) failed in %s; internal %u free, PSRAM %u free", (unsigned)size,
                 (unsigned)caps, function ? function : "?", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    }
}

#ifndef SW_RELEASE
// Free sizes only: walking the heap for the largest block made the panel
// blink in tanmatsu-fallout.
static void heartbeat_task(void* arg) {
    (void)arg;
    int64_t last = esp_timer_get_time();
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(4000));
        uint32_t sound, sound_longest;
        sw_sound_take_stats(&sound, &sound_longest);
        const int64_t now  = esp_timer_get_time();
        const float   secs = (float)(now - last) / 1e6f;
        last               = now;
        // A script takes the numbers of the game itself.
        if (!sw_script_active()) {
            sw_stats_t g;
            sw_stats_take(&g);
            const float n = g.frames ? (float)g.frames : 1.0f;
            ESP_LOGI(TAG, "%s: %.1f turns/s, %.1f shown/s; turn %.1f ms (longest %.1f), %.1f waiting; card %u KB in %u ms", sw_state(),
                     (float)g.frames / secs, (float)g.shown / secs, (float)g.work_us / 1000.0f / n, (float)g.longest_us / 1000.0f,
                     (float)g.wait_us / 1000.0f / n, (unsigned)g.read_kb, (unsigned)(g.read_us / 1000));
        }
        ESP_LOGI(TAG, "sound %.1f%% (longest %.1f ms); internal %u free (least %u), PSRAM %u free (least %u), stack %u left",
                 (float)sound / 10000.0f / secs, (float)sound_longest / 1000.0f,
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM), (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM),
                 (unsigned)uxTaskGetStackHighWaterMark(game_task_handle));
        sw_sound_stats_t c;
        sw_sound_take_counters(&c);
        const TaskHandle_t keys = xTaskGetHandle("sw-keys"), usb = xTaskGetHandle("sw-usb");
        ESP_LOGI(TAG, "audio: %u blocks, %u slow, longest gap %.1f ms, peak %d; stacks left: audio %u, keys %u, usb %u, heartbeat %u",
                 (unsigned)c.blocks, (unsigned)c.slow, (float)c.longest_gap_us / 1000.0f, c.peak, (unsigned)c.stack,
                 keys != NULL ? (unsigned)uxTaskGetStackHighWaterMark(keys) : 0, usb != NULL ? (unsigned)uxTaskGetStackHighWaterMark(usb) : 0,
                 (unsigned)uxTaskGetStackHighWaterMark(NULL));
        tpk_sdlog_sync();
    }
}
#endif

void sw_tanmatsu_start(sw_fatal_fn fatal) {
    show_error = fatal;
    heap_caps_register_failed_alloc_callback(alloc_failed);
    if (!sw_video_start()) {
        quit_to_launcher("Not enough memory for the display.");
    }
    sw_keys_start();
    sw_usb_start();
    if (xTaskCreatePinnedToCoreWithCaps(game_task, "sw-game", GAME_STACK, NULL, 5, &game_task_handle, 0,
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        quit_to_launcher("Not enough memory to start the game.");
    }
#ifndef SW_RELEASE
    xTaskCreatePinnedToCore(heartbeat_task, "sw-heartbeat", 6144, NULL, 2, NULL, 1);
#ifndef SW_AUTORUN
    tpk_profiler_start(game_task_handle, 0);
#endif
#endif
    tpk_crashlog_watch();
}

// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// Brings up the badge, reports a crash of the previous run, mounts the SD
// card and hands over to the game (components/game), which checks its files
// itself. From tanmatsu-darkforces (be88976).
//
// The order is the port kit's (examples/minimal/main/main.c): the crash
// record first, then the SD log, the build stamp and the report. A run after
// a crash only reports it and goes back to the launcher. A message closes on
// a key press only.

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "bsp/device.h"
#include "bsp/display.h"
#include "bsp/input.h"
#include "bsp/storage.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sw_port.h"
#include "sw_tanmatsu.h"
#include "nvs_flash.h"
#include "pax_fonts.h"
#include "pax_gfx.h"
#include "pax_text.h"
#include "tpk_audio.h"
#include "tpk_crashlog.h"
#include "tpk_sdlog.h"

static const char TAG[] = "main";

// A picture as large as the panel, turned the way the panel is, with the
// title on it. Only before the game owns the display.
static bool screen_begin(pax_buf_t* fb, size_t* h_res, size_t* v_res) {
    bsp_display_color_format_t format = 0;
    bsp_display_endianness_t   endian = 0;
    if (bsp_display_get_parameters(h_res, v_res, &format, &endian) != ESP_OK) {
        return false;
    }
    pax_buf_init(fb, NULL, *h_res, *v_res, PAX_BUF_16_565RGB);
    pax_buf_reversed(fb, endian == BSP_DISPLAY_ENDIAN_BIG);
    switch (bsp_display_get_default_rotation()) {
        case BSP_DISPLAY_ROTATION_90:
            pax_buf_set_orientation(fb, PAX_O_ROT_CCW);
            break;
        case BSP_DISPLAY_ROTATION_180:
            pax_buf_set_orientation(fb, PAX_O_ROT_HALF);
            break;
        case BSP_DISPLAY_ROTATION_270:
            pax_buf_set_orientation(fb, PAX_O_ROT_CW);
            break;
        default:
            break;
    }
    pax_background(fb, 0xFF000000);
    pax_draw_text(fb, 0xFFD0A040, pax_font_sky_mono, 24, 48, 40, SW_TITLE);
    return true;
}

static void screen_end(pax_buf_t* fb, size_t h_res, size_t v_res, const char* footer) {
    pax_draw_text(fb, 0xFFA0A0A0, pax_font_sky_mono, 16, 48, pax_buf_get_height(fb) - 56, footer);
    bsp_display_blit(0, 0, h_res, v_res, pax_buf_get_pixels(fb));
    bsp_display_wait(UINT32_MAX);
    pax_buf_destroy(fb);
}

// Breaks the lines that are wider than the panel at a space.
static void wrap(char* text, int columns) {
    char* space = NULL;
    int   used  = 0;
    for (char* c = text; *c != 0; c++) {
        if (*c == '\n') {
            used  = 0;
            space = NULL;
            continue;
        }
        if (*c == ' ') {
            space = c;
        }
        if (++used > columns && space != NULL) {
            *space = '\n';
            used   = (int)(c - space);
            space  = NULL;
        }
    }
}

static void show_screen(const char* message, const char* footer) {
    pax_buf_t fb    = {0};
    size_t    h_res = 0, v_res = 0;
    if (screen_begin(&fb, &h_res, &v_res)) {
        static char text[400];
        const int   letter = (int)pax_text_size(pax_font_sky_mono, 16, "M").x;
        strlcpy(text, message, sizeof(text));
        wrap(text, (pax_buf_get_width(&fb) - 2 * 48) / (letter > 0 ? letter : 9));
        pax_draw_text(&fb, 0xFFFFFFFF, pax_font_sky_mono, 16, 48, 80, text);
        screen_end(&fb, h_res, v_res, footer);
    }
}

#ifdef SW_AUTORUN
// The last way out of a run with nobody there, from before the card is
// mounted until the launcher is back. First as the power button does, then
// without asking anyone.
static void watchdog_task(void* arg) {
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(SW_AUTORUN_SECONDS * 1000));
    ESP_LOGE(TAG, "BAD: the time is up");
    sw_tanmatsu_leave();
    vTaskDelay(pdMS_TO_TICKS(15000));
    bsp_device_restart_to_launcher();
}
#endif

// Shows a message until a key goes down, then returns to the launcher.
static void fatal_message(const char* message) {
    ESP_LOGE(TAG, "%s", message);
    tpk_sdlog_flush();
    show_screen(message, "Press any key to return to the launcher");
#ifdef SW_AUTORUN
    vTaskDelay(pdMS_TO_TICKS(3000));
    tpk_sdlog_stop();
    bsp_device_restart_to_launcher();
#endif
    QueueHandle_t queue = NULL;
    if (bsp_input_get_queue(&queue) == ESP_OK) {
        // A key that was down when the game stopped is released about now:
        // that is not an answer. A mouse sends no scancodes.
        vTaskDelay(pdMS_TO_TICKS(500));
        xQueueReset(queue);
        bsp_input_event_t event;
        while (xQueueReceive(queue, &event, portMAX_DELAY) == pdTRUE) {
            if (event.type == INPUT_EVENT_TYPE_SCANCODE &&
                (event.args_scancode.scancode & BSP_INPUT_SCANCODE_RELEASE_MODIFIER) == 0) {
                break;
            }
            if (event.type == INPUT_EVENT_TYPE_ACTION && event.args_action.type == BSP_INPUT_ACTION_TYPE_POWER_BUTTON &&
                event.args_action.state) {
                break;
            }
        }
    }
    tpk_sdlog_stop();
    bsp_device_restart_to_launcher();
}

// The engine opens a few files at a time. The BSP owns the SD card. A card that was busy in the launcher a moment ago
// can need a second try.
static esp_err_t mount_sd_card(void) {
    esp_err_t err = ESP_FAIL;
    for (int attempt = 0; attempt < 3; attempt++) {
        err = bsp_storage_mount_advanced(BSP_STORAGE_TYPE_SDCARD, SW_SD_MOUNT, 20, false);
        if (err == ESP_OK) {
            return ESP_OK;
        }
        ESP_LOGW(TAG, "SD mount attempt %d failed: %s", attempt + 1, esp_err_to_name(err));
        vTaskDelay(pdMS_TO_TICKS(300));
    }
    return err;
}

void app_main(void) {
    const bool crashed = tpk_crashlog_pending();
#ifdef SW_AUTORUN
    xTaskCreatePinnedToCore(watchdog_task, "sw-watchdog", 4096, NULL, 20, NULL, 1);
#endif

    // Never erase NVS here: the launcher's settings (WiFi) live in it.
    nvs_flash_init();

    const bsp_configuration_t bsp_configuration = {
        .display =
            {
                .requested_color_format = BSP_DISPLAY_COLOR_FORMAT_16_565RGB,
                .num_fbs                = 2,  // the PPA draws into one while the other is on screen
            },
    };
    esp_err_t res = bsp_device_initialize(&bsp_configuration);
    if (res != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize the BSP: %s", esp_err_to_name(res));
        bsp_device_restart_to_launcher();
        return;
    }

    if (mount_sd_card() != ESP_OK) {
        if (crashed) {
            bsp_device_restart_to_launcher();
        }
        fatal_message("No SD card found.\n\nCopy the files of " SW_NAME " to the folder\n" SW_FOLDER " on the SD card.");
        return;
    }

    mkdir(SW_GAME_DIR, 0777);
#ifdef SW_AUTORUN
    mkdir(SW_WRITE_DIR, 0777);
#endif
#ifndef SW_RELEASE
    // No serial console on the Tanmatsu: the log goes to the card.
    tpk_sdlog_start(SW_WRITE_DIR "/log.txt", SW_WRITE_DIR "/log.old.txt");
#endif
#ifdef SW_TEST
    esp_log_level_set("*", ESP_LOG_INFO);
#endif
    esp_log_level_set("BADGE_HID_HOST", ESP_LOG_WARN);

    // The build stamp changes at every link: it names the build of this log.
    const esp_app_desc_t* app = esp_app_get_description();
    char                  elf[17];
    esp_app_get_elf_sha256(elf, sizeof(elf));
    ESP_LOGI(TAG, "%s for Tanmatsu %s, ELF %s", SW_NAME, app->version, elf);

    // A crash early in start-up must not take its own report with it.
    tpk_crashlog_report();
    tpk_crashlog_report_stall();
    tpk_sdlog_flush();
    if (crashed) {
        // This run only reports the crash of the previous one.
        tpk_sdlog_stop();
        bsp_device_restart_to_launcher();
        return;
    }

    show_screen("Loading...", "Power button: leave the game");
    tpk_sdlog_flush();
    // The volume that the player set in the launcher. One that the player set in
    // the game replaces it (sw_settings_load()). Here and not in the game's
    // task, because it reads the flash chip, which a task with its stack in
    // PSRAM must not do.
    sw_settings.volume = tpk_audio_launcher_volume();
    sw_tanmatsu_start(fatal_message);
}

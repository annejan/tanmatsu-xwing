// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// Pictures on the panel. The game's task fills an RGB565 picture, then
// tpk_display scales and turns it on the second core while the game goes on.
// Three pictures: one is read by the scaler, one may wait, one is drawn.
// 320x200 was made for pixels that are 1.2 times as tall as wide, 640x480
// for square ones: both fill 640x480 of the panel.
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sw_port.h"
#include "sw_tanmatsu.h"
#include "tpk_display.h"

static const char TAG[] = "sw-video";

#ifdef SW_GAME_TIE
#define MAX_WIDTH  640
#define MAX_HEIGHT 480
#else
#define MAX_WIDTH  320
#define MAX_HEIGHT 200
#endif

static uint16_t* pictures[3];
static unsigned  next_picture;
static int       width, height;

bool sw_video_start(void) {
    for (int i = 0; i < 3; i++) {
        pictures[i] = tpk_display_alloc_buffer(MAX_WIDTH, MAX_HEIGHT);
        if (pictures[i] == NULL) { return false; }
    }
    width  = 320;
    height = 200;
    tpk_display_set_pixel_aspect(1.2f);  // counts at the next init or size
    return tpk_display_init(320, 200) == ESP_OK;
}

void sw_video_stop(void) { tpk_display_present_wait_ms(500); }

uint16_t* sw_video_begin(int w, int h) {
    if (w * h > MAX_WIDTH * MAX_HEIGHT) { sw_platform_fatal("The game made a picture that is too large."); }
    if (w != width || h != height) {
        ESP_LOGI(TAG, "Pictures are %dx%d", w, h);
        width  = w;
        height = h;
        tpk_display_present_wait_ms(500);
        tpk_display_set_pixel_aspect(h > 240 ? 1.0f : 1.2f);
        tpk_display_set_picture_size((size_t)w, (size_t)h);
    }
    for (;;) {
        for (unsigned i = 0; i < 3; i++) {
            uint16_t* p = pictures[(next_picture + i) % 3];
            if (!tpk_display_picture_busy(p)) {
                next_picture = (next_picture + i + 1) % 3;
                return p;
            }
        }
        vTaskDelay(1);
    }
}

void sw_video_show(uint16_t* picture, int w, int h) {
    (void)w;
    (void)h;
    tpk_display_present_async(picture);
}

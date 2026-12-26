// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// A USB mouse and a USB game controller through tpk_badge_hid, which keeps
// how far the mouse moved and where the sticks are. The game asks once in
// each frame. USB keyboards go into the BSP's input queue (sw_keys.c). After
// tanmatsu-darkforces.

#include "badge_hid_host.h"
#include "bsp/input.h"
#include "bsp/power.h"
#include "sw_port.h"
#include "sw_tanmatsu.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char TAG[] = "sw-usb";

static volatile bool started;

static void start_task(void* arg) {
    (void)arg;
    // Let the game get through its start first.
    vTaskDelay(pdMS_TO_TICKS(3000));
    esp_err_t err = bsp_power_set_usb_host_boost_enabled(true);
    if (err == ESP_OK) {
        QueueHandle_t queue = NULL;
        bsp_input_get_queue(&queue);
        err = badge_hid_init(queue);
        if (err != ESP_OK) {
            bsp_power_set_usb_host_boost_enabled(false);
        }
    }
    if (err == ESP_OK) {
        started = true;
        ESP_LOGI(TAG, "USB host started");
    } else {
        ESP_LOGW(TAG, "USB host failed: %s", esp_err_to_name(err));
    }
    vTaskDelete(NULL);
}

void sw_usb_start(void) {
    xTaskCreatePinnedToCore(start_task, "sw-usb", 4096, NULL, 4, NULL, 1);
}

void sw_usb_stop(void) {
    if (started) {
        started = false;
        if (badge_hid_deinit() == ESP_OK) {
            bsp_power_set_usb_host_boost_enabled(false);
        }
    }
}

static void pump_mouse(const badge_hid_state_t* state) {
    static int  x, y, scroll;
    static bool seen;
    if (!state->mouse_seen) {
        return;
    }
    if (!seen) {
        seen   = true;
        x      = state->mouse_x;
        y      = state->mouse_y;
        scroll = state->mouse_scroll;
    }
    const uint8_t now     = state->mouse.buttons.val & 7;
    const uint8_t changed = (state->mouse_pressed | state->mouse_released) & 7;
    static uint8_t before;
    // Down and up again since the last frame: show the other state first.
    const uint8_t missed = changed & (uint8_t) ~(now ^ before);
    if (missed != 0) {
        sw_input_mouse(0, 0, 0, before ^ missed);
    }
    sw_input_mouse(state->mouse_x - x, state->mouse_y - y, state->mouse_scroll - scroll, now);
    before = now;
    x      = state->mouse_x;
    y      = state->mouse_y;
    scroll = state->mouse_scroll;
}

static float axis(uint8_t value) {
    const float f = ((float)value - 128.0f) / 127.0f;
    return f < -1.0f ? -1.0f : (f > 1.0f ? 1.0f : f);
}

static void pump_pad(const badge_hid_state_t* state) {
    // AeronGamepadButton, which has SDL's order.
    enum { A, B, X, Y, BACK, GUIDE, START, LEFT_STICK, RIGHT_STICK, LEFT_SHOULDER, RIGHT_SHOULDER, UP, DOWN, LEFT, RIGHT };
    static bool was;
    sw_pad_t    pad = {0};
    // Not device_connected: that is false after any device was unplugged.
    const bool  is  = state->gamepad_seen;
    if (is && !state->gamepad.valid) {
        return;
    }
    if (is) {
        const gamepad_report_t* g = &state->gamepad;
        pad.lx                    = axis(g->lx);
        pad.ly                    = axis(g->ly);
        pad.rx                    = axis(g->rx);
        pad.ry                    = axis(g->ry);
        pad.lt                    = g->buttons.l2 && g->lt == 0 ? 1.0f : g->lt / 255.0f;
        pad.rt                    = g->buttons.r2 && g->rt == 0 ? 1.0f : g->rt / 255.0f;
        pad.buttons = (uint32_t)g->buttons.a << A | (uint32_t)g->buttons.b << B | (uint32_t)g->buttons.x << X |
                      (uint32_t)g->buttons.y << Y | (uint32_t)g->buttons.select << BACK | (uint32_t)g->buttons.home << GUIDE |
                      (uint32_t)g->buttons.start << START | (uint32_t)g->buttons.l3 << LEFT_STICK |
                      (uint32_t)g->buttons.r3 << RIGHT_STICK | (uint32_t)g->buttons.l1 << LEFT_SHOULDER |
                      (uint32_t)g->buttons.r1 << RIGHT_SHOULDER | (uint32_t)g->dpad_up << UP | (uint32_t)g->dpad_down << DOWN |
                      (uint32_t)g->dpad_left << LEFT | (uint32_t)g->dpad_right << RIGHT;
    }
    if (is || was) {
        sw_input_pad(is ? &pad : NULL);
    }
    was = is;
}

void sw_usb_pump(void) {
    if (!started) {
        return;
    }
    static uint32_t   sequence;
    static bool       connected;
    badge_hid_state_t state;
    badge_hid_get_state(&state);
    if (state.sequence == sequence && state.device_connected == connected) {
        return;
    }
    // Again, now with the presses and releases, which this clears.
    badge_hid_take_state(&state, true, true);
    if (state.device_connected && !connected) {
        ESP_LOGI(TAG, "Connected: %s %s (%s)", state.manufacturer, state.product, state.protocol);
    }
    sequence  = state.sequence;
    connected = state.device_connected;
    pump_mouse(&state);
    pump_pad(&state);
}

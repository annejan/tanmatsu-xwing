// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// A USB mouse and a USB game controller through tpk_badge_hid, which keeps
// how far the mouse moved and where the sticks are. The game asks once in
// each frame. USB keyboards go into the BSP's input queue (sw_keys.c). After
// tanmatsu-darkforces.

#include <string.h>

#include "badge_hid_host.h"
#include "bsp/input.h"
#include "bsp/power.h"
#include "sw_pad_report.h"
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

// What has to be shown before `now`: the other state of the buttons that went
// down and up again, or up and down again, since `before`.
static uint32_t between(uint32_t before, uint32_t now, uint32_t changed) { return before ^ (changed & ~(now ^ before)); }

// HID counts left, right, middle; the games left, middle, right.
static uint32_t mouse_buttons(uint32_t hid) { return (hid & 1) | (hid & 2) << 1 | (hid & 4) >> 1; }

static void pump_mouse(const badge_hid_state_t* state) {
    static int      x, y, scroll;
    static bool     seen;
    static uint32_t before;
    if (!state->mouse_seen) {
        return;
    }
    if (!seen) {
        seen   = true;
        x      = state->mouse_x;
        y      = state->mouse_y;
        scroll = state->mouse_scroll;
    }
    const uint32_t now   = mouse_buttons(state->mouse.buttons.val);
    const uint32_t other = between(before, now, mouse_buttons(state->mouse_pressed | state->mouse_released));
    if (other != before) {
        sw_input_mouse(0, 0, 0, other);
    }
    sw_input_mouse(state->mouse_x - x, state->mouse_y - y, state->mouse_scroll - scroll, now);
    before = now;
    x      = state->mouse_x;
    y      = state->mouse_y;
    scroll = state->mouse_scroll;
}

// The state of badge_hid has the changes of the pad's numbered buttons, but
// not of the cross and the analogue triggers. So each report is looked at
// here (-Wl,--wrap), in the USB task.
static portMUX_TYPE pad_lock = portMUX_INITIALIZER_UNLOCKED;
static sw_pad_t     pad_now;
static uint32_t     pad_changed;

gamepad_report_t __real_handle_gamepad_event(const uint8_t* data, int length);
gamepad_report_t __wrap_handle_gamepad_event(const uint8_t* data, int length) {
    const gamepad_report_t report = __real_handle_gamepad_event(data, length);
    if (report.valid) {
        const sw_pad_t pad = sw_pad_from_report(&report);
        taskENTER_CRITICAL(&pad_lock);
        pad_changed |= pad.buttons ^ pad_now.buttons;
        pad_now = pad;
        taskEXIT_CRITICAL(&pad_lock);
    }
    return report;
}

static void pump_pad(const badge_hid_state_t* state) {
    static bool     was;
    static uint32_t before;
    // Not device_connected: that is false after any device was unplugged.
    const bool is = state->gamepad_seen;
    if (is && !state->gamepad.valid) {
        return;
    }
    taskENTER_CRITICAL(&pad_lock);
    if (!is) {
        memset(&pad_now, 0, sizeof(pad_now));
    }
    const sw_pad_t pad     = pad_now;
    const uint32_t changed = pad_changed;
    pad_changed            = 0;
    taskEXIT_CRITICAL(&pad_lock);
    if (is) {
        const uint32_t other = between(before, pad.buttons, changed);
        if (other != before) {
            sw_pad_t first = pad;
            first.lt = first.rt = 0;
            first.buttons       = other;
            sw_input_pad(&first);
        }
        sw_input_pad(&pad);
    } else if (was) {
        sw_input_pad(NULL);
    }
    before = pad.buttons;
    was    = is;
}

#ifdef SW_USB_TEST
bool sw_usb_test_take(badge_hid_state_t* out);
#endif

void sw_usb_pump(void) {
#ifdef SW_USB_TEST
    static badge_hid_state_t made_up;
    if (sw_usb_test_take(&made_up)) {
        pump_mouse(&made_up);
        pump_pad(&made_up);
        return;
    }
#endif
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

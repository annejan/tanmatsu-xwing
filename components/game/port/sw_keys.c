// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// The badge's keys, and a USB keyboard's, for sw_input.cpp. The badge has no
// F7 to F12, Page Up, Page Down, Pause or Caps Lock: Fn makes them.
//
//   Fn + F1..F6      F7..F12
//   Fn + Up, Down    Page Up, Page Down
//   Fn + P, C        Pause, Caps Lock
//
// The three space bars come as navigation events: trigger, space, trigger
// (sw_input_trigger). After tanmatsu-darkforces.
// The volume keys change the speaker volume; the power button leaves.

#include <stdatomic.h>

#include "bsp/input.h"
#include "sw_port.h"
#include "sw_tanmatsu.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "tpk_audio.h"

// The BSP's PC scancodes (set 1) to SDL2 scancodes.
static const struct {
    uint16_t pc;
    uint16_t key;
} keys[] = {
    {BSP_INPUT_SCANCODE_ESC, 41},
    {BSP_INPUT_SCANCODE_1, 30},
    {BSP_INPUT_SCANCODE_2, 31},
    {BSP_INPUT_SCANCODE_3, 32},
    {BSP_INPUT_SCANCODE_4, 33},
    {BSP_INPUT_SCANCODE_5, 34},
    {BSP_INPUT_SCANCODE_6, 35},
    {BSP_INPUT_SCANCODE_7, 36},
    {BSP_INPUT_SCANCODE_8, 37},
    {BSP_INPUT_SCANCODE_9, 38},
    {BSP_INPUT_SCANCODE_0, 39},
    {BSP_INPUT_SCANCODE_MINUS, 45},
    {BSP_INPUT_SCANCODE_EQUAL, 46},
    {BSP_INPUT_SCANCODE_BACKSPACE, 42},
    {BSP_INPUT_SCANCODE_TAB, 43},
    {BSP_INPUT_SCANCODE_Q, 20},
    {BSP_INPUT_SCANCODE_W, 26},
    {BSP_INPUT_SCANCODE_E, 8},
    {BSP_INPUT_SCANCODE_R, 21},
    {BSP_INPUT_SCANCODE_T, 23},
    {BSP_INPUT_SCANCODE_Y, 28},
    {BSP_INPUT_SCANCODE_U, 24},
    {BSP_INPUT_SCANCODE_I, 12},
    {BSP_INPUT_SCANCODE_O, 18},
    {BSP_INPUT_SCANCODE_P, 19},
    {BSP_INPUT_SCANCODE_LEFTBRACE, 47},
    {BSP_INPUT_SCANCODE_RIGHTBRACE, 48},
    {BSP_INPUT_SCANCODE_ENTER, 40},
    {BSP_INPUT_SCANCODE_LEFTCTRL, 224},
    {BSP_INPUT_SCANCODE_A, 4},
    {BSP_INPUT_SCANCODE_S, 22},
    {BSP_INPUT_SCANCODE_D, 7},
    {BSP_INPUT_SCANCODE_F, 9},
    {BSP_INPUT_SCANCODE_G, 10},
    {BSP_INPUT_SCANCODE_H, 11},
    {BSP_INPUT_SCANCODE_J, 13},
    {BSP_INPUT_SCANCODE_K, 14},
    {BSP_INPUT_SCANCODE_L, 15},
    {BSP_INPUT_SCANCODE_SEMICOLON, 51},
    {BSP_INPUT_SCANCODE_APOSTROPHE, 52},
    {BSP_INPUT_SCANCODE_GRAVE, 53},
    {BSP_INPUT_SCANCODE_LEFTSHIFT, 225},
    {BSP_INPUT_SCANCODE_BACKSLASH, 49},
    {BSP_INPUT_SCANCODE_Z, 29},
    {BSP_INPUT_SCANCODE_X, 27},
    {BSP_INPUT_SCANCODE_C, 6},
    {BSP_INPUT_SCANCODE_V, 25},
    {BSP_INPUT_SCANCODE_B, 5},
    {BSP_INPUT_SCANCODE_N, 17},
    {BSP_INPUT_SCANCODE_M, 16},
    {BSP_INPUT_SCANCODE_COMMA, 54},
    {BSP_INPUT_SCANCODE_DOT, 55},
    {BSP_INPUT_SCANCODE_SLASH, 56},
    {BSP_INPUT_SCANCODE_RIGHTSHIFT, 229},
    {BSP_INPUT_SCANCODE_KPASTERISK, 85},
    {BSP_INPUT_SCANCODE_LEFTALT, 226},
    {BSP_INPUT_SCANCODE_CAPSLOCK, 57},
    {BSP_INPUT_SCANCODE_F1, 58},
    {BSP_INPUT_SCANCODE_F2, 59},
    {BSP_INPUT_SCANCODE_F3, 60},
    {BSP_INPUT_SCANCODE_F4, 61},
    {BSP_INPUT_SCANCODE_F5, 62},
    {BSP_INPUT_SCANCODE_F6, 63},
    {BSP_INPUT_SCANCODE_F7, 64},
    {BSP_INPUT_SCANCODE_F8, 65},
    {BSP_INPUT_SCANCODE_F9, 66},
    {BSP_INPUT_SCANCODE_F10, 67},
    {BSP_INPUT_SCANCODE_F11, 68},
    {BSP_INPUT_SCANCODE_F12, 69},
    {BSP_INPUT_SCANCODE_NUMLOCK, 83},
    {BSP_INPUT_SCANCODE_SCROLLLOCK, 71},
    {BSP_INPUT_SCANCODE_KP7, 95},
    {BSP_INPUT_SCANCODE_KP8, 96},
    {BSP_INPUT_SCANCODE_KP9, 97},
    {BSP_INPUT_SCANCODE_KPMINUS, 86},
    {BSP_INPUT_SCANCODE_KP4, 92},
    {BSP_INPUT_SCANCODE_KP5, 93},
    {BSP_INPUT_SCANCODE_KP6, 94},
    {BSP_INPUT_SCANCODE_KPPLUS, 87},
    {BSP_INPUT_SCANCODE_KP1, 89},
    {BSP_INPUT_SCANCODE_KP2, 90},
    {BSP_INPUT_SCANCODE_KP3, 91},
    {BSP_INPUT_SCANCODE_KP0, 98},
    {BSP_INPUT_SCANCODE_KPDOT, 99},
    {BSP_INPUT_SCANCODE_ESCAPED_KPENTER, 88},
    {BSP_INPUT_SCANCODE_ESCAPED_RCTRL, 228},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_KPSLASH, 84},
    {BSP_INPUT_SCANCODE_ESCAPED_RALT, 230},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_HOME, 74},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_PGUP, 75},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_END, 77},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_PGDN, 78},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_INSERT, 73},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_DEL, 76},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_UP, 82},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_DOWN, 81},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_LEFT, 80},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_RIGHT, 79},
};

static const struct {
    uint16_t pc;
    uint16_t key;
} fn_keys[] = {
    {BSP_INPUT_SCANCODE_F1, 64},
    {BSP_INPUT_SCANCODE_F2, 65},
    {BSP_INPUT_SCANCODE_F3, 66},
    {BSP_INPUT_SCANCODE_F4, 67},
    {BSP_INPUT_SCANCODE_F5, 68},
    {BSP_INPUT_SCANCODE_F6, 69},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_UP, 75},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_DOWN, 78},
    {BSP_INPUT_SCANCODE_P, 72},
    {BSP_INPUT_SCANCODE_C, 57},
};

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

enum { TRIGGER = 0x100 };  // no key: the left space bar, and one more the right one

typedef struct {
    uint16_t key;
    bool     down;
} key_event_small_t;

static QueueHandle_t bsp_queue, game_queue;
static TaskHandle_t  task;
static atomic_bool   lost;

static void send(uint16_t key, bool down) {
    const key_event_small_t event = {key, down};
    if (key != 0 && xQueueSend(game_queue, &event, 0) != pdTRUE) {
        atomic_store(&lost, true);
    }
}

static void on_scancode(uint32_t code) {
    // What each key sent when it went down: it lets go of the same, whatever
    // Fn does meanwhile.
    static uint16_t sent[COUNT(keys)];
    static bool     fn;
    const bool      down = (code & BSP_INPUT_SCANCODE_RELEASE_MODIFIER) == 0;
    code &= ~(uint32_t)BSP_INPUT_SCANCODE_RELEASE_MODIFIER;
    if (code == BSP_INPUT_SCANCODE_FN) {
        fn = down;
        return;
    }
    for (size_t i = 0; i < COUNT(keys); i++) {
        if (keys[i].pc != code) {
            continue;
        }
        if (!down) {
            send(sent[i], false);
            sent[i] = 0;
            return;
        }
        if (sent[i] != 0) {
            return;  // the keyboard's own repeat
        }
        sent[i] = keys[i].key;
        for (size_t j = 0; fn && j < COUNT(fn_keys); j++) {
            if (fn_keys[j].pc == code) {
                sent[i] = fn_keys[j].key;
            }
        }
        send(sent[i], true);
        return;
    }
}

static void on_navigation(const bsp_input_event_args_navigation_t* nav) {
    enum { SPACE = 44 };
    switch (nav->key) {
        case BSP_INPUT_NAVIGATION_KEY_SPACE_L: send(TRIGGER, nav->state); break;
        case BSP_INPUT_NAVIGATION_KEY_SPACE_M: send(SPACE, nav->state); break;
        case BSP_INPUT_NAVIGATION_KEY_SPACE_R: send(TRIGGER + 1, nav->state); break;
        case BSP_INPUT_NAVIGATION_KEY_VOLUME_UP:
        case BSP_INPUT_NAVIGATION_KEY_VOLUME_DOWN:
            if (nav->state) {
                tpk_audio_set_volume(tpk_audio_get_volume() + (nav->key == BSP_INPUT_NAVIGATION_KEY_VOLUME_UP ? 5 : -5));
                sw_settings.volume = tpk_audio_get_volume();
                sw_settings_changed();
            }
            break;
        default: break;
    }
}

// The BSP's queue has 32 places and loses what does not fit: this task
// empties it at once, also while a level loads.
static void drain_task(void* arg) {
    (void)arg;
    bsp_input_event_t event;
    for (;;) {
        if (xQueueReceive(bsp_queue, &event, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        switch (event.type) {
            case INPUT_EVENT_TYPE_SCANCODE: on_scancode(event.args_scancode.scancode); break;
            case INPUT_EVENT_TYPE_NAVIGATION: on_navigation(&event.args_navigation); break;
            case INPUT_EVENT_TYPE_ACTION:
                if (event.args_action.type == BSP_INPUT_ACTION_TYPE_POWER_BUTTON && event.args_action.state) {
                    sw_tanmatsu_leave();
                }
                break;
            default: break;
        }
    }
}

void sw_keys_start(void) {
    game_queue = xQueueCreate(256, sizeof(key_event_small_t));
    if (game_queue != NULL && bsp_input_get_queue(&bsp_queue) == ESP_OK && bsp_queue != NULL) {
        xTaskCreatePinnedToCore(drain_task, "sw-keys", 4096, NULL, 6, &task, 1);
    }
}

void sw_keys_stop(void) {
    if (task != NULL && task != xTaskGetCurrentTaskHandle()) {
        vTaskDelete(task);
        task = NULL;
    }
}

void sw_keys_pump(void) {
    if (game_queue == NULL) {
        return;
    }
    if (atomic_exchange(&lost, false)) {
        // Nobody knows which key went up: let go of all of them.
        xQueueReset(game_queue);
        sw_input_release_all();
    }
    key_event_small_t event;
    while (xQueueReceive(game_queue, &event, 0) == pdTRUE) {
        if (event.key >= TRIGGER) {
            sw_input_trigger(event.key - TRIGGER, event.down);
        } else {
            sw_input_key(event.key, event.down);
        }
    }
}

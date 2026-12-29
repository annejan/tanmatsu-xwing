// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// What the engine's side of the port and the platform's side ask of each
// other. The platform is the badge (sw_tanmatsu.c, sw_video.c, sw_sound.c,
// sw_keys.c, sw_usb.c) or a PC without a window (tools/host/host.c).
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

// ---- the platform's side ----

uint64_t sw_time_us(void);
void     sw_sleep_us(uint32_t us);
/// Memory that the card's controller can write into without a copy.
void*    sw_alloc_card(size_t bytes);
void     sw_log_line(int level, const char* text);  // 0 information, 1 warning, 2 error
uint32_t sw_random(void);

/// A picture to draw in, RGB565, `width` pixels a line. Waits for a free one.
uint16_t* sw_video_begin(int width, int height);
void      sw_video_show(uint16_t* picture, int width, int height);

typedef void (*sw_render_fn)(void* user, int16_t* stereo, size_t frames);
bool sw_sound_start(int rate, sw_render_fn render, void* user);
void sw_sound_stop(void);
/// Around everything that touches the music and effects engine. Recursive.
void sw_audio_lock(void);
void sw_audio_unlock(void);

/// Passes on what the keys, the mouse and the controller did.
void sw_platform_input(void);
void sw_platform_frame(void);
/// Shows the message, waits for a key and leaves.
void sw_platform_fatal(const char* message) __attribute__((noreturn));

// ---- the engine's side ----

/// Runs the game with its files in `folder`. False: `error` says why.
bool sw_engine_run(const char* folder, char* error, size_t size);
/// Before that: where the player's files go ("user" in it), if not `folder`.
void sw_files_user_folder(const char* folder);
/// Asks the game to stop. From any task.
void sw_engine_quit(void);
/// In a mission, where the arrows steer. Otherwise they move the pointer.
bool sw_engine_flying(void);

// Keys have SDL's scancodes (USB HID usages). From the game's task.
void sw_input_key(int key, bool down);
void sw_input_release_all(void);
/// Buttons: 1 left, 2 middle, 4 right (AERON_MOUSE_BUTTON_*). For a press and
/// its release since the last frame, two calls: the game sees both.
void sw_input_mouse(int dx, int dy, int wheel, uint32_t buttons);
/// Left and right space bar: fire and roll in flight, buttons in the menus.
void sw_input_trigger(int which, bool down);
typedef struct {
    float    lx, ly, rx, ry, lt, rt;  // down and right are positive
    uint32_t buttons;                 // AeronGamepadButton, and the two below
} sw_pad_t;
#define SW_PAD_RT (1u << 30)  // a trigger that is pulled far enough to be a button
#define SW_PAD_LT (1u << 31)
void sw_input_pad(const sw_pad_t* pad);  // NULL: unplugged. Twice, as the mouse
/// The game has read fire and roll, as `buttons` (bits 0 and 1).
void sw_input_looked(unsigned buttons);

bool sw_script_load(const char* path);
/// A script in the app; its pictures go to `folder`.
bool sw_script_text(const char* text, const char* folder);
#ifdef SW_USB_TEST
/// One report of a made-up USB mouse (HID's buttons: 1 left, 2 right, 4
/// middle) or controller (sticks and triggers 0 to 255), sw_usb_test.c.
bool sw_usb_test_mouse(unsigned buttons, int dx, int dy);
bool sw_usb_test_pad(unsigned buttons, int lx, int ly, int lt, int rt);
#endif
/// What the display did since the last call, for the script's labels.
void sw_platform_note(char* text, size_t size);
bool sw_script_active(void);

typedef struct {
    uint32_t frames, work_us, longest_us, shown, wait_us;
    uint32_t read_kb, read_us;
} sw_stats_t;
/// The numbers since the last call.
void sw_stats_take(sw_stats_t* stats);
const char* sw_state(void);

typedef struct {
    int volume;       // percent
    int sensitivity;  // percent, of the arrows and the mouse in flight
    int invert;       // 1: up on the arrows and the mouse is nose up
    int large;        // TIE Fighter: fly in 640x480
} sw_settings_t;
extern sw_settings_t sw_settings;
void sw_settings_load(const char* folder);
void sw_settings_changed(void);  // written a moment later, by:
void sw_settings_tick(void);     // once in each frame
void sw_settings_flush(void);

#ifdef __cplusplus
}
#endif

// Code that runs for every pixel stays in internal memory on the badge.
#ifdef ESP_PLATFORM
#include "esp_attr.h"
#define SW_FAST IRAM_ATTR __attribute__((noinline))
#else
#define SW_FAST
#endif

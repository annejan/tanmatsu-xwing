// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// The badge: what main/ and the platform files share.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define SW_SD_MOUNT "/sd"
#ifdef SW_GAME_TIE
#define SW_TITLE  "Star Wars: TIE Fighter (OpenTIE)"
#define SW_NAME   "TIE Fighter"
#define SW_FOLDER "/tiefighter"
#else
#define SW_TITLE  "Star Wars: X-Wing (OpenXW)"
#define SW_NAME   "X-Wing"
#define SW_FOLDER "/xwing"
#endif
#define SW_GAME_DIR SW_SD_MOUNT SW_FOLDER
#ifdef SW_AUTORUN
// The build that plays a script (Makefile): all that it writes goes here, and
// it comes back to the launcher after this many seconds, whatever happens.
#define SW_WRITE_DIR SW_GAME_DIR "/test"
#define SW_AUTORUN_SECONDS 240
void sw_refresh_note(char* text, size_t size);
void sw_refresh_log(void);
#else
#define SW_WRITE_DIR SW_GAME_DIR
#endif

/// Shows a message, waits for a key and goes back to the launcher.
typedef void (*sw_fatal_fn)(const char* message);

/// Start the game on a task of its own. Returns at once.
void sw_tanmatsu_start(sw_fatal_fn fatal);
/// The power button. The game stops and writes the pilot and the settings,
/// not the mission. A second call does not wait for it.
void sw_tanmatsu_leave(void);

// sw_video.c
bool sw_video_start(void);
void sw_video_stop(void);

// sw_sound.c
/// Microseconds spent on sound since the last call, and the longest block.
// Blocks made, blocks that took longer than they last, the longest time
// between two starts, the loudest sample seen, and the audio task's stack.
typedef struct {
    uint32_t blocks, slow, longest_gap_us, stack;
    int      peak;
} sw_sound_stats_t;
void sw_sound_take_counters(sw_sound_stats_t* out);
void sw_sound_take_stats(uint32_t* total_us, uint32_t* longest_us);

// sw_keys.c
void sw_keys_start(void);
void sw_keys_stop(void);
void sw_keys_pump(void);

// sw_usb.c
void sw_usb_start(void);
void sw_usb_stop(void);
void sw_usb_pump(void);

#ifdef __cplusplus
}
#endif

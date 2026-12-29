// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// Shared by the files of the engine's side.
#pragma once
#include "internal.h"  // aeron/src
#include "sw_port.h"

// sw_files.c
/// Looks at the card once and remembers what is there.
bool sw_files_start(const char* folder);
/// A file that is part of the app.
void sw_files_embed(const char* path, const void* data, size_t size);
void sw_files_stats(uint32_t* kilobytes, uint32_t* us);
int  sw_files_count(void);

// sw_aeron.c
int32_t sw_frame_begin(void);  // microseconds since the last one
void    sw_frame_end(uint64_t wait_us);
extern uint64_t sw_picture_hash;
extern bool     sw_hash_pictures;

// sw_input.c
void sw_input_frame(AeronInputSnapshot* input, int32_t delta_us);
typedef struct {
    int  dx, dy;
    bool yes, back;
} sw_menu_keys_t;
/// Clicks there, in the game's coordinates.
void sw_input_click(int x, int y);
/// How often fire and roll went down in the eyes of the game, and how often
/// left, middle and right were given to its menus.
enum { SW_FIRE, SW_ROLL, SW_LEFT, SW_MIDDLE, SW_RIGHT, SW_SEEN };
extern unsigned sw_input_seen[SW_SEEN];
/// What the player did on the settings page since the last frame.
sw_menu_keys_t sw_input_menu(int32_t delta_us);

// sw_pad.c
/// The controller's buttons: sends the games' keys, returns the buttons that
/// the menus see. Once in each frame.
uint32_t sw_pad_frame(uint32_t buttons, bool flying);
/// A stick with a dead zone, soft near the middle.
float sw_pad_curve(float v);
/// What is held now does nothing until it is let go.
void  sw_pad_ignore_held(void);
/// The press that closed the settings page is not one for the game.
void  sw_input_page_closed(void);
void  sw_input_key_event(int key, bool down);
/// This screen can be left with Escape.
bool sw_engine_has_way_back(void);

// sw_script.c
void sw_script_frame(int32_t delta_us);
/// Script commands of one game. True: known.
bool sw_game_command(const char* line);
/// The number of the player's target, -1 for none.
int sw_game_target(void);
extern int sw_fixed_step_us;  // not 0: the game's clock steps by this much each frame
extern char sw_shot_path[];   // write the next picture here

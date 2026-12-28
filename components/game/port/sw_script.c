// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// A script of keys, for a run with nobody at the keyboard: the PC build's
// tests, and autorun.txt on the badge in a build that is not a release. Each
// line is a time and a command. The time counts thirtieths of a second of
// the game's clock; "+5" is from the line before.
//
//   0 step 33333           the clock steps by this much a frame (exact runs)
//   30 type LUKE           letters
//   +20 key Return         a key, SDL's name with _ for a space
//   +20 key Left_Alt+2 12  two keys, 12 units long
//   +10 down Up / up Up    an arrow or another key, until told otherwise
//   +10 fire 5             the left space bar; "roll 5" the right one
//   +10 mouse 34 264       the pointer, in the game's 640x480
//   +5 click
//   +5 move 40 0           the mouse in flight
//   +5 pad 1 0.5 -1        a controller: buttons (hexadecimal), left stick
//   +5 shot name.ppm       the picture, in the game's folder
//   +5 label text          a line in the log, with the numbers since the last
//   +5 remove user/A.PLT   a file in the game's folder, for the same start each time
//   +5 tap mouse 1         down and up between two frames: 1 left, 2 middle, 4 right; also
//                          tap pad 40000000 (hexadecimal, SW_PAD_RT) and tap fire
//   +5 seen                how often the game saw fire and roll go down, in the log
//   +5 must fly            ends the script when no flight is under way
//   +5 quit
#include <time.h>

#include "sw_internal.h"

int  sw_fixed_step_us;
char sw_shot_path[160];

typedef struct { int at; char* text; } line_t;
static line_t* lines;
static int     line_count, line_next;
static int64_t clock_us;
static struct { int key; int64_t until; } held[12];
static char folder[128];
static bool click_down;

enum { FIRE = 1000, ROLL };

// The games take their chance from the time of day: the same one in each exact
// run (-Wl,--wrap=time).
time_t __real_time(time_t* t);
time_t __wrap_time(time_t* t) {
    if (sw_fixed_step_us == 0) { return __real_time(t); }
    if (t != NULL) { *t = 800000000; }
    return 800000000;
}

bool sw_script_active(void) { return line_next < line_count; }

bool sw_script_load(const char* path) {
    FILE* f = fopen(path, "r");
    if (f == NULL) { return false; }
    const char* slash = strrchr(path, '/');
    snprintf(folder, sizeof(folder), "%.*s", slash != NULL ? (int)(slash - path) : 0, path);
    char buffer[200];
    int  at = 0;
    while (fgets(buffer, sizeof(buffer), f) != NULL) {
        buffer[strcspn(buffer, "\r\n#")] = 0;
        char* space = strchr(buffer, ' ');
        if (space == NULL) { continue; }
        at          = buffer[0] == '+' ? at + atoi(buffer + 1) : atoi(buffer);
        line_t* now = realloc(lines, (size_t)(line_count + 1) * sizeof(*lines));
        if (now == NULL) { break; }
        lines               = now;
        lines[line_count++] = (line_t){at, strdup(space + 1)};
    }
    fclose(f);
    return line_count > 0;
}

static void press(int key, bool down) {
    if (key == FIRE || key == ROLL) {
        sw_input_trigger(key - FIRE, down);
    } else {
        sw_input_key(key, down);
    }
}

static void hold(int key, int units) {
    press(key, true);
    for (int i = 0; i < 12; i++) {
        if (held[i].key == 0) {
            held[i].key   = key;
            held[i].until = clock_us + (int64_t)units * 33333;
            return;
        }
    }
}

static int key_of(char* name) {
    for (char* c = name; *c != 0; c++) { if (*c == '_') { *c = ' '; } }
    const int key = SDL_GetScancodeFromName(name);
    if (key == 0) { Aeron_LogWarn("script", "no key %s", name); }
    return key;
}

static void command(char* l) {
    char  a[64] = "";
    int   x, y, n = 3;
    
    if (sscanf(l, "key %63s %d", a, &n) >= 1) {
        char* plus = strchr(a + 1, '+');
        if (plus != NULL) {
            *plus = 0;
            hold(key_of(a), n + 1);
            hold(key_of(plus + 1), n);
        } else {
            hold(key_of(a), n);
        }
    } else if (sscanf(l, "down %63s", a) == 1) {
        press(key_of(a), true);
    } else if (sscanf(l, "up %63s", a) == 1) {
        press(key_of(a), false);
    } else if (sscanf(l, "fire %d", &n) == 1) {
        hold(FIRE, n);
    } else if (sscanf(l, "roll %d", &n) == 1) {
        hold(ROLL, n);
    } else if (strncmp(l, "type ", 5) == 0) {
        for (char* c = l + 5; *c != 0; c++) {
            char      s[8] = {*c, 0};
            const int key  = SDL_GetScancodeFromName(*c == ' ' ? "Space" : s);
            hold(key, 2);
        }
    } else if (sscanf(l, "mouse %d %d", &x, &y) == 2) {
        Aeron_WarpMouseLogical(x * g_aeron.logical_height / 480, y * g_aeron.logical_height / 480);
    } else if (sscanf(l, "move %d %d", &x, &y) == 2) {
        sw_input_mouse(x, y, 0, 0);
    } else if (strcmp(l, "click") == 0) {
        sw_input_mouse(0, 0, 0, 1);
        click_down = true;
    } else if (sscanf(l, "tap mouse %d", &n) == 1) {  // down and up between two frames
        sw_input_mouse(0, 0, 0, (uint32_t)n);
        sw_input_mouse(0, 0, 0, 0);
    } else if (sscanf(l, "tap pad %x", (unsigned*)&n) == 1) {
        const sw_pad_t down = {.buttons = (uint32_t)n}, up = {0};
        sw_input_pad(&down);
        sw_input_pad(&up);
    } else if (strcmp(l, "tap fire") == 0) {
        sw_input_trigger(0, true);
        sw_input_trigger(0, false);
    } else if (strcmp(l, "seen") == 0) {
        Aeron_LogInfo("script", "at %d the game has seen fire %u and roll %u times", (int)(clock_us / 33333), sw_input_seen_presses(0),
                      sw_input_seen_presses(1));
    } else if (strcmp(l, "must fly") == 0) {  // the keys of a fight do harm in the menus: Backspace deletes a pilot
        if (!sw_engine_flying()) {
            Aeron_LogInfo("script", "not in flight at %d: the script ends", (int)(clock_us / 33333));
            line_next = line_count;
            g_aeron.quit_requested = 1;
        }
    } else if (strcmp(l, "pad out") == 0) {
        sw_input_pad(NULL);
    } else if (strncmp(l, "pad ", 4) == 0) {  // buttons, left stick, left and right trigger, right stick sideways
        sw_pad_t p = {0};
        if (sscanf(l + 4, "%x %f %f %f %f %f", (unsigned*)&p.buttons, &p.lx, &p.ly, &p.lt, &p.rt, &p.rx) >= 1) { sw_input_pad(&p); }
    } else if (sscanf(l, "shot %63s", a) == 1) {
        snprintf(sw_shot_path, sizeof(sw_shot_path), "%s/%s", folder, a);
    } else if (strncmp(l, "step ", 5) == 0) {
        sw_fixed_step_us = atoi(l + 5);
        sw_hash_pictures = true;
    } else if (sscanf(l, "remove %63s", a) == 1) {
        char path[200];
        snprintf(path, sizeof(path), "%s/%s", folder, a);
        remove(path);
    } else if (strncmp(l, "label ", 6) == 0) {
        sw_stats_t s;
        sw_stats_take(&s);
        const unsigned frames = s.frames != 0 ? s.frames : 1;
        Aeron_LogInfo("script", "at %d, %s: %u frames, %u shown, %u us each (longest %u), %u us waiting; card %u KB in %u ms; pictures %08x%08x",
                      (int)(clock_us / 33333), l + 6, (unsigned)s.frames, (unsigned)s.shown, (unsigned)s.work_us / frames,
                      (unsigned)s.longest_us, (unsigned)s.wait_us / frames, (unsigned)s.read_kb, (unsigned)s.read_us / 1000,
                      (unsigned)(sw_picture_hash >> 32), (unsigned)sw_picture_hash);
        sw_picture_hash = 14695981039346656037ull;  // of the pictures up to the next label
    } else if (strcmp(l, "quit") == 0) {
        Aeron_LogInfo("script", "quit, pictures %08x%08x", (unsigned)(sw_picture_hash >> 32), (unsigned)sw_picture_hash);
        g_aeron.quit_requested = 1;
    } else if (!sw_game_command(l)) {
        Aeron_LogWarn("script", "unknown: %s", l);
    }
}

void sw_script_frame(int32_t delta_us) {
    if (line_count == 0) { return; }
    clock_us += delta_us;
    if (click_down) {
        sw_input_mouse(0, 0, 0, 0);
        click_down = false;
    }
    for (int i = 0; i < 12; i++) {
        if (held[i].key != 0 && clock_us >= held[i].until) {
            press(held[i].key, false);
            held[i].key = 0;
        }
    }
    while (line_next < line_count && (int64_t)lines[line_next].at * 33333 <= clock_us) { command(lines[line_next++].text); }
}

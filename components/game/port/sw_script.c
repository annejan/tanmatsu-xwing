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
//   +5 usb mouse 2 40 0    one report of a made-up USB mouse: HID's buttons (1 left, 2 right,
//                          4 middle) and movement
//   +5 usb pad 1 128 0 0 255  of a controller: its numbered buttons (hexadecimal), left stick,
//                          left and right trigger (0 to 255, the stick's middle is 128)
//   +5 usb tap mouse 2     down and up, both before the next frame; also usb tap pad 0 0 255
//                          (buttons, left and right trigger)
//   +5 safe                the settings page's "never lost"
//   +5 target none         the player looks at no target
//   +5 check fire=5 target=1  how often the game saw that since the last check: fire, roll,
//                          and in the menus left, middle, right; target: 1 when there is one
//   +5 forget              the next check counts from here
//   +5 result              good and bad checks so far, in the log
//   +5 must fly            ends the script when no flight is under way
//   +5 quit
#include <time.h>

#include "sw_internal.h"

int  sw_fixed_step_us;
char sw_shot_path[160];

typedef struct { int at; char* text; } line_t;
static line_t* lines;
static int     line_count, line_next;
static uint64_t label_at;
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

static bool read_script(FILE* f) {
    label_at = sw_time_us();
    if (f == NULL) { return false; }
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

bool sw_script_load(const char* path) {
    const char* slash = strrchr(path, '/');
    snprintf(folder, sizeof(folder), "%.*s", slash != NULL ? (int)(slash - path) : 0, path);
    return read_script(fopen(path, "r"));
}

bool sw_script_text(const char* text, const char* to) {
    sw_strlcpy(folder, to, sizeof(folder));
    return read_script(fmemopen((void*)text, strlen(text), "r"));
}

// ---- checks ----

static int      good_checks, bad_checks;
static unsigned checked[SW_SEEN];

static void check(const char* wanted) {
    static const char* const names[SW_SEEN] = {"fire", "roll", "left", "middle", "right"};
    bool                     good = true;
    int                      n;
    for (int i = 0; i < SW_SEEN; i++) {
        char        name[12];
        const char* at = NULL;
        snprintf(name, sizeof(name), "%s=", names[i]);
        at = strstr(wanted, name);
        if (at != NULL && sscanf(at + strlen(name), "%d", &n) == 1) { good &= sw_input_seen[i] - checked[i] == (unsigned)n; }
    }
    const char* target = strstr(wanted, "target=");
    if (target != NULL) { good &= (sw_game_target() >= 0) == (atoi(target + 7) != 0); }
    good ? good_checks++ : bad_checks++;
    Aeron_LogInfo("script", "%s at %d: wanted %s; seen fire %u, roll %u, in the menus left %u, middle %u, right %u; target %d",
                  good ? "GOOD" : "BAD", (int)(clock_us / 33333), wanted, sw_input_seen[0] - checked[0], sw_input_seen[1] - checked[1],
                  sw_input_seen[2] - checked[2], sw_input_seen[3] - checked[3], sw_input_seen[4] - checked[4], sw_game_target());
    memcpy(checked, sw_input_seen, sizeof(checked));
}

#ifdef SW_USB_TEST
static bool usb(const char* l) {
    unsigned b;
    int      x = 0, y = 0, lt = 0, rt = 0;
    if (sscanf(l, "mouse %u %d %d", &b, &x, &y) >= 1) { return sw_usb_test_mouse(b, x, y); }
    if (sscanf(l, "tap mouse %u", &b) == 1) { return sw_usb_test_mouse(b, 0, 0) && sw_usb_test_mouse(0, 0, 0); }
    if (sscanf(l, "tap pad %x %d %d", &b, &lt, &rt) >= 1) {
        return sw_usb_test_pad(b, 128, 128, lt, rt) && sw_usb_test_pad(0, 128, 128, 0, 0);
    }
    x = y = 128;
    return sscanf(l, "pad %x %d %d %d %d", &b, &x, &y, &lt, &rt) >= 1 && sw_usb_test_pad(b, x, y, lt, rt);
}
#endif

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
#ifdef SW_USB_TEST
    } else if (strncmp(l, "usb ", 4) == 0) {
        if (!usb(l + 4)) {
            bad_checks++;
            Aeron_LogWarn("script", "BAD: no report for %s", l);
        }
#endif
    } else if (strncmp(l, "check ", 6) == 0) {
        check(l + 6);
    } else if (strcmp(l, "forget") == 0) {
        memcpy(checked, sw_input_seen, sizeof(checked));
    } else if (strcmp(l, "result") == 0) {
        Aeron_LogInfo("script", "RESULT: %d good, %d bad", good_checks, bad_checks);
    } else if (strcmp(l, "must fly") == 0) {  // the keys of a fight do harm in the menus: Backspace deletes a pilot
        if (!sw_engine_flying()) {
            Aeron_LogInfo("script", "BAD: not in flight at %d: the script ends", (int)(clock_us / 33333));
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
        const unsigned  frames = s.frames != 0 ? s.frames : 1;
        const uint64_t  now = sw_time_us();
        char            display[160];
        sw_platform_note(display, sizeof(display));
        Aeron_LogInfo("script", "%s: %.1f s, %.1f pictures/s%s%s", l + 6, (double)(now - label_at) / 1e6,
                      (double)s.shown * 1e6 / (double)(now - label_at + 1), display[0] != 0 ? "; " : "", display);
        label_at = now;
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

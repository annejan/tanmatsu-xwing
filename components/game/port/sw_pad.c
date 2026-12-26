// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What the buttons of a game controller do. The stick, the roll and the two
// buttons of a joystick go to the games as a joystick (sw_input.c). The rest
// are the games' own keys. The same table serves both games.
//
// In flight                         with Back held
//   A   target in the sight           shields front, back
//   B   next target                   S-foils (X-Wing), beam (TIE Fighter)
//   X   next weapon                   who attacks me
//   Y   fire mode                     nearest fighter
//   LB, RB  throttle                  RB: confirm (space bar)
//   D-pad   look, while held          up, right: charge lasers, shields
//                                     left, down: energy to lasers, to shields
//   L3  speed of the target
//   R3  nearest fighter               hyperspace
//   Start  settings                   Back alone: the map
//
// In the menus A and the right trigger click, B and Back go back, Start opens
// the settings.
#include <math.h>

#include "sw_internal.h"

#define PAD(button) (1u << AERON_GAMEPAD_BUTTON_##button)
#define ALT 0x100
// SDL's scancodes.
#define LETTER(c) (4 + (c) - 'A')
#define DIGIT(n) (29 + (n))
enum { F9 = 66, F10 = 67 };

#ifdef SW_GAME_TIE
enum { IN_SIGHT = DIGIT(1) | ALT, SPECIAL = LETTER('B') };
#else
enum { IN_SIGHT = LETTER('U'), SPECIAL = LETTER('F') };
#endif
enum { FORWARD = DIGIT(8) };

static const struct { uint32_t button; int key, with_back; } taps[] = {
    {PAD(SOUTH), IN_SIGHT, LETTER('S')},
    {PAD(EAST), LETTER('T'), SPECIAL},
    {PAD(WEST), LETTER('W'), LETTER('E')},
    {PAD(NORTH), LETTER('X'), LETTER('R')},
    {PAD(LEFT_STICK), AERON_KEY_RETURN, 0},
    {PAD(RIGHT_STICK), LETTER('R'), LETTER('H')},
    {PAD(RIGHT_SHOULDER), 0, AERON_KEY_SPACE},
    {PAD(START), AERON_KEY_ESCAPE, AERON_KEY_ESCAPE},
};
static const struct { uint32_t button; int look, energy; } cross[] = {
    {PAD(DPAD_UP), DIGIT(5), F9},
    {PAD(DPAD_RIGHT), DIGIT(6), F10},
    {PAD(DPAD_DOWN), DIGIT(2), AERON_KEY_APOSTROPHE},
    {PAD(DPAD_LEFT), DIGIT(4), AERON_KEY_SEMICOLON},
};
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

static uint32_t before, ignored;
static int      throttle;      // the key that is down for it
static bool     looking, combined, was_flying;

static void tap(int key) {
    if (key == 0) { return; }
    if (key & ALT) { sw_input_key_event(AERON_KEY_LALT, true); }
    sw_input_key_event(key & 0xff, true);
    sw_input_key_event(key & 0xff, false);
    if (key & ALT) { sw_input_key_event(AERON_KEY_LALT, false); }
}

static void set_throttle(int key) {
    if (key == throttle) { return; }
    if (throttle != 0) { sw_input_key(throttle, false); }
    throttle = key;
    if (key != 0) { sw_input_key(key, true); }
}

float sw_pad_curve(float v) {
    const float dead = 0.12f, a = fabsf(v);
    if (a <= dead) { return 0; }
    const float m = a >= 1 ? 1 : (a - dead) / (1 - dead);
    return copysignf(m * (0.4f + 0.6f * m * m), v);
}

void sw_pad_ignore_held(void) { ignored |= before; before = 0; }

uint32_t sw_pad_frame(uint32_t buttons, bool flying) {
    if (flying != was_flying) {  // what was held on one side does nothing on the other
        was_flying = flying;
        ignored    = buttons;
        before     = 0;
        looking = combined = false;
        set_throttle(0);
    }
    ignored &= buttons;
    buttons &= ~ignored;
    const uint32_t down = buttons & ~before, up = before & ~buttons;
    before = buttons;
    if (!flying) {
#ifdef SW_GAME_TIE
        if (down & (PAD(EAST) | PAD(BACK))) { tap(AERON_KEY_ESCAPE); }
        return buttons & ~(PAD(EAST) | PAD(BACK));
#else
        // X-Wing's menus have no way back but the screen's own buttons.
        if ((down & (PAD(EAST) | PAD(BACK))) != 0 && sw_engine_has_way_back()) { tap(AERON_KEY_ESCAPE); }
        return buttons & ~PAD(BACK);
#endif
    }

    if (sw_engine_has_way_back()) {  // TIE Fighter's map, goals, damage
        if (down & (PAD(EAST) | PAD(BACK) | PAD(START))) { tap(AERON_KEY_ESCAPE); }
        if (down & PAD(SOUTH)) { tap(AERON_KEY_SPACE); }
        set_throttle(0);
        combined = true;  // letting go of Back does not open the map again
        return 0;
    }
    const bool back = (buttons & PAD(BACK)) != 0;
    if (down & PAD(BACK)) { combined = false; }
    if ((up & PAD(BACK)) != 0 && !combined) { tap(LETTER('M')); }
    for (size_t i = 0; i < COUNT(taps); i++) {
        if ((down & taps[i].button) == 0) { continue; }
        tap(back ? taps[i].with_back : taps[i].key);
        combined |= back;
    }
    for (size_t i = 0; i < COUNT(cross); i++) {
        if ((down & cross[i].button) == 0) { continue; }
        tap(back ? cross[i].energy : cross[i].look);
        combined |= back;
        looking |= !back;
    }
    if (looking && (buttons & (PAD(DPAD_UP) | PAD(DPAD_RIGHT) | PAD(DPAD_DOWN) | PAD(DPAD_LEFT))) == 0) {
        looking = false;
        tap(FORWARD);
    }
    set_throttle(back ? 0 : (buttons & PAD(RIGHT_SHOULDER)) != 0 ? AERON_KEY_EQUALS : (buttons & PAD(LEFT_SHOULDER)) != 0 ? AERON_KEY_MINUS : 0);
    return 0;
}

// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Buttons for a game that looks at what is held, and only now and then. Each
// change stays until the game has looked at it, so a press and its release
// between two looks are both seen. "Let go and pressed again" is seen as that
// too, and ends as held.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t out;                // what the game sees
    uint32_t held;               // what is held now
    uint32_t pressed, released;  // changes that the game has not been shown
    uint32_t unseen;             // changes of `out` that it has not looked at
    int32_t  wait_us;            // for a game that does not look at all
} sw_latch_t;

static inline void sw_latch_set(sw_latch_t* l, uint32_t held) {
    l->pressed |= held & ~l->held;
    l->released |= l->held & ~held;
    l->held = held;
}

/// Once in each frame. `looked`: the game has read `out` since the last call.
static inline void sw_latch_frame(sw_latch_t* l, bool looked, int32_t delta_us) {
    l->wait_us -= delta_us;
    if (looked || l->wait_us <= 0) { l->unseen = 0; }
    const uint32_t down = ~l->unseen & ~l->out & (l->pressed | l->held);
    const uint32_t up   = ~l->unseen & l->out & (l->released | ~l->held);
    l->pressed &= ~down;
    l->released &= ~up;
    l->out ^= down | up;
    l->unseen |= down | up;
    if ((down | up) != 0) { l->wait_us = 250000; }
    // A change to what is shown already is none.
    l->pressed &= ~l->out | l->released;
    l->released &= l->out | l->pressed;
}

/// Forgets the changes that were not shown.
static inline void sw_latch_drop(sw_latch_t* l) { l->pressed = l->released = 0; }

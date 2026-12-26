// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// The page of settings, over the game's last picture. Escape in flight.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    const char*        name;  // NULL: an empty line
    int*               value;
    int                least, most, step;
    const char* const* words;           // one for each value, or NULL: a number
    void (*action)(void);               // for a line without a value
} sw_item_t;

void sw_page_open(const char* title, const sw_item_t* items, int count);
void sw_page_close(void);
bool sw_page_is_open(void);
/// Once in each frame while it is open. False: the player closed it.
bool sw_page_frame(int32_t delta_us);
/// Not the same number: the page looks different.
unsigned sw_page_generation(void);
void sw_page_draw(uint16_t* picture, int width, int height);

// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
#include "sw_page.h"

#include "font8x8.h"
#include "sw_internal.h"

static const char*      title;
static const sw_item_t* items;
static int              count, line;
static bool             open;
static unsigned         generation;

bool     sw_page_is_open(void) { return open; }
unsigned sw_page_generation(void) { return generation; }

void sw_page_open(const char* name, const sw_item_t* list, int n) {
    title = name;
    items = list;
    count = n;
    line  = 0;
    open  = true;
    generation++;
}

void sw_page_close(void) { sw_input_page_closed(); 
    open = false;
    generation++;
}

static void change(const sw_item_t* it, int direction) {
    if (it->value == NULL) { return; }
    int v = *it->value + direction * it->step;
    if (it->words != NULL) {  // around
        v = v > it->most ? it->least : v < it->least ? it->most : v;
    }
    *it->value = v > it->most ? it->most : v < it->least ? it->least : v;
}

bool sw_page_frame(int32_t delta_us) {
    const sw_menu_keys_t k = sw_input_menu(delta_us);
    if (k.dx == 0 && k.dy == 0 && !k.yes && !k.back) { return true; }
    generation++;
    if (k.back) { return false; }
    if (k.dy != 0) {
        do { line = (line + k.dy + count) % count; } while (items[line].name == NULL);
    }
    const sw_item_t* it = &items[line];
    if (k.dx != 0) { change(it, k.dx); }
    if (k.yes) {
        if (it->action != NULL) {
            it->action();
            return false;
        }
        if (it->value == NULL) { return false; }
        if (it->words != NULL) { change(it, 1); }
    }
    return true;
}

// ---- drawing: 40 by 25 letters, larger on a larger picture ----

static uint16_t* target;
static int       pitch, scale;

static void letters(int x, int y, const char* text, uint16_t color) {
    for (; *text != 0; text++, x += 8) {
        const unsigned c = (unsigned)(uint8_t)*text - 0x20u;
        if (c >= 95 || x < 0 || x > 312) { continue; }
        for (int r = 0; r < 8 * scale; r++) {
            uint16_t* p = target + (y * scale + r) * pitch + x * scale;
            for (int i = 0; i < 8 * scale; i++) {
                if (font8x8[c][r / scale] >> (i / scale) & 1) { p[i] = color; }
            }
        }
    }
}

void sw_page_draw(uint16_t* picture, int width, int height) {
    if (!open) { return; }
    for (int i = 0; i < width * height; i++) { picture[i] = (uint16_t)(picture[i] >> 2 & 0x39e7); }
    target = picture;
    pitch  = width;
    scale  = width / 320;
    letters(24, 8, title, 0xfe60);
    int y = 14;
    for (int i = 0; i < count; i++) {
        const sw_item_t* it = &items[i];
        y += it->name != NULL ? 10 : 5;
        if (it->name == NULL) { continue; }
        const uint16_t color = i == line ? 0xffff : 0x9cd3;
        char           text[24];
        if (i == line) { letters(8, y, ">", 0xfe60); }
        letters(24, y, it->name, color);
        if (it->value == NULL) { continue; }
        if (it->words != NULL) {
            snprintf(text, sizeof(text), "%s", it->words[*it->value - it->least]);
        } else {
            snprintf(text, sizeof(text), "%d", *it->value);
        }
        letters(224, y, text, i == line ? 0xffff : 0xfe60);
    }
    letters(24, height / scale - 12, "Arrows: choose, change   Esc: back", 0x8410);
}

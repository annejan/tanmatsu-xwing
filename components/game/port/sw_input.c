// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// The keys, the mouse and the controller as the games want them.
//
// The games steer with a stick. The badge has none, so there is always a
// game controller here: its left stick is the arrow keys, with a ramp and a
// way back to the centre, or the real controller's stick. In the menus,
// which want a mouse, the arrows move the pointer and the left space bar is
// the button.
#include <math.h>

#include "sw_internal.h"
#include "sw_latch.h"

enum { KEY_RIGHT = 79, KEY_LEFT, KEY_DOWN, KEY_UP };
#define PAD(button) (1u << AERON_GAMEPAD_BUTTON_##button)

static bool     arrows[4];  // right, left, down, up
static float    stick[2];   // from the arrows
static float    pointer[2], pointer_speed;
static bool     flying;
static sw_pad_t pad;
static int      repeat_key;
static int32_t  repeat_in;
static sw_latch_t mouse, buttons, triggers;  // of the mouse, the controller, the space bars
static bool     looked;
static unsigned seen_buttons;
unsigned        sw_input_seen[SW_SEEN];
static float    mouse_stick[2];
static int      click_frames;

// ---- names of keys, as SDL has them; the settings use them ----

static const char* const names[] = {
    "", "", "", "", "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S",
    "T", "U", "V", "W", "X", "Y", "Z", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "Return", "Escape",
    "Backspace", "Tab", "Space", "-", "=", "[", "]", "\\", "#", ";", "'", "`", ",", ".", "/", "CapsLock", "F1", "F2",
    "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12", "PrintScreen", "ScrollLock", "Pause", "Insert",
    "Home", "PageUp", "Delete", "End", "PageDown", "Right", "Left", "Down", "Up", "Numlock", "Keypad /", "Keypad *",
    "Keypad -", "Keypad +", "Keypad Enter", "Keypad 1", "Keypad 2", "Keypad 3", "Keypad 4", "Keypad 5", "Keypad 6",
    "Keypad 7", "Keypad 8", "Keypad 9", "Keypad 0", "Keypad ."};
static const char* const modifier_names[] = {"Left Ctrl",  "Left Shift",  "Left Alt",  "Left GUI",
                                             "Right Ctrl", "Right Shift", "Right Alt", "Right GUI"};
#define NAMES ((int)(sizeof(names) / sizeof(names[0])))

const char* SDL_GetScancodeName(SDL_Scancode code) {
    if (code > 0 && code < NAMES) { return names[code]; }
    return code >= 224 && code < 232 ? modifier_names[code - 224] : "";
}
SDL_Scancode SDL_GetScancodeFromName(const char* name) {
    for (int i = 4; i < NAMES; i++) { if (strcasecmp(name, names[i]) == 0) { return i; } }
    for (int i = 0; i < 8; i++) { if (strcasecmp(name, modifier_names[i]) == 0) { return 224 + i; } }
    return SDL_SCANCODE_UNKNOWN;
}

// ---- keys ----

static uint8_t modifiers(const AeronInputSnapshot* in) {
    uint8_t m = 0;
    for (int k = 224; k < 232; k++) { if (in->key_down[k]) { m |= AeronKey_Modifier((AeronKey)k); } }
    return m;
}

static void add_text(AeronInputSnapshot* in, int key, uint8_t mods) {
    static const char plain[] = "1234567890\r\x1b\b\t -=[]\\#;'`,./";
    static const char shifted[] = "!@#$%^&*()\r\x1b\b\t _+{}|~:\"~<>?";
    const bool shift = (mods & AERON_KEY_MOD_SHIFT) != 0;
    char       c     = 0;
    if (key >= 4 && key < 30) { c = (char)((shift ? 'A' : 'a') + key - 4); }
    if (key >= 30 && key <= 56) { c = (shift ? shifted : plain)[key - 30]; }
    if (c < ' ' || (mods & (AERON_KEY_MOD_CTRL | AERON_KEY_MOD_ALT)) != 0 || in->text_length + 1 >= sizeof(in->text)) { return; }
    in->text[in->text_length++] = c;
    in->text[in->text_length]   = 0;
}

static void key_event(int key, bool down, bool repeat) {
    AeronInputSnapshot* in = &g_aeron.input;
    if (down) {
        if (in->key_down[key] && !repeat) { return; }
        if (!repeat) { in->key_pressed[key] = 1; }
        in->key_down[key] = 1;
        if (in->key_typed[key] < 255) { in->key_typed[key]++; }
    } else {
        if (!in->key_down[key]) { return; }
        in->key_down[key]     = 0;
        in->key_released[key] = 1;
    }
    const uint8_t mods = modifiers(in);
    if (down) {
        if ((mods & AERON_KEY_MOD_ALT) != 0 && in->key_alt_typed[key] < 255) { in->key_alt_typed[key]++; }
        add_text(in, key, mods);
    }
    if (in->key_event_count < AERON_KEY_EVENT_CAPACITY) {
        in->key_events[in->key_event_count++] =
            (AeronKeyEvent){.chord = {(uint16_t)key, mods}, .down = down, .repeat = repeat};
    } else {
        in->key_events_overflow = 1;
    }
}

void sw_input_key_event(int key, bool down) { key_event(key, down, false); }

void sw_input_key(int key, bool down) {
    if (key >= KEY_RIGHT && key <= KEY_UP) {
        arrows[key - KEY_RIGHT] = down;
        return;
    }
    if (key <= 0 || key >= AERON_KEY_COUNT) { return; }
    key_event(key, down, false);
    if (down && key < 224) {
        repeat_key = key;
        repeat_in  = 400000;
    } else if (key == repeat_key) {
        repeat_key = 0;
    }
}

void sw_input_trigger(int which, bool down) {
    const uint32_t bit = 1u << (which & 1);
    sw_latch_set(&triggers, down ? triggers.held | bit : triggers.held & ~bit);
}

void sw_input_looked(unsigned now) {
    looked = true;
    for (int i = 0; i < 2; i++) { sw_input_seen[SW_FIRE + i] += (now & ~seen_buttons) >> i & 1; }
    seen_buttons = now;
}

void sw_input_release_all(void) {
    for (int k = 1; k < AERON_KEY_COUNT; k++) { key_event(k, false, false); }
    memset(arrows, 0, sizeof(arrows));
    memset(&triggers, 0, sizeof(triggers));
    repeat_key = 0;
}

static float clamp(float v) { return v < -1 ? -1 : v > 1 ? 1 : v; }

// ---- mouse ----

static void set_buttons(uint32_t now) {
    AeronMouseSnapshot* m = &g_aeron.input.mouse;
    for (int i = 0; i < 3; i++) { sw_input_seen[SW_LEFT + i] += (now & ~m->buttons) >> i & 1; }
    m->pressed_buttons |= now & ~m->buttons;
    m->released_buttons |= m->buttons & ~now;
    m->buttons = now;
}

static void move_pointer(float dx, float dy) {
    AeronMouseSnapshot* m = &g_aeron.input.mouse;
    pointer[0] += dx;
    pointer[1] += dy;
    const int x = (int)pointer[0], y = (int)pointer[1];
    pointer[0] -= (float)x;
    pointer[1] -= (float)y;
    const int w = g_aeron.logical_width, h = g_aeron.logical_height;
    m->raw_x += x;
    m->raw_y += y;
    if (m->raw_x < 0) { m->raw_x = 0; }
    if (m->raw_y < 0) { m->raw_y = 0; }
    if (m->raw_x >= w) { m->raw_x = w - 1; }
    if (m->raw_y >= h) { m->raw_y = h - 1; }
    m->x = m->raw_x;
    m->y = m->raw_y;
}

void sw_input_mouse(int dx, int dy, int wheel, uint32_t now) {
    AeronMouseSnapshot* m = &g_aeron.input.mouse;
    const float scale = (float)sw_settings.sensitivity / 100.0f;
    // In flight the mouse is a stick that goes back to the centre.
    mouse_stick[0] = clamp(mouse_stick[0] + (float)dx * scale * 0.006f);
    mouse_stick[1] = clamp(mouse_stick[1] + (float)dy * scale * 0.006f);
    m->wheel_y += wheel;
    if (!flying) { move_pointer((float)dx * (float)g_aeron.logical_width / 640.0f, (float)dy * (float)g_aeron.logical_width / 640.0f); }
    sw_latch_set(&mouse, now);
}

// ---- controller ----

void sw_input_pad(const sw_pad_t* now) {
    if (now != NULL) {
        pad = *now;
        sw_latch_set(&buttons, pad.buttons | (pad.rt > 0.4f ? SW_PAD_RT : 0) | (pad.lt > 0.4f ? SW_PAD_LT : 0));
    } else {
        memset(&pad, 0, sizeof(pad));
        sw_latch_set(&buttons, 0);
        sw_latch_drop(&buttons);
    }
}

static int16_t axis(float v) { return (int16_t)lrintf(clamp(v) * 32767.0f); }

/// From the arrows: full in a third of a second, back in a sixth, and at once
/// through the centre for the other side.
static void steer(int i, int wanted, float seconds) {
    const float full = clamp(0.4f + 0.6f * (float)sw_settings.sensitivity / 100.0f);
    float       v    = stick[i];
    if (wanted == 0) {
        const float back = seconds * 6.0f;
        v                = v > back ? v - back : v < -back ? v + back : 0;
    } else {
        if (v * (float)wanted < 0) { v = 0; }
        v += (float)wanted * seconds * 3.0f;
        v = v > full ? full : v < -full ? -full : v;
    }
    stick[i] = v;
}

void sw_input_click(int x, int y) {
    Aeron_WarpMouseLogical(x, y);
    click_frames = 6;
}

static void set_controller(AeronInputSnapshot* in, float seconds) {
    AeronControllerSnapshot* c = &in->controllers[0];
    if (!c->connected) {
        memset(c, 0, sizeof(*c));
        c->connected   = 1;
        c->kind        = AERON_CONTROLLER_KIND_GAMEPAD;
        c->instance_id = 1;
        strcpy(c->name, "Tanmatsu");
        strcpy(c->path, "tanmatsu");
        strcpy(c->guid, "74616e6d617473750000000000000000");
        c->axis_count                = AERON_GAMEPAD_AXIS_COUNT;
        c->button_count              = 15;
        c->gamepad_available_axes    = (1u << AERON_GAMEPAD_AXIS_COUNT) - 1;
        c->gamepad_available_buttons = (1u << 15) - 1;
    }
    const uint32_t seen = sw_pad_frame(buttons.out & ~(SW_PAD_RT | SW_PAD_LT), flying);
    steer(0, flying ? arrows[0] - arrows[1] : 0, seconds);
    steer(1, flying ? (arrows[2] - arrows[3]) * (sw_settings.invert ? -1 : 1) : 0, seconds);
    c->gamepad_axes[AERON_GAMEPAD_AXIS_LEFTX]         = axis(stick[0] + mouse_stick[0] + sw_pad_curve(pad.lx));
    c->gamepad_axes[AERON_GAMEPAD_AXIS_LEFTY]         = axis(stick[1] + (sw_pad_curve(pad.ly) + mouse_stick[1]) * (sw_settings.invert ? -1.0f : 1.0f));
    c->gamepad_axes[AERON_GAMEPAD_AXIS_RIGHTX]        = axis(sw_pad_curve(pad.rx));
    c->gamepad_axes[AERON_GAMEPAD_AXIS_RIGHTY]        = 0;
    c->gamepad_axes[AERON_GAMEPAD_AXIS_LEFT_TRIGGER]  = 0;
    c->gamepad_axes[AERON_GAMEPAD_AXIS_RIGHT_TRIGGER] = 0;
    uint32_t now = seen;
    if (flying) {
        now |= ((triggers.out & 1) || (buttons.out & SW_PAD_RT) || (mouse.out & AERON_MOUSE_BUTTON_LEFT) ? PAD(SOUTH) : 0) |
               ((triggers.out & 2) || (buttons.out & SW_PAD_LT) || (mouse.out & AERON_MOUSE_BUTTON_RIGHT) ? PAD(EAST) : 0) |
               (mouse.out & AERON_MOUSE_BUTTON_MIDDLE ? PAD(NORTH) : 0);
        const float keep = 1 - seconds * 2.5f;
        mouse_stick[0] *= keep;
        mouse_stick[1] *= keep;
    } else {
        mouse_stick[0] = mouse_stick[1] = 0;
    }
    c->gamepad_pressed_buttons  = now & ~c->gamepad_buttons;
    c->gamepad_released_buttons = c->gamepad_buttons & ~now;
    c->gamepad_buttons          = now;
}

// ---- once in each frame ----

void sw_input_frame(AeronInputSnapshot* in, int32_t delta_us) {
    const float seconds = (float)delta_us * 1e-6f;
    const bool  now     = sw_engine_flying();
    if (now != flying) {
        // What was held in the menu is not held in flight.
        flying = now;
        memset(&triggers, 0, sizeof(triggers));
        sw_latch_drop(&mouse);
        sw_latch_drop(&buttons);
        stick[0] = stick[1] = 0;
    }
    // In flight the games have more frames than looks. The menus keep a press.
    sw_latch_frame(&mouse, looked || !flying, delta_us);
    sw_latch_frame(&buttons, looked || !flying, delta_us);
    sw_latch_frame(&triggers, looked || !flying, delta_us);
    looked = false;
    if (repeat_key != 0 && (repeat_in -= delta_us) <= 0) {
        repeat_in = 45000;
        key_event(repeat_key, true, true);
    }
    uint32_t clicks = mouse.out;
    if (!flying) {
        const uint32_t b = buttons.out;
        const int x = arrows[0] - arrows[1] + (b & PAD(DPAD_RIGHT) ? 1 : 0) - (b & PAD(DPAD_LEFT) ? 1 : 0);
        const int y = arrows[2] - arrows[3] + (b & PAD(DPAD_DOWN) ? 1 : 0) - (b & PAD(DPAD_UP) ? 1 : 0);
        const float px = sw_pad_curve(pad.lx), py = sw_pad_curve(pad.ly);
        if (x != 0 || y != 0 || px != 0 || py != 0) {
            const float unit = (float)g_aeron.logical_width;
            pointer_speed += seconds * 0.9f * unit;
            if (pointer_speed < 0.12f * unit) { pointer_speed = 0.12f * unit; }
            if (pointer_speed > 0.75f * unit) { pointer_speed = 0.75f * unit; }
            move_pointer(((float)x + px) * pointer_speed * seconds, ((float)y + py) * pointer_speed * seconds);
        } else {
            pointer_speed = 0;
        }
        clicks |= ((triggers.out & 1) || (b & (PAD(SOUTH) | SW_PAD_RT)) != 0 ? AERON_MOUSE_BUTTON_LEFT : 0) |
                  ((triggers.out & 2) || (b & SW_PAD_LT) ? AERON_MOUSE_BUTTON_RIGHT : 0);
    }
    if (click_frames > 0) {  // first a few frames above it, then the button
        if (--click_frames < 3) { clicks |= AERON_MOUSE_BUTTON_LEFT; }
        if (click_frames == 0) { clicks = 0; }
    }
    set_buttons(flying ? 0 : clicks);
    in->mouse.inside_content = 1;
    set_controller(in, seconds);
}

// ---- the settings page ----

sw_menu_keys_t sw_input_menu(int32_t delta_us) {
    static int32_t      wait;
    static int          before_x, before_y;
    AeronInputSnapshot* in = &g_aeron.input;
    const uint32_t      b  = in->controllers[0].gamepad_buttons;
    const int x = arrows[0] - arrows[1] + (b & PAD(DPAD_RIGHT) || pad.lx > 0.6f) - (b & PAD(DPAD_LEFT) || pad.lx < -0.6f);
    const int y = arrows[2] - arrows[3] + (b & PAD(DPAD_DOWN) || pad.ly > 0.6f) - (b & PAD(DPAD_UP) || pad.ly < -0.6f);
    sw_menu_keys_t k = {0};
    if (x != before_x || y != before_y) {
        wait = 350000;
        k.dx = x;
        k.dy = x != 0 ? 0 : y;
    } else if ((x != 0 || y != 0) && (wait -= delta_us) <= 0) {
        wait = 90000;
        k.dx = x;
        k.dy = x != 0 ? 0 : y;
    }
    before_x = x;
    before_y = y;
    const uint32_t pressed = in->controllers[0].gamepad_pressed_buttons;
    k.yes  = in->key_pressed[AERON_KEY_RETURN] || in->key_pressed[AERON_KEY_SPACE] || (pressed & PAD(SOUTH)) != 0 ||
            (in->mouse.pressed_buttons & AERON_MOUSE_BUTTON_LEFT) != 0;
    k.back = in->key_pressed[AERON_KEY_ESCAPE] || (pressed & (PAD(EAST) | PAD(BACK) | PAD(START))) != 0;
    return k;
}

void sw_input_page_closed(void) {
    AeronControllerSnapshot* c = &g_aeron.input.controllers[0];
    sw_pad_ignore_held();
    c->gamepad_buttons = c->gamepad_pressed_buttons = 0;
}

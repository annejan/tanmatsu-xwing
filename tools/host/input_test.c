// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// From a USB report to what the engines read, with the port's own sw_usb.c,
// sw_input.c and sw_pad.c. Reports come between frames; the "game" here looks
// at fire and roll in every third frame only, as in flight. See input_test.sh.
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "badge_hid_host.h"
#include "sw_internal.h"

AeronRuntime  g_aeron;
sw_settings_t sw_settings = {.sensitivity = 100};
static bool   flying;
bool sw_engine_flying(void) { return flying; }
bool sw_engine_has_way_back(void) { return false; }
uint8_t AeronKey_Modifier(AeronKey key) { return (uint8_t)(key == AERON_KEY_LALT ? AERON_KEY_MOD_ALT : 0); }
int  Aeron_WarpMouseLogical(int x, int y) { (void)x; (void)y; return 1; }

// ---- the badge's side ----
static badge_hid_state_t hid;
static gamepad_report_t  coming;
void sw_usb_start(void);
void sw_usb_pump(void);
// Not in the port as it was before 0.1.1.
__attribute__((weak)) gamepad_report_t __wrap_handle_gamepad_event(const uint8_t* data, int length);
__attribute__((weak)) void sw_input_looked(unsigned buttons) { (void)buttons; }
gamepad_report_t __real_handle_gamepad_event(const uint8_t* data, int length) { (void)data; (void)length; return coming; }
void badge_hid_get_state(badge_hid_state_t* out) { *out = hid; }
void badge_hid_take_state(badge_hid_state_t* out, bool m, bool g) {
    *out = hid;
    if (m) { hid.mouse_pressed = hid.mouse_released = 0; }
    if (g) { hid.gamepad_pressed = hid.gamepad_released = 0; }
}
esp_err_t badge_hid_init(QueueHandle_t q) { (void)q; return ESP_OK; }
esp_err_t badge_hid_deinit(void) { return ESP_OK; }

static void mouse(int buttons) {  // HID: 1 left, 2 right, 4 middle
    hid.sequence++;
    hid.mouse_seen = true;
    hid.mouse_pressed |= buttons & ~hid.mouse.buttons.val;
    hid.mouse_released |= hid.mouse.buttons.val & ~buttons;
    hid.mouse.buttons.val = (uint8_t)buttons;
}
enum { NONE, A, UP, RT, LT, B };
static void pad(int what) {
    coming         = (gamepad_report_t){.valid = true, .lx = 128, .ly = 128, .rx = 128, .ry = 128};
    coming.buttons.a = what == A;
    coming.buttons.b = what == B;
    coming.dpad_up   = what == UP;
    coming.rt        = what == RT ? 255 : 0;
    coming.lt        = what == LT ? 255 : 0;
    if (__wrap_handle_gamepad_event != NULL) { __wrap_handle_gamepad_event(NULL, 0); }
    hid.sequence++;
    hid.gamepad_seen = true;
    hid.gamepad      = coming;
}

// ---- the game's side ----
static int      failures, count;
static unsigned menu[3], keys[256], action[3], before;  // presses: left, middle, right; keys; fire, roll, nearest
static unsigned last_keys;
static void frame(void) {
    AeronInputSnapshot* in = &g_aeron.input;
    memset(in->key_pressed, 0, sizeof(in->key_pressed));
    in->mouse.pressed_buttons = in->mouse.released_buttons = 0;
    in->key_event_count = 0;
    sw_usb_pump();
    sw_input_frame(in, 8000);
    for (int i = 0; i < 3; i++) { menu[i] += in->mouse.pressed_buttons >> i & 1; }
    for (int k = 0; k < 256; k++) { keys[k] += in->key_pressed[k]; last_keys += in->key_pressed[k]; }
    if (++count % 3 != 0) { return; }
    const uint32_t b   = in->controllers[0].gamepad_buttons;
    const unsigned now = (b >> AERON_GAMEPAD_BUTTON_SOUTH & 1) | (b >> AERON_GAMEPAD_BUTTON_EAST & 1) << 1 | (b >> AERON_GAMEPAD_BUTTON_NORTH & 1) << 2;
    for (int i = 0; i < 3; i++) { action[i] += (now & ~before) >> i & 1; }
    before = now;
    sw_input_looked(now);
}
static void frames(int n) { while (n-- > 0) { frame(); } }
static void clear(void) {
    frames(60);
    memset(menu, 0, sizeof(menu)); memset(keys, 0, sizeof(keys)); memset(action, 0, sizeof(action));
    last_keys = 0;
}
static void is(const char* what, bool good) {
    printf("%s %s\n", good ? "good" : "FAIL", what);
    failures += !good;
}
static bool three(const unsigned* a, unsigned x, unsigned y, unsigned z) { return a[0] == x && a[1] == y && a[2] == z; }
static bool held(int bit) { return (g_aeron.input.controllers[0].gamepad_buttons >> bit & 1) != 0; }

int main(void) {
    static const char* const names[] = {"left", "right", "middle"};
    static const int         hids[] = {1, 2, 4}, at_menu[] = {0, 2, 1}, at_flight[] = {0, 1, 2};
    char                     text[100];
    g_aeron.logical_width = 640, g_aeron.logical_height = 480;
    sw_usb_start();
    mouse(0); pad(NONE);
    for (int f = 0; f < 2; f++) {
        flying = f;
        const char* const where = f ? "in flight" : "in the menus";
        for (int quick = 0; quick < 2; quick++) {
            for (int i = 0; i < 3; i++) {
                clear();
                mouse(hids[i]);
                if (!quick) { frames(9); }
                mouse(0);
                frames(30);
                const int at = f ? at_flight[i] : at_menu[i];
                snprintf(text, sizeof(text), "%s, %s button of the mouse, %s", where, names[i], quick ? "between two frames" : "held for 9 frames");
                is(text, three(f ? action : menu, at == 0, at == 1, at == 2));
            }
        }
        for (int i = 0; i < 2; i++) {
            clear();
            pad(i ? LT : RT); pad(NONE);
            frames(30);
            snprintf(text, sizeof(text), "%s, %s trigger of the pad, between two frames", where, i ? "left" : "right");
            is(text, f ? three(action, i == 0, i == 1, 0) : three(menu, i == 0, 0, i == 1));
        }
        // The space bars, too.
        clear();
        sw_input_trigger(0, true); sw_input_trigger(0, false);
        frames(30);
        snprintf(text, sizeof(text), "%s, space bar, between two frames", where);
        is(text, three(f ? action : menu, 1, 0, 0));
        // Let go and pressed again between two looks.
        for (int i = 0; i < 2; i++) {
            clear();
            i ? pad(RT) : mouse(1);
            frames(30);
            if (i) { pad(NONE); pad(RT); } else { mouse(0); mouse(1); }
            frames(30);
            const bool still = f ? held(AERON_GAMEPAD_BUTTON_SOUTH) : (g_aeron.input.mouse.buttons & 1) != 0;
            snprintf(text, sizeof(text), "%s, %s: let go and pressed again is two presses and ends as held", where, i ? "pad" : "mouse");
            is(text, still && three(f ? action : menu, 2, 0, 0));
            i ? pad(NONE) : mouse(0);
            frames(30);
            snprintf(text, sizeof(text), "%s, %s: and is let go at the end", where, i ? "pad" : "mouse");
            is(text, !(f ? held(AERON_GAMEPAD_BUTTON_SOUTH) : (g_aeron.input.mouse.buttons & 1) != 0));
        }
    }
    clear();
    pad(A); pad(NONE); frames(30);
#ifdef SW_GAME_TIE
    is("in flight, A of the pad, between two frames", keys[30] == 1 && keys[226] == 1 && last_keys == 2);
#else
    is("in flight, A of the pad, between two frames", keys[24] == 1 && last_keys == 1);
#endif
    clear();
    pad(UP); pad(NONE); frames(30);
    is("in flight, the cross of the pad, between two frames: looks and looks back", keys[34] == 1 && keys[37] == 1 && last_keys == 2);
    clear();
    pad(RT); frames(9);
    hid.gamepad_seen = false; hid.sequence++; memset(&hid.gamepad, 0, sizeof(hid.gamepad));
    frames(30);
    is("in flight, unplugged with the trigger pulled", !held(AERON_GAMEPAD_BUTTON_SOUTH) && three(action, 1, 0, 0));
    printf("%d failures\n", failures);
    return failures != 0;
}

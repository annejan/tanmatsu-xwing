// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Simulated USB controllers through the code that runs on the badge: a report
// descriptor and reports of a real pad (from the hid-host component's tests),
// the port kit's decoder, then the table in sw_pad.c. Prints and checks the
// keys that the game gets.   See hid_test.sh.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sw_pad_report.h"
#include "sw_internal.h"
#include "test_descriptors.h"

#ifdef SW_GAME_TIE
#define IN_SIGHT_KEYS "226 30 -30 -226 "
#else
#define IN_SIGHT_KEYS "24 -24 "
#endif

static char sent[400];
static int  failures;
static bool way_back;

void sw_input_key_event(int key, bool down) { sprintf(sent + strlen(sent), "%s%d ", down ? "" : "-", key); }
void sw_input_key(int key, bool down) { sprintf(sent + strlen(sent), "%s%d* ", down ? "" : "-", key); }
bool sw_engine_has_way_back(void) { return way_back; }

#define CHECK(what, wanted) do { if (strcmp(sent, wanted) != 0) { failures++; printf("FAIL %s: \"%s\", not \"%s\"\n", what, sent, wanted); } sent[0] = 0; } while (0)
#define TRUE_(what, x) do { if (!(x)) { failures++; printf("FAIL %s\n", what); } } while (0)

static void put(uint8_t* d, const hid_field_t* f, int32_t v) {
    for (int i = 0; i < f->bit_size; i++) {
        const int b = f->bit_offset + i;
        d[b / 8] = (uint8_t)((d[b / 8] & ~(1 << (b % 8))) | (((uint32_t)v >> i & 1) << (b % 8)));
    }
}

static hid_gamepad_t       pad;
static gamepad_numbering_t numbering;

/// A report with the sticks at these places (-1 to 1) and one button of the
/// descriptor down (0: none).
static sw_pad_t report(float x, float y, int usage, int hat) {
    uint8_t             d[80] = {0};
    const hid_layout_t* l     = &pad.layout;
    const hid_field_t*  axes[] = {&l->x, &l->y, &l->z, &l->rz};
    const float         at[]   = {x, y, 0, 0};
    uint8_t*            body   = d + (l->report_id != 0);
    d[0]                       = l->report_id;
    for (int i = 0; i < 4; i++) {
        const double span = (double)axes[i]->logical_max - axes[i]->logical_min;
        if (axes[i]->present) { put(body, axes[i], (int32_t)(axes[i]->logical_min + span * (at[i] + 1) / 2 + 0.5)); }
    }
    if (l->hat.present) { put(body, &l->hat, hat < 0 ? l->hat.logical_max + 1 : l->hat.logical_min + hat); }
    for (int i = 0; i < l->button_count && i < 32; i++) {
        if (usage != 0 && l->button_usage[i] == usage) {
            const int b = l->buttons.bit_offset + i;
            body[b / 8] |= (uint8_t)(1 << (b % 8));
        }
    }
    const gamepad_report_t g = parse_gamepad_report(d, sizeof(d) - 1, &pad, numbering);
    TRUE_("a valid report", g.valid);
    return sw_pad_from_report(&g);
}

static void press(int usage, int hat, const char* what, const char* wanted) {
    sent[0] = 0;
    sw_pad_frame(report(0, 0, usage, hat).buttons, true);
    sw_pad_frame(report(0, 0, 0, -1).buttons, true);
    CHECK(what, wanted);
}

static void device(const char* name, const uint8_t* desc, size_t size, uint16_t vid, uint16_t pid) {
    memset(&pad, 0, sizeof(pad));
    if (!hid_gamepad_open(&pad, desc, size, vid, pid)) { failures++; printf("FAIL %s does not open\n", name); return; }
    numbering = gamepad_numbering(&pad, vid, pid);
    const int before = failures;
    sw_pad_t  p      = report(0, 0, 0, -1);
    TRUE_("the middle", sw_pad_curve(p.lx) == 0 && sw_pad_curve(p.ly) == 0 && p.buttons == 0);
    p = report(1, -1, 0, -1);
    TRUE_("right and up", sw_pad_curve(p.lx) > 0.99f && sw_pad_curve(p.ly) < -0.99f);
    p = report(-0.5f, 0.05f, 0, -1);
    TRUE_("half left, dead zone", sw_pad_curve(p.lx) < -0.15f && sw_pad_curve(p.lx) > -0.3f && sw_pad_curve(p.ly) == 0);
    sw_pad_frame(0, true);
    const bool ps = numbering == GAMEPAD_NUMBERING_PLAYSTATION;
    press(ps ? 2 : 1, -1, "A", IN_SIGHT_KEYS);
    press(ps ? 3 : 2, -1, "B", "23 -23 ");
    press(ps ? 1 : 4, -1, "X", "26 -26 ");
    press(ps ? 4 : 5, -1, "Y", "27 -27 ");
    press(ps ? 5 : 7, -1, "left shoulder", "45* -45* ");
    press(ps ? 6 : 8, -1, "right shoulder", "46* -46* ");
    press(ps ? 10 : 12, -1, "Start", "41 -41 ");
    press(ps ? 9 : 11, -1, "Back alone", "16 -16 ");
    if (pad.layout.hat.present) {
        press(0, 2, "cross right", "35 -35 37 -37 ");
        press(0, 6, "cross left", "33 -33 37 -37 ");
        // Back first, then the cross: energy, and no map when Back is let go.
        sw_pad_frame(report(0, 0, ps ? 9 : 11, -1).buttons, true);
        sw_pad_frame(report(0, 0, ps ? 9 : 11, 0).buttons, true);
        sw_pad_frame(report(0, 0, ps ? 9 : 11, -1).buttons, true);
        sw_pad_frame(report(0, 0, 0, -1).buttons, true);
        CHECK("Back and cross up", "66 -66 ");
    }
    printf("%-34s numbering %d, %2d buttons, %s\n", name, (int)numbering, pad.layout.button_count, failures == before ? "good" : "BAD");
}

/// Reports that a real Stadia controller sent: a trigger is an axis and a button in one.
static void stadia_triggers(void) {
    static const uint8_t left[]  = {0x03, 0x08, 0x04, 0x00, 0x80, 0x80, 0x80, 0x80, 0xff, 0x00, 0x00};
    static const uint8_t right[] = {0x03, 0x08, 0x08, 0x00, 0x80, 0x80, 0x80, 0x80, 0x00, 0xff, 0x00};
    gamepad_report_t     g       = parse_gamepad_report(left, sizeof(left), &pad, numbering);
    TRUE_("Stadia, left trigger alone", sw_pad_from_report(&g).buttons == SW_PAD_LT);
    g = parse_gamepad_report(right, sizeof(right), &pad, numbering);
    TRUE_("Stadia, right trigger alone", sw_pad_from_report(&g).buttons == SW_PAD_RT);
}

int main(void) {
    device("Stadia Controller", gamepad1_desc, sizeof(gamepad1_desc), 0x18D1, 0x9400);
    stadia_triggers();
    device("copy of a DualShock 4", gamepad2_desc, sizeof(gamepad2_desc), 0, 0);
    device("Xbox Wireless Controller", gamepad5_desc, sizeof(gamepad5_desc), 0x045E, 0x0B12);
    device("Luna Controller", gamepad8_desc, sizeof(gamepad8_desc), 0x1949, 0x0419);
    device("DualSense", gamepad9_desc, sizeof(gamepad9_desc), 0x054C, 0x0CE6);
    // Unplugged while the throttle is held, then plugged in again.
    sw_pad_frame(0, true);
    sent[0] = 0;
    sw_pad_frame(1u << AERON_GAMEPAD_BUTTON_RIGHT_SHOULDER, true);
    sw_pad_frame(0, true);
    CHECK("unplugged with a button down", "46* -46* ");
    // Start opens the settings; the same press may not close them.
    TRUE_("start in flight", sw_pad_frame(1u << AERON_GAMEPAD_BUTTON_START, true) == 0);
    TRUE_("start still down on the page", sw_pad_frame(1u << AERON_GAMEPAD_BUTTON_START, false) == 0);
    sw_pad_frame(0, false);
    TRUE_("start again on the page", sw_pad_frame(1u << AERON_GAMEPAD_BUTTON_START, false) != 0);
    float last = 0;
    for (int i = 0; i <= 100; i++) {
        const float v = sw_pad_curve((float)i / 100);
        TRUE_("the curve only rises", v >= last && v == -sw_pad_curve(-(float)i / 100));
        last = v;
    }
    TRUE_("the curve ends at 1", last > 0.999f);
    printf("%d failures\n", failures);
    return failures != 0;
}

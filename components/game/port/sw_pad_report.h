// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// A decoded USB report as the controller of the games. Used by sw_usb.c and
// by the PC test (tools/host/hid_test.c).
#pragma once
#include "badge_hid_drivers.h"
#include "sw_port.h"

static inline float sw_pad_axis(uint8_t value) {
    const float f = ((float)value - 128.0f) / 127.0f;
    return f < -1.0f ? -1.0f : (f > 1.0f ? 1.0f : f);
}

static inline sw_pad_t sw_pad_from_report(const gamepad_report_t* g) {
    // AeronGamepadButton, which has SDL's order.
    enum { A, B, X, Y, BACK, GUIDE, START, LEFT_STICK, RIGHT_STICK, LEFT_SHOULDER, RIGHT_SHOULDER, UP, DOWN, LEFT, RIGHT };
    sw_pad_t p = {.lx = sw_pad_axis(g->lx), .ly = sw_pad_axis(g->ly), .rx = sw_pad_axis(g->rx), .ry = sw_pad_axis(g->ry)};
    p.lt       = g->buttons.l2 && g->lt == 0 ? 1.0f : (float)g->lt / 255.0f;
    p.rt       = g->buttons.r2 && g->rt == 0 ? 1.0f : (float)g->rt / 255.0f;
    p.buttons  = (uint32_t)g->buttons.a << A | (uint32_t)g->buttons.b << B | (uint32_t)g->buttons.x << X | (uint32_t)g->buttons.y << Y |
                (uint32_t)g->buttons.select << BACK | (uint32_t)g->buttons.home << GUIDE | (uint32_t)g->buttons.start << START |
                (uint32_t)g->buttons.l3 << LEFT_STICK | (uint32_t)g->buttons.r3 << RIGHT_STICK | (uint32_t)g->buttons.l1 << LEFT_SHOULDER |
                (uint32_t)g->buttons.r1 << RIGHT_SHOULDER | (uint32_t)g->dpad_up << UP | (uint32_t)g->dpad_down << DOWN |
                (uint32_t)g->dpad_left << LEFT | (uint32_t)g->dpad_right << RIGHT |
                (p.rt > 0.4f ? SW_PAD_RT : 0) | (p.lt > 0.4f ? SW_PAD_LT : 0);
    return p;
}

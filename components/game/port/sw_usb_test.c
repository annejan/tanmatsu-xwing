// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// A made-up USB mouse and controller for the test scripts (sw_script.c): the
// bytes of their reports go through badge_hid's own decoder, and the state is
// kept as badge_hid_host.c keeps it. sw_usb.c reads it in place of the real
// one. Not in a release.
#include <string.h>

#include "badge_hid_host.h"
#include "sw_port.h"
#include "usb/hid.h"

// Three buttons, movement.
static const uint8_t mouse_descriptor[] = {
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x09, 0x01, 0xA1, 0x00, 0x05, 0x09, 0x19, 0x01, 0x29, 0x03, 0x15, 0x00,
    0x25, 0x01, 0x95, 0x03, 0x75, 0x01, 0x81, 0x02, 0x95, 0x01, 0x75, 0x05, 0x81, 0x03, 0x05, 0x01, 0x09, 0x30,
    0x09, 0x31, 0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x02, 0x81, 0x06, 0xC0, 0xC0};
// Two sticks, brake and accelerator (the triggers), 16 buttons.
static const uint8_t pad_descriptor[] = {
    0x05, 0x01, 0x09, 0x05, 0xA1, 0x01, 0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x04, 0x09, 0x30, 0x09,
    0x31, 0x09, 0x32, 0x09, 0x35, 0x81, 0x02, 0x05, 0x02, 0x95, 0x02, 0x09, 0xC5, 0x09, 0xC4, 0x81, 0x02, 0x05,
    0x09, 0x19, 0x01, 0x29, 0x10, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x10, 0x81, 0x02, 0xC0};

static badge_hid_state_t state;

bool sw_usb_test_mouse(unsigned buttons, int dx, int dy) {
    static bool open;
    if (!open) { open = decode_descriptor_register_driver(mouse_descriptor, sizeof(mouse_descriptor), HID_PROTOCOL_MOUSE, 0, 0) == ESP_OK; }
    const uint8_t        bytes[3] = {(uint8_t)buttons, (uint8_t)(int8_t)dx, (uint8_t)(int8_t)dy};
    const mouse_report_t r        = handle_mouse_event(bytes, sizeof(bytes));
    if (!open || !r.valid) { return false; }
    state.sequence++;
    state.mouse_seen = true;
    state.mouse_pressed |= r.buttons.val & ~state.mouse.buttons.val;
    state.mouse_released |= state.mouse.buttons.val & ~r.buttons.val;
    state.mouse = r;
    state.mouse_x += r.x_displacement;
    state.mouse_y += r.y_displacement;
    return true;
}

bool sw_usb_test_pad(unsigned buttons, int lx, int ly, int lt, int rt) {
    static bool open;
    if (!open) { open = decode_descriptor_register_driver(pad_descriptor, sizeof(pad_descriptor), 0, 0, 0) == ESP_OK; }
    const uint8_t bytes[8] = {(uint8_t)lx, (uint8_t)ly, 128, 128, (uint8_t)lt, (uint8_t)rt, (uint8_t)buttons, (uint8_t)(buttons >> 8)};
    const gamepad_report_t r = handle_gamepad_event(bytes, sizeof(bytes));
    if (!open || !r.valid) { return false; }
    state.sequence++;
    state.gamepad_seen = true;
    state.gamepad_pressed |= r.usage_buttons & ~state.gamepad.usage_buttons;
    state.gamepad_released |= state.gamepad.usage_buttons & ~r.usage_buttons;
    state.gamepad = r;
    return true;
}

bool sw_usb_test_take(badge_hid_state_t* out) {
    if (state.sequence == 0) { return false; }
    *out                = state;
    state.mouse_pressed = state.mouse_released = 0;
    state.gamepad_pressed = state.gamepad_released = 0;
    return true;
}

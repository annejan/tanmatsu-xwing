#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Builds and runs hid_test.c for both games. Needs managed_components, which
# the badge build fetches.
set -e
cd "$(dirname "$0")/../.."
hid=managed_components/badgeteam__hid-host kit=port-kit/components/tpk_badge_hid
mkdir -p build/hid/usb
cat > build/hid/esp_log.h <<'H'
#pragma once
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_ERR_NOT_SUPPORTED 0x106
#define ESP_LOGE(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
#define ESP_LOGI(...) ((void)0)
#define ESP_LOGD(...) ((void)0)
#define ESP_LOG_BUFFER_HEX(...) ((void)0)
H
echo '#include "esp_log.h"' > build/hid/esp_err.h
printf '#pragma once\n#define HID_PROTOCOL_KEYBOARD 1\n#define HID_PROTOCOL_MOUSE 2\n' > build/hid/usb/hid.h
for game in xwing tie; do
    engine=OpenXW flag=
    [ $game = xwing ] || { engine=OpenTIE; flag=-DSW_GAME_TIE=1; }
    cc -g -O1 -fsanitize=address,undefined $flag -Ibuild/hid -Icomponents/game/shim -Icomponents/game/port -I$engine/aeron/include -I$engine/aeron/src \
        -I$kit/include -I$hid/include -I$hid/test_native tools/host/hid_test.c components/game/port/sw_pad.c \
        $kit/src/badge_hid_drivers.c $hid/src/hid_layout.c $hid/src/hid_gamepad.c -lm -o build/hid/test-$game
    echo "$game:"; build/hid/test-$game
done

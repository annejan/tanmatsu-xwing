#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Builds and runs hid_test.c for both games. Needs managed_components, which
# the badge build fetches.
set -e
cd "$(dirname "$0")/../.."
hid=managed_components/badgeteam__hid-host kit=port-kit/components/tpk_badge_hid
mkdir -p build/hid
for game in xwing tie; do
    engine=OpenXW flag=
    [ $game = xwing ] || { engine=OpenTIE; flag=-DSW_GAME_TIE=1; }
    cc -g -O1 -fsanitize=address,undefined $flag -Itools/host/stubs -Icomponents/game/shim -Icomponents/game/port -I$engine/aeron/include -I$engine/aeron/src \
        -I$kit/include -I$hid/include -I$hid/test_native tools/host/hid_test.c components/game/port/sw_pad.c \
        $kit/src/badge_hid_drivers.c $hid/src/hid_layout.c $hid/src/hid_gamepad.c -lm -o build/hid/test-$game
    echo "$game:"; build/hid/test-$game
done

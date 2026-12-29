#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Builds and runs input_test.c for both games. usage: input_test.sh [folder of
# another version of components/game/port]
set -e
cd "$(dirname "$0")/../.."
port=${1:-components/game/port}
kit=port-kit/components/tpk_badge_hid w=build/input
mkdir -p $w
result=0
for game in xwing tie; do
    engine=OpenXW flag=
    [ $game = xwing ] || { engine=OpenTIE; flag=-DSW_GAME_TIE=1; }
    cc -g -O1 -fsanitize=address,undefined $flag -Itools/host/stubs -I"$port" -Icomponents/game/shim -I$engine/aeron/include -I$engine/aeron/src \
        -I$kit/include -Imanaged_components/badgeteam__hid-host/include tools/host/input_test.c \
        "$port"/sw_input.c "$port"/sw_pad.c "$port"/sw_usb.c -lm -o $w/test-$game
    echo "$game:"; $w/test-$game || result=1
done
exit $result

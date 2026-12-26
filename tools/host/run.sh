#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-only
#
# usage: run.sh <data folder with game.gog> <script> [xwing|tie]
# Runs a script in out/play/<name>: the pilot of the last run stays, unless
# FRESH=1. Then puts the script's shots on one sheet, sheet.png.
top=$(cd "$(dirname "$0")/../.." && pwd)
data=$(cd "$1" && pwd) script=$2 game=${3:-xwing}
run=$top/out/play/$game-$(basename "$script" .txt)
mkdir -p "$run"; rm -f "$run"/*.ppm "$run"/sheet.png; [ -z "$FRESH" ] || rm -rf "$run/user"
ln -sf "$data"/game.* "$run/"
cp "$script" "$run/s.txt"
timeout "${T:-300}" "${GAME:-$top/build/host-$game/game}" "$run" "$run/s.txt" > "$run/log.txt" 2>&1
echo "exit $?"
grep -vE "xw.imuse|frontend: Opening" "$run/log.txt" | tail -"${N:-12}"
command -v magick > /dev/null && magick montage "$run"/*.ppm -label '%f' -tile 4x -geometry 320x240+3+3 "$run/sheet.png" && echo "$run/sheet.png"

#!/bin/sh
# usage: run.sh xw|tie 64|32 <script> [csv]: one headless run, no display and no sound device
cd "$(dirname "$0")/.." || exit 1
s=${PATCH:+p}${DBOPL:+d} # PATCH=1: with the changes of patch.py
g=$1; u=$PWD/out/user_$g$2
case $g in xw) d=$PWD/gamedata/xwcd; app=xw;; tie) d=$PWD/gamedata/tiecd; app=tie;; esac
mkdir -p "$u/scout/$app"; [ -n "$KEEP" ] || rm -rf "$u/scout/$app"/*; cp pc/${g}_user.yaml "$u/scout/$app/config.yaml"
env -u DISPLAY -u WAYLAND_DISPLAY SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy \
  taskset -c 13 timeout ${T:-120} $WRAP out/$g$2$s/$g "$d" "$PWD/out/res/$g" "$u" "$3" "$4"

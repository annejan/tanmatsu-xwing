#!/bin/sh
# usage: build.sh xw|tie 64|32
cd "$(dirname "$0")/.." || exit 1
s=${PATCH:+p}${DBOPL:+d} # PATCH=1: with the changes of patch.py
python3 pc/gen.py "$1" "$2" > "out/$1$2$s.ninja"
taskset -c 13 ninja -j1 -k0 -f "out/$1$2$s.ninja" > "out/$1$2$s.build.log" 2>&1; r=$?
grep -oE "(error|undefined).{0,150}" "out/$1$2$s.build.log" | sort -u | head -30
exit $r

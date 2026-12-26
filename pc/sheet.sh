#!/bin/sh
# usage: sheet.sh <out.png> <a.ppm> ...: a contact sheet, four pictures wide
o=$1; shift; montage "$@" -tile 4x -geometry 400x300+4+4 -label '%f' "$o"

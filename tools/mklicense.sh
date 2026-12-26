#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Writes metadata/*/LICENSE, the licence file that goes into each app
# repository package with the binary: the overview (LICENSE), then the full
# text of every licence in LICENSES/. The GPL and the LGPL ask that their
# text travel with the program.
#   tools/mklicense.sh

set -euo pipefail
cd "$(dirname "$0")/.."

out=metadata/xwing/LICENSE
{
    cat LICENSE
    for f in LICENSES/*.txt; do
        id=$(basename "$f" .txt)
        printf '\n\n==============================================================================\n%s\n==============================================================================\n\n' "$id"
        cat "$f"
    done
} > "$out"
cp "$out" metadata/tiefighter/LICENSE
echo "$out: $(wc -c < "$out") bytes"

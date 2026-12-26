#!/bin/sh
# usage: OPT=-Os rv32.sh xw|tie: compiles the parts for the badge's processor and links them with all unused functions
# dropped, only to know the size. Nothing here runs. pc/headless.c stands in for the port's own platform layer.
cd "$(dirname "$0")/.." || exit 1
g=$1; o=${OPT:--Os}; export OPT=$o
mkdir -p out/rv32inc; ln -sfn /usr/include/SDL3 out/rv32inc/SDL3 # headers only
python3 pc/gen.py $g rv32 > out/${g}rv32.ninja
taskset -c 13 ninja -j1 -k0 -f out/${g}rv32.ninja > out/${g}rv32.log 2>&1; grep -E "error:" out/${g}rv32.log | sed 's/.*Open//' | sort | uniq -c | sort -rn | head -${N:-20}
T=$HOME/.espressif/tools/riscv32-esp-elf/esp-14.2.0_20241119/riscv32-esp-elf/bin/riscv32-esp-elf-
d=$(sed -n 's/^builddir = //p' out/${g}rv32.ninja)
${T}gcc -march=rv32imafc_zicsr_zifencei -mabi=ilp32f -nostartfiles -Wl,-e,main -Wl,--gc-sections -Wl,--unresolved-symbols=ignore-all -Wl,-Map=$d/map \
  $(find $d -name '*.o' | sort) -lm -o $d/$g.elf 2>&1 | grep -v "warning\|in function" | head
${T}size $d/$g.elf

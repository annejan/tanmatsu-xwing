#!/bin/sh
# usage: stubs.sh xw|tie: writes pc/<game>_stubs.c with one reporting stub for each symbol the link misses
cd "$(dirname "$0")/.." || exit 1
g=$1; echo "/* made by stubs.sh */" > pc/${g}_stubs.c
python3 pc/gen.py $g 64 > out/${g}64.ninja
taskset -c 13 ninja -j1 -k0 -f out/${g}64.ninja > out/${g}64.build.log 2>&1
{ echo '/* Made by stubs.sh: symbols of the parts that are left out (GPU, decoders). Each reports its first call. */'
  echo '#include <stdio.h>'
  echo '#define S(n) void* n(void) { static int c; if (!c++) fprintf(stderr, "[stub] %s called\n", #n); return 0; }'
  grep -o "undefined reference to .*" out/${g}64.build.log | sed "s/.*\`\(.*\)'/S(\1)/" | sort -u; } > pc/${g}_stubs.new
mv pc/${g}_stubs.new pc/${g}_stubs.c; grep -c "^S(" pc/${g}_stubs.c; grep "error:" out/${g}64.build.log

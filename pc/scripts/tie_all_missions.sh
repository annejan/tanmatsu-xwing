cd "$(dirname "$0")/../.." || exit 1
mk() { cat pc/scripts/tie_pre.txt; [ "$2" = vga ] && echo "+1 vga"; echo "+1 mission $1"; echo "+1 scene 3"; echo "+60 label $1"; echo "+60 key Backspace"; for i in 1 2 3 4 5 6 7 8; do echo "+20 key T"; echo "+30 key Left 10"; echo "+30 key Up 6"; echo "+40 key Return";  echo "+30 shot out/shots/T$1$2_$i.ppm"; done; echo "+1 quit"; }
for m in $(ls gamedata/tiecd/MISSION | sed 's/\..*//' | tr A-Z a-z | sort); do for v in vga svga; do
mk $m $v > out/ts.txt
pc/run.sh tie 32 out/ts.txt out/ts.csv > out/ts.log 2>&1; r=$?
echo "$m $v exit=$r $(python3 -c "
v=sorted(int(l.split(',')[2])/1e6 for l in list(open('out/ts.csv')) if l.split(',')[1]=='$m' )[:]
n=len(v); v=v or [0]
print('frames %d p50 %.2f p95 %.2f p99 %.2f'%(n,v[n//2],v[int(n*.95)],v[int(n*.99)]))") $(grep -oE 'peak since last [0-9.]+' out/ts.log | tail -1)"
case $m in b10m6mw|b11m1mw|b2m5fw|b9m1dw|b12m*) ;; *) rm -f out/shots/T$m${v}_*;; esac
done; done

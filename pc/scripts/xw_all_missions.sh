cd "$(dirname "$0")/../.." || exit 1; export PATCH=1
for m in $(find gamedata/xwcd -iname "*.xwi" | sed 's/.*\///;s/\..*//' | tr a-z A-Z | sort -u); do
sed "s/T5M18WB/$m/g" pc/scripts/xw_T5M18WB.txt > out/s_$m.txt
pc/run.sh xw 32 out/s_$m.txt out/s.csv > out/s.log 2>&1; r=$?
echo "$m exit=$r $(python3 -c "
import sys
v=sorted(int(l.split(',')[2])/1e6 for l in list(open('out/s.csv')) if l.split(',')[1]=='$m' )
n=len(v); v=v or [0]
print('frames %d p50 %.2f p95 %.2f p99 %.2f'%(n,v[n//2],v[int(n*.95)],v[int(n*.99)]))") $(grep -oE 'peak since last [0-9.]+' out/s.log | tail -1) $(grep -ciE 'stub|error|fail' out/s.log)"
rm out/s_$m.txt; done

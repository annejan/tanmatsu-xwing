#!/usr/bin/env python3
"""usage: stats.py <csv>...: instructions a frame for each label of a run, and the time they would take on the badge at 4.0 ms a million."""
import sys, collections
for f in sys.argv[1:]:
    d = collections.OrderedDict()
    for l in open(f):
        n, lab, g, a = l.strip().split(",")
        d.setdefault(lab, []).append((int(g) / 1e6, int(a) / 1e6))
    print(f)
    for lab, v in d.items():
        g = sorted(x[0] for x in v); a = sorted(x[1] for x in v)
        p = lambda s, q: s[min(len(s) - 1, int(len(s) * q))]
        m = sum(g) / len(g)
        print(f"  {lab:14} {len(v):5} frames  game M: mean {m:6.2f} p50 {p(g,.5):6.2f} p95 {p(g,.95):6.2f} max {g[-1]:7.2f}"
              f" = {4*m:5.1f} / {4*p(g,.95):5.1f} / {4*g[-1]:6.1f} ms   sound M: mean {sum(a)/len(a):5.2f} max {a[-1]:5.2f}")

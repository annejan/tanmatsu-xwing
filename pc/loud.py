#!/usr/bin/env python3
"""usage: loud.py <a.pcm> <b.pcm>: compares the loudness of two 22050 Hz stereo renders (HL_PCM=file run.sh ...) in steps of 0.1 s."""
import array, math, sys
def load(p): return array.array("h", open(p, "rb").read())[::2]
x, y = load(sys.argv[1]), load(sys.argv[2]); n = min(len(x), len(y)); b = 2205
env = lambda a: [math.sqrt(sum(v * v for v in a[i:i + b]) / b) for i in range(0, n - b, b)]
e, f = env(x), env(y); m, k = sum(e) / len(e), sum(f) / len(f)
c = sum((p - m) * (q - k) for p, q in zip(e, f)) / math.sqrt(sum((p - m) ** 2 for p in e) * sum((q - k) ** 2 for q in f))
print(f"{n / 22050:.0f} s, mean loudness {m:.0f} and {k:.0f}, envelope correlation {c:.3f}")

#!/usr/bin/env python3
"""usage: patch.py <engine> <out folder>: changed copies of engine files, to measure what a cut is worth. The submodule stays as it is.
Prints the paths of the files it replaces."""
import sys, os
E, out = sys.argv[1:3]
os.makedirs(out, exist_ok=True)
def patch(f, pairs):
    p = f"{E}/{f}"
    if not os.path.exists(p): return
    s = open(p).read()
    for a, b in pairs:
        assert s.count(a) == 1, (f, a, s.count(a))
        s = s.replace(a, b)
    o = f"{out}/{f.replace('/', '_')}"
    if not os.path.exists(o) or open(o).read() != s: open(o, "w").write(s)
    print(f, o)
# 15 KB of face lists were cleared for every line of the picture: clear only those that the line before used
patch("src/xw_dos94/render/sweep_visibility.c", [
    ("\tActiveMesh mesh[128];", "\tActiveMesh mesh[128];\n\tuint8_t touched[128], numTouched; bool isTouched[128];"),
    ("\tmemset(v->mesh, 0, sizeof v->mesh);", "\twhile (v->numTouched) { unsigned t = v->touched[--v->numTouched]; memset(&v->mesh[t], 0, sizeof v->mesh[t]); v->isTouched[t] = false; }"),
    ("\tActiveMesh* state = &v->mesh[id];", "\tActiveMesh* state = &v->mesh[id];\n\tif (!v->isTouched[id]) { v->isTouched[id] = true; v->touched[v->numTouched++] = id; }")])
# sound at 22050 Hz, no upsampling filter
patch("src/xw_dos94/audio/gamesnd.c", [("outputSampleRate = 44100", "outputSampleRate = 22050"), ("Output_Start(44100", "Output_Start(22050")])
patch("src/tie_runtime/audio/imuse_session.c", [("TIE_IMUSE_AUDIO_RATE = 44100", "TIE_IMUSE_AUDIO_RATE = 22050")])

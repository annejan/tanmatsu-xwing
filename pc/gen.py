#!/usr/bin/env python3
"""Writes a ninja file that builds one engine without its GPU parts.

usage: gen.py xw|tie 64|32|rv32 > out/<name>.ninja
The source lists are read from the engine's own CMakeLists.txt.
"""
import re, sys, os
game, arch = sys.argv[1:3]
top = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
E = f"{top}/{'OpenXW' if game == 'xw' else 'OpenTIE'}"
cm = open(f"{E}/CMakeLists.txt").read()
def lst(name, text=cm):
    m = re.search(r"set\(%s\s(.*?)\)" % name, text, re.S)
    return [s for s in re.findall(r"[\w./-]+\.c\b", re.sub(r"#.*", "", m.group(1)))]
out = f"{top}/out/{game}{arch}" + ("p" if os.environ.get("PATCH") else "") + ("d" if os.environ.get("DBOPL") else "")
objs = {}
def add(group, files, flags=""):
    for f in files:
        objs.setdefault(group, []).append((f if f.startswith("/") else f"{E}/{f}", flags))
exec(open(f"{top}/pc/{game}_parts.py").read())
if os.environ.get("PATCH"):
    import subprocess
    new = dict(l.split() for l in subprocess.check_output(["python3", f"{top}/pc/patch.py", E, f"{top}/out/patched_{game}"], text=True).splitlines())
    for g in objs: objs[g] = [(new.get(os.path.relpath(f, E), f), fl) for f, fl in objs[g]]
    INCLUDES += [f"{E}/" + os.path.dirname(f) for f in new]
opt = os.environ.get("OPT", "-O2")
if arch == "rv32":
    tc = os.path.expanduser("~/.espressif/tools/riscv32-esp-elf/esp-14.2.0_20241119/riscv32-esp-elf/bin/riscv32-esp-elf-")
    base = f"{opt} -march=rv32imafc_zicsr_zifencei -mabi=ilp32f -U__INT32_TYPE__ -D__INT32_TYPE__=int -U__UINT32_TYPE__ '-D__UINT32_TYPE__=unsigned int' -ffunction-sections -fdata-sections -I{top}/out/rv32inc -D_GNU_SOURCE"
else:
    tc = ""
    base = f"-m{arch} {opt} -g -fno-omit-frame-pointer -ffunction-sections -fdata-sections" + (" -msse2 -mfpmath=sse -D_FILE_OFFSET_BITS=64" if arch == "32" else "")
inc = " ".join(f"-I{i}" for i in INCLUDES)
print(f"builddir = {out}\nrule cc\n  command = {tc}gcc {base} -w {DEFINES} {inc} $fl -MMD -MF $out.d -c $in -o $out\n  depfile = $out.d\n  deps = gcc")
print(f"rule link\n  command = {tc}gcc {base} -no-pie -Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free,--wrap=memset,--wrap=memcpy,--wrap=time -Wl,--gc-sections -Wl,-Map=$out.map -o $out $in $libs")
alls = []
for g, fl in objs.items():
    for f, flags in fl:
        o = f"{out}/{g}/" + os.path.relpath(f, top).replace("/", "_") + ".o"
        print(f"build {o}: cc {f}\n  fl = {flags}")
        alls.append(o)
if arch == "rv32":
    print("build all: phony " + " ".join(alls))
else:
    libs = {"64": "-lSDL3 -lm -lpthread -lstdc++", "32": "/usr/lib/libSDL3.so.0 -lm -lpthread -lstdc++"}[arch]
    print(f"build {out}/{game}: link {' '.join(alls)}\n  libs = {libs}\nbuild all: phony {out}/{game}")
print("default all")

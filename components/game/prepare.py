#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-only
"""Prepares one of the two engines for the build.

usage: prepare.py xwing|tie <engine folder> <output folder>

The engines (OpenXW, OpenTIE) are git submodules and stay as they are. This
script reads their source lists, leaves out what needs a GPU, makes changed
copies of the few files that this port changes, and writes:

  engine.cmake       the source files, include folders, definitions
  changed/*.c        the changed copies
  sw_snapshot.c      empty functions in place of the picture for the GPU
  sw_imuse_lock.c    a lock around the music engine, which two tasks use
  sw_embedded.h      the engine's own settings files, for the app
"""
import os
import re
import sys

game, E, out = sys.argv[1:4]
XW = game == "xwing"
os.makedirs(f"{out}/changed", exist_ok=True)


def read(path):
    with open(f"{E}/{path}", encoding="utf-8", errors="surrogateescape") as f:
        return f.read()


def write(name, text):
    path = f"{out}/{name}"
    if os.path.exists(path):
        with open(path, encoding="utf-8", errors="surrogateescape") as f:
            if f.read() == text:
                return  # unchanged: nothing to compile again
    with open(path, "w", encoding="utf-8", errors="surrogateescape") as f:
        f.write(text)


def listed(name, text):
    m = re.search(r"set\(%s\s(.*?)\)" % name, text, re.S)
    if not m:
        sys.exit(f"{name} is not in the engine's CMakeLists.txt")
    return re.findall(r"[\w./-]+\.c\b", re.sub(r"#.*", "", m.group(1)))


# ---- which files ----
top = read("CMakeLists.txt")
sources = []
if XW:
    recovered = listed("XW_RECOVERED_SOURCES", top)
    runtime = [f for f in listed("XW_RUNTIME_SOURCES", top)
               if "/snapshot/" not in f and not f.endswith("audio/output.c")]
    skip_landru = ("btnchk.c", "btnsldr.c", "btnstr.c", "btntext.c")
    sources += runtime + ["src/xw_app/installation.c"]
else:
    recovered = listed("TIE_RECOVERED_SOURCES", top)
    runtime = [f for f in listed("TIE_RUNTIME_SOURCES", top) if not f.endswith("audio/output.c")]
    skip_landru = ("actback.c", "actrect.c", "dlg.c", "dlgjoy.c")
    sources += runtime + ["src/tie_app/setup/installation.c", "aeron/tools/opt2gltf/opt.c"]
    sources += [f"src/tie_app/config/{f}.c" for f in ("app_config", "controller_config", "keyboard_config")]
    sources += [f"src/tie_formats/{f}.c" for f in
                ("common", "lfd", "panel", "shape", "cockpit", "xact", "cockpit_font", "cockpit_masks")]
sources += recovered
sources += [f"src/landru/{f}" for f in listed("LANDRU_SOURCES", read("src/landru/CMakeLists.txt")) if f not in skip_landru]
sources += [f"src/imuse/{f}" for f in listed("IMUSE_SOURCES", read("src/imuse/CMakeLists.txt"))]
sources += [f"aeron/third_party/libyaml/src/{f}.c" for f in
            ("api", "dumper", "emitter", "loader", "parser", "reader", "scanner", "writer")]
sources += [f"aeron/src/{f}.c" for f in
            ("config_file", "input", "log", "numeric", "paths", "surface", "sync", "vfs", "vfs_iso9660", "gamepad")]
sources += [f"aeron/src/compat/{f}.c" for f in
            ("config", "ddraw", "d3d", "dinput", "dsound", "guids", "winmm_joystick", "winmm_audio")]
sources += [f"aeron/src/asset/{f}.c" for f in
            ("lfd", "pnl", "act", "bitmap_font", "bmp", "decode_types", "abp_font", "image_coverage")]

includes = ["src", "aeron/include", "aeron/src", "src/landru/include", "src/landru", "src/imuse/include", "src/imuse",
            "src/imuse/third_party/nuked-opl3-fast", "aeron/third_party/libyaml/include",
            "aeron/third_party/libyaml/src", "aeron/third_party"]
defines = ["LANDRU_MODERN", "HAVE_FM4_OPL3=1", "YAML_DECLARE_STATIC", "YAML_VERSION_MAJOR=0", "YAML_VERSION_MINOR=2",
           "YAML_VERSION_PATCH=5", 'YAML_VERSION_STRING="0.2.5"', "NDEBUG"]
if XW:
    defines += ["XW_MODERN", "LANDRU_GAME_XW", "SW_GAME_XWING=1"]
else:
    defines += ["TIE_MODERN", "LANDRU_GAME_TIE", 'TIE_VERSION_STRING="Tanmatsu"', "SW_GAME_TIE=1"]
    includes.append("aeron/tools/opt2gltf")

# ---- changed copies ----
changed = {}


def change(path, *pairs):
    """Each pair: a text that is there once, and what comes in its place."""
    text = read(path)
    for old, new in pairs:
        if text.count(old) != 1:
            sys.exit(f"{path}: {text.count(old)} times in it, not once: {old!r}")
        text = text.replace(old, new)
    note(path, text)


def cut(path, *spans):
    """Each span: from the first text up to the second one (None: the end)."""
    text = read(path)
    for start, end in spans:
        a = text.index(start)
        b = len(text) if end is None else text.index(end, a)
        text = text[:a] + text[b:]
    note(path, text)


def note(path, text):
    name = path.replace("/", "_")
    write(f"changed/{name}", "/* Changed for the Tanmatsu by components/game/prepare.py. */\n" + text)
    changed[path] = f"{out}/changed/{name}"
    if os.path.dirname(path) not in includes:
        includes.append(os.path.dirname(path))


# SDL's events and controllers: port/sw_input.c has the badge's.
cut("aeron/src/input.c", ("static uint8_t Aeron_KeyModifiers(", "int AeronKey_FromName("),
    ("static void Aeron_AppendText(", "const AeronInputSnapshot* Aeron_InputSnapshot("))
cut("aeron/src/gamepad.c", ("static int Aeron_FindControllerSlot(", None))
# The index of port/sw_files.c tells no upper from lower case; a disc image does.
change("aeron/src/vfs.c", ("return vfs && Aeron_VfsRootValid(root) &&\n",
                           "return vfs && Aeron_VfsRootValid(root) && vfs->iso_roots[root] &&\n"))
if XW:
    # 15 KB of lists were cleared for every line of the picture: only those
    # that the line before used.
    change("src/xw_dos94/render/sweep_visibility.c",
           ("\tActiveMesh mesh[128];",
            "\tActiveMesh mesh[128];\n\tuint8_t touched[128], numTouched;\n\tbool isTouched[128];"),
           ("\tmemset(v->mesh, 0, sizeof v->mesh);",
            "\twhile (v->numTouched) {\n\t\tunsigned t = v->touched[--v->numTouched];\n"
            "\t\tmemset(&v->mesh[t], 0, sizeof v->mesh[t]);\n\t\tv->isTouched[t] = false;\n\t}"),
           ("\tActiveMesh* state = &v->mesh[id];",
            "\tActiveMesh* state = &v->mesh[id];\n\tif (!v->isTouched[id]) {\n\t\tv->isTouched[id] = true;\n"
            "\t\tv->touched[v->numTouched++] = id;\n\t}"))
    # The rate of the effects' samples: no filter to double it.
    change("src/xw_dos94/audio/gamesnd.c", ("outputSampleRate = 44100", "outputSampleRate = 22050"),
           ("Output_Start(44100", "Output_Start(22050"))
else:
    # 12.6 MB of tables for the models of 1998, which are not used.
    change("src/tie_runtime/display/tie98_texture_cache.c",
           ("SOFTWARE_SHADE_TABLE_CACHE_SIZE = 1024", "SOFTWARE_SHADE_TABLE_CACHE_SIZE = 1"),
           ("HARDWARE_SHADE_TABLE_CACHE_SIZE = 1024", "HARDWARE_SHADE_TABLE_CACHE_SIZE = 1"))
    # The light of a face can fall below its row of shades: for the first
    # material that read before the table. Upstream only guards the upper end.
    change("src/tie/xtrans2.c", ("shade[(comb >> 11) > 15 ? 15 : comb >> 11]", "shade[comb < 0 ? 0 : (comb >> 11) > 15 ? 15 : comb >> 11]"))
    # A turned sprite at the edge of the picture wrote outside it. Upstream
    # guards the other two places that write.
    change("src/tie/rotscale.c", ("screen_offset[xs];\n\t\t\t\t\t\t\t\t*plot = col;\n",
                                  "screen_offset[xs];\n\t\t\t\t\t\t\t\tif (plot >= buf_base && plot < buf_end)\n"
                                  "\t\t\t\t\t\t\t\t\t*plot = col;\n"))
    change("src/tie_runtime/audio/imuse_session.c", ("TIE_IMUSE_AUDIO_RATE = 44100", "TIE_IMUSE_AUDIO_RATE = 22050"))

# ---- the picture for the GPU's renderer: X-Wing keeps 4 MB of it ----
if XW:
    names = set()
    folder = "src/xw_runtime/snapshot"
    for f in sorted(os.listdir(f"{E}/{folder}")):
        if f.endswith(".h") and "internal" not in f:
            names |= set(re.findall(r"^[A-Za-z][\w\s*]*?\b(Xw\w+)\(", read(f"{folder}/{f}"), re.M))
    write("sw_snapshot.c", "/* Made by components/game/prepare.py. The GPU's renderer draws from copies of the\n"
          " * world that these functions make. Without a GPU nothing reads them. */\n#include <stddef.h>\n"
          + "".join(f"void* {n}(void) {{ return NULL; }}\n" for n in sorted(names)))
    sources_extra = [f"{out}/sw_snapshot.c"]
else:
    sources_extra = []

# ---- the lock around iMUSE ----
used = set()
for f in runtime + recovered:
    used |= set(re.findall(r"\b(imuse_\w+)\s*\(", read(f)))
wraps, body = [], []
for f in sorted(os.listdir(f"{E}/src/imuse/include/imuse")):
    text = re.sub(r"//[^\n]*", "", re.sub(r"/\*.*?\*/", "", read(f"src/imuse/include/imuse/{f}"), flags=re.S))
    for ret, name, args in re.findall(r"^([A-Za-z][\w ]*?[\s*]+)(imuse_\w+)\s*\(([^;{}]*)\)\s*;", text, re.M):
        if name not in used or name in wraps or "sc55" in name:
            continue
        ret, args = ret.strip(), " ".join(args.split())
        params = [] if args in ("", "void") else args.split(",")
        call = ", ".join(re.search(r"(\w+)\s*(\[\w*\])?$", p).group(1) for p in params)
        wraps.append(name)
        keep = "" if ret == "void" else f"{ret} result = "
        give = "" if ret == "void" else " return result;"
        body.append(f"{ret} __real_{name}({args});\n{ret} __wrap_{name}({args}) {{\n"
                    f"\tsw_audio_lock();\n\t{keep}__real_{name}({call});\n\tsw_audio_unlock();{give}\n}}\n")
missing = used - set(wraps)
write("sw_imuse_lock.c", "/* Made by components/game/prepare.py. The game calls iMUSE from its own task while the\n"
      " * audio task walks the same lists. */\n#include <imuse.h>\n#include \"sw_port.h\"\n" + "".join(body))
sources_extra.append(f"{out}/sw_imuse_lock.c")

# ---- files that go into the app ----
embedded = ["resources/config.yaml", "aeron/resources/scene3d_defaults.yaml"]
if XW:
    embedded += ["resources/gate_lights.yaml", "resources/opt_alpha_overrides.yaml"]
rows = []
for path in embedded:
    if not os.path.exists(f"{E}/{path}"):
        found = [os.path.join(d, os.path.basename(path)) for d, _, fs in os.walk(E) if os.path.basename(path) in fs]
        if not found:
            sys.exit(f"{path} is missing")
        path = os.path.relpath(found[0], E)
    text = read(path)
    if XW and path.endswith("/config.yaml"):
        # The 1994 version, its AdLib music and its own pace.
        for old, new in (("  version: xw98", "  version: xw94"), ("update_rate: unlocked", "update_rate: native"),
                         ("arrangement: windows", "arrangement: adlb"), ("mouse_flight: true", "mouse_flight: false")):
            if old not in text:
                sys.exit(f"{path}: {old!r} is not in it")
            text = text.replace(old, new)
    elif path.endswith("/config.yaml"):
        for old, new, n in (("  version: tie98", "  version: tie95", 2), ("update_rate: unlocked", "update_rate: tie95", 1),
                            ("mouse_flight: true", "mouse_flight: false", 1), ("sb16_filter: true", "sb16_filter: false", 1),
                            ("player_engine_sound: true", "player_engine_sound: false", 1)):
            if text.count(old) != n:
                sys.exit(f"{path}: {old!r} is not in it")
            text = text.replace(old, new)
    if path.endswith("/config.yaml"):
        # The port has the dead zone and the curve itself (sw_pad.c).
        if text.count("deadzone: 0.08") != 3:
            sys.exit(f"{path}: the dead zones are not as they were")
        text = text.replace("deadzone: 0.08", "deadzone: 0.02")
    data = text.encode("utf-8", "surrogateescape")
    # Comments and empty lines are of no use on the badge.
    data = b"\n".join(l for l in data.split(b"\n") if l.strip() and not l.strip().startswith(b"#")) + b"\n"
    target = "aeron/" + os.path.basename(path) if "scene3d" in path else os.path.basename(path)
    rows.append((target, data))
write("sw_embedded.h", "/* Made by components/game/prepare.py. */\nstatic const struct { const char* path; const char* text; } "
      "sw_embedded[] = {\n" + "".join(
          '{"%s",\n%s},\n' % (t, "\n".join('"%s\\n"' % l.decode().replace("\\", "\\\\").replace('"', '\\"')
                                           for l in d.split(b"\n") if l)) for t, d in rows) + "};\n")


def quoted(items):
    return "\n    ".join('"%s"' % i.replace("\\", "\\\\").replace('"', '\\"') for i in items)


full = [changed.get(s, f"{E}/{s}") for s in dict.fromkeys(sources)]
old = [changed.get(s, f"{E}/{s}") for s in recovered]
write("engine.cmake", f"set(ENGINE_SOURCES\n    {quoted(full + sources_extra)})\n"
      f"set(ENGINE_RECOVERED\n    {quoted(old)})\n"
      f"set(ENGINE_INCLUDES\n    {quoted([f'{E}/{i}' for i in includes])})\n"
      f"set(ENGINE_DEFINES\n    {quoted(defines)})\n"
      f"set(ENGINE_WRAPS\n    {quoted(wraps + ["time", "XwControllerMapping_Modifiers" if XW else "TieKeyboardMapping_ReadButtons"])})\n")
print(f"{game}: {len(full)} files, {len(changed)} changed, {len(wraps)} iMUSE calls locked; not locked: {' '.join(sorted(missing))}")

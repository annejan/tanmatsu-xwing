A, L, I = "aeron", "src/landru", "src/imuse"
DEFINES = ("-std=gnu11 -DXW_MODERN -DLANDRU_GAME_XW -DLANDRU_MODERN -DHAVE_FM4_OPL3=1 -DYAML_DECLARE_STATIC "
           "-DYAML_VERSION_MAJOR=0 -DYAML_VERSION_MINOR=2 -DYAML_VERSION_PATCH=5 -DYAML_VERSION_STRING='\"0.2.5\"'")
INCLUDES = [f"{E}/src", f"{E}/aeron/include", f"{E}/aeron/src", f"{E}/{L}/include", f"{E}/{L}", f"{E}/{I}/include",
            f"{E}/{I}", f"{E}/{I}/third_party/nuked-opl3-fast", f"{E}/aeron/third_party/libyaml/include",
            f"{E}/aeron/third_party/libyaml/src", f"{E}/aeron/third_party", f"{top}/pc"]
rec, run = lst("XW_RECOVERED_SOURCES"), lst("XW_RUNTIME_SOURCES")
add("game98", rec, "-fno-strict-aliasing")
add("dos94", [f for f in run if "xw_dos94" in f])
add("runtime", [f for f in run if "xw_dos94" not in f and not f.endswith("audio/output.c")])
lt = open(f"{E}/{L}/CMakeLists.txt").read()
add("landru", [f"{L}/{f}" for f in lst("LANDRU_SOURCES", lt) if f not in ("btnchk.c", "btnsldr.c", "btnstr.c", "btntext.c")])
it = open(f"{E}/{I}/CMakeLists.txt").read()
add("imuse", [f"{I}/{f}" for f in lst("IMUSE_SOURCES", it)])
if os.environ.get("DBOPL"): # the DOSBox emulator from a sibling port
    D = os.path.expanduser("~/Projects/tanmatsu-blood/components/dbopl/dosbox")
    add("opl", [f"{top}/pc/opl3_dbopl.cpp", f"{D}/dbopl.cpp"], f"-I{D} -std=gnu++17")
else:
    add("opl", [f"{I}/third_party/nuked-opl3-fast/opl3.c"], "-DOPL_WF_TABLE_RUNTIME=0 -DOPL_ENABLE_STEREOEXT=0 -DOPL_COMPAT_OLD_EG=0 -DOPL_COMPAT_DEFERRED_4OP_ALG=0")
add("yaml", [f"{A}/third_party/libyaml/src/{f}.c" for f in "api dumper emitter loader parser reader scanner writer".split()])
add("aeron", [f"{A}/src/{f}.c" for f in "config_file input log numeric paths random surface sync vfs vfs_iso9660 audio gamepad".split()])
add("compat", [f"{A}/src/compat/{f}.c" for f in "config ddraw d3d dinput dsound guids winmm_joystick winmm_audio".split()])
add("asset", [f"{A}/src/asset/{f}.c" for f in "lfd pnl act bitmap_font bmp decode_types abp_font image_coverage".split()])
add("app", ["src/xw_app/installation.c"])
add("host", [f"{top}/pc/headless.c", f"{top}/pc/hl_mem.c", f"{top}/pc/xw_stubs.c", f"{top}/pc/xw_main.c", f"{top}/pc/xw_hook.c"])

A, L, I = "aeron", "src/landru", "src/imuse"
DEFINES = ("-std=gnu11 -DTIE_MODERN -DLANDRU_GAME_TIE -DLANDRU_MODERN -DHAVE_FM4_OPL3=1 -DYAML_DECLARE_STATIC -DTIE_VERSION_STRING='\"scout\"' "
           "-DYAML_VERSION_MAJOR=0 -DYAML_VERSION_MINOR=2 -DYAML_VERSION_PATCH=5 -DYAML_VERSION_STRING='\"0.2.5\"'")
INCLUDES = [f"{E}/src", f"{E}/aeron/include", f"{E}/aeron/src", f"{E}/{L}/include", f"{E}/{L}", f"{E}/{I}/include",
            f"{E}/{I}", f"{E}/{I}/third_party/nuked-opl3-fast", f"{E}/aeron/third_party/libyaml/include",
            f"{E}/aeron/third_party/libyaml/src", f"{E}/aeron/third_party", f"{E}/aeron/tools/opt2gltf", f"{top}/pc"]
rec, run = lst("TIE_RECOVERED_SOURCES"), lst("TIE_RUNTIME_SOURCES")
add("game98", [f for f in rec if "tie98" in f], "-fno-strict-aliasing")
add("game95", [f for f in rec if "tie98" not in f], "-fno-strict-aliasing")
add("runtime", [f for f in run if not f.endswith("audio/output.c")])
add("formats", [f"src/tie_formats/{f}.c" for f in "common lfd panel shape cockpit xact cockpit_font cockpit_masks".split()])
lt = open(f"{E}/{L}/CMakeLists.txt").read()
add("landru", [f"{L}/{f}" for f in lst("LANDRU_SOURCES", lt) if f not in ("actback.c", "actrect.c", "dlg.c", "dlgjoy.c")])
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
add("opt98", [f"{A}/tools/opt2gltf/opt.c"])
add("app", ["src/tie_app/setup/installation.c"] + [f"src/tie_app/config/{f}.c" for f in "app_config controller_config keyboard_config".split()])
add("host", [f"{top}/pc/headless.c", f"{top}/pc/hl_mem.c", f"{top}/pc/tie_stubs.c", f"{top}/pc/tie_main.c"])

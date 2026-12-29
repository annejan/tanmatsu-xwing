# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-only
#
# OpenXW or OpenTIE as an ESP-IDF component: GAME says which. The engines are
# the unchanged upstreams (git submodules); prepare.py lists their files and
# makes changed copies of a few in the build folder. port/ has what upstream
# has in SDL3 and on the GPU. tools/host builds the same files for a PC.
set(COMPONENT ${CMAKE_CURRENT_LIST_DIR})
set(GEN ${CMAKE_CURRENT_BINARY_DIR}/generated)
set(ENGINE_SOURCES)
set(PORT_SOURCES)

# ESP-IDF reads this file twice; the first pass must make nothing.
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    include(${COMPONENT}/files.cmake)
endif()
set(platform_srcs port/sw_keys.c port/sw_sound.c port/sw_tanmatsu.c port/sw_usb.c port/sw_video.c)
if(NOT SW_RELEASE)
    list(APPEND platform_srcs port/sw_usb_test.c)
endif()
if(SW_AUTORUN)
    list(APPEND platform_srcs port/sw_refresh.c)
endif()

idf_component_register(
    SRCS ${ENGINE_SOURCES} ${PORT_SOURCES} ${platform_srcs}
    INCLUDE_DIRS port
    PRIV_INCLUDE_DIRS shim opl ${GEN} ${ENGINE_INCLUDES}
    PRIV_REQUIRES esp_timer badge-bsp
                  tpk_display tpk_audio tpk_sdlog tpk_crashlog tpk_badge_hid tpk_profiler
    LDFRAGMENTS linker.lf
)
if(CMAKE_BUILD_EARLY_EXPANSION)
    return()
endif()

# The code reads memory as other types, counts on signed overflow and was
# written for signed chars. int32_t is long on this compiler, int in the
# engine's formats and prototypes. No fused multiply-add: the same numbers,
# and so the same pictures, as the PC build.
set_property(SOURCE ${ENGINE_SOURCES} ${PORT_SOURCES} APPEND PROPERTY COMPILE_OPTIONS
    -include ${COMPONENT}/shim/int32_is_int.h
    -O2 -w -fwrapv -fno-strict-aliasing -fsigned-char -fno-math-errno -ffp-contract=off)
set_property(SOURCE ${ENGINE_SOURCES} ${PORT_SOURCES} APPEND PROPERTY COMPILE_DEFINITIONS
    ${ENGINE_DEFINES} DOSBOX_NO_MUTEX)
set_property(SOURCE ${platform_srcs} APPEND PROPERTY COMPILE_OPTIONS -O2)

# Small instead of fast, for what runs only while loading and in the menus.
set(small_srcs ${ENGINE_SOURCES})
list(FILTER small_srcs INCLUDE REGEX "/(aeron|landru|frontend|libyaml|config|storage|asset|compat|tie_formats|setup)/|aeron_src_")
set_property(SOURCE ${small_srcs} APPEND PROPERTY COMPILE_OPTIONS -Os)

foreach(w ${ENGINE_WRAPS} exit handle_gamepad_event)
    target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=${w}")
endforeach()
if(GAME STREQUAL "tie")
    target_compile_definitions(${COMPONENT_LIB} PUBLIC SW_GAME_TIE=1)
endif()
if(SW_TEST)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE LOG_LOCAL_LEVEL=ESP_LOG_INFO)
endif()
if(SW_RELEASE)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE SW_RELEASE=1)
else()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE SW_USB_TEST=1)
endif()
# The script that the app plays by itself (Makefile, AUTORUN).
if(SW_AUTORUN)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE SW_AUTORUN=1)
    configure_file(${COMPONENT}/../../${SW_AUTORUN} ${CMAKE_CURRENT_BINARY_DIR}/sw_autorun COPYONLY)
    target_add_binary_data(${COMPONENT_LIB} ${CMAKE_CURRENT_BINARY_DIR}/sw_autorun TEXT)
    target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=dw_gdma_channel_enable_ctrl")  # sw_refresh.c
endif()

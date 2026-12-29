# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-only
#
# The port without the badge: the same engine files, changes and port files,
# with host.c in place of the panel, the sound task and the keys. 32 bits, as
# the badge.
#
#   cmake -S tools/host -B build/host-xwing -DGAME=xwing && cmake --build build/host-xwing -j2
#   build/host-xwing/game <folder with the game> <script> [seconds]
cmake_minimum_required(VERSION 3.16)
project(starfighter_host C CXX)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(GAME xwing CACHE STRING "xwing or tie")
set(BITS 32 CACHE STRING "32, as the badge, or 64")
set(OPT -O1 CACHE STRING "Optimization")
option(SANITIZE "Build with the address and undefined behaviour sanitizers" OFF)

set(COMPONENT ${CMAKE_CURRENT_LIST_DIR}/../../components/game)
get_filename_component(COMPONENT ${COMPONENT} ABSOLUTE)
set(GEN ${CMAKE_CURRENT_BINARY_DIR}/generated)
include(${COMPONENT}/files.cmake)

add_executable(game host.c ${ENGINE_SOURCES} ${PORT_SOURCES})
target_include_directories(game PRIVATE ${COMPONENT}/shim ${COMPONENT}/port ${COMPONENT}/opl ${GEN} ${ENGINE_INCLUDES})
target_compile_definitions(game PRIVATE ${ENGINE_DEFINES} DOSBOX_NO_MUTEX)
if(GAME STREQUAL "tie")
    target_compile_definitions(game PRIVATE SW_GAME_TIE=1)
endif()
target_compile_options(game PRIVATE -m${BITS} -msse2 -mfpmath=sse -g ${OPT} -w -fwrapv -fno-strict-aliasing -D_FILE_OFFSET_BITS=64
    -ffunction-sections -fdata-sections $<$<COMPILE_LANGUAGE:C>:-std=gnu17>)
target_link_options(game PRIVATE -m${BITS} -no-pie -Wl,--gc-sections)
foreach(w ${ENGINE_WRAPS})
    target_link_options(game PRIVATE -Wl,--wrap=${w})
endforeach()
target_link_libraries(game PRIVATE m pthread)
# The badge's USB side and its decoder, for the scripts' made-up mouse and
# controller. A badge build fetches managed_components.
set(HID ${COMPONENT}/../../managed_components/badgeteam__hid-host)
set(KIT ${COMPONENT}/../../port-kit/components/tpk_badge_hid)
if(EXISTS ${HID}/src/hid_layout.c)
    target_sources(game PRIVATE ${COMPONENT}/port/sw_usb.c ${COMPONENT}/port/sw_usb_test.c ${KIT}/src/badge_hid_drivers.c
        ${HID}/src/hid_layout.c ${HID}/src/hid_gamepad.c)
    target_include_directories(game PRIVATE stubs ${KIT}/include ${HID}/include)
    target_compile_definitions(game PRIVATE SW_USB_TEST=1)
    target_link_options(game PRIVATE -Wl,--wrap=handle_gamepad_event)
endif()
if(SANITIZE)
    target_compile_options(game PRIVATE -fsanitize=address,undefined -fno-sanitize=alignment,shift)
    target_link_options(game PRIVATE -fsanitize=address,undefined)
endif()

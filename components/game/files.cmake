# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-only
#
# The files of one game, for the badge (CMakeLists.txt) and for the PC
# (tools/host). Needs GAME, COMPONENT, GEN and Python3_EXECUTABLE.
if(GAME STREQUAL "tie")
    set(ENGINE ${COMPONENT}/../../OpenTIE)
else()
    set(ENGINE ${COMPONENT}/../../OpenXW)
endif()
get_filename_component(ENGINE ${ENGINE} ABSOLUTE)
if(NOT EXISTS ${ENGINE}/src/landru/CMakeLists.txt)
    message(FATAL_ERROR "The engine is missing. Run: git submodule update --init --recursive (README.md)")
endif()
execute_process(COMMAND ${Python3_EXECUTABLE} ${COMPONENT}/prepare.py ${GAME} ${ENGINE} ${GEN} RESULT_VARIABLE prepared)
if(NOT prepared EQUAL 0)
    message(FATAL_ERROR "The changes for the Tanmatsu do not fit this version of the engine")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${COMPONENT}/prepare.py ${ENGINE}/CMakeLists.txt)
include(${GEN}/engine.cmake)
set(PORT_SOURCES port/sw_aeron.c port/sw_files.c port/sw_game_${GAME}.c port/sw_input.c port/sw_opl.cpp port/sw_pad.c port/sw_page.c port/sw_script.c
    port/sw_sdl.c port/sw_settings.c port/sw_stubs.c opl/dosbox/dbopl.cpp)
list(TRANSFORM PORT_SOURCES PREPEND ${COMPONENT}/)

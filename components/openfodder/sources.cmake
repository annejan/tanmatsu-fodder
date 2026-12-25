# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# What is built of the unchanged OpenFodder (openfodder/, a submodule at tag
# 2.0.0), for the badge (CMakeLists.txt) and for a PC (host/CMakeLists.txt).
# Upstream's own list is every .cpp file under Source/.

set(OF_BASE ${CMAKE_CURRENT_LIST_DIR})
set(OF_DIR ${OF_BASE}/openfodder)
set(OF_SRC ${OF_DIR}/Source)

file(GLOB_RECURSE OF_SRCS ${OF_SRC}/*.cpp)
# Not built:
#   Start_Emscripten.cpp          the browser's main loop
#   ScriptingEngine.cpp, Utils/duk*  JavaScript for random maps: port/of_scripting.cpp
list(FILTER OF_SRCS EXCLUDE REGEX "/(Start_Emscripten|ScriptingEngine|duktape|duk_trans_socket_windows)\\.cpp$")

# The stand-in for SDL and SDL_mixer, and the engine's script class.
set(OF_PORT_SRCS
    ${OF_BASE}/port/of_sdl.cpp
    ${OF_BASE}/port/of_mixer.cpp
    ${OF_BASE}/port/of_amf.cpp
    ${OF_BASE}/port/of_scripting.cpp
    ${OF_BASE}/port/of_surface.cpp
    ${OF_BASE}/port/of_script.cpp
)

# cSurface::draw(short, short) is port/of_surface.cpp's.
set(OF_LINK_OPTIONS "-Wl,--wrap=_ZN8cSurface4drawEss")

set(OF_INCS ${OF_BASE}/shim ${OF_BASE}/port ${OF_SRC})

# main() of stdafx.cpp becomes a function that the port calls. Call this
# after the target that has the sources is made.
function(of_source_options)
    set_property(SOURCE ${OF_SRC}/stdafx.cpp APPEND PROPERTY COMPILE_DEFINITIONS main=openfodder_main)
endfunction()

# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# OpenFodder, the free engine for Cannon Fodder and Cannon Fodder 2, as an
# ESP-IDF component. sources.cmake lists what is built of the unchanged
# upstream (openfodder/, a submodule at tag 2.0.0).

include(${CMAKE_CURRENT_LIST_DIR}/sources.cmake)
set(OF_GEN ${CMAKE_CURRENT_BINARY_DIR}/generated)
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    # About.cpp prints it; upstream's CMake asks git.
    file(WRITE ${OF_GEN}/gitver.hpp "const char* gitversion = \"2.0.0\";\n")
endif()

set(own_srcs
    ${OF_PORT_SRCS}
    port/of_input.c
    port/of_tanmatsu.cpp
    port/usb_mouse.c
)

idf_component_register(
    SRCS ${OF_SRCS} ${own_srcs}
    INCLUDE_DIRS port
    PRIV_INCLUDE_DIRS ${OF_BASE}/shim ${OF_SRC} ${OF_GEN}
    PRIV_REQUIRES esp_timer esp_pm pthread badge-bsp
                  tpk_display tpk_audio tpk_sdlog tpk_crashlog tpk_badge_hid tpk_profiler
    LDFRAGMENTS linker.lf
)

# ESP-IDF reads this file twice; the first pass must make nothing.
if(CMAKE_BUILD_EARLY_EXPANSION)
    return()
endif()

of_source_options()

# Upstream's code is not ours to fix: no warnings for it. Small code where
# speed does not matter: the JSON and option parsers are large templates.
set_property(SOURCE ${OF_SRCS} port/of_scripting.cpp port/of_surface.cpp APPEND PROPERTY COMPILE_OPTIONS -w -std=gnu++17)
set_property(SOURCE ${OF_SRC}/Parameters.cpp ${OF_SRC}/Campaign.cpp ${OF_SRC}/GameData.cpp
    APPEND PROPERTY COMPILE_OPTIONS -Os)
set_property(SOURCE port/of_sdl.cpp port/of_mixer.cpp port/of_tanmatsu.cpp port/of_script.cpp port/of_amf.cpp
    APPEND PROPERTY COMPILE_OPTIONS -std=gnu++17)

# exit() goes back to the launcher, and the working folder is the game's
# folder on the card (port/of_tanmatsu.cpp).
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=exit" "-Wl,--wrap=getcwd" ${OF_LINK_OPTIONS})

if(OF_RELEASE)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE OF_RELEASE=1)
endif()

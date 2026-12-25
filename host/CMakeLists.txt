# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The port on a PC, without a window: the same engine and SDL stand-in as on
# the badge, with a script for the input, pictures and a sound file for the
# output (host_platform.cpp). For the scout and for tests.
#   cmake -S host -B build-host -G Ninja && ninja -C build-host
#   build-host/ofhost <root folder> <output folder> <seconds> [script] -- [OpenFodder's options]
# <root folder> has Data/Dos_CD, Data/Dos2_CD and Campaigns, as /sd/fodder.

cmake_minimum_required(VERSION 3.24)
project(ofhost C CXX)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
option(SANITIZE "Address and undefined behaviour sanitizers" OFF)

include(${CMAKE_CURRENT_LIST_DIR}/../components/openfodder/sources.cmake)
set(OF_GEN ${CMAKE_BINARY_DIR}/generated)
file(WRITE ${OF_GEN}/gitver.hpp "const char* gitversion = \"2.0.0\";\n")

add_executable(ofhost ${OF_SRCS} ${OF_PORT_SRCS} host_platform.cpp)
target_include_directories(ofhost PRIVATE ${OF_INCS} ${OF_GEN})
of_source_options()
target_compile_features(ofhost PRIVATE cxx_std_17)
set_property(SOURCE ${OF_SRCS} APPEND PROPERTY COMPILE_OPTIONS -w)
set_property(SOURCE ${OF_PORT_SRCS} host_platform.cpp APPEND PROPERTY COMPILE_OPTIONS -Wall -Wextra)
# These two include the engine's headers.
set_property(SOURCE ${OF_BASE}/port/of_scripting.cpp ${OF_BASE}/port/of_surface.cpp APPEND PROPERTY COMPILE_OPTIONS -w)
find_package(Threads REQUIRED)
target_link_libraries(ofhost PRIVATE Threads::Threads)
target_link_options(ofhost PRIVATE ${OF_LINK_OPTIONS})
if(SANITIZE)
    target_compile_options(ofhost PRIVATE -fsanitize=address,undefined -fno-sanitize=vptr)
    target_link_options(ofhost PRIVATE -fsanitize=address,undefined)
endif()

# A module of Cannon Fodder 2 to a file of sound, to compare with another player.
add_executable(amf2raw amf2raw.cpp ${OF_BASE}/port/of_amf.cpp)
target_include_directories(amf2raw PRIVATE ${OF_BASE}/port)

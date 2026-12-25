// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Input from a file, for a run with nobody at the keys: on a PC (host/) and,
// in debug builds, on the badge (/sd/fodder/script.txt).
//
// A line is "<milliseconds since the start> <what>":
//   key <SDL scancode>   down and up (41 Esc, 40 Enter, 44 space, 16 M, 19 P)
//   move <dx> <dy>       the pointer, in pixels of the game's screen
//   down <button>        1 left, 3 right
//   up <button>
//   shot                 keep the next picture
//   quit                 as the window's close button
//   end                  stop the program
// Lines that start with # are comments. The times must not go back.

#pragma once

#include <cstdint>
#include <deque>
#include <string>

#include "of_platform.h"

class OfScript {
  public:
    // False when there is no such file or it has no lines.
    bool load(const char* path);

    // Adds what is due at `nowMs` to `events`. Sets `shot` or `end` when
    // such a line is due; leaves them as they are otherwise.
    void run(uint32_t nowMs, std::deque<ofp_event_t>& events, bool& shot, bool& end);

  private:
    struct Line {
        uint32_t    ms;
        std::string what;
        int         a, b;
    };
    std::deque<Line> lines_;
};

// Writes an RGB565 picture as a PPM file. False when the file cannot be made.
bool of_write_ppm(const char* path, const uint16_t* picture, int w, int h);

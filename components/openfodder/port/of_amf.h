// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// A player for the music of Cannon Fodder 2 for DOS: DSMI "Advanced Module
// Format" files, version 14, as the game has them (4 channel Amiga modules,
// converted). Not a general AMF player: it knows the commands that the seven
// files of the game use, and treats the others as no command.
//
// The format: OpenMPT's soundlib/Load_amf.cpp describes it. No code of
// OpenMPT is here.

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

class OfAmf {
  public:
    // Takes a copy of the file. False when it is not such a file, or when a
    // part of it points outside the file.
    bool load(const uint8_t* file, size_t size);

    // From the first row. `loop`: start again after the last row.
    void start(bool loop);
    bool playing() const {
        return playing_;
    }
    void stop() {
        playing_ = false;
    }

    // Adds `frames` stereo frames at `rate` Hz to `out` (signed 16 bit,
    // clamped). `volume` is 0 to 128.
    void render(int16_t* out, int frames, int rate, int volume);

  private:
    struct Sample {
        uint32_t offset, length, loopStart, loopEnd;
        uint16_t rate;
        uint8_t  volume;
        bool     looped;
    };
    struct Track {
        uint32_t offset;  // of the first event in file_
        uint32_t events;
    };
    struct Order {
        uint16_t rows;
        uint16_t track[4];  // index + 1 in tracks_, 0: none
    };
    struct Channel {
        int      sample;  // -1: none
        bool     active;
        uint64_t pos;     // in the sample, 32.32
        int      period, target;
        int      volume;  // 0 to 64
        int      portaSpeed, vibSpeed, vibDepth, vibPos;
        uint32_t cursor;  // next event of the track
        // What the row asks for on the ticks after the first.
        int  volSlide, portaSlide, retrig;
        bool tonePorta, vibrato;
    };

    void row();
    void tick();
    void setOrder(int order, int row);

    std::vector<uint8_t> file_;
    std::vector<Sample>  samples_;
    std::vector<Track>   tracks_;
    std::vector<Order>   orders_;
    int                  pan_[4]       = {};
    int                  firstTempo_ = 125, firstSpeed_ = 6;

    Channel channels_[4] = {};
    bool    playing_ = false, loop_ = false;
    int     order_ = 0, row_ = 0, tick_ = 0, speed_ = 6, tempo_ = 125;
    int     nextOrder_ = -1, nextRow_ = 0;
    int     framesLeft_ = 0;  // of the tick
};

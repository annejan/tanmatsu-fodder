// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// of_platform.h on a PC, without a window. The input comes from a script, a
// picture is written every so often as a PPM file, the sound goes to a raw
// file, and the end prints how long a frame took.
//
//   ofhost <root folder> <output folder> <seconds> [script] -- [OpenFodder's options]
//
// A script line is "<milliseconds> <what>": key <scancode> (down and up),
// move <dx> <dy>, down <button>, up <button>, shot (write the next picture),
// quit. Lines starting with # are comments.

#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "of_platform.h"

int openfodder_main(int argc, char* argv[]);

namespace {

using Clock = std::chrono::steady_clock;
const Clock::time_point startTime = Clock::now();

std::string outDir;
uint32_t    runMs = 10000;
uint16_t    buffer[OFP_MAX_W * OFP_MAX_H];

struct Line {
    uint32_t    ms;
    std::string what;
    int         a, b;
};
std::deque<Line>        script;
std::deque<ofp_event_t> events;
bool                    shotAsked;
int                     shots, frames;
uint32_t                lastPresentUs, worstGapUs, firstFrameMs;
uint64_t                gapSumUs;

std::thread       audioThread;
std::atomic<bool> audioRun;
FILE*             audioFile;
uint64_t          mixUs, mixFrames;

void writePpm(const uint16_t* p, int w, int h) {
    char name[512];
    snprintf(name, sizeof(name), "%s/shot%03d-%dx%d.ppm", outDir.c_str(), shots++, w, h);
    FILE* f = fopen(name, "wb");
    if (f == nullptr) {
        return;
    }
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int i = 0; i < w * h; i++) {
        const uint16_t v      = p[i];
        const uint8_t  rgb[3] = {(uint8_t)((v >> 11) << 3), (uint8_t)(((v >> 5) & 63) << 2), (uint8_t)((v & 31) << 3)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

void finish() {
    audioRun = false;
    if (audioThread.joinable()) {
        audioThread.join();
    }
    printf("host: %d frames in %u ms, first after %u ms; mean gap %.2f ms, worst %.2f ms; mixer %.3f ms a second of sound\n",
           frames, ofp_ticks_ms(), firstFrameMs, frames > 1 ? gapSumUs / 1000.0 / (frames - 1) : 0.0,
           worstGapUs / 1000.0, mixFrames ? mixUs / 1000.0 / (mixFrames / (double)OFP_AUDIO_RATE) : 0.0);
    FILE* f = fopen("/proc/self/status", "r");
    char  line[256];
    while (f != nullptr && fgets(line, sizeof(line), f)) {
        if (strncmp(line, "VmHWM", 5) == 0 || strncmp(line, "VmPeak", 6) == 0) {
            printf("host: %s", line);
        }
    }
    fflush(stdout);
    _exit(0);
}

void runScript() {
    const uint32_t now = ofp_ticks_ms();
    while (!script.empty() && script.front().ms <= now) {
        const Line l = script.front();
        script.pop_front();
        if (l.what == "key") {
            events.push_back({OFP_KEY_DOWN, (uint32_t)l.a, 0, 0});
            events.push_back({OFP_KEY_UP, (uint32_t)l.a, 0, 0});
        } else if (l.what == "move") {
            events.push_back({OFP_MOVE, 0, l.a, l.b});
        } else if (l.what == "down") {
            events.push_back({OFP_BUTTON_DOWN, (uint32_t)l.a, 0, 0});
        } else if (l.what == "up") {
            events.push_back({OFP_BUTTON_UP, (uint32_t)l.a, 0, 0});
        } else if (l.what == "shot") {
            shotAsked = true;
        } else if (l.what == "quit") {
            events.push_back({OFP_QUIT, 0, 0, 0});
        }
    }
    if (now >= runMs) {
        finish();
    }
}

}  // namespace

extern "C" {

uint16_t* ofp_picture(void) {
    return buffer;
}

void ofp_present(const uint16_t* picture, int w, int h) {
    const uint32_t now = ofp_micros();
    if (frames == 0) {
        firstFrameMs = now / 1000;
    } else {
        const uint32_t gap = now - lastPresentUs;
        gapSumUs += gap;
        if (gap > worstGapUs) {
            worstGapUs = gap;
        }
    }
    lastPresentUs = now;
    frames++;
    if (shotAsked) {
        shotAsked = false;
        writePpm(picture, w, h);
    }
}

uint32_t ofp_ticks_ms(void) {
    return (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - startTime).count();
}

uint32_t ofp_micros(void) {
    return (uint32_t)std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - startTime).count();
}

void ofp_delay_ms(uint32_t ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

bool ofp_poll(ofp_event_t* ev) {
    runScript();
    if (events.empty()) {
        return false;
    }
    *ev = events.front();
    events.pop_front();
    return true;
}

bool ofp_audio_start(ofp_audio_fill_t fill) {
    audioFile = fopen((outDir + "/sound-44100-s16-stereo.raw").c_str(), "wb");
    audioRun  = true;
    audioThread = std::thread([fill] {
        // As the badge: blocks of 512 frames, at the speed of the clock.
        std::vector<int16_t> block(512 * 2);
        uint64_t             done = 0;
        while (audioRun) {
            const uint64_t due = (uint64_t)ofp_micros() * OFP_AUDIO_RATE / 1000000;
            if (done >= due) {
                ofp_delay_ms(2);
                continue;
            }
            const auto t0 = Clock::now();
            fill(block.data(), 512);
            mixUs += std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - t0).count();
            mixFrames += 512;
            done += 512;
            if (audioFile != nullptr) {
                fwrite(block.data(), 4, 512, audioFile);
            }
        }
    });
    return true;
}

void ofp_audio_stop(void) {
    audioRun = false;
}

void ofp_log(const char* format, ...) {
    va_list args;
    va_start(args, format);
    fputs("port: ", stdout);
    vprintf(format, args);
    fputc('\n', stdout);
    va_end(args);
}

}  // extern "C"

int main(int argc, char* argv[]) {
    if (argc < 4) {
        fprintf(stderr, "ofhost <root folder> <output folder> <seconds> [script] -- [OpenFodder's options]\n");
        return 2;
    }
    char resolved[4096];
    outDir = realpath(argv[2], resolved) ? resolved : argv[2];
    runMs  = (uint32_t)(atof(argv[3]) * 1000);
    int at = 4;
    if (at < argc && strcmp(argv[at], "--") != 0) {
        FILE* f = fopen(argv[at], "r");
        char  line[256];
        while (f != nullptr && fgets(line, sizeof(line), f)) {
            Line     l {};
            char     what[32] = "";
            unsigned ms       = 0;
            if (line[0] != '#' && sscanf(line, "%u %31s %d %d", &ms, what, &l.a, &l.b) >= 2) {
                l.ms   = ms;
                l.what = what;
                script.push_back(l);
            }
        }
        if (f != nullptr) {
            fclose(f);
        }
        at++;
    }
    if (at < argc && strcmp(argv[at], "--") == 0) {
        at++;
    }
    std::vector<char*> args {argv[0]};
    for (; at < argc; at++) {
        args.push_back(argv[at]);
    }
    if (chdir(argv[1]) != 0) {
        perror(argv[1]);
        return 2;
    }
    const int res = openfodder_main((int)args.size(), args.data());
    printf("host: the game ended (%d)\n", res);
    finish();
}

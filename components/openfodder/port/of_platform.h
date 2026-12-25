// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What the SDL stand-in (of_sdl.cpp, of_mixer.cpp) needs from the machine
// below it. The badge has it in of_tanmatsu.cpp, a PC in host/host_platform.cpp.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// The largest picture: the game's own is 320x200 (PC data) or 320x225 (Amiga
// data); the map overview is drawn at up to this size.
#define OFP_MAX_W 640
#define OFP_MAX_H 480

// What the picture the panel is asked to show is called to the player: the
// monitor of the time was 4:3.
#define OFP_DISPLAY_W 800
#define OFP_DISPLAY_H 480

#define OFP_AUDIO_RATE 44100

typedef enum {
    OFP_NONE = 0,
    OFP_KEY_DOWN,     // code: an SDL scancode
    OFP_KEY_UP,
    OFP_MOVE,         // dx, dy: how far the pointer moved
    OFP_BUTTON_DOWN,  // code: 1 left, 3 right
    OFP_BUTTON_UP,
    OFP_QUIT,
} ofp_event_type_t;

typedef struct {
    ofp_event_type_t type;
    uint32_t         code;
    int              dx, dy;
} ofp_event_t;

// A picture of OFP_MAX_W x OFP_MAX_H RGB565 pixels that nothing reads now.
uint16_t* ofp_picture(void);
// Shows the left w pixels and top h lines of it; lines are w pixels apart.
void ofp_present(const uint16_t* picture, int w, int h);

uint32_t ofp_ticks_ms(void);
uint32_t ofp_micros(void);
void     ofp_delay_ms(uint32_t ms);

bool ofp_poll(ofp_event_t* ev);

// Fills `frames` stereo frames of signed 16 bit at OFP_AUDIO_RATE.
typedef void (*ofp_audio_fill_t)(int16_t* samples, int frames);
bool ofp_audio_start(ofp_audio_fill_t fill);
void ofp_audio_stop(void);

// A line for the log.
void ofp_log(const char* format, ...) __attribute__((format(printf, 1, 2)));

// Counted by of_sdl.cpp and of_mixer.cpp, for the heartbeat line. A call
// takes the numbers and sets them to zero.
typedef struct {
    uint32_t frames;      // pictures presented
    uint32_t convert_us;  // 32 bit to RGB565, and the scaling of a map overview
    uint32_t present_us;  // in ofp_picture() and ofp_present()
    uint32_t pace_us;     // waited for the 60 Hz of a "vsync" screen
    uint32_t mix_us;      // in the sound callback
    uint32_t voices;      // most effects playing at once
} ofp_stats_t;
void ofp_take_stats(ofp_stats_t* out);
void ofp_count_mix(uint32_t us, uint32_t voices);

#ifdef __cplusplus
}
#endif

// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// SDL's audio device and SDL_mixer's channels, as far as OpenFodder 2.0.0
// uses them (shim/SDL.h, shim/SDL_mixer.h), mixed into the one stream of
// of_platform.h: 44100 Hz, stereo, signed 16 bit.
//
// The engine has two kinds of sound. With PC data it opens SDL_mixer at
// 22050 Hz, unsigned 8 bit, stereo, and plays effects on channels: Creative
// Voice files (Cannon Fodder) or raw 8000 Hz samples that it converts itself
// (Cannon Fodder 2). With Amiga sound files it opens an SDL audio device at
// 44100 Hz and fills it from its own Paula mixer. Both end here.
//
// Music files (WAV for Cannon Fodder, AMF modules for Cannon Fodder 2) are
// not played: Mix_LoadMUS() finds nothing.

#include <SDL.h>
#include <SDL_mixer.h>

#include <cstdio>
#include <cstring>
#include <mutex>
#include <new>
#include <vector>

#include "of_amf.h"
#include "of_platform.h"

struct SDL_RWops {
    const uint8_t* mem;
    int            size;
};

struct Mix_Music {
    OfAmf song;
};

namespace {

const int kChannels  = 8;
const int kMixerRate = 22050;  // what the engine opens SDL_mixer with

struct Channel {
    Mix_Chunk* chunk;   // nullptr: free
    uint32_t   pos;     // in stereo frames of the chunk, 16.16
    int        volume;  // 0..128
    bool       ended;   // played to its end; the engine has not been told yet
};

std::recursive_mutex lock;
Channel              channels[kChannels];
void (*finished)(int);
bool mixerOpen, started;

Mix_Music* music;  // the one that plays, or nullptr
int        musicVolume = 128;
int        fadeFrames, fadeLeft;  // Mix_FadeOutMusic: of how many frames, how many are left

SDL_AudioCallback deviceCallback;
void*             deviceUser;
bool              devicePaused = true;

void fill(int16_t* out, int frames) {
    const uint32_t t0     = ofp_micros();
    uint32_t       voices = 0;
    std::lock_guard<std::recursive_mutex> guard(lock);
    if (deviceCallback != nullptr && !devicePaused) {
        deviceCallback(deviceUser, (Uint8*)out, frames * 4);
    } else {
        memset(out, 0, (size_t)frames * 4);
    }
    // 22050 to 44100 Hz: each frame twice, the second one half way to the next.
    const uint32_t step = (uint32_t)(((uint64_t)kMixerRate << 16) / OFP_AUDIO_RATE);
    for (Channel& c : channels) {
        if (c.chunk == nullptr || c.ended) {
            continue;
        }
        voices++;
        const uint8_t* data = c.chunk->abuf;
        const uint32_t len  = c.chunk->alen / 2;  // frames
        for (int i = 0; i < frames; i++) {
            const uint32_t at = c.pos >> 16;
            if (at >= len) {
                c.ended = true;
                break;
            }
            const uint32_t nextAt = at + 1 < len ? at + 1 : at;
            const int      frac   = (int)(c.pos & 0xFFFF);
            for (int ch = 0; ch < 2; ch++) {
                const int a = (int)data[at * 2 + ch] - 128, b = (int)data[nextAt * 2 + ch] - 128;
                // 8 bit to 16 bit is times 256; half of that leaves room for
                // several effects at once.
                const int s   = (a * (65536 - frac) + b * frac) >> 9;
                int       sum = out[i * 2 + ch] + ((s * c.volume) >> 7);
                out[i * 2 + ch] = (int16_t)(sum > 32767 ? 32767 : (sum < -32768 ? -32768 : sum));
            }
            c.pos += step;
        }
    }
    if (music != nullptr && music->song.playing()) {
        voices++;
        if (fadeFrames == 0) {
            music->song.render(out, frames, OFP_AUDIO_RATE, musicVolume);
        } else {
            // In pieces of 5 ms, each a little softer.
            int done = 0;
            while (done < frames && fadeLeft > 0) {
                const int piece = frames - done < OFP_AUDIO_RATE / 200 ? frames - done : OFP_AUDIO_RATE / 200;
                music->song.render(out + done * 2, piece, OFP_AUDIO_RATE,
                                   (int)((int64_t)musicVolume * fadeLeft / fadeFrames));
                done += piece;
                fadeLeft -= piece < fadeLeft ? piece : fadeLeft;
            }
            if (fadeLeft == 0) {
                music->song.stop();
                fadeFrames = 0;
            }
        }
    }
    ofp_count_mix(ofp_micros() - t0, voices);
}

void startOutput() {
    if (!started) {
        started = ofp_audio_start(fill);
    }
}

// The engine's "channel finished" function changes a list that the engine's
// own threads also change, and with SDL it runs on the audio thread. Here it
// runs on the thread that plays the next effect.
void reportEnded() {
    for (int i = 0; i < kChannels; i++) {
        bool ended = false;
        {
            std::lock_guard<std::recursive_mutex> guard(lock);
            if (channels[i].chunk != nullptr && channels[i].ended) {
                channels[i].chunk = nullptr;
                channels[i].ended = false;
                ended             = true;
            }
        }
        if (ended && finished != nullptr) {
            finished(i);
        }
    }
}

// Unsigned 8 bit mono at `rate` to unsigned 8 bit stereo at 22050 Hz.
uint8_t* toMixerFormat(const uint8_t* in, uint32_t frames, uint32_t rate, uint32_t* outBytes) {
    if (rate == 0) {
        rate = 8000;
    }
    const uint32_t outFrames = (uint32_t)((uint64_t)frames * kMixerRate / rate);
    uint8_t*       out       = (uint8_t*)malloc(outFrames * 2 + 2);
    if (out == nullptr) {
        return nullptr;
    }
    for (uint32_t i = 0; i < outFrames; i++) {
        const uint64_t at16 = ((uint64_t)i * rate << 16) / kMixerRate;
        const uint32_t at   = (uint32_t)(at16 >> 16);
        const int      frac = (int)(at16 & 0xFFFF);
        const int      a = in[at], b = in[at + 1 < frames ? at + 1 : at];
        const uint8_t  s = (uint8_t)((a * (65536 - frac) + b * frac) >> 16);
        out[i * 2]       = s;
        out[i * 2 + 1]   = s;
    }
    *outBytes = outFrames * 2;
    return out;
}

}  // namespace

extern "C" {

// The audio device (the engine's Amiga sound)

int SDL_OpenAudioDevice(const char*, int, const SDL_AudioSpec* desired, SDL_AudioSpec* obtained, int) {
    if (desired->freq != OFP_AUDIO_RATE || desired->format != AUDIO_S16LSB || desired->channels != 2) {
        ofp_log("audio: no device for %d Hz, format 0x%x, %d channels", desired->freq, desired->format,
                desired->channels);
        return -1;
    }
    {
        std::lock_guard<std::recursive_mutex> guard(lock);
        deviceCallback = desired->callback;
        deviceUser     = desired->userdata;
        devicePaused   = true;
    }
    if (obtained != nullptr) {
        *obtained = *desired;
    }
    startOutput();
    return started ? 2 : -1;
}

void SDL_PauseAudioDevice(SDL_AudioDeviceID, int pause_on) {
    std::lock_guard<std::recursive_mutex> guard(lock);
    devicePaused = pause_on != 0;
}

void SDL_CloseAudioDevice(SDL_AudioDeviceID) {
    std::lock_guard<std::recursive_mutex> guard(lock);
    deviceCallback = nullptr;
}

void SDL_CloseAudio(void) {
}

int SDL_BuildAudioCVT(SDL_AudioCVT* cvt, SDL_AudioFormat src_format, Uint8 src_channels, int src_rate,
                      SDL_AudioFormat dst_format, Uint8 dst_channels, int dst_rate) {
    memset(cvt, 0, sizeof(*cvt));
    if (src_format != AUDIO_U8 || dst_format != AUDIO_U8 || src_channels != 1 || dst_channels != 2 ||
        dst_rate != kMixerRate || src_rate <= 0) {
        return -1;
    }
    cvt->needed    = 1;
    cvt->src_rate  = src_rate;
    cvt->dst_rate  = dst_rate;
    cvt->len_mult  = 2 * ((dst_rate + src_rate - 1) / src_rate);
    cvt->len_ratio = 2.0 * dst_rate / src_rate;
    return 1;
}

int SDL_ConvertAudio(SDL_AudioCVT* cvt) {
    if (!cvt->needed || cvt->buf == nullptr) {
        return -1;
    }
    uint32_t bytes = 0;
    uint8_t* out   = toMixerFormat(cvt->buf, (uint32_t)cvt->len, (uint32_t)cvt->src_rate, &bytes);
    if (out == nullptr) {
        return -1;
    }
    if (bytes > (uint32_t)(cvt->len * cvt->len_mult)) {
        bytes = (uint32_t)(cvt->len * cvt->len_mult);
    }
    memcpy(cvt->buf, out, bytes);
    free(out);
    cvt->len_cvt = (int)bytes;
    return 0;
}

SDL_RWops* SDL_RWFromMem(void* mem, int size) {
    SDL_RWops* rw = (SDL_RWops*)malloc(sizeof(SDL_RWops));
    if (rw != nullptr) {
        rw->mem  = (const uint8_t*)mem;
        rw->size = size;
    }
    return rw;
}

// SDL_mixer

int Mix_OpenAudio(int frequency, Uint16 format, int channelCount, int) {
    if (frequency != kMixerRate || format != AUDIO_U8 || channelCount != 2) {
        ofp_log("mixer: no output for %d Hz, format 0x%x, %d channels", frequency, format, channelCount);
        return -1;
    }
    startOutput();
    mixerOpen = started;
    return started ? 0 : -1;
}

void Mix_CloseAudio(void) {
    std::lock_guard<std::recursive_mutex> guard(lock);
    for (Channel& c : channels) {
        c.chunk = nullptr;
        c.ended = false;
    }
    finished  = nullptr;
    mixerOpen = false;
}

void Mix_ChannelFinished(void (*channel_finished)(int channel)) {
    std::lock_guard<std::recursive_mutex> guard(lock);
    finished = channel_finished;
}

// A Creative Voice file with 8 bit samples.
Mix_Chunk* Mix_LoadWAV_RW(SDL_RWops* src, int freesrc) {
    if (src == nullptr) {
        return nullptr;
    }
    const uint8_t* p    = src->mem;
    const int      size = src->size;
    Mix_Chunk*     chunk = nullptr;
    if (size > 26 && memcmp(p, "Creative Voice File\x1a", 20) == 0) {
        size_t   at   = (size_t)(p[20] | (p[21] << 8));
        uint32_t rate = 0;
        // The first block with samples is the effect; none of the game's
        // files has more than one.
        while (at + 4 <= (size_t)size && p[at] != 0) {
            const uint8_t type = p[at];
            const size_t  len  = (size_t)p[at + 1] | ((size_t)p[at + 2] << 8) | ((size_t)p[at + 3] << 16);
            const uint8_t* body = p + at + 4;
            if (at + 4 + len > (size_t)size) {
                break;
            }
            const uint8_t* samples = nullptr;
            size_t         count   = 0;
            if (type == 1 && len > 2 && body[1] == 0) {
                rate    = 1000000u / (256u - body[0]);
                samples = body + 2;
                count   = len - 2;
            } else if (type == 9 && len > 12 && body[4] == 8 && body[5] == 1 && body[6] == 0 && body[7] == 0) {
                rate    = (uint32_t)body[0] | ((uint32_t)body[1] << 8) | ((uint32_t)body[2] << 16) |
                          ((uint32_t)body[3] << 24);
                samples = body + 12;
                count   = len - 12;
            }
            if (samples != nullptr && count > 0) {
                uint32_t bytes = 0;
                uint8_t* data  = toMixerFormat(samples, (uint32_t)count, rate, &bytes);
                if (data != nullptr) {
                    chunk = (Mix_Chunk*)calloc(1, sizeof(Mix_Chunk));
                    if (chunk == nullptr) {
                        free(data);
                    } else {
                        chunk->allocated = 1;
                        chunk->abuf      = data;
                        chunk->alen      = bytes;
                        chunk->volume    = 128;
                    }
                }
                break;
            }
            at += 4 + len;
        }
    }
    if (chunk == nullptr) {
        static int told;
        if (told++ < 3) {
            ofp_log("mixer: an effect of %d bytes is not a Creative Voice file with 8 bit samples", size);
        }
    }
    if (freesrc) {
        free(src);
    }
    return chunk;
}

Mix_Chunk* Mix_QuickLoad_RAW(Uint8* mem, Uint32 len) {
    Mix_Chunk* chunk = (Mix_Chunk*)calloc(1, sizeof(Mix_Chunk));
    if (chunk != nullptr) {
        chunk->abuf   = mem;
        chunk->alen   = len;
        chunk->volume = 128;
    }
    return chunk;
}

void Mix_FreeChunk(Mix_Chunk* chunk) {
    if (chunk == nullptr) {
        return;
    }
    {
        std::lock_guard<std::recursive_mutex> guard(lock);
        for (Channel& c : channels) {
            if (c.chunk == chunk) {
                c.chunk = nullptr;
                c.ended = false;
            }
        }
    }
    if (chunk->allocated) {
        free(chunk->abuf);
    }
    free(chunk);
}

int Mix_PlayChannel(int, Mix_Chunk* chunk, int) {
    reportEnded();
    if (chunk == nullptr || !mixerOpen) {
        return -1;
    }
    std::lock_guard<std::recursive_mutex> guard(lock);
    for (int i = 0; i < kChannels; i++) {
        if (channels[i].chunk == nullptr) {
            channels[i].chunk  = chunk;
            channels[i].pos    = 0;
            channels[i].volume = 128;
            channels[i].ended  = false;
            return i;
        }
    }
    return -1;
}

int Mix_Volume(int channel, int volume) {
    if (channel < 0 || channel >= kChannels) {
        return 0;
    }
    std::lock_guard<std::recursive_mutex> guard(lock);
    channels[channel].volume = volume < 0 ? 0 : (volume > 128 ? 128 : volume);
    return volume;
}

Mix_Music* Mix_LoadMUS(const char* file) {
    // The music of Cannon Fodder 2: a module of at most 351 KB. Cannon
    // Fodder asks for WAV files that no release of the game has.
    std::vector<uint8_t> data;
    FILE*                f = fopen(file, "rb");
    if (f != nullptr) {
        uint8_t part[4096];
        size_t  got;
        while ((got = fread(part, 1, sizeof(part), f)) > 0 && data.size() < 4u * 1024 * 1024) {
            data.insert(data.end(), part, part + got);
        }
        fclose(f);
    }
    Mix_Music* m = new (std::nothrow) Mix_Music;
    if (m == nullptr || !m->song.load(data.data(), data.size())) {
        static int told;
        if (told++ < 4) {
            ofp_log("mixer: no music from %s (%u bytes)", file, (unsigned)data.size());
        }
        delete m;
        return nullptr;
    }
    return m;
}

void Mix_FreeMusic(Mix_Music* m) {
    if (m == nullptr) {
        return;
    }
    {
        std::lock_guard<std::recursive_mutex> guard(lock);
        if (music == m) {
            music = nullptr;
        }
    }
    delete m;
}

int Mix_PlayMusic(Mix_Music* m, int loops) {
    if (m == nullptr) {
        return -1;
    }
    std::lock_guard<std::recursive_mutex> guard(lock);
    music      = m;
    fadeFrames = 0;
    m->song.start(loops < 0);
    startOutput();
    return 0;
}

int Mix_VolumeMusic(int volume) {
    std::lock_guard<std::recursive_mutex> guard(lock);
    const int before = musicVolume;
    if (volume >= 0) {
        musicVolume = volume > 128 ? 128 : volume;
    }
    return before;
}

int Mix_FadeOutMusic(int ms) {
    std::lock_guard<std::recursive_mutex> guard(lock);
    if (music == nullptr || !music->song.playing()) {
        return 0;
    }
    fadeFrames = fadeLeft = ms <= 0 ? 1 : (int)((int64_t)OFP_AUDIO_RATE * ms / 1000);
    return 1;
}

}  // extern "C"

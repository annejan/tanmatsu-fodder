// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "of_amf.h"

#include <cmath>
#include <cstring>

namespace {

const int kChannels = 4;

// A quarter of ProTracker's sine, 0 to 255.
const uint8_t kSine[32] = {0,   24,  49,  74,  97,  120, 141, 161, 180, 197, 212, 224, 235, 244, 250, 253,
                           255, 253, 250, 244, 235, 224, 212, 197, 180, 161, 141, 120, 97,  74,  49,  24};

// The file counts notes in half tones, 60 is the note that plays a sample
// at its own rate. As an Amiga period that is 428; a period is 4 times as
// fine here, so that a slide of 1 is the slide of 1 of the Amiga.
int periodOf(int note) {
    return (int)lround(428.0 * 4.0 * pow(2.0, (60 - note) / 12.0));
}

const int kPeriodBase = 428 * 4;
const int kPeriodMin  = 14 * 4;
const int kPeriodMax  = 1712 * 4;

uint16_t rd16(const uint8_t* p) {
    return (uint16_t)(p[0] | (p[1] << 8));
}

uint32_t rd32(const uint8_t* p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

}  // namespace

bool OfAmf::load(const uint8_t* file, size_t size) {
    playing_ = false;
    samples_.clear();
    tracks_.clear();
    orders_.clear();
    // "AMF", version 14, a title of 32 bytes, 5 counts, 32 pan values, tempo
    // and speed.
    if (size < 75 || memcmp(file, "AMF", 3) != 0 || file[3] != 14) {
        return false;
    }
    const unsigned sampleCount = file[36], orderCount = file[37], mapCount = rd16(file + 38);
    if (file[40] != kChannels || sampleCount == 0 || orderCount == 0 || mapCount == 0) {
        return false;
    }
    for (int c = 0; c < kChannels; c++) {
        const int pan = (int8_t)file[41 + c];
        pan_[c]       = pan < -64 ? -64 : (pan > 64 ? 64 : pan);  // 100 is "surround": to the right here
    }
    firstTempo_ = file[73] < 32 ? 125 : file[73];
    firstSpeed_ = file[74] == 0 ? 6 : file[74];

    size_t at = 75;
    // For each order: the number of rows, and for each channel a number in
    // the track map.
    const size_t orderSize = 2 + 2 * kChannels;
    if (size - at < orderCount * orderSize) {
        return false;
    }
    const size_t ordersAt = at;
    at += orderCount * orderSize;

    // The samples: 65 bytes each.
    if (size - at < sampleCount * 65u) {
        return false;
    }
    std::vector<uint32_t> placeOf(sampleCount);  // which block of sample data, from 1; 0: none
    for (unsigned s = 0; s < sampleCount; s++) {
        const uint8_t* h = file + at + s * 65u;
        Sample         smp {};
        placeOf[s]    = rd32(h + 46);
        smp.length    = rd32(h + 50);
        smp.rate      = rd16(h + 54);
        smp.volume    = h[56] > 64 ? 64 : h[56];
        smp.loopStart = rd32(h + 57);
        smp.loopEnd   = rd32(h + 61);
        smp.looped    = h[0] != 0 && smp.loopEnd > smp.loopStart + 2 && smp.loopEnd <= smp.length;
        if (smp.rate == 0) {
            smp.rate = 8363;
        }
        samples_.push_back(smp);
    }
    at += sampleCount * 65u;

    // The track map, then the tracks: a count of events, one byte, and three
    // bytes for each event.
    if (size - at < mapCount * 2u) {
        return false;
    }
    const size_t mapAt = at;
    at += mapCount * 2u;
    unsigned trackCount = 0;
    for (unsigned i = 0; i < mapCount; i++) {
        const unsigned t = rd16(file + mapAt + i * 2);
        trackCount       = t > trackCount ? t : trackCount;
    }
    for (unsigned t = 0; t < trackCount; t++) {
        if (size - at < 3) {
            return false;
        }
        const uint32_t events = rd16(file + at);
        at += 3;
        if (size - at < events * 3u) {
            return false;
        }
        tracks_.push_back({(uint32_t)at, events});
        at += events * 3u;
    }

    for (unsigned o = 0; o < orderCount; o++) {
        const uint8_t* p = file + ordersAt + o * orderSize;
        Order          order {};
        order.rows = rd16(p);
        if (order.rows == 0 || order.rows > 256) {
            order.rows = 64;
        }
        for (int c = 0; c < kChannels; c++) {
            const unsigned inMap = rd16(p + 2 + c * 2);
            if (inMap >= 1 && inMap <= mapCount) {
                const unsigned track = rd16(file + mapAt + (inMap - 1) * 2);
                order.track[c]       = track <= trackCount ? (uint16_t)track : 0;
            }
        }
        orders_.push_back(order);
    }

    // The sample data follows, one block after the other, in the order of
    // the samples' block numbers.
    for (unsigned block = 1; block <= sampleCount; block++) {
        uint32_t length = 0;
        for (unsigned s = 0; s < sampleCount; s++) {
            if (placeOf[s] == block) {
                if (samples_[s].length > size - at) {
                    samples_[s].length = (uint32_t)(size - at);  // a file that was cut
                    samples_[s].looped = samples_[s].looped && samples_[s].loopEnd <= samples_[s].length;
                }
                samples_[s].offset = (uint32_t)at;
                length             = samples_[s].length > length ? samples_[s].length : length;
            }
        }
        at += length;
    }
    for (unsigned s = 0; s < sampleCount; s++) {
        if (placeOf[s] == 0 || placeOf[s] > sampleCount) {
            samples_[s].length = 0;
        }
    }
    file_.assign(file, file + size);
    return true;
}

void OfAmf::setOrder(int order, int row) {
    if (order >= (int)orders_.size()) {
        if (!loop_) {
            playing_ = false;
            return;
        }
        order = 0;
    }
    order_ = order;
    row_   = row < orders_[order_].rows ? row : 0;
    for (int c = 0; c < kChannels; c++) {
        // To the first event of this row or a later one.
        Channel& ch = channels_[c];
        ch.cursor   = 0;
        const int t = orders_[order_].track[c];
        if (t != 0) {
            const Track& track = tracks_[t - 1];
            while (ch.cursor < track.events && file_[track.offset + ch.cursor * 3] < row_) {
                ch.cursor++;
            }
        }
    }
}

void OfAmf::start(bool loop) {
    if (orders_.empty()) {
        return;
    }
    loop_ = loop;
    for (Channel& ch : channels_) {
        ch        = Channel {};
        ch.sample = -1;
        ch.period = ch.target = kPeriodBase;
    }
    speed_      = firstSpeed_;
    tempo_      = firstTempo_;
    tick_       = 0;
    framesLeft_ = 0;
    nextOrder_  = -1;
    playing_    = true;
    setOrder(0, 0);
}

// The first tick of a row: read the row's events.
void OfAmf::row() {
    nextOrder_ = -1;
    nextRow_   = 0;
    for (int c = 0; c < kChannels; c++) {
        Channel& ch   = channels_[c];
        ch.volSlide   = 0;
        ch.portaSlide = 0;
        ch.retrig     = 0;
        ch.tonePorta  = false;
        ch.vibrato    = false;

        const int t = orders_[order_].track[c];
        if (t == 0) {
            continue;
        }
        const Track& track  = tracks_[t - 1];
        int          note = -1, noteVolume = 0xFF, instrument = -1, fineVol = 0, finePorta = 0, setVolume = -1;
        bool         cut = false;
        while (ch.cursor < track.events) {
            const uint8_t* e = &file_[track.offset + ch.cursor * 3];
            if (e[0] > row_) {
                break;
            }
            ch.cursor++;
            if (e[0] < row_) {
                continue;
            }
            const int command = e[1], value = e[2], sv = (int8_t)e[2];
            if (command < 0x7F) {
                if (command == 0 && value == 0) {
                    cut = true;
                } else {
                    note       = command;
                    noteVolume = value;
                }
                continue;
            }
            switch (command) {
                case 0x80:
                    instrument = value;
                    break;
                case 0x81:
                    if (value != 0) {
                        speed_ = value;
                    }
                    break;
                case 0x8B:  // vibrato as before, and a volume slide
                    ch.vibrato = true;
                    // fallthrough
                case 0x8A:  // 0x8A: slide to the note as before, and a volume slide
                    if (command == 0x8A) {
                        ch.tonePorta = true;
                    }
                    // fallthrough
                case 0x82:
                    ch.volSlide = sv < 0 ? -((-sv) & 0x0F) : (sv & 0x0F);
                    break;
                case 0x83:
                    setVolume = value > 64 ? 64 : value;
                    break;
                case 0x84:  // below zero: the pitch goes up
                    ch.portaSlide = sv < 0 ? -((-sv) & 0x7F) : sv;
                    break;
                case 0x86:
                    if (value != 0) {
                        ch.portaSpeed = value;
                    }
                    ch.tonePorta = true;
                    break;
                case 0x89:
                    if ((value & 0xF0) != 0) {
                        ch.vibSpeed = value >> 4;
                    }
                    if ((value & 0x0F) != 0) {
                        ch.vibDepth = value & 0x0F;
                    }
                    ch.vibrato = true;
                    break;
                case 0x8C:
                    if (nextOrder_ < 0) {
                        nextOrder_ = order_ + 1;
                    }
                    nextRow_ = value;
                    break;
                case 0x8D:
                    nextOrder_ = value;
                    nextRow_   = 0;
                    break;
                case 0x8F:
                    ch.retrig = value;
                    break;
                case 0x91:
                    fineVol = sv < 0 ? -((-sv) & 0x0F) : (sv & 0x0F);
                    break;
                case 0x92:
                    finePorta = sv < 0 ? -((-sv) & 0x0F) : (sv & 0x0F);
                    break;
                case 0x95:
                    if (value >= 32) {
                        tempo_ = value;
                    }
                    break;
                default:
                    break;
            }
        }

        if (instrument >= 0 && instrument < (int)samples_.size()) {
            ch.sample = instrument;
            ch.volume = samples_[instrument].volume;
        }
        if (cut) {
            ch.active = false;
        } else if (note >= 0) {
            if (ch.tonePorta && ch.active) {
                ch.target = periodOf(note);
            } else {
                ch.period = ch.target = periodOf(note);
                ch.pos                = 0;
                ch.vibPos             = 0;
                ch.active             = ch.sample >= 0 && samples_[ch.sample].length != 0;
            }
            if (noteVolume != 0xFF) {
                ch.volume = noteVolume > 64 ? 64 : noteVolume;
            }
        }
        if (setVolume >= 0) {
            ch.volume = setVolume;
        }
        ch.volume += fineVol;
        ch.volume = ch.volume < 0 ? 0 : (ch.volume > 64 ? 64 : ch.volume);
        ch.period += finePorta * 4;
    }
}

// Every tick but the first of a row.
void OfAmf::tick() {
    for (Channel& ch : channels_) {
        if (ch.volSlide != 0) {
            ch.volume += ch.volSlide;
            ch.volume = ch.volume < 0 ? 0 : (ch.volume > 64 ? 64 : ch.volume);
        }
        if (ch.portaSlide != 0) {
            ch.period += ch.portaSlide * 4;
        }
        if (ch.tonePorta) {
            const int step = ch.portaSpeed * 4;
            if (ch.period < ch.target) {
                ch.period = ch.period + step > ch.target ? ch.target : ch.period + step;
            } else if (ch.period > ch.target) {
                ch.period = ch.period - step < ch.target ? ch.target : ch.period - step;
            }
        }
        if (ch.vibrato) {
            ch.vibPos = (ch.vibPos + ch.vibSpeed) & 63;
        }
        if (ch.retrig != 0 && tick_ % ch.retrig == 0) {
            ch.pos = 0;
        }
        ch.period = ch.period < kPeriodMin ? kPeriodMin : (ch.period > kPeriodMax ? kPeriodMax : ch.period);
    }
}

void OfAmf::render(int16_t* out, int frames, int rate, int volume) {
    while (frames > 0 && playing_) {
        if (framesLeft_ == 0) {
            if (tick_ == 0) {
                row();
            } else {
                tick();
            }
            framesLeft_ = rate * 5 / (tempo_ * 2);
            if (++tick_ >= speed_) {
                tick_ = 0;
                // The row is over after this tick.
            }
        }
        const int now = frames < framesLeft_ ? frames : framesLeft_;
        for (int c = 0; c < kChannels; c++) {
            Channel& ch = channels_[c];
            if (!ch.active) {
                continue;
            }
            const Sample&  smp  = samples_[ch.sample];
            const uint8_t* data = &file_[smp.offset];
            int            period = ch.period;
            if (ch.vibrato) {
                const int v = (kSine[ch.vibPos & 31] * ch.vibDepth) >> 7;
                period += (ch.vibPos & 32) != 0 ? -v * 4 : v * 4;
                period = period < kPeriodMin ? kPeriodMin : period;
            }
            // The sample's own rate at the base period.
            const uint64_t step = (uint64_t)(((double)smp.rate * kPeriodBase / period) / rate * 4294967296.0);
            // Half of the stereo width: the game's music is all the way left
            // or right in each channel.
            const int pan   = pan_[c] / 2;
            const int gainL = (64 - pan) * ch.volume * volume, gainR = (64 + pan) * ch.volume * volume;
            const uint32_t end = smp.looped ? smp.loopEnd : smp.length;
            for (int i = 0; i < now; i++) {
                uint32_t at = (uint32_t)(ch.pos >> 32);
                if (at >= end) {
                    if (!smp.looped) {
                        ch.active = false;
                        break;
                    }
                    const uint32_t loop = smp.loopEnd - smp.loopStart;
                    at                  = smp.loopStart + (at - smp.loopStart) % loop;
                    ch.pos              = ((uint64_t)at << 32) | (ch.pos & 0xFFFFFFFFu);
                }
                uint32_t next = at + 1;
                if (next >= end) {
                    next = smp.looped ? smp.loopStart : at;
                }
                const int frac = (int)((ch.pos >> 17) & 0x7FFF);
                const int a = (int)data[at] - 128, b = (int)data[next] - 128;
                const int s = (a * (32768 - frac) + b * frac) >> 15;  // -128 to 127
                // 127 * 64 (pan) * 64 (volume) * 128 (music volume) is 2^26:
                // a full channel is 2^13 after the shift, four fit in 16 bits.
                int l = out[i * 2] + ((s * gainL) >> 13), r = out[i * 2 + 1] + ((s * gainR) >> 13);
                out[i * 2]     = (int16_t)(l > 32767 ? 32767 : (l < -32768 ? -32768 : l));
                out[i * 2 + 1] = (int16_t)(r > 32767 ? 32767 : (r < -32768 ? -32768 : r));
                ch.pos += step;
            }
        }
        out += now * 2;
        frames -= now;
        framesLeft_ -= now;
        if (framesLeft_ == 0 && tick_ == 0) {
            // The last tick of the row has played: to the next row.
            if (nextOrder_ >= 0) {
                setOrder(nextOrder_, nextRow_);
            } else if (++row_ >= orders_[order_].rows) {
                setOrder(order_ + 1, 0);
            }
        }
    }
}

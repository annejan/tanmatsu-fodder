// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "of_script.h"

#include <cstdio>
#include <vector>

bool OfScript::load(const char* path) {
    FILE* f = fopen(path, "r");
    if (f == nullptr) {
        return false;
    }
    char line[160];
    while (fgets(line, sizeof(line), f) != nullptr) {
        Line     l {};
        char     what[16] = "";
        unsigned ms       = 0;
        if (line[0] != '#' && sscanf(line, "%u %15s %d %d", &ms, what, &l.a, &l.b) >= 2) {
            l.ms   = ms;
            l.what = what;
            lines_.push_back(l);
        }
    }
    fclose(f);
    return !lines_.empty();
}

void OfScript::run(uint32_t nowMs, std::deque<ofp_event_t>& events, bool& shot, bool& end) {
    while (!lines_.empty() && lines_.front().ms <= nowMs) {
        const Line l = lines_.front();
        lines_.pop_front();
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
            shot = true;
        } else if (l.what == "quit") {
            events.push_back({OFP_QUIT, 0, 0, 0});
        } else if (l.what == "end") {
            end = true;
        }
    }
}

bool of_write_ppm(const char* path, const uint16_t* picture, int w, int h) {
    FILE* f = fopen(path, "wb");
    if (f == nullptr) {
        return false;
    }
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    std::vector<uint8_t> row((size_t)w * 3);
    bool                 ok = true;
    for (int y = 0; y < h && ok; y++) {
        for (int x = 0; x < w; x++) {
            const uint16_t v = picture[(size_t)y * w + x];
            row[x * 3]       = (uint8_t)((v >> 11) << 3);
            row[x * 3 + 1]   = (uint8_t)(((v >> 5) & 63) << 2);
            row[x * 3 + 2]   = (uint8_t)((v & 31) << 3);
        }
        ok = fwrite(row.data(), 1, row.size(), f) == row.size();
    }
    ok = fclose(f) == 0 && ok;
    return ok;
}

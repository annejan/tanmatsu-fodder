// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// amf2raw <file.AMF> <out.raw> <seconds>: plays a module of Cannon Fodder 2
// with the port's player (port/of_amf.cpp) into a file of 44100 Hz signed
// 16 bit stereo, to compare with another player:
//   ffmpeg -i file.AMF -f s16le -ac 2 -ar 44100 reference.raw

#include <cstdio>
#include <cstdlib>
#include <vector>

#include "of_amf.h"

int main(int argc, char** argv) {
    if (argc < 4) {
        fprintf(stderr, "usage: amf2raw <file.AMF> <out.raw> <seconds>\n");
        return 2;
    }
    std::vector<uint8_t> data;
    FILE*                f = fopen(argv[1], "rb");
    if (f == nullptr) {
        perror(argv[1]);
        return 1;
    }
    int c;
    while ((c = fgetc(f)) != EOF) {
        data.push_back((uint8_t)c);
    }
    fclose(f);
    OfAmf song;
    if (!song.load(data.data(), data.size())) {
        fprintf(stderr, "%s: not a module this player knows\n", argv[1]);
        return 1;
    }
    song.start(false);
    FILE* out = fopen(argv[2], "wb");
    if (out == nullptr) {
        perror(argv[2]);
        return 1;
    }
    const int            seconds = atoi(argv[3]);
    std::vector<int16_t> block(4410 * 2);
    long                 frames = 0;
    for (int i = 0; i < seconds * 10 && song.playing(); i++) {
        std::fill(block.begin(), block.end(), 0);
        song.render(block.data(), 4410, 44100, 128);
        fwrite(block.data(), 4, 4410, out);
        frames += 4410;
    }
    fclose(out);
    printf("%s: %.1f s%s\n", argv[1], frames / 44100.0, song.playing() ? " (not at its end)" : "");
    return 0;
}

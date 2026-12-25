// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The part of SDL_mixer that OpenFodder 2.0.0 uses. port/of_mixer.cpp has the
// functions.

#pragma once

#include "SDL.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Mix_Chunk {
    int    allocated;
    Uint8* abuf;
    Uint32 alen;
    Uint8  volume;
} Mix_Chunk;

typedef struct Mix_Music Mix_Music;

int  Mix_OpenAudio(int frequency, Uint16 format, int channels, int chunksize);
void Mix_CloseAudio(void);
void Mix_ChannelFinished(void (*channel_finished)(int channel));

Mix_Chunk* Mix_LoadWAV_RW(SDL_RWops* src, int freesrc);
Mix_Chunk* Mix_QuickLoad_RAW(Uint8* mem, Uint32 len);
void       Mix_FreeChunk(Mix_Chunk* chunk);
int        Mix_PlayChannel(int channel, Mix_Chunk* chunk, int loops);
int        Mix_Volume(int channel, int volume);

Mix_Music* Mix_LoadMUS(const char* file);
void       Mix_FreeMusic(Mix_Music* music);
int        Mix_PlayMusic(Mix_Music* music, int loops);
int        Mix_VolumeMusic(int volume);
int        Mix_FadeOutMusic(int ms);

#ifdef __cplusplus
}
#endif

// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// In place of cSurface::draw() (Source/Surface.cpp), by the linker
// (--wrap). The engine's function clears a 32 bit surface as large as the
// picture and writes every pixel into it through the colour table; the
// window then reads the part it shows. On the badge that was 17 ms of a
// 20 ms frame, all memory traffic in PSRAM. Here the texture gets the 8 bit
// picture and the table, and the window makes its RGB565 pixels from those.
// The same pixels: value 0 and values from g_MaxColors on are black, and so
// are the first lines and columns that the engine skips.

// The picture and the table are protected members of cSurface.
#define protected public
#include "stdafx.hpp"
#undef protected

#include "of_texture.h"

extern "C" {

void __real__ZN8cSurface4drawEss(cSurface* self, int16 pSkipX, int16 pSkipY);

void __wrap__ZN8cSurface4drawEss(cSurface* self, int16 pSkipX, int16 pSkipY) {
    if (self->mIsLoadedImage) {
        return;
    }
    if (self->mTexture == nullptr) {
        __real__ZN8cSurface4drawEss(self, pSkipX, pSkipY);
        return;
    }
    static_assert(sizeof(self->mPaletteSDL[0]) == sizeof(uint32_t));
    of_texture_indexed(self->mTexture, self->mSurfaceBuffer, (const uint32_t*)self->mPaletteSDL, (int)g_MaxColors,
                       pSkipX, pSkipY);
}

}  // extern "C"

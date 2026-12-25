// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Beside SDL's own functions: a texture that is an 8 bit picture with a
// colour table (port/of_sdl.cpp), for port/of_surface.cpp.

#pragma once

#include <SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

// The texture shows `pixels` from now on: one byte for each pixel, the
// texture's width apart, read when the texture is drawn. `xrgb` has
// `colours` colours as 0x00RRGGBB (copied now); pixel value 0 and values
// from `colours` on are black. The first `skipY` lines and `skipX` columns
// are black too. The next SDL_UpdateTexture() ends it.
void of_texture_indexed(SDL_Texture* texture, const uint8_t* pixels, const uint32_t* xrgb, int colours, int skipX,
                        int skipY);

#ifdef __cplusplus
}
#endif

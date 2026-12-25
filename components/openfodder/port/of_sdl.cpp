// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// SDL 2's video, events, timer and mutex, as far as OpenFodder 2.0.0 uses
// them (shim/SDL.h), on of_platform.h.
//
// The engine draws 8 bit pictures and turns each into a 32 bit SDL surface
// (cSurface::draw). It then "updates a texture" from that surface and
// "copies" a part of it to the window. Here a texture is the surface's own
// memory, and the copy turns that part into an RGB565 picture for the panel.

#include <SDL.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>

#include "of_platform.h"
#include "of_texture.h"

struct SDL_Window {
    int w, h;
};
struct SDL_Renderer {
    bool vsync;
};
struct SDL_Texture {
    const void*     pixels;
    int             w, h, pitch;
    SDL_PixelFormat format;
    // Set by of_texture_indexed(): the picture as 8 bit pixels with a table.
    const uint8_t* indexed;
    int            skipX, skipY;
    uint16_t       table[256];
};
struct SDL_mutex {
    std::recursive_mutex m;
};

namespace {

SDL_Window   theWindow;
SDL_Renderer theRenderer;

uint16_t* picture;
int       pictureW, pictureH;
uint32_t  lastPresentUs;

std::atomic<uint32_t> statFrames, statConvertUs, statPresentUs, statPaceUs, statMixUs, statVoices;

uint32_t buttons;         // SDL_BUTTON() bits
int      pointerX, pointerY;
bool     havePending;
ofp_event_t pending;

int shiftOf(uint32_t mask) {
    int s = 0;
    if (mask == 0) {
        return 0;
    }
    while ((mask & 1) == 0) {
        mask >>= 1;
        s++;
    }
    return s;
}

void setFormat(SDL_PixelFormat* f, int depth, uint32_t r, uint32_t g, uint32_t b, uint32_t a) {
    f->BitsPerPixel  = (uint8_t)depth;
    f->BytesPerPixel = (uint8_t)((depth + 7) / 8);
    f->Rmask         = r;
    f->Gmask         = g;
    f->Bmask         = b;
    f->Amask         = a;
}

inline uint16_t to565(uint32_t xrgb) {
    return (uint16_t)(((xrgb >> 8) & 0xF800) | ((xrgb >> 5) & 0x07E0) | ((xrgb >> 3) & 0x001F));
}

// One pixel of a surface of any format as RGB565 (the picture of the About
// screen comes from a PNG file).
inline uint16_t pixelAt(const SDL_Texture* t, int x, int y, int rs, int gs, int bs) {
    const uint8_t* p = (const uint8_t*)t->pixels + (size_t)y * t->pitch + (size_t)x * t->format.BytesPerPixel;
    uint32_t       v = 0;
    memcpy(&v, p, t->format.BytesPerPixel);
    const uint32_t r = (v & t->format.Rmask) >> rs, g = (v & t->format.Gmask) >> gs, b = (v & t->format.Bmask) >> bs;
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

}  // namespace

extern "C" {

void ofp_take_stats(ofp_stats_t* out) {
    out->frames     = statFrames.exchange(0);
    out->convert_us = statConvertUs.exchange(0);
    out->present_us = statPresentUs.exchange(0);
    out->pace_us    = statPaceUs.exchange(0);
    out->mix_us     = statMixUs.exchange(0);
    out->voices     = statVoices.exchange(0);
}

void ofp_count_mix(uint32_t us, uint32_t voices) {
    statMixUs += us;
    if (voices > statVoices) {
        statVoices = voices;
    }
}

int SDL_Init(Uint32) {
    return 0;
}

void SDL_Quit(void) {
}

const char* SDL_GetError(void) {
    return "";
}

Uint32 SDL_GetTicks(void) {
    return ofp_ticks_ms();
}

void SDL_Delay(Uint32 ms) {
    // SDL_Delay(0) is a yield in the engine's wait loops.
    ofp_delay_ms(ms == 0 ? 1 : ms);
}

SDL_bool SDL_SetHint(const char*, const char*) {
    return SDL_TRUE;
}

SDL_bool SDL_SetHintWithPriority(const char*, const char*, SDL_HintPriority) {
    return SDL_TRUE;
}

// Surfaces

SDL_Surface* SDL_CreateRGBSurfaceFrom(void* pixels, int w, int h, int depth, int pitch, Uint32 r, Uint32 g, Uint32 b,
                                      Uint32 a) {
    if (pixels == nullptr || w <= 0 || h <= 0) {
        return nullptr;
    }
    SDL_Surface* s = (SDL_Surface*)calloc(1, sizeof(SDL_Surface) + sizeof(SDL_PixelFormat));
    if (s == nullptr) {
        return nullptr;
    }
    s->format = (SDL_PixelFormat*)(s + 1);
    setFormat(s->format, depth, r, g, b, a);
    s->w      = w;
    s->h      = h;
    s->pitch  = pitch;
    s->pixels = pixels;
    s->flags  = 1;  // the pixels are not ours
    return s;
}

SDL_Surface* SDL_CreateRGBSurface(Uint32, int w, int h, int depth, Uint32 r, Uint32 g, Uint32 b, Uint32 a) {
    const int pitch  = w * ((depth + 7) / 8);
    void*     pixels = calloc((size_t)pitch, (size_t)h);
    if (pixels == nullptr) {
        return nullptr;
    }
    SDL_Surface* s = SDL_CreateRGBSurfaceFrom(pixels, w, h, depth, pitch, r, g, b, a);
    if (s == nullptr) {
        free(pixels);
        return nullptr;
    }
    s->flags = 0;
    return s;
}

void SDL_FreeSurface(SDL_Surface* s) {
    if (s == nullptr) {
        return;
    }
    // Pixels that came from elsewhere (stb_image) stay, as with SDL.
    if (s->flags == 0) {
        free(s->pixels);
    }
    free(s);
}

int SDL_FillRect(SDL_Surface* dst, const SDL_Rect* rect, Uint32 color) {
    if (dst == nullptr || rect != nullptr || dst->format->BytesPerPixel != 4) {
        return -1;  // the engine only clears whole 32 bit surfaces
    }
    if (color == 0) {
        memset(dst->pixels, 0, (size_t)dst->pitch * dst->h);
    } else {
        uint32_t* p = (uint32_t*)dst->pixels;
        for (size_t i = 0, n = (size_t)dst->w * dst->h; i < n; i++) {
            p[i] = color;
        }
    }
    return 0;
}

Uint32 SDL_MapRGB(const SDL_PixelFormat* f, Uint8 r, Uint8 g, Uint8 b) {
    return ((uint32_t)r << shiftOf(f->Rmask) & f->Rmask) | ((uint32_t)g << shiftOf(f->Gmask) & f->Gmask) |
           ((uint32_t)b << shiftOf(f->Bmask) & f->Bmask) | f->Amask;
}

// Window

SDL_Window* SDL_CreateWindow(const char*, int, int, int w, int h, Uint32) {
    theWindow.w = w;
    theWindow.h = h;
    return &theWindow;
}

void SDL_DestroyWindow(SDL_Window*) {
}

void SDL_SetWindowTitle(SDL_Window*, const char*) {
}

void SDL_SetWindowSize(SDL_Window* window, int w, int h) {
    if (window != nullptr) {
        window->w = w;
        window->h = h;
    }
}

void SDL_GetWindowSize(SDL_Window* window, int* w, int* h) {
    if (w != nullptr) {
        *w = window != nullptr ? window->w : OFP_DISPLAY_W;
    }
    if (h != nullptr) {
        *h = window != nullptr ? window->h : OFP_DISPLAY_H;
    }
}

void SDL_SetWindowPosition(SDL_Window*, int, int) {
}

void SDL_GetWindowPosition(SDL_Window*, int* x, int* y) {
    if (x != nullptr) {
        *x = 0;
    }
    if (y != nullptr) {
        *y = 0;
    }
}

int SDL_SetWindowFullscreen(SDL_Window*, Uint32) {
    return 0;
}

SDL_bool SDL_GetWindowGrab(SDL_Window*) {
    return SDL_TRUE;
}

int SDL_GetCurrentDisplayMode(int, SDL_DisplayMode* mode) {
    memset(mode, 0, sizeof(*mode));
    mode->w = OFP_DISPLAY_W;
    mode->h = OFP_DISPLAY_H;
    // The briefing's helicopter flies at the speed of the original with 60.
    mode->refresh_rate = 60;
    return 0;
}

// Renderer and textures

SDL_Renderer* SDL_CreateRenderer(SDL_Window*, int, Uint32) {
    return &theRenderer;
}

void SDL_DestroyRenderer(SDL_Renderer*) {
}

int SDL_RenderSetVSync(SDL_Renderer* renderer, int vsync) {
    renderer->vsync = vsync != 0;
    return 0;
}

int SDL_SetRenderDrawColor(SDL_Renderer*, Uint8, Uint8, Uint8, Uint8) {
    return 0;
}

int SDL_RenderClear(SDL_Renderer*) {
    return 0;
}

SDL_Texture* SDL_CreateTexture(SDL_Renderer*, Uint32, int, int w, int h) {
    SDL_Texture* t = (SDL_Texture*)calloc(1, sizeof(SDL_Texture));
    if (t != nullptr) {
        t->w = w;
        t->h = h;
        setFormat(&t->format, 32, 0xFF0000, 0x00FF00, 0x0000FF, 0);
    }
    return t;
}

SDL_Texture* SDL_CreateTextureFromSurface(SDL_Renderer*, SDL_Surface* surface) {
    SDL_Texture* t = (SDL_Texture*)calloc(1, sizeof(SDL_Texture));
    if (t != nullptr) {
        // The engine keeps the surface as long as the texture.
        t->pixels = surface->pixels;
        t->w      = surface->w;
        t->h      = surface->h;
        t->pitch  = surface->pitch;
        t->format = *surface->format;
    }
    return t;
}

void SDL_DestroyTexture(SDL_Texture* t) {
    free(t);
}

int SDL_UpdateTexture(SDL_Texture* t, const SDL_Rect*, const void* pixels, int pitch) {
    // No copy: the engine draws the texture before it changes the surface.
    t->pixels  = pixels;
    t->pitch   = pitch;
    t->indexed = nullptr;
    return 0;
}

void of_texture_indexed(SDL_Texture* t, const uint8_t* pixels, const uint32_t* xrgb, int colours, int skipX,
                        int skipY) {
    t->indexed = pixels;
    t->skipX   = skipX;
    t->skipY   = skipY;
    for (int i = 0; i < 256; i++) {
        t->table[i] = i != 0 && i < colours ? to565(xrgb[i]) : 0;
    }
}

int SDL_SetTextureBlendMode(SDL_Texture*, SDL_BlendMode) {
    return 0;
}

int SDL_SetTextureAlphaMod(SDL_Texture*, Uint8) {
    return 0;
}

int SDL_SetTextureColorMod(SDL_Texture*, Uint8, Uint8, Uint8) {
    return 0;
}

int SDL_RenderCopy(SDL_Renderer*, SDL_Texture* t, const SDL_Rect* src, const SDL_Rect*) {
    if (t == nullptr || (t->pixels == nullptr && t->indexed == nullptr)) {
        return -1;
    }
    SDL_Rect s = {0, 0, t->w, t->h};
    if (src != nullptr) {
        s = *src;
    }
    if (s.x < 0) {
        s.x = 0;
    }
    if (s.y < 0) {
        s.y = 0;
    }
    if (s.x + s.w > t->w) {
        s.w = t->w - s.x;
    }
    if (s.y + s.h > t->h) {
        s.h = t->h - s.y;
    }
    if (s.w <= 0 || s.h <= 0) {
        return -1;
    }
    uint32_t t0 = ofp_micros();
    if (picture == nullptr) {
        picture = ofp_picture();
    }
    const uint32_t t1 = ofp_micros();
    statPresentUs += t1 - t0;

    if (t->indexed != nullptr) {
        // The engine's own 8 bit picture (port/of_surface.cpp).
        int w = s.w, h = s.h;
        if (w > OFP_MAX_W || h > OFP_MAX_H) {
            // A whole map: made smaller, nearest pixel, to the shape of the
            // game's screen.
            w = OFP_MAX_W;
            h = OFP_MAX_W * 200 / 320;
        }
        pictureW = w;
        pictureH = h;
        const uint16_t* table = t->table;
        for (int y = 0; y < h; y++) {
            const int      sy  = s.y + (h == s.h ? y : (int)((int64_t)y * s.h / h));
            const uint8_t* in  = t->indexed + (size_t)sy * t->w + s.x;
            uint16_t*      out = picture + (size_t)y * w;
            if (sy < t->skipY) {
                memset(out, 0, (size_t)w * 2);
            } else if (w == s.w) {
                for (int x = 0; x < w; x++) {
                    out[x] = table[in[x]];
                }
            } else {
                for (int x = 0; x < w; x++) {
                    out[x] = table[in[(int64_t)x * s.w / w]];
                }
            }
            // The engine leaves the first columns of a picture black.
            for (int x = 0; x < w && s.x + (int)((int64_t)x * s.w / w) < t->skipX; x++) {
                out[x] = 0;
            }
        }
        statConvertUs += ofp_micros() - t1;
        return 0;
    }
    const bool plain = t->format.BytesPerPixel == 4 && t->format.Rmask == 0xFF0000 && t->format.Gmask == 0x00FF00 &&
                       t->format.Bmask == 0x0000FF;
    if (plain && s.w <= OFP_MAX_W && s.h <= OFP_MAX_H) {
        // The game's own picture: pixel for pixel.
        pictureW = s.w;
        pictureH = s.h;
        for (int y = 0; y < s.h; y++) {
            const uint32_t* in  = (const uint32_t*)((const uint8_t*)t->pixels + (size_t)(s.y + y) * t->pitch) + s.x;
            uint16_t*       out = picture + (size_t)y * s.w;
            for (int x = 0; x < s.w; x++) {
                out[x] = to565(in[x]);
            }
        }
    } else {
        // A whole map, or a picture from a file: made smaller, nearest pixel,
        // to the shape of the game's screen.
        int w = s.w, h = s.h;
        if (w > OFP_MAX_W || h > OFP_MAX_H) {
            w = OFP_MAX_W;
            h = OFP_MAX_W * 200 / 320;
        }
        pictureW       = w;
        pictureH       = h;
        const int rs = shiftOf(t->format.Rmask), gs = shiftOf(t->format.Gmask), bs = shiftOf(t->format.Bmask);
        for (int y = 0; y < h; y++) {
            const int sy  = s.y + (int)((int64_t)y * s.h / h);
            uint16_t* out = picture + (size_t)y * w;
            if (plain) {
                const uint32_t* in = (const uint32_t*)((const uint8_t*)t->pixels + (size_t)sy * t->pitch) + s.x;
                for (int x = 0; x < w; x++) {
                    out[x] = to565(in[(int64_t)x * s.w / w]);
                }
            } else {
                for (int x = 0; x < w; x++) {
                    out[x] = pixelAt(t, s.x + (int)((int64_t)x * s.w / w), sy, rs, gs, bs);
                }
            }
        }
    }
    statConvertUs += ofp_micros() - t1;
    return 0;
}

void SDL_RenderPresent(SDL_Renderer* renderer) {
    if (picture != nullptr && pictureW > 0) {
        const uint32_t t0 = ofp_micros();
        ofp_present(picture, pictureW, pictureH);
        statPresentUs += ofp_micros() - t0;
        statFrames++;
        picture  = nullptr;
        pictureW = 0;
    }
    if (renderer->vsync) {
        // The screens that the engine draws "with vsync" have no other clock.
        const uint32_t t0 = ofp_micros();
        while ((uint32_t)(ofp_micros() - lastPresentUs) < 16667u) {
            ofp_delay_ms(1);
        }
        statPaceUs += ofp_micros() - t0;
    }
    lastPresentUs = ofp_micros();
}

// Mouse

int SDL_ShowCursor(int) {
    return 0;
}

int SDL_SetRelativeMouseMode(SDL_bool) {
    return 0;
}

Uint32 SDL_GetMouseState(int* x, int* y) {
    if (x != nullptr) {
        *x = pointerX;
    }
    if (y != nullptr) {
        *y = pointerY;
    }
    return buttons;
}

SDL_Window* SDL_GetMouseFocus(void) {
    return &theWindow;
}

int SDL_WarpMouseGlobal(int, int) {
    return 0;
}

// Events

int SDL_PollEvent(SDL_Event* event) {
    // The engine moves its pointer only while the window has the focus, and
    // it starts without.
    static bool focused;
    if (!focused) {
        focused = true;
        memset(event, 0, sizeof(*event));
        event->type         = SDL_WINDOWEVENT;
        event->window.event = SDL_WINDOWEVENT_FOCUS_GAINED;
        return 1;
    }
    ofp_event_t ev;
    if (havePending) {
        ev          = pending;
        havePending = false;
    } else if (!ofp_poll(&ev)) {
        return 0;
    }
    memset(event, 0, sizeof(*event));
    switch (ev.type) {
        case OFP_KEY_DOWN:
        case OFP_KEY_UP:
            event->type                = ev.type == OFP_KEY_DOWN ? SDL_KEYDOWN : SDL_KEYUP;
            event->key.state           = ev.type == OFP_KEY_DOWN;
            event->key.keysym.scancode = (SDL_Scancode)ev.code;
            return 1;
        case OFP_MOVE: {
            // The engine keeps the last motion event only (cFodder::
            // eventProcess): all that moved since the last call is one event.
            int         dx = ev.dx, dy = ev.dy;
            ofp_event_t next;
            while (ofp_poll(&next)) {
                if (next.type != OFP_MOVE) {
                    pending     = next;
                    havePending = true;
                    break;
                }
                dx += next.dx;
                dy += next.dy;
            }
            // It also drops a move of more than 100 as a glitch.
            dx       = dx > 100 ? 100 : (dx < -100 ? -100 : dx);
            dy       = dy > 100 ? 100 : (dy < -100 ? -100 : dy);
            pointerX = pointerX + dx < 0 ? 0 : (pointerX + dx >= theWindow.w ? theWindow.w - 1 : pointerX + dx);
            pointerY = pointerY + dy < 0 ? 0 : (pointerY + dy >= theWindow.h ? theWindow.h - 1 : pointerY + dy);
            event->type        = SDL_MOUSEMOTION;
            event->motion.x    = pointerX;
            event->motion.y    = pointerY;
            event->motion.xrel = dx;
            event->motion.yrel = dy;
            return 1;
        }
        case OFP_BUTTON_DOWN:
        case OFP_BUTTON_UP:
            event->type          = ev.type == OFP_BUTTON_DOWN ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
            event->button.button = (uint8_t)ev.code;
            event->button.state  = ev.type == OFP_BUTTON_DOWN;
            event->button.clicks = 1;
            event->button.x      = pointerX;
            event->button.y      = pointerY;
            if (ev.type == OFP_BUTTON_DOWN) {
                buttons |= SDL_BUTTON(ev.code);
            } else {
                buttons &= ~SDL_BUTTON(ev.code);
            }
            return 1;
        case OFP_QUIT:
            event->type = SDL_QUIT;
            return 1;
        default:
            return 0;
    }
}

// Threads

SDL_mutex* SDL_CreateMutex(void) {
    return new SDL_mutex;
}

void SDL_DestroyMutex(SDL_mutex* mutex) {
    delete mutex;
}

int SDL_LockMutex(SDL_mutex* mutex) {
    if (mutex == nullptr) {
        return -1;
    }
    mutex->m.lock();
    return 0;
}

int SDL_UnlockMutex(SDL_mutex* mutex) {
    if (mutex == nullptr) {
        return -1;
    }
    mutex->m.unlock();
    return 0;
}

}  // extern "C"

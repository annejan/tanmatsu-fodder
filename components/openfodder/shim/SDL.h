// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The part of SDL 2 that OpenFodder 2.0.0 uses, for a build without SDL.
// The names, the numbers and the layout of SDL_Event are SDL 2's (the engine
// reads motion.x of a button event). port/of_sdl.cpp has the functions.

#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <assert.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint8_t  Uint8;
typedef int8_t   Sint8;
typedef uint16_t Uint16;
typedef int16_t  Sint16;
typedef uint32_t Uint32;
typedef int32_t  Sint32;
typedef uint64_t Uint64;
typedef int64_t  Sint64;

typedef enum { SDL_FALSE = 0, SDL_TRUE = 1 } SDL_bool;

#define SDL_LIL_ENDIAN 1234
#define SDL_BIG_ENDIAN 4321
#define SDL_BYTEORDER  SDL_LIL_ENDIAN

#define SDL_INIT_AUDIO 0x00000010u
#define SDL_INIT_VIDEO 0x00000020u

#define SDL_assert(x) assert(x)
#define SDL_malloc    malloc
#define SDL_free      free

int         SDL_Init(Uint32 flags);
void        SDL_Quit(void);
const char* SDL_GetError(void);
Uint32      SDL_GetTicks(void);
void        SDL_Delay(Uint32 ms);

// Hints: accepted and ignored.
#define SDL_HINT_RENDER_SCALE_QUALITY     "SDL_RENDER_SCALE_QUALITY"
#define SDL_HINT_MOUSE_RELATIVE_MODE_WARP "SDL_MOUSE_RELATIVE_MODE_WARP"
typedef enum { SDL_HINT_DEFAULT, SDL_HINT_NORMAL, SDL_HINT_OVERRIDE } SDL_HintPriority;
SDL_bool SDL_SetHint(const char* name, const char* value);
SDL_bool SDL_SetHintWithPriority(const char* name, const char* value, SDL_HintPriority priority);

// Video

typedef struct SDL_Rect {
    int x, y, w, h;
} SDL_Rect;

typedef struct SDL_PixelFormat {
    Uint8  BitsPerPixel, BytesPerPixel;
    Uint32 Rmask, Gmask, Bmask, Amask;
} SDL_PixelFormat;

typedef struct SDL_Surface {
    Uint32           flags;
    SDL_PixelFormat* format;
    int              w, h, pitch;
    void*            pixels;
} SDL_Surface;

typedef struct SDL_Window   SDL_Window;
typedef struct SDL_Renderer SDL_Renderer;
typedef struct SDL_Texture  SDL_Texture;

typedef struct SDL_DisplayMode {
    Uint32 format;
    int    w, h, refresh_rate;
    void*  driverdata;
} SDL_DisplayMode;

#define SDL_WINDOWPOS_CENTERED          0x2FFF0000
#define SDL_WINDOW_SHOWN                0x00000004u
#define SDL_WINDOW_FULLSCREEN_DESKTOP   0x00001001u
#define SDL_RENDERER_ACCELERATED        0x00000002u
#define SDL_RENDERER_PRESENTVSYNC       0x00000004u
#define SDL_PIXELFORMAT_RGB888          0x16161804u
#define SDL_TEXTUREACCESS_STREAMING     1
typedef enum { SDL_BLENDMODE_NONE = 0, SDL_BLENDMODE_BLEND = 1, SDL_BLENDMODE_ADD = 2 } SDL_BlendMode;

SDL_Surface* SDL_CreateRGBSurface(Uint32 flags, int w, int h, int depth, Uint32 r, Uint32 g, Uint32 b, Uint32 a);
SDL_Surface* SDL_CreateRGBSurfaceFrom(void* pixels, int w, int h, int depth, int pitch, Uint32 r, Uint32 g, Uint32 b,
                                      Uint32 a);
void         SDL_FreeSurface(SDL_Surface* surface);
int          SDL_FillRect(SDL_Surface* dst, const SDL_Rect* rect, Uint32 color);
Uint32       SDL_MapRGB(const SDL_PixelFormat* format, Uint8 r, Uint8 g, Uint8 b);

SDL_Window* SDL_CreateWindow(const char* title, int x, int y, int w, int h, Uint32 flags);
void        SDL_DestroyWindow(SDL_Window* window);
void        SDL_SetWindowTitle(SDL_Window* window, const char* title);
void        SDL_SetWindowSize(SDL_Window* window, int w, int h);
void        SDL_GetWindowSize(SDL_Window* window, int* w, int* h);
void        SDL_SetWindowPosition(SDL_Window* window, int x, int y);
void        SDL_GetWindowPosition(SDL_Window* window, int* x, int* y);
int         SDL_SetWindowFullscreen(SDL_Window* window, Uint32 flags);
SDL_bool    SDL_GetWindowGrab(SDL_Window* window);
int         SDL_GetCurrentDisplayMode(int display, SDL_DisplayMode* mode);

SDL_Renderer* SDL_CreateRenderer(SDL_Window* window, int index, Uint32 flags);
void          SDL_DestroyRenderer(SDL_Renderer* renderer);
int           SDL_RenderSetVSync(SDL_Renderer* renderer, int vsync);
int           SDL_SetRenderDrawColor(SDL_Renderer* renderer, Uint8 r, Uint8 g, Uint8 b, Uint8 a);
int           SDL_RenderClear(SDL_Renderer* renderer);
int           SDL_RenderCopy(SDL_Renderer* renderer, SDL_Texture* texture, const SDL_Rect* src, const SDL_Rect* dst);
void          SDL_RenderPresent(SDL_Renderer* renderer);

SDL_Texture* SDL_CreateTexture(SDL_Renderer* renderer, Uint32 format, int access, int w, int h);
SDL_Texture* SDL_CreateTextureFromSurface(SDL_Renderer* renderer, SDL_Surface* surface);
void         SDL_DestroyTexture(SDL_Texture* texture);
int          SDL_UpdateTexture(SDL_Texture* texture, const SDL_Rect* rect, const void* pixels, int pitch);
int          SDL_SetTextureBlendMode(SDL_Texture* texture, SDL_BlendMode mode);
int          SDL_SetTextureAlphaMod(SDL_Texture* texture, Uint8 alpha);
int          SDL_SetTextureColorMod(SDL_Texture* texture, Uint8 r, Uint8 g, Uint8 b);

// Mouse

#define SDL_BUTTON(x)    (1u << ((x) - 1))
#define SDL_BUTTON_LEFT  1
#define SDL_BUTTON_RIGHT 3
int         SDL_ShowCursor(int toggle);
int         SDL_SetRelativeMouseMode(SDL_bool enabled);
Uint32      SDL_GetMouseState(int* x, int* y);
SDL_Window* SDL_GetMouseFocus(void);
int         SDL_WarpMouseGlobal(int x, int y);

// Keys: the scancodes the engine names, and the ones the port sends.

typedef enum {
    SDL_SCANCODE_UNKNOWN   = 0,
    SDL_SCANCODE_A         = 4,
    SDL_SCANCODE_M         = 16,
    SDL_SCANCODE_P         = 19,
    SDL_SCANCODE_Z         = 29,
    SDL_SCANCODE_1         = 30,
    SDL_SCANCODE_2         = 31,
    SDL_SCANCODE_3         = 32,
    SDL_SCANCODE_9         = 38,
    SDL_SCANCODE_0         = 39,
    SDL_SCANCODE_RETURN    = 40,
    SDL_SCANCODE_ESCAPE    = 41,
    SDL_SCANCODE_BACKSPACE = 42,
    SDL_SCANCODE_TAB       = 43,
    SDL_SCANCODE_SPACE     = 44,
    SDL_SCANCODE_MINUS     = 45,
    SDL_SCANCODE_EQUALS    = 46,
    SDL_SCANCODE_F1        = 58,
    SDL_SCANCODE_F2        = 59,
    SDL_SCANCODE_F3        = 60,
    SDL_SCANCODE_F9        = 66,
    SDL_SCANCODE_F10       = 67,
    SDL_SCANCODE_F11       = 68,
    SDL_SCANCODE_F12       = 69,
    SDL_SCANCODE_KP_MINUS  = 86,
    SDL_SCANCODE_KP_PLUS   = 87,
    SDL_SCANCODE_LCTRL     = 224,
    SDL_SCANCODE_RCTRL     = 228,
} SDL_Scancode;

// Events

typedef enum {
    SDL_QUIT            = 0x100,
    SDL_WINDOWEVENT     = 0x200,
    SDL_KEYDOWN         = 0x300,
    SDL_KEYUP           = 0x301,
    SDL_MOUSEMOTION     = 0x400,
    SDL_MOUSEBUTTONDOWN = 0x401,
    SDL_MOUSEBUTTONUP   = 0x402,
    SDL_MOUSEWHEEL      = 0x403,
    SDL_FINGERDOWN      = 0x700,
    SDL_FINGERUP        = 0x701,
    SDL_FINGERMOTION    = 0x702,
    SDL_MULTIGESTURE    = 0x802,
} SDL_EventType;

enum { SDL_WINDOWEVENT_FOCUS_GAINED = 12, SDL_WINDOWEVENT_FOCUS_LOST = 13 };

typedef struct SDL_Keysym {
    SDL_Scancode scancode;
    Sint32       sym;
    Uint16       mod;
    Uint32       unused;
} SDL_Keysym;

typedef struct SDL_WindowEvent {
    Uint32 type, timestamp, windowID;
    Uint8  event, padding1, padding2, padding3;
    Sint32 data1, data2;
} SDL_WindowEvent;

typedef struct SDL_KeyboardEvent {
    Uint32     type, timestamp, windowID;
    Uint8      state, repeat, padding2, padding3;
    SDL_Keysym keysym;
} SDL_KeyboardEvent;

typedef struct SDL_MouseMotionEvent {
    Uint32 type, timestamp, windowID, which, state;
    Sint32 x, y, xrel, yrel;
} SDL_MouseMotionEvent;

typedef struct SDL_MouseButtonEvent {
    Uint32 type, timestamp, windowID, which;
    Uint8  button, state, clicks, padding1;
    Sint32 x, y;
} SDL_MouseButtonEvent;

typedef struct SDL_MouseWheelEvent {
    Uint32 type, timestamp, windowID, which;
    Sint32 x, y;
    Uint32 direction;
} SDL_MouseWheelEvent;

typedef struct SDL_TouchFingerEvent {
    Uint32 type, timestamp;
    Sint64 touchId, fingerId;
    float  x, y, dx, dy, pressure;
    Uint32 windowID;
} SDL_TouchFingerEvent;

typedef union SDL_Event {
    Uint32               type;
    SDL_WindowEvent      window;
    SDL_KeyboardEvent    key;
    SDL_MouseMotionEvent motion;
    SDL_MouseButtonEvent button;
    SDL_MouseWheelEvent  wheel;
    SDL_TouchFingerEvent tfinger;
    Uint8                padding[56];
} SDL_Event;

int SDL_PollEvent(SDL_Event* event);

// Threads

typedef struct SDL_mutex SDL_mutex;
SDL_mutex*               SDL_CreateMutex(void);
void                     SDL_DestroyMutex(SDL_mutex* mutex);
int                      SDL_LockMutex(SDL_mutex* mutex);
int                      SDL_UnlockMutex(SDL_mutex* mutex);

// Sound

typedef Uint16 SDL_AudioFormat;
#define AUDIO_U8     0x0008
#define AUDIO_S16LSB 0x8010
#define AUDIO_S16    AUDIO_S16LSB

typedef void (*SDL_AudioCallback)(void* userdata, Uint8* stream, int len);

typedef struct SDL_AudioSpec {
    int               freq;
    SDL_AudioFormat   format;
    Uint8             channels, silence;
    Uint16            samples, padding;
    Uint32            size;
    SDL_AudioCallback callback;
    void*             userdata;
} SDL_AudioSpec;

typedef Uint32 SDL_AudioDeviceID;
// The result goes into an int that the engine tests with "< 0".
int  SDL_OpenAudioDevice(const char* device, int iscapture, const SDL_AudioSpec* desired, SDL_AudioSpec* obtained,
                         int allowed_changes);
void SDL_PauseAudioDevice(SDL_AudioDeviceID dev, int pause_on);
void SDL_CloseAudioDevice(SDL_AudioDeviceID dev);
void SDL_CloseAudio(void);

// Only for what Sound_PC2.cpp asks: unsigned 8 bit mono to unsigned 8 bit
// stereo at another rate.
typedef struct SDL_AudioCVT {
    int    needed;
    int    src_rate, dst_rate;
    Uint8* buf;
    int    len, len_cvt, len_mult;
    double len_ratio;
} SDL_AudioCVT;
int SDL_BuildAudioCVT(SDL_AudioCVT* cvt, SDL_AudioFormat src_format, Uint8 src_channels, int src_rate,
                      SDL_AudioFormat dst_format, Uint8 dst_channels, int dst_rate);
int SDL_ConvertAudio(SDL_AudioCVT* cvt);

typedef struct SDL_RWops SDL_RWops;
SDL_RWops*               SDL_RWFromMem(void* mem, int size);

#ifdef __cplusplus
}
#endif

// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Input on the badge: its keyboard and a USB mouse. After
// tanmatsu-syndicate's port/fs_input.c.
//
// Cannon Fodder is played with the mouse. Without one the badge keys make a
// pointer:
//   arrows          move the pointer (faster while held)
//   left space      left mouse button: walk, select, menus
//   right space     right mouse button: shoot (hold); with the left one held
//                   too: grenade or rocket
//   middle space    the space key: grenades or rockets
//   Esc             abort the mission, leave a screen
//   M               the map; P pause; 1 2 3 select a squad
// The volume keys change the speaker volume; the power button leaves.
//
// Not passed on: F1 and F2 (the engine switches to Amiga data, which is not
// there), minus, equals and F11 (window size), F12 (mouse lock).

#include <stddef.h>
#include <string.h>

#include "bsp/input.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "of_input.h"
#include "of_platform.h"
#include "tpk_audio.h"
#include "tpk_crashlog.h"
#include "usb_mouse.h"

// SDL scancodes (shim/SDL.h): letters from 4, digits 1..9 from 30, 0 is 39.
#define SC_A         4
#define SC_1         30
#define SC_0         39
#define SC_RETURN    40
#define SC_ESCAPE    41
#define SC_BACKSPACE 42
#define SC_SPACE     44
#define SC_F9        66
#define SC_F10       67
#define SC_LCTRL     224
#define SC_RCTRL     228

typedef struct {
    uint16_t pc;
    uint8_t  key;
} key_map_t;

// PC set 1 (BSP) to SDL scancode.
static const key_map_t key_map[] = {
    {BSP_INPUT_SCANCODE_ESC, SC_ESCAPE},
    {BSP_INPUT_SCANCODE_ENTER, SC_RETURN},
    {BSP_INPUT_SCANCODE_ESCAPED_KPENTER, SC_RETURN},
    {BSP_INPUT_SCANCODE_BACKSPACE, SC_BACKSPACE},
    {BSP_INPUT_SCANCODE_LEFTCTRL, SC_LCTRL},
    {BSP_INPUT_SCANCODE_ESCAPED_RCTRL, SC_RCTRL},
    {BSP_INPUT_SCANCODE_1, SC_1},
    {BSP_INPUT_SCANCODE_2, SC_1 + 1},
    {BSP_INPUT_SCANCODE_3, SC_1 + 2},
    {BSP_INPUT_SCANCODE_4, SC_1 + 3},
    {BSP_INPUT_SCANCODE_5, SC_1 + 4},
    {BSP_INPUT_SCANCODE_6, SC_1 + 5},
    {BSP_INPUT_SCANCODE_7, SC_1 + 6},
    {BSP_INPUT_SCANCODE_8, SC_1 + 7},
    {BSP_INPUT_SCANCODE_9, SC_1 + 8},
    {BSP_INPUT_SCANCODE_0, SC_0},
    {BSP_INPUT_SCANCODE_A, SC_A + 'a' - 'a'},
    {BSP_INPUT_SCANCODE_B, SC_A + 'b' - 'a'},
    {BSP_INPUT_SCANCODE_C, SC_A + 'c' - 'a'},
    {BSP_INPUT_SCANCODE_D, SC_A + 'd' - 'a'},
    {BSP_INPUT_SCANCODE_E, SC_A + 'e' - 'a'},
    {BSP_INPUT_SCANCODE_F, SC_A + 'f' - 'a'},
    {BSP_INPUT_SCANCODE_G, SC_A + 'g' - 'a'},
    {BSP_INPUT_SCANCODE_H, SC_A + 'h' - 'a'},
    {BSP_INPUT_SCANCODE_I, SC_A + 'i' - 'a'},
    {BSP_INPUT_SCANCODE_J, SC_A + 'j' - 'a'},
    {BSP_INPUT_SCANCODE_K, SC_A + 'k' - 'a'},
    {BSP_INPUT_SCANCODE_L, SC_A + 'l' - 'a'},
    {BSP_INPUT_SCANCODE_M, SC_A + 'm' - 'a'},
    {BSP_INPUT_SCANCODE_N, SC_A + 'n' - 'a'},
    {BSP_INPUT_SCANCODE_O, SC_A + 'o' - 'a'},
    {BSP_INPUT_SCANCODE_P, SC_A + 'p' - 'a'},
    {BSP_INPUT_SCANCODE_Q, SC_A + 'q' - 'a'},
    {BSP_INPUT_SCANCODE_R, SC_A + 'r' - 'a'},
    {BSP_INPUT_SCANCODE_S, SC_A + 's' - 'a'},
    {BSP_INPUT_SCANCODE_T, SC_A + 't' - 'a'},
    {BSP_INPUT_SCANCODE_U, SC_A + 'u' - 'a'},
    {BSP_INPUT_SCANCODE_V, SC_A + 'v' - 'a'},
    {BSP_INPUT_SCANCODE_W, SC_A + 'w' - 'a'},
    {BSP_INPUT_SCANCODE_X, SC_A + 'x' - 'a'},
    {BSP_INPUT_SCANCODE_Y, SC_A + 'y' - 'a'},
    {BSP_INPUT_SCANCODE_Z, SC_A + 'z' - 'a'},
    // With --cheats only: F9 makes the squad invincible, F10 ends the phase.
    {BSP_INPUT_SCANCODE_F5, SC_F9},
    {BSP_INPUT_SCANCODE_F6, SC_F10},
    {BSP_INPUT_SCANCODE_F9, SC_F9},
    {BSP_INPUT_SCANCODE_F10, SC_F10},
};

// The game's event queue

#define QUEUE_SIZE 128
static ofp_event_t queue[QUEUE_SIZE];
static int         queue_head, queue_count;

static void push(ofp_event_type_t type, uint32_t code, int dx, int dy)
{
    if (queue_count == QUEUE_SIZE) {
        return;
    }
    ofp_event_t* ev = &queue[(queue_head + queue_count) % QUEUE_SIZE];
    ev->type        = type;
    ev->code        = code;
    ev->dx          = dx;
    ev->dy          = dy;
    queue_count++;
}

// The pointer and its buttons, from a USB mouse and from the badge's keys.

static uint8_t usb_buttons, key_buttons;  // bit 0 left, 1 right

static void push_button(int b, bool pressed)
{
    static const uint8_t number[2] = {1, 3};
    push(pressed ? OFP_BUTTON_DOWN : OFP_BUTTON_UP, number[b], 0, 0);
}

static void key_button(int b, bool pressed)
{
    if (((key_buttons >> b) & 1) == pressed) {
        return;
    }
    key_buttons = (uint8_t)(pressed ? (key_buttons | (1 << b)) : (key_buttons & ~(1 << b)));
    // One button from two places: down while either is.
    if (((usb_buttons >> b) & 1) == 0) {
        push_button(b, pressed);
    }
}

static void poll_mouse(void)
{
    // The game's screen is 320 pixels wide: half a pixel for each count.
    static int rest_x, rest_y;
    int        dx, dy, wheel;
    uint8_t    now, changed;
    if (!usb_mouse_poll(&dx, &dy, &wheel, &now, &changed)) {
        return;
    }
    rest_x += dx;
    rest_y += dy;
    dx      = rest_x / 2;
    dy      = rest_y / 2;
    rest_x -= dx * 2;
    rest_y -= dy * 2;
    if (dx != 0 || dy != 0) {
        push(OFP_MOVE, 0, dx, dy);
    }
    for (int b = 0; b < 2; b++) {
        const bool was = (usb_buttons >> b) & 1, is = (now >> b) & 1;
        if ((key_buttons >> b) & 1) {
            continue;
        }
        if (was != is) {
            push_button(b, is);
        } else if ((changed >> b) & 1) {
            // Down and up again (or up and down) since the last report.
            push_button(b, !is);
            push_button(b, is);
        }
    }
    usb_buttons = now & 3;
}

static bool    arrow_down[4];  // left, right, up, down
static int64_t arrow_since;
static int64_t last_move;

// Move the pointer for the arrows that are down: slow at first, for a small
// target, and up to 500 pixels a second after a second and a half.
static void move_pointer(void)
{
    if (!(arrow_down[0] || arrow_down[1] || arrow_down[2] || arrow_down[3])) {
        return;
    }
    const int64_t now     = esp_timer_get_time();
    int           elapsed = (int)((now - last_move) / 1000);
    if (elapsed < 16) {
        return;
    }
    if (elapsed > 100) {
        elapsed = 16;  // the game was loading
    }
    last_move              = now;
    const int64_t held     = now - arrow_since;
    const int     per_16ms = held < 250000 ? 1 : (held < 700000 ? 3 : (held < 1500000 ? 5 : 8));
    const int     step     = (per_16ms * elapsed + 8) / 16;
    const int     dx       = (arrow_down[1] ? step : 0) - (arrow_down[0] ? step : 0);
    const int     dy       = (arrow_down[3] ? step : 0) - (arrow_down[2] ? step : 0);
    if (dx != 0 || dy != 0) {
        push(OFP_MOVE, 0, dx, dy);
    }
}

static void handle_arrow(int which, bool pressed)
{
    if (pressed && !(arrow_down[0] || arrow_down[1] || arrow_down[2] || arrow_down[3])) {
        arrow_since = esp_timer_get_time();
        last_move   = arrow_since;
        // The first step at once: a tap can be over before move_pointer().
        push(OFP_MOVE, 0, which == 0 ? -1 : (which == 1 ? 1 : 0), which == 2 ? -1 : (which == 3 ? 1 : 0));
    }
    arrow_down[which] = pressed;
}

static void handle_scancode(uint32_t code)
{
    const bool pressed = (code & BSP_INPUT_SCANCODE_RELEASE_MODIFIER) == 0;
    code &= ~(uint32_t)BSP_INPUT_SCANCODE_RELEASE_MODIFIER;
    switch (code) {
        case BSP_INPUT_SCANCODE_SPACE: return;  // the space keys come as navigation events
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_LEFT: handle_arrow(0, pressed); return;
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_RIGHT: handle_arrow(1, pressed); return;
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_UP: handle_arrow(2, pressed); return;
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_DOWN: handle_arrow(3, pressed); return;
        default: break;
    }
    for (size_t i = 0; i < sizeof(key_map) / sizeof(key_map[0]); i++) {
        if (key_map[i].pc == code) {
            push(pressed ? OFP_KEY_DOWN : OFP_KEY_UP, key_map[i].key, 0, 0);
            return;
        }
    }
}

static void handle_navigation(const bsp_input_event_args_navigation_t* nav)
{
    switch (nav->key) {
        case BSP_INPUT_NAVIGATION_KEY_SPACE_L: key_button(0, nav->state); break;
        case BSP_INPUT_NAVIGATION_KEY_SPACE_R: key_button(1, nav->state); break;
        case BSP_INPUT_NAVIGATION_KEY_SPACE_M: push(nav->state ? OFP_KEY_DOWN : OFP_KEY_UP, SC_SPACE, 0, 0); break;
        case BSP_INPUT_NAVIGATION_KEY_VOLUME_UP:
        case BSP_INPUT_NAVIGATION_KEY_VOLUME_DOWN:
            if (nav->state) {
                tpk_audio_set_volume(tpk_audio_get_volume() + (nav->key == BSP_INPUT_NAVIGATION_KEY_VOLUME_UP ? 5 : -5));
            }
            break;
        default: break;
    }
}

// The BSP's input queue has 32 places, and what does not fit is lost. A
// task takes the events from it at once into a queue with more room.
static QueueHandle_t bsp_queue, game_queue;
static TaskHandle_t  drain_handle;

static bool wanted(const bsp_input_event_t* event)
{
    switch (event->type) {
        case INPUT_EVENT_TYPE_SCANCODE: return true;
        case INPUT_EVENT_TYPE_NAVIGATION:
            switch (event->args_navigation.key) {
                case BSP_INPUT_NAVIGATION_KEY_SPACE_L:
                case BSP_INPUT_NAVIGATION_KEY_SPACE_M:
                case BSP_INPUT_NAVIGATION_KEY_SPACE_R:
                case BSP_INPUT_NAVIGATION_KEY_VOLUME_UP:
                case BSP_INPUT_NAVIGATION_KEY_VOLUME_DOWN: return true;
                default: return false;
            }
        default: return false;
    }
}

static bool power_pressed(const bsp_input_event_t* event)
{
    return event->type == INPUT_EVENT_TYPE_ACTION && event->args_action.type == BSP_INPUT_ACTION_TYPE_POWER_BUTTON &&
           event->args_action.state;
}

static void drain_task(void* arg)
{
    (void)arg;
    bsp_input_event_t event;
    for (;;) {
        if (xQueueReceive(bsp_queue, &event, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        // Here and not in ofp_poll(): a game that loads or hangs does not
        // get there.
        if (power_pressed(&event)) {
            of_tanmatsu_leave();
        } else if (wanted(&event)) {
            xQueueSend(game_queue, &event, 0);
        }
    }
}

void of_input_start(void)
{
    if (game_queue != NULL) {
        return;
    }
    if (bsp_input_get_queue(&bsp_queue) != ESP_OK || bsp_queue == NULL) {
        return;
    }
    game_queue = xQueueCreate(256, sizeof(bsp_input_event_t));
    if (game_queue == NULL ||
        xTaskCreatePinnedToCore(drain_task, "of-input", 3072, NULL, 6, &drain_handle, 1) != pdPASS) {
        ESP_LOGE("of-input", "Could not start the input task");
    }
}

void of_input_stop(void)
{
    if (drain_handle != NULL && drain_handle != xTaskGetCurrentTaskHandle()) {
        vTaskDelete(drain_handle);
        drain_handle = NULL;
    }
}

static void pump(void)
{
    tpk_crashlog_progress();
    of_input_start();
    bsp_input_event_t event;
    while (game_queue != NULL && queue_count < QUEUE_SIZE - 4 && xQueueReceive(game_queue, &event, 0) == pdTRUE) {
        switch (event.type) {
            case INPUT_EVENT_TYPE_SCANCODE: handle_scancode(event.args_scancode.scancode); break;
            case INPUT_EVENT_TYPE_NAVIGATION: handle_navigation(&event.args_navigation); break;
            default: break;
        }
    }
    if (queue_count < QUEUE_SIZE - 16) {
        poll_mouse();
    }
    move_pointer();
}

bool of_input_poll(ofp_event_t* ev)
{
    if (queue_count == 0) {
        pump();
    }
    if (queue_count == 0) {
        return false;
    }
    *ev        = queue[queue_head];
    queue_head = (queue_head + 1) % QUEUE_SIZE;
    queue_count--;
    return true;
}

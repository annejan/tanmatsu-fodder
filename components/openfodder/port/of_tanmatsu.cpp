// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The badge below of_platform.h, and OpenFodder's start and end. After
// tanmatsu-syndicate's port/fs_tanmatsu.cpp.

#include "of_tanmatsu.h"

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <iostream>
#include <streambuf>
#include <string>
#include <vector>

#include <sys/stat.h>

extern "C" {
#include "badge_hid_host.h"  // has no C++ guard
}
#include "bsp/device.h"
#include "bsp/power.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "esp_pthread.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include "tpk_audio.h"
#include "tpk_crashlog.h"
#include "tpk_display.h"
#include "tpk_profiler.h"
#include "tpk_sdlog.h"

#include "of_input.h"
#include "esp_system.h"
#include "of_platform.h"
#include "of_script.h"
#include "usb_mouse.h"

// The engine, for the heartbeat's count of its 50 Hz "interrupts".
#include "stdafx.hpp"

static_assert(TPK_AUDIO_SAMPLE_RATE == OFP_AUDIO_RATE);

int openfodder_main(int argc, char* argv[]);

namespace {

const char TAG[] = "fodder";

// Both in PSRAM. The engine's two threads: its main loop, and the 50 Hz
// "interrupt" that draws the map and the sprites.
const uint32_t kGameStack      = 512 * 1024;
const uint32_t kInterruptStack = 256 * 1024;
const int      kStartVolume    = 100;  // the scale is in decibels: 60 is hardly heard
// How long the game gets to stop after the power button.
const uint32_t kLeaveTimeoutMs = 3000;

of_fatal_fn       showError;
TaskHandle_t      gameHandle, leaveHandle;
std::atomic<bool> quitAsked {false};
char              errorText[320];

uint16_t* pictures[3];  // one on its way to the panel, one waiting, one to draw into
int       pictureNumber;
bool      displayReady;
bool      squarePixels;
uint32_t  endAtMs;  // --port-seconds: leave by itself, for a run with nobody there

// script.txt: input, kept pictures and the end of a run with nobody there.
// In every build, so that the release build can be tested as it is. A run
// with a script also keeps a record on the card (kTestFile): the release
// build has no log.
OfScript                script;
bool                    scripted, shotAsked, endAsked;
int                     shots;
std::deque<ofp_event_t> scriptEvents;
const char* const       kTestFile = OF_GAME_DIR "/fodder-test.txt";

void testLine(const char* format, ...) {
    if (!scripted) {
        return;
    }
    FILE* f = fopen(kTestFile, "a");
    if (f == nullptr) {
        return;
    }
    va_list args;
    va_start(args, format);
    vfprintf(f, format, args);
    va_end(args);
    fputc('\n', f);
    fclose(f);
}

[[noreturn]] void quitToLauncher() {
    // The game that ends and the power button can both get here.
    static std::atomic_flag quitting = ATOMIC_FLAG_INIT;
    if (quitting.test_and_set()) {
        for (;;) {
            vTaskDelay(portMAX_DELAY);
        }
    }
    tpk_crashlog_pause(true);
    ESP_LOGI(TAG, "Quitting to the launcher");
    testLine("%u ms: quitting to the launcher", (unsigned)ofp_ticks_ms());
#ifndef OF_RELEASE
    tpk_profiler_stop(OF_GAME_DIR "/fodder-profile.bin");
#endif
    // Nothing may keep running that could hold the badge on a blank screen:
    // the sound, the last picture, USB.
    tpk_audio_stop();
    if (displayReady) {
        tpk_display_present_wait_ms(500);
    }
    of_input_stop();
    if (badge_hid_deinit() == ESP_OK) {
        bsp_power_set_usb_host_boost_enabled(false);
    }
    tpk_sdlog_flush();
    tpk_sdlog_stop();
    bsp_device_restart_to_launcher();
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}

// An error that ends the game: on the screen.
[[noreturn]] void fail(const char* text) {
    ESP_LOGE(TAG, "%s", text);
    strlcpy(errorText, text, sizeof(errorText));
    tpk_crashlog_pause(true);
    tpk_audio_stop();
    if (displayReady) {
        tpk_display_present_wait_ms(500);
    }
    of_input_stop();
    if (scripted) {
        testLine("%u ms: error: %s", (unsigned)ofp_ticks_ms(), text);
        quitToLauncher();  // nobody is there to press a key
    }
    if (showError != nullptr && endAtMs == 0) {
        showError(errorText);  // waits for a key and starts the launcher
    }
    quitToLauncher();
}

// A failed allocation is logged at once, at most 5 lines a second.
void allocFailed(size_t size, uint32_t caps, const char* function) {
    static int64_t windowUs;
    static int     lines;
    const int64_t  now = esp_timer_get_time();
    if (now - windowUs > 1000000) {
        windowUs = now;
        lines    = 0;
    }
    if (++lines <= 5) {
        ESP_LOGW(TAG, "Allocation of %u bytes (caps 0x%x) failed in %s; internal %u free, PSRAM %u free", (unsigned)size,
                 (unsigned)caps, function ? function : "?", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    }
}

// The engine writes to std::cout and std::cerr: a line of it is a log line.
class LogBuf : public std::streambuf {
    std::string line;

  protected:
    int overflow(int c) override {
        if (c == '\n' || line.size() >= 200) {
            if (!line.empty()) {
                ESP_LOGI("engine", "%s", line.c_str());
            }
            line.clear();
        }
        if (c != '\n' && c != EOF && c != '\r') {
            line.push_back((char)c);
        }
        return c;
    }
    int sync() override {
        return 0;
    }
};
LogBuf logBuf;

// One option on each line of args.txt, as on OpenFodder's command line
// (--skipintro, --cheats, --columns, 25 ...), and the port's own:
//   --port-seconds N   leave after N seconds
//   --port-square      square pixels: a wider picture than the 4:3 monitor's
std::vector<std::string> readArgs() {
    std::vector<std::string> args {"openfodder"};
    FILE*                    f = fopen(OF_GAME_DIR "/args.txt", "r");
    if (f == nullptr) {
        return args;
    }
    char line[200];
    while (fgets(line, sizeof(line), f) != nullptr) {
        std::string s(line);
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) {
            s.pop_back();
        }
        if (s.empty() || s[0] == '#') {
            continue;
        }
        if (s == "--port-square") {
            squarePixels = true;
        } else if (s.rfind("--port-seconds", 0) == 0) {
            endAtMs = (uint32_t)(atof(s.c_str() + 14) * 1000);
        } else {
            args.push_back(s);
        }
    }
    fclose(f);
    return args;
}

void gameTask(void*) {
    ESP_LOGI(TAG, "Starting OpenFodder");
    tpk_sdlog_flush();

    pictures[0] = tpk_display_alloc_buffer(OFP_MAX_W, OFP_MAX_H);
    pictures[1] = tpk_display_alloc_buffer(OFP_MAX_W, OFP_MAX_H);
    pictures[2] = tpk_display_alloc_buffer(OFP_MAX_W, OFP_MAX_H);
    if (pictures[0] == nullptr || pictures[1] == nullptr || pictures[2] == nullptr || tpk_display_init(OFP_MAX_W, OFP_MAX_H) != ESP_OK) {
        fail("Could not start the display.");
    }
    displayReady = true;

    std::cout.rdbuf(&logBuf);
    std::cerr.rdbuf(&logBuf);
    srand(esp_random());

    // The engine starts its "interrupt" with std::thread.
    esp_pthread_cfg_t cfg = esp_pthread_get_default_config();
    cfg.stack_size        = kInterruptStack;
    cfg.stack_alloc_caps  = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
    cfg.prio              = 5;
    cfg.pin_to_core       = 1;
    cfg.thread_name       = "of-interrupt";
    esp_pthread_set_cfg(&cfg);

    std::vector<std::string> args = readArgs();
    std::vector<char*>       argv;
    for (std::string& a : args) {
        ESP_LOGI(TAG, "argument: %s", a.c_str());
        argv.push_back(a.data());
    }

    errorText[0] = '\0';
    int res      = 1;
    try {
        res = openfodder_main(static_cast<int>(argv.size()), argv.data());
    } catch (const std::exception& e) {
        strlcpy(errorText, e.what(), sizeof(errorText));
    } catch (...) {
        strlcpy(errorText, "Unknown error", sizeof(errorText));
    }
    ESP_LOGI(TAG, "The game ended (%d)", res);
    testLine("%u ms: the game ended by itself (%d)", (unsigned)ofp_ticks_ms(), res);
    if (errorText[0] != '\0') {
        const std::string text = std::string("OpenFodder stopped:\n") + errorText;
        fail(text.c_str());
    }
    quitToLauncher();
}

// Every few seconds: the frame rate and where the port's time goes, the
// engine's 50 Hz ticks, how idle each core was, free memory. Free sizes
// only: walking the heap for the largest block made the panel blink in
// tanmatsu-fallout.
void heartbeatTask(void*) {
    int64_t  lastUs   = esp_timer_get_time();
    int16_t  lastTick = 0;
    uint32_t lastIdle[2] = {0, 0}, lastTotal = 0;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(4000));
        const int64_t now  = esp_timer_get_time();
        const float   secs = (float)(now - lastUs) / 1e6f;
        lastUs             = now;
        ofp_stats_t s;
        ofp_take_stats(&s);
        const float frames = s.frames > 0 ? (float)s.frames : 1.0f;
        int16_t     tick   = lastTick;
        if (g_Fodder) {
            tick = g_Fodder->mInterruptTick;
        }
        const int ticks = (int16_t)(tick - lastTick);
        lastTick        = tick;
        float idle[2]   = {-1, -1};
#if CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS
        const uint32_t total = (uint32_t)portGET_RUN_TIME_COUNTER_VALUE();
        for (int c = 0; c < 2; c++) {
            const uint32_t v = ulTaskGetIdleRunTimeCounterForCore(c);
            idle[c]          = total != lastTotal ? 100.0f * (float)(v - lastIdle[c]) / (float)(total - lastTotal) : -1;
            lastIdle[c]      = v;
        }
        lastTotal = total;
#endif
        tpk_display_stats_t d;
        tpk_display_get_stats(&d);
        ESP_LOGI(TAG,
                 "alive: %.1f fps (%.1f engine ticks/s); a frame: convert %.2f ms, present %.2f ms, paced %.2f ms; "
                 "sound %.2f ms a second, %u voices; idle core0 %.0f%% core1 %.0f%%; shown %u, replaced %u; "
                 "internal %u, PSRAM %u free, stack %u left",
                 (float)s.frames / secs, (float)ticks / secs, (float)s.convert_us / 1000.0f / frames,
                 (float)s.present_us / 1000.0f / frames, (float)s.pace_us / 1000.0f / frames,
                 (float)s.mix_us / 1000.0f / secs, (unsigned)s.voices, idle[0], idle[1], (unsigned)d.presented,
                 (unsigned)d.replaced, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                 gameHandle ? (unsigned)uxTaskGetStackHighWaterMark(gameHandle) : 0u);
        tpk_sdlog_sync();
        testLine("%u ms: %.1f fps, %.1f ticks/s, sound %.1f ms/s, %u voices, idle %.0f%% %.0f%%, internal %u free "
                 "(least %u), PSRAM %u free (least %u), game stack %u left",
                 (unsigned)ofp_ticks_ms(), (float)s.frames / secs, (float)ticks / secs,
                 (float)s.mix_us / 1000.0f / secs, (unsigned)s.voices, idle[0], idle[1],
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                 (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM),
                 gameHandle ? (unsigned)uxTaskGetStackHighWaterMark(gameHandle) : 0u);
    }
}

// The power button. The game gets a quit request and ends. A game that loads
// or hangs does not: a second press, or some seconds, and this task ends it.
void leaveTask(void*) {
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(kLeaveTimeoutMs));
    ESP_LOGW(TAG, "The game did not stop by itself");
    quitToLauncher();
}

}  // namespace

extern "C" {

void of_tanmatsu_leave(void) {
    if (leaveHandle != nullptr) {
        xTaskNotifyGive(leaveHandle);
        return;
    }
    ESP_LOGI(TAG, "Power button: leaving");
    quitAsked = true;
    // 8 KB: the quit flushes files and stops USB on this stack.
    if (xTaskCreatePinnedToCore(leaveTask, "of-leave", 8192, nullptr, 7, &leaveHandle, 1) != pdPASS) {
        leaveHandle = nullptr;
    }
}

void of_tanmatsu_start(of_fatal_fn fatal) {
    showError = fatal;
#if CONFIG_PM_ENABLE
    // The sdkconfig turns on frequency scaling. The game wants full speed.
    static esp_pm_lock_handle_t pmLock;
    if (esp_pm_lock_create(ESP_PM_CPU_FREQ_MAX, 0, "fodder", &pmLock) == ESP_OK) {
        esp_pm_lock_acquire(pmLock);
    }
#endif
    heap_caps_register_failed_alloc_callback(allocFailed);
    // The engine looks for every release it knows, in upper and lower case.
    esp_log_level_set("scandir", ESP_LOG_NONE);
    usb_mouse_start();
    of_input_start();
    scripted = script.load(OF_GAME_DIR "/script.txt");
    if (scripted) {
        ESP_LOGW(TAG, "Input from " OF_GAME_DIR "/script.txt");
        testLine("start: built %s, %s build, reset reason %d, internal %u free, PSRAM %u free", __DATE__ " " __TIME__,
#ifdef OF_RELEASE
                 "release",
#else
                 "debug",
#endif
                 (int)esp_reset_reason(), (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    }

    if (xTaskCreatePinnedToCoreWithCaps(gameTask, "of-game", kGameStack, nullptr, 5, &gameHandle, 0,
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        fail("Not enough memory to start the game.");
    }
#ifdef OF_RELEASE
    if (scripted)
#endif
    {
        xTaskCreatePinnedToCore(heartbeatTask, "of-heartbeat", 8192, nullptr, 2, nullptr, 1);
    }
#ifndef OF_RELEASE
    // The last minute before the quit, for port-kit/tools/profile_report.py.
    tpk_profiler_start(gameHandle, 0);
#endif
    tpk_crashlog_watch();
}

// of_platform.h

uint16_t* ofp_picture(void) {
    uint16_t* p = pictures[pictureNumber];
    while (tpk_display_picture_busy(p)) {
        vTaskDelay(1);
    }
    return p;
}

void ofp_present(const uint16_t* picture, int w, int h) {
    // A 320x200 picture was made for a 4:3 monitor: pixels 1.2 times as tall
    // as wide. So was 320x225 (the Amiga's PAL screen).
    float aspect = 1.0f;
    if (!squarePixels) {
        if (w * 200 == h * 320) {
            aspect = 1.2f;
        } else if (w * 225 == h * 320) {
            aspect = 1.0667f;
        }
    }
    tpk_display_set_pixel_aspect(aspect);
    tpk_display_present_async_sized(picture, (size_t)w, (size_t)h, (size_t)w);
    // No wait here: the engine holds its picture lock, and its 50 Hz tick
    // waits for that. Of three pictures one is always free: a picture that
    // still waits is replaced by this one.
    for (int i = 1; i <= 2; i++) {
        const int next = (pictureNumber + i) % 3;
        if (!tpk_display_picture_busy(pictures[next])) {
            pictureNumber = next;
            break;
        }
    }
    if (shotAsked) {
        shotAsked = false;
        char name[80];
        snprintf(name, sizeof(name), OF_GAME_DIR "/shot%03d.ppm", shots++);
        // Not inside the log call: the release build has no log, and the
        // arguments of a log call that is compiled out are never computed.
        const bool written = of_write_ppm(name, picture, w, h);
        ESP_LOGI(TAG, "script: %s, %dx%d%s", name, w, h, written ? "" : " (not written)");
        testLine("%u ms: %s%s", (unsigned)ofp_ticks_ms(), name, written ? "" : " (not written)");
    }
    if (endAsked) {
        ESP_LOGI(TAG, "script: the end");
        testLine("%u ms: the script's end", (unsigned)ofp_ticks_ms());
        quitToLauncher();
    }
    if (endAtMs != 0 && ofp_ticks_ms() >= endAtMs) {
        ESP_LOGI(TAG, "port: the end (--port-seconds)");
        quitToLauncher();
    }
}

uint32_t ofp_ticks_ms(void) {
    return (uint32_t)(esp_timer_get_time() / 1000);
}

uint32_t ofp_micros(void) {
    return (uint32_t)esp_timer_get_time();
}

void ofp_delay_ms(uint32_t ms) {
    vTaskDelay(pdMS_TO_TICKS(ms));
}

bool ofp_poll(ofp_event_t* ev) {
    if (quitAsked.exchange(false)) {
        *ev = {OFP_QUIT, 0, 0, 0};
        return true;
    }
    if (scripted) {
        script.run(ofp_ticks_ms(), scriptEvents, shotAsked, endAsked);
        if (!scriptEvents.empty()) {
            *ev = scriptEvents.front();
            scriptEvents.pop_front();
            return true;
        }
    }
    return of_input_poll(ev);
}

bool ofp_audio_start(ofp_audio_fill_t fill) {
    tpk_audio_set_volume(kStartVolume);
    return tpk_audio_start(fill) == ESP_OK;
}

void ofp_audio_stop(void) {
    tpk_audio_stop();
}

void ofp_log(const char* format, ...) {
    char    line[200];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    ESP_LOGI("port", "%s", line);
}

// The engine looks for Data, Campaigns and Saves in the working folder.
char* __wrap_getcwd(char* buf, size_t size) {
    if (buf == nullptr || size < sizeof(OF_GAME_DIR)) {
        return nullptr;
    }
    strcpy(buf, OF_GAME_DIR);
    return buf;
}

// exit() from anywhere in the engine goes back to the launcher.
void __wrap_exit(int status) {
    ESP_LOGI(TAG, "exit(%d)", status);
    quitToLauncher();
}

}  // extern "C"

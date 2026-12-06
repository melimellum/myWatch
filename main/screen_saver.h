#pragma once

#include <stdint.h>
#include "lvgl.h"

// Who can ask the screen to stay on.
enum class KeepAwakeSource : uint8_t
{
    Flashlight,
    Stopwatch,
    Timer,
    Alarm
};

// Creates the touch shield and the inactivity timer.
// Call once at startup, after the display is started, while holding the
// display lock.
void screenSaverInit();

// A source asks to keep the screen on (keep = true) or lets it dim again
// (keep = false). Call it only from an LVGL callback or while holding the
// display lock.
void screenSaverKeepAwake(KeepAwakeSource source, bool keep);

// Wakes the screen immediately (for example, from a future "raise to wake"
// feature). Same calling rules as above.
void screenSaverWake();
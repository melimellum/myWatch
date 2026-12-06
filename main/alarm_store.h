#pragma once

#include <stdint.h>
#include "rtc.h"

// Number of alarms.
constexpr int ALARM_COUNT = 5;

struct Alarm
{
    uint8_t hour;      // 0..23
    uint8_t minute;    // 0..59
    bool    enabled;   // true: the alarm rings every day at hour:minute
    bool    sound;     // true: the buzzer beeps, false: only the screen lights up
};

// Loads the alarms from flash (or sets defaults). Call once at startup,
// before the clock task starts.
void alarmsInit();

// Returns a copy of an alarm (index 0..ALARM_COUNT-1).
Alarm alarmGet(int index);

// Changes an alarm and saves all alarms to flash.
void alarmSet(int index, const Alarm &alarm);

// Call with the current time. Returns the index of an alarm that must ring
// right now, or -1. It reports each minute only once.
int alarmsCheck(const RTC_Time *now);
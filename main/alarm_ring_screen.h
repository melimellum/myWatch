// alarm_ring_screen.h
#pragma once

#include "lvgl.h"

// Creates the "alarm is ringing" screen and returns it (does not show it)
lv_obj_t *createAlarmRingScreen();

// Starts the alarm: lights up the screen, shows the ring screen and, if the
// alarm has sound on, beeps three times. Call it only from an LVGL callback
// or while holding the display lock.
void alarmRingTrigger(int alarmIndex);
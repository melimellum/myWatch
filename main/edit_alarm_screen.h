// edit_alarm_screen.h
#pragma once

#include "lvgl.h"

// Creates the alarm editor screen and returns it (does not show it)
lv_obj_t *createEditAlarmScreen();

// Chooses which alarm (0..ALARM_COUNT-1) the editor will edit. Call it before
// navigating to the editor.
void editAlarmSelect(int index);
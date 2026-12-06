#pragma once

#include <stdint.h>
#include "lvgl.h"

// Shared helpers for the screens that edit the time and the date.

// ---- Colors (format 0xRRGGBB) ----
constexpr uint32_t EDIT_COLOR_BACKGROUND = 0x000000;   // black
constexpr uint32_t EDIT_COLOR_TEXT       = 0x969696;   // light grey
constexpr uint32_t EDIT_COLOR_DIM        = 0x505050;   // dark grey
constexpr uint32_t EDIT_COLOR_ACCENT     = 0x00897B;   // teal
constexpr uint32_t EDIT_COLOR_ERROR      = 0xB23B3B;   // red

// ---- Year range of the year roller ----
// The RTC stores two digits, so the real limit is 2000..2099.
constexpr int EDIT_YEAR_MIN = 2025;
constexpr int EDIT_YEAR_MAX = 2099;

// ---- Date helpers ----
int  clampValue(int value, int minValue, int maxValue);
int  daysInMonth(int year, int month);                 // month: 1..12
int  weekdayFromDate(int year, int month, int day);    // 0 = sunday ... 6 = saturday

// ---- Roller helpers ----
// Creates a roller with the numbers minValue..maxValue.
//   digits   - 2 or 4: how many digits each number is shown with
//   width    - roller width in pixels
//   infinite - true: after the last value comes the first one again
lv_obj_t *createNumberRoller(lv_obj_t *parent, int minValue, int maxValue,
                             int digits, int width, bool infinite);
void setRollerValue(lv_obj_t *roller, int value, int minValue);
int  getRollerValue(lv_obj_t *roller, int minValue);

// Creates an invisible container whose children are placed in a row
// (vertical = false) or in a column (vertical = true), centered.
lv_obj_t *createContainer(lv_obj_t *parent, bool vertical, int gap);

// ---- Button helpers ----
// Creates a round "pill" button with a caption. The caption label is returned
// through outLabel, so its text can be changed later with setPillLook().
lv_obj_t *createPillButton(lv_obj_t *parent, int width, int height,
                           lv_event_cb_t onClick, lv_obj_t **outLabel);

// Changes the caption and its color (the border follows the color).
void setPillLook(lv_obj_t *button, lv_obj_t *label, const char *text, uint32_t color);
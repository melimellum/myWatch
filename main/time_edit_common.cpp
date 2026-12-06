// time_edit_common.cpp
//
// Shared helpers for the screens that edit the time and the date:
// date calculations, rollers, containers and the "set" button.

#include "time_edit_common.h"

#include <stdio.h>

// Custom font generated with the LVGL font converter. It is compiled as C
// code, so it must be declared with C linkage (extern "C").
extern "C" {
    extern const lv_font_t science_gothic_18;
}

// ---- Date helpers ----

int clampValue(int value, int minValue, int maxValue)
{
    if (value < minValue) return minValue;
    if (value > maxValue) return maxValue;
    return value;
}

static bool isLeapYear(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

// Number of days in the given month (month: 1..12).
int daysInMonth(int year, int month)
{
    static const int DAYS[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

    if (month == 2 && isLeapYear(year))
    {
        return 29;
    }

    return DAYS[month - 1];
}

// Day of the week for a date: 0 = sunday, 1 = monday, ... 6 = saturday.
// This matches the weekday numbers used by the clock screen.
// (Sakamoto's method; the table holds the month offsets.)
int weekdayFromDate(int year, int month, int day)
{
    static const int OFFSET[] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };

    if (month < 3)
    {
        year -= 1;   // January and February count as months of the previous year
    }

    return (year + year / 4 - year / 100 + year / 400 + OFFSET[month - 1] + day) % 7;
}

// ---- Roller helpers ----

lv_obj_t *createNumberRoller(lv_obj_t *parent, int minValue, int maxValue,
                             int digits, int width, bool infinite)
{
    // Build the option text: one value per line, for example "00\n01\n...\n23".
    // The buffer is large enough for the longest list (the years: 75 values
    // of 4 digits plus a separator).
    char options[400];
    int  pos = 0;

    for (int value = minValue; value <= maxValue; ++value)
    {
        bool last = (value == maxValue);

        if (digits == 4)
        {
            pos += snprintf(options + pos, sizeof(options) - pos,
                            last ? "%04d" : "%04d\n", value);
        }
        else
        {
            pos += snprintf(options + pos, sizeof(options) - pos,
                            last ? "%02d" : "%02d\n", value);
        }
    }

    lv_obj_t *roller = lv_roller_create(parent);

    lv_roller_set_options(roller, options,
                          infinite ? LV_ROLLER_MODE_INFINITE : LV_ROLLER_MODE_NORMAL);
    lv_roller_set_visible_row_count(roller, 3);
    lv_obj_set_width(roller, width);

    // A roller has two parts, and each part has its own style:
    //   LV_PART_MAIN     - the whole widget, including the values that are not selected
    //   LV_PART_SELECTED - the highlighted value in the middle
    lv_obj_set_style_bg_opa(roller, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(roller, 0, 0);
    lv_obj_set_style_text_line_space(roller, 6, 0);   // extra space between the rows

    lv_obj_set_style_text_font(roller, &science_gothic_18, LV_PART_MAIN);
    lv_obj_set_style_text_color(roller, lv_color_hex(EDIT_COLOR_DIM), LV_PART_MAIN);

    lv_obj_set_style_text_font(roller, &science_gothic_18, LV_PART_SELECTED);
    lv_obj_set_style_text_color(roller, lv_color_hex(EDIT_COLOR_ACCENT), LV_PART_SELECTED);
    lv_obj_set_style_bg_opa(roller, LV_OPA_TRANSP, LV_PART_SELECTED);   // remove the default highlight fill

    return roller;
}

// Selects a value in a roller. The roller holds the values minValue..maxValue
// as lines of text, so the selected line number is (value - minValue).
void setRollerValue(lv_obj_t *roller, int value, int minValue)
{
    lv_roller_set_selected(roller, static_cast<uint32_t>(value - minValue), LV_ANIM_OFF);
}

int getRollerValue(lv_obj_t *roller, int minValue)
{
    return static_cast<int>(lv_roller_get_selected(roller)) + minValue;
}

lv_obj_t *createContainer(lv_obj_t *parent, bool vertical, int gap)
{
    lv_obj_t *box = lv_obj_create(parent);

    lv_obj_set_size(box, LV_SIZE_CONTENT, LV_SIZE_CONTENT);

    // Make the container invisible: no background, no border, no padding.
    lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_set_style_pad_row(box, gap, 0);
    lv_obj_set_style_pad_column(box, gap, 0);

    // Disable scrolling, so no scrollbars appear.
    lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_set_flex_flow(box, vertical ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(box,
        LV_FLEX_ALIGN_CENTER,
        LV_FLEX_ALIGN_CENTER,
        LV_FLEX_ALIGN_CENTER);

    return box;
}

// ---- Button helpers ----

lv_obj_t *createPillButton(lv_obj_t *parent, int width, int height,
                           lv_event_cb_t onClick, lv_obj_t **outLabel)
{
    lv_obj_t *button = lv_button_create(parent);

    lv_obj_set_size(button, width, height);

    // Style: a pill shape with a colored border and no fill.
    lv_obj_set_style_radius(button, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(button, 2, 0);
    lv_obj_set_style_shadow_width(button, 0, 0);

    // Pressed look: do not grow the button (the default theme does), show a
    // faint teal fill instead.
    lv_obj_set_style_transform_width(button, 0, LV_STATE_PRESSED);
    lv_obj_set_style_transform_height(button, 0, LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(button, lv_color_hex(EDIT_COLOR_ACCENT), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(button, LV_OPA_20, LV_STATE_PRESSED);

    lv_obj_t *label = lv_label_create(button);
    lv_obj_set_style_text_font(label, &science_gothic_18, 0);
    lv_obj_center(label);

    lv_obj_add_event_cb(button, onClick, LV_EVENT_CLICKED, nullptr);

    if (outLabel != nullptr)
    {
        *outLabel = label;
    }

    return button;
}

void setPillLook(lv_obj_t *button, lv_obj_t *label, const char *text, uint32_t color)
{
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_border_color(button, lv_color_hex(color), 0);
}
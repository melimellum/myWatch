// edit_date_screen.cpp
//
// The "Edit date" screen: three rollers (day, month, year) and a "set" button.
//
// Tapping "set" writes the chosen date into the RTC. The time is kept as it
// is, and the weekday is calculated from the date (the RTC chip does not
// calculate it). After a successful save the screen returns to the list.
// Swiping right goes back without saving.

#include "edit_date_screen.h"

#include "esp_log.h"
#include "navigation.h"         // navigateTo() and ScreenId
#include "rtc.h"                // RTC_Time, readRTC(), setRTC()
#include "time_edit_common.h"   // rollers, buttons, colors, date helpers

// Everything in an anonymous namespace is private to this file.
namespace
{
    const char *TAG = "EDIT_DATE";

    constexpr int BUTTON_WIDTH    = 140;
    constexpr int BUTTON_HEIGHT   = 44;
    constexpr int BUTTON_OFFSET_Y = -34;   // distance of the button from the bottom edge

    // Widgets. They stay nullptr until createEditDateScreen() has been called.
    lv_obj_t *dayRoller   = nullptr;
    lv_obj_t *monthRoller = nullptr;
    lv_obj_t *yearRoller  = nullptr;
    lv_obj_t *setButton   = nullptr;
    lv_obj_t *setLabel    = nullptr;   // the caption inside the button

    // Shows "error" on the button. It becomes "set" again the next time the
    // screen appears.
    void showError()
    {
        setPillLook(setButton, setLabel, "error", EDIT_COLOR_ERROR);
    }

    // Called by LVGL when this screen starts to appear: put the rollers on the
    // current RTC date.
    // It runs inside the LVGL task, which already holds the display lock.
    void onScreenLoadStart(lv_event_t *)
    {
        setPillLook(setButton, setLabel, "set", EDIT_COLOR_ACCENT);

        RTC_Time now;
        if (readRTC(&now) != ESP_OK)
        {
            return;   // keep whatever the rollers show
        }

        setRollerValue(dayRoller,   clampValue(now.day,   1, 31), 1);
        setRollerValue(monthRoller, clampValue(now.month, 1, 12), 1);
        setRollerValue(yearRoller,
                       clampValue(2000 + now.year, EDIT_YEAR_MIN, EDIT_YEAR_MAX),
                       EDIT_YEAR_MIN);
    }

    // Called when the "set" button is tapped.
    void onSetClicked(lv_event_t *)
    {
        // Read the current RTC first, to keep the time unchanged.
        RTC_Time time;
        if (readRTC(&time) != ESP_OK)
        {
            showError();
            return;
        }

        int year  = getRollerValue(yearRoller,  EDIT_YEAR_MIN);
        int month = getRollerValue(monthRoller, 1);
        int day   = getRollerValue(dayRoller,   1);

        // The day roller allows 1..31 for every month. If the chosen day does
        // not exist (for example 31 February), use the last day of that month
        // and show it on the roller, so the user sees what was saved.
        int maxDay = daysInMonth(year, month);
        if (day > maxDay)
        {
            day = maxDay;
            setRollerValue(dayRoller, day, 1);
        }

        time.day     = static_cast<uint8_t>(day);
        time.month   = static_cast<uint8_t>(month);
        time.year    = static_cast<uint8_t>(year - 2000);                 // the RTC stores two digits
        time.weekday = static_cast<uint8_t>(weekdayFromDate(year, month, day));

        esp_err_t result = setRTC(&time);
        if (result != ESP_OK)
        {
            ESP_LOGE(TAG, "setRTC failed: %s", esp_err_to_name(result));
            showError();
            return;
        }

        // Saved: go back to the list (it slides in from the left).
        navigateTo(ScreenId::SetTime, LV_DIR_RIGHT);
    }
}

// Builds the screen and returns it.
// The screen is created but not shown: the navigation module decides when to
// load it. Call this only while holding the display lock (or from an LVGL
// callback).
lv_obj_t *createEditDateScreen()
{
    // Passing nullptr as the parent creates a brand new, separate screen.
    lv_obj_t *screen = lv_obj_create(nullptr);

    lv_obj_set_style_bg_color(screen, lv_color_hex(EDIT_COLOR_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    // ---- One row of rollers: day, month, year ----
    lv_obj_t *row = createContainer(screen, false, 8);
    lv_obj_align(row, LV_ALIGN_CENTER, 0, -30);   // screen center, moved 30 px up

    dayRoller   = createNumberRoller(row, 1, 31, 2, 52, true);
    monthRoller = createNumberRoller(row, 1, 12, 2, 52, true);
    yearRoller  = createNumberRoller(row, EDIT_YEAR_MIN, EDIT_YEAR_MAX, 4, 72, false);

    // ---- The "set" button ----
    setButton = createPillButton(screen, BUTTON_WIDTH, BUTTON_HEIGHT, onSetClicked, &setLabel);
    lv_obj_align(setButton, LV_ALIGN_BOTTOM_MID, 0, BUTTON_OFFSET_Y);
    setPillLook(setButton, setLabel, "set", EDIT_COLOR_ACCENT);

    // Fill the rollers from the RTC every time the screen starts to appear.
    lv_obj_add_event_cb(screen, onScreenLoadStart, LV_EVENT_SCREEN_LOAD_START, nullptr);

    return screen;
}
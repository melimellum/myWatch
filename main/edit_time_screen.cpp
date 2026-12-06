// edit_time_screen.cpp
//
// The "Edit time" screen: two rollers (hours and minutes) and a "set" button.
//
// Tapping "set" writes the chosen hours and minutes into the RTC. The seconds
// are set to 0, and the date is kept as it is. After a successful save the
// screen returns to the list. Swiping right goes back without saving.

#include "edit_time_screen.h"

#include "esp_log.h"
#include "navigation.h"         // navigateTo() and ScreenId
#include "rtc.h"                // RTC_Time, readRTC(), setRTC()
#include "time_edit_common.h"   // rollers, buttons, colors

// Everything in an anonymous namespace is private to this file.
namespace
{
    const char *TAG = "EDIT_TIME";

    constexpr int BUTTON_WIDTH    = 140;
    constexpr int BUTTON_HEIGHT   = 44;
    constexpr int BUTTON_OFFSET_Y = -34;   // distance of the button from the bottom edge

    // Widgets. They stay nullptr until createEditTimeScreen() has been called.
    lv_obj_t *hourRoller   = nullptr;
    lv_obj_t *minuteRoller = nullptr;
    lv_obj_t *setButton    = nullptr;
    lv_obj_t *setLabel     = nullptr;   // the caption inside the button

    // Shows "error" on the button. It becomes "set" again the next time the
    // screen appears.
    void showError()
    {
        setPillLook(setButton, setLabel, "error", EDIT_COLOR_ERROR);
    }

    // Called by LVGL when this screen starts to appear: put the rollers on the
    // current RTC time.
    // It runs inside the LVGL task, which already holds the display lock.
    void onScreenLoadStart(lv_event_t *)
    {
        setPillLook(setButton, setLabel, "set", EDIT_COLOR_ACCENT);

        RTC_Time now;
        if (readRTC(&now) != ESP_OK)
        {
            return;   // keep whatever the rollers show
        }

        setRollerValue(hourRoller,   clampValue(now.hours,   0, 23), 0);
        setRollerValue(minuteRoller, clampValue(now.minutes, 0, 59), 0);
    }

    // Called when the "set" button is tapped.
    void onSetClicked(lv_event_t *)
    {
        // Read the current RTC first, to keep the date unchanged.
        RTC_Time time;
        if (readRTC(&time) != ESP_OK)
        {
            showError();
            return;
        }

        time.hours   = static_cast<uint8_t>(getRollerValue(hourRoller,   0));
        time.minutes = static_cast<uint8_t>(getRollerValue(minuteRoller, 0));
        time.seconds = 0;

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
lv_obj_t *createEditTimeScreen()
{
    // Passing nullptr as the parent creates a brand new, separate screen.
    lv_obj_t *screen = lv_obj_create(nullptr);

    lv_obj_set_style_bg_color(screen, lv_color_hex(EDIT_COLOR_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    // ---- One row of rollers: hours : minutes ----
    lv_obj_t *row = createContainer(screen, false, 8);
    lv_obj_align(row, LV_ALIGN_CENTER, 0, -30);   // screen center, moved 30 px up

    hourRoller = createNumberRoller(row, 0, 23, 2, 64, true);

    lv_obj_t *colon = lv_label_create(row);
    lv_label_set_text(colon, ":");
    lv_obj_set_style_text_color(colon, lv_color_hex(EDIT_COLOR_TEXT), 0);

    minuteRoller = createNumberRoller(row, 0, 59, 2, 64, true);

    // ---- The "set" button ----
    setButton = createPillButton(screen, BUTTON_WIDTH, BUTTON_HEIGHT, onSetClicked, &setLabel);
    lv_obj_align(setButton, LV_ALIGN_BOTTOM_MID, 0, BUTTON_OFFSET_Y);
    setPillLook(setButton, setLabel, "set", EDIT_COLOR_ACCENT);

    // Fill the rollers from the RTC every time the screen starts to appear.
    lv_obj_add_event_cb(screen, onScreenLoadStart, LV_EVENT_SCREEN_LOAD_START, nullptr);

    return screen;
}
// set_time_screen.cpp
//
// The "Set time" screen: a list with two full-width buttons that show the
// current time and the current date. Tapping a button opens the editor for it
// (edit time or edit date).
//
// The values are read from the RTC every time the screen starts to appear, so
// after saving in an editor the new value is visible here.

#include "set_time_screen.h"

#include <stdio.h>
#include "navigation.h"         // navigateTo() and ScreenId
#include "rtc.h"                // RTC_Time, readRTC()
#include "time_edit_common.h"   // shared colors and helpers

// Custom font generated with the LVGL font converter (C linkage, see above).
extern "C" {
    extern const lv_font_t science_gothic_18;
}

// Everything in an anonymous namespace is private to this file.
namespace
{
    // ---- Button layout (in pixels), the same as in the Settings list ----
    constexpr int BUTTON_WIDTH   = 210;   // almost the full screen width
    constexpr int BUTTON_HEIGHT  = 56;
    constexpr int BUTTON_GAP     = 12;    // vertical space between buttons
    constexpr int BUTTON_RADIUS  = 20;    // corner roundness
    constexpr int FIRST_BUTTON_Y = 28;    // distance from the top edge to the first button
    constexpr int TEXT_MARGIN    = 16;    // distance of the texts from the button edges

    // Month names. The index is (month number - 1).
    const char *const MONTHS[] = {
        "Jan", "Feb", "Mar", "Apr", "May", "Jun",
        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
    };

    // Labels that show the current values. They stay nullptr until
    // createSetTimeScreen() has been called.
    lv_obj_t *timeValueLabel = nullptr;
    lv_obj_t *dateValueLabel = nullptr;

    // Called by LVGL when a button is tapped. It runs inside the LVGL task,
    // which already holds the display lock, so we must not take the lock here.
    // LV_DIR_LEFT means the new screen slides in from the right.
    void onTimeClicked(lv_event_t *)
    {
        navigateTo(ScreenId::EditTime, LV_DIR_LEFT);
    }

    void onDateClicked(lv_event_t *)
    {
        navigateTo(ScreenId::EditDate, LV_DIR_LEFT);
    }

    // Reads the RTC and shows the time and the date on the two buttons.
    void refreshValues()
    {
        RTC_Time now;
        char     buffer[24];

        if (readRTC(&now) != ESP_OK)
        {
            lv_label_set_text(timeValueLabel, "--:--");
            lv_label_set_text(dateValueLabel, "-- --- ----");
            return;
        }

        snprintf(buffer, sizeof(buffer), "%02d:%02d", now.hours, now.minutes);
        lv_label_set_text(timeValueLabel, buffer);

        if (now.month >= 1 && now.month <= 12)
        {
            snprintf(buffer, sizeof(buffer), "%d %s %d",
                     now.day, MONTHS[now.month - 1], 2000 + now.year);
        }
        else
        {
            snprintf(buffer, sizeof(buffer), "-- --- ----");
        }
        lv_label_set_text(dateValueLabel, buffer);
    }

    // Called by LVGL when this screen starts to appear.
    void onScreenLoadStart(lv_event_t *)
    {
        refreshValues();
    }

    // Creates one row of the list: a caption on the left ("time") and the
    // current value on the right ("14:30").
    //   row        - position in the list: 0 = top
    //   caption    - the fixed text on the left
    //   onClick    - function to call when the row is tapped
    //   valueLabel - receives the label with the value, so it can be updated
    void createRowButton(lv_obj_t *parent, int row, const char *caption,
                         lv_event_cb_t onClick, lv_obj_t **valueLabel)
    {
        lv_obj_t *button = lv_button_create(parent);

        lv_obj_set_size(button, BUTTON_WIDTH, BUTTON_HEIGHT);
        lv_obj_align(button, LV_ALIGN_TOP_MID, 0,
                     FIRST_BUTTON_Y + row * (BUTTON_HEIGHT + BUTTON_GAP));

        // Style: a rounded rectangle with a teal border and no fill.
        lv_obj_set_style_radius(button, BUTTON_RADIUS, 0);
        lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(button, 2, 0);
        lv_obj_set_style_border_color(button, lv_color_hex(EDIT_COLOR_ACCENT), 0);
        lv_obj_set_style_shadow_width(button, 0, 0);

        // Pressed look: do not grow the button, show a faint teal fill instead.
        lv_obj_set_style_transform_width(button, 0, LV_STATE_PRESSED);
        lv_obj_set_style_transform_height(button, 0, LV_STATE_PRESSED);
        lv_obj_set_style_bg_color(button, lv_color_hex(EDIT_COLOR_ACCENT), LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(button, LV_OPA_20, LV_STATE_PRESSED);

        // The caption, at the left edge, in teal.
        lv_obj_t *captionLabel = lv_label_create(button);
        lv_label_set_text(captionLabel, caption);
        lv_obj_set_style_text_color(captionLabel, lv_color_hex(EDIT_COLOR_ACCENT), 0);
        lv_obj_set_style_text_font(captionLabel, &science_gothic_18, 0);
        lv_obj_align(captionLabel, LV_ALIGN_LEFT_MID, TEXT_MARGIN, 0);

        // The value, at the right edge, in grey.
        *valueLabel = lv_label_create(button);
        lv_label_set_text(*valueLabel, "--");
        lv_obj_set_style_text_color(*valueLabel, lv_color_hex(EDIT_COLOR_TEXT), 0);
        lv_obj_set_style_text_font(*valueLabel, &science_gothic_18, 0);
        lv_obj_align(*valueLabel, LV_ALIGN_RIGHT_MID, -TEXT_MARGIN, 0);

        lv_obj_add_event_cb(button, onClick, LV_EVENT_CLICKED, nullptr);
    }
}

// Builds the screen and returns it.
// The screen is created but not shown: the navigation module decides when to
// load it. Call this only while holding the display lock (or from an LVGL
// callback).
lv_obj_t *createSetTimeScreen()
{
    // Passing nullptr as the parent creates a brand new, separate screen.
    lv_obj_t *screen = lv_obj_create(nullptr);

    lv_obj_set_style_bg_color(screen, lv_color_hex(EDIT_COLOR_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    createRowButton(screen, 0, "time", onTimeClicked, &timeValueLabel);
    createRowButton(screen, 1, "date", onDateClicked, &dateValueLabel);

    // Refresh the shown values every time the screen starts to appear.
    lv_obj_add_event_cb(screen, onScreenLoadStart, LV_EVENT_SCREEN_LOAD_START, nullptr);

    refreshValues();

    return screen;
}
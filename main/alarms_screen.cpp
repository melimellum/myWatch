// alarms_screen.cpp
//
// The "Alarms" screen: a list of ALARM_COUNT rows. Every row shows the alarm
// time and has an on/off switch.
//   - Tapping the switch turns the alarm on or off.
//   - Tapping the rest of the row opens the editor for that alarm.
// The rows are refreshed every time the screen starts to appear.

#include "alarms_screen.h"

#include <stdint.h>
#include <stdio.h>
#include "alarm_store.h"
#include "edit_alarm_screen.h"   // editAlarmSelect()
#include "navigation.h"          // navigateTo() and ScreenId
#include "time_edit_common.h"    // shared colors

// Custom font generated with the LVGL font converter (C linkage, see above).
extern "C" {
    extern const lv_font_t science_gothic_18;
}

// Everything in an anonymous namespace is private to this file.
namespace
{
    // ---- Layout (in pixels) ----
    constexpr int ROW_WIDTH    = 210;   // almost the full screen width
    constexpr int ROW_HEIGHT   = 40;
    constexpr int ROW_GAP      = 6;     // vertical space between rows
    constexpr int ROW_RADIUS   = 16;    // corner roundness
    constexpr int FIRST_ROW_Y  = 14;    // distance from the top edge to the first row
    constexpr int TEXT_MARGIN  = 14;    // distance of the time from the left edge
    constexpr int SWITCH_MARGIN = 12;   // distance of the switch from the right edge

    // The widgets of every row. They stay nullptr until createAlarmsScreen()
    // has been called.
    lv_obj_t *timeLabels[ALARM_COUNT] = {};
    lv_obj_t *switches[ALARM_COUNT]   = {};

    // The alarm number is passed to the callbacks as the "user data" of the
    // event. This reads it back.
    int indexFromEvent(lv_event_t *e)
    {
        return static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
    }

    // Called by LVGL when a row (outside the switch) is tapped. It runs inside
    // the LVGL task, which already holds the display lock.
    void onRowClicked(lv_event_t *e)
    {
        editAlarmSelect(indexFromEvent(e));
        navigateTo(ScreenId::EditAlarm, LV_DIR_LEFT);
    }

    // Called by LVGL when a switch is toggled by the user.
    void onSwitchChanged(lv_event_t *e)
    {
        int index = indexFromEvent(e);
        lv_obj_t *sw = static_cast<lv_obj_t *>(lv_event_get_target(e));

        Alarm alarm = alarmGet(index);
        alarm.enabled = lv_obj_has_state(sw, LV_STATE_CHECKED);
        alarmSet(index, alarm);

        // A switched-off alarm is shown dimmed.
        lv_obj_set_style_text_color(timeLabels[index],
            lv_color_hex(alarm.enabled ? EDIT_COLOR_TEXT : EDIT_COLOR_DIM), 0);
    }

    // Reads the alarms and shows them in the rows.
    void refreshRows()
    {
        for (int i = 0; i < ALARM_COUNT; ++i)
        {
            Alarm alarm = alarmGet(i);

            char buffer[16];
            snprintf(buffer, sizeof(buffer), "%02d:%02d", alarm.hour, alarm.minute);
            lv_label_set_text(timeLabels[i], buffer);

            lv_obj_set_style_text_color(timeLabels[i],
                lv_color_hex(alarm.enabled ? EDIT_COLOR_TEXT : EDIT_COLOR_DIM), 0);

            if (alarm.enabled)
            {
                lv_obj_add_state(switches[i], LV_STATE_CHECKED);
            }
            else
            {
                lv_obj_remove_state(switches[i], LV_STATE_CHECKED);
            }
        }
    }

    // Called by LVGL when this screen starts to appear.
    void onScreenLoadStart(lv_event_t *)
    {
        refreshRows();
    }

    // Creates one row of the list.
    //   row - position in the list: 0 = top (also the alarm number)
    void createRow(lv_obj_t *parent, int row)
    {
        void *userData = reinterpret_cast<void *>(static_cast<intptr_t>(row));

        // The row is a button, so it can be tapped to open the editor.
        lv_obj_t *button = lv_button_create(parent);

        lv_obj_set_size(button, ROW_WIDTH, ROW_HEIGHT);
        lv_obj_align(button, LV_ALIGN_TOP_MID, 0, FIRST_ROW_Y + row * (ROW_HEIGHT + ROW_GAP));

        // Style: a rounded rectangle with a teal border and no fill.
        lv_obj_set_style_radius(button, ROW_RADIUS, 0);
        lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(button, 2, 0);
        lv_obj_set_style_border_color(button, lv_color_hex(EDIT_COLOR_ACCENT), 0);
        lv_obj_set_style_shadow_width(button, 0, 0);

        // Pressed look: do not grow the button, show a faint teal fill instead.
        lv_obj_set_style_transform_width(button, 0, LV_STATE_PRESSED);
        lv_obj_set_style_transform_height(button, 0, LV_STATE_PRESSED);
        lv_obj_set_style_bg_color(button, lv_color_hex(EDIT_COLOR_ACCENT), LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(button, LV_OPA_20, LV_STATE_PRESSED);

        lv_obj_add_event_cb(button, onRowClicked, LV_EVENT_CLICKED, userData);

        // The alarm time at the left edge.
        timeLabels[row] = lv_label_create(button);
        lv_label_set_text(timeLabels[row], "--:--");
        lv_obj_set_style_text_font(timeLabels[row], &science_gothic_18, 0);
        lv_obj_align(timeLabels[row], LV_ALIGN_LEFT_MID, TEXT_MARGIN, 0);

        // The on/off switch at the right edge. It receives its own taps, so
        // tapping it does not open the editor.
        switches[row] = lv_switch_create(button);
        lv_obj_set_size(switches[row], 44, 24);
        lv_obj_align(switches[row], LV_ALIGN_RIGHT_MID, -SWITCH_MARGIN, 0);

        // A switch has three parts, and each part has its own style:
        //   LV_PART_MAIN      - the track (dark when off)
        //   LV_PART_INDICATOR - the filled track (teal when on)
        //   LV_PART_KNOB      - the round handle
        lv_obj_set_style_bg_color(switches[row], lv_color_hex(EDIT_COLOR_DIM), LV_PART_MAIN);
        // The selector combines a part and a state, so both are converted to a
        // plain number first (mixing two different enum types is not allowed).
        lv_obj_set_style_bg_color(switches[row], lv_color_hex(EDIT_COLOR_ACCENT),
            static_cast<lv_style_selector_t>(
                static_cast<uint32_t>(LV_PART_INDICATOR) |
                static_cast<uint32_t>(LV_STATE_CHECKED)));
        lv_obj_set_style_bg_color(switches[row], lv_color_hex(EDIT_COLOR_TEXT), LV_PART_KNOB);

        lv_obj_add_event_cb(switches[row], onSwitchChanged, LV_EVENT_VALUE_CHANGED, userData);
    }
}

// Builds the screen and returns it.
// The screen is created but not shown: the navigation module decides when to
// load it. Call this only while holding the display lock (or from an LVGL
// callback).
lv_obj_t *createAlarmsScreen()
{
    // Passing nullptr as the parent creates a brand new, separate screen.
    lv_obj_t *screen = lv_obj_create(nullptr);

    lv_obj_set_style_bg_color(screen, lv_color_hex(EDIT_COLOR_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    for (int row = 0; row < ALARM_COUNT; ++row)
    {
        createRow(screen, row);
    }

    // Refresh the rows every time the screen starts to appear.
    lv_obj_add_event_cb(screen, onScreenLoadStart, LV_EVENT_SCREEN_LOAD_START, nullptr);

    refreshRows();

    return screen;
}
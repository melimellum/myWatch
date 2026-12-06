// edit_alarm_screen.cpp
//
// The alarm editor: two rollers (hours and minutes), a "sound on / sound off"
// button and a "save" button.
//
// Tapping "save" writes the alarm and switches it ON, then returns to the
// list. Swiping right goes back without saving.

#include "edit_alarm_screen.h"

#include "alarm_store.h"
#include "navigation.h"         // navigateTo() and ScreenId
#include "time_edit_common.h"   // rollers, buttons, colors

// Everything in an anonymous namespace is private to this file.
namespace
{
    constexpr int BUTTON_WIDTH    = 140;
    constexpr int BUTTON_HEIGHT   = 44;
    constexpr int SAVE_OFFSET_Y   = -34;    // distance of the "save" button from the bottom edge
    constexpr int SOUND_OFFSET_Y  = -90;    // distance of the "sound" button from the bottom edge

    int  selectedIndex = 0;      // the alarm being edited
    bool soundOn       = true;   // the sound choice, not saved until "save" is tapped

    // Widgets. They stay nullptr until createEditAlarmScreen() has been called.
    lv_obj_t *hourRoller   = nullptr;
    lv_obj_t *minuteRoller = nullptr;
    lv_obj_t *soundButton  = nullptr;
    lv_obj_t *soundLabel   = nullptr;

    // Updates the "sound" button to match the soundOn choice.
    void showSound()
    {
        setPillLook(soundButton, soundLabel,
                    soundOn ? "sound on" : "sound off",
                    soundOn ? EDIT_COLOR_ACCENT : EDIT_COLOR_DIM);
    }

    // Called when the "sound" button is tapped. It runs inside the LVGL task,
    // which already holds the display lock.
    void onSoundClicked(lv_event_t *)
    {
        soundOn = !soundOn;
        showSound();
    }

    // Called when the "save" button is tapped.
    void onSaveClicked(lv_event_t *)
    {
        Alarm alarm;
        alarm.hour    = static_cast<uint8_t>(getRollerValue(hourRoller,   0));
        alarm.minute  = static_cast<uint8_t>(getRollerValue(minuteRoller, 0));
        alarm.enabled = true;       // saving an alarm switches it on
        alarm.sound   = soundOn;

        alarmSet(selectedIndex, alarm);

        // Back to the list (it slides in from the left).
        navigateTo(ScreenId::Alarms, LV_DIR_RIGHT);
    }

    // Called by LVGL when this screen starts to appear: show the chosen alarm.
    void onScreenLoadStart(lv_event_t *)
    {
        Alarm alarm = alarmGet(selectedIndex);

        setRollerValue(hourRoller,   clampValue(alarm.hour,   0, 23), 0);
        setRollerValue(minuteRoller, clampValue(alarm.minute, 0, 59), 0);

        soundOn = alarm.sound;
        showSound();
    }
}

void editAlarmSelect(int index)
{
    selectedIndex = clampValue(index, 0, ALARM_COUNT - 1);
}

// Builds the screen and returns it.
// The screen is created but not shown: the navigation module decides when to
// load it. Call this only while holding the display lock (or from an LVGL
// callback).
lv_obj_t *createEditAlarmScreen()
{
    // Passing nullptr as the parent creates a brand new, separate screen.
    lv_obj_t *screen = lv_obj_create(nullptr);

    lv_obj_set_style_bg_color(screen, lv_color_hex(EDIT_COLOR_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    // ---- One row of rollers: hours : minutes ----
    lv_obj_t *row = createContainer(screen, false, 8);
    lv_obj_align(row, LV_ALIGN_CENTER, 0, -56);

    hourRoller = createNumberRoller(row, 0, 23, 2, 64, true);

    lv_obj_t *colon = lv_label_create(row);
    lv_label_set_text(colon, ":");
    lv_obj_set_style_text_color(colon, lv_color_hex(EDIT_COLOR_TEXT), 0);

    minuteRoller = createNumberRoller(row, 0, 59, 2, 64, true);

    // ---- The "sound on / off" button ----
    soundButton = createPillButton(screen, BUTTON_WIDTH, BUTTON_HEIGHT, onSoundClicked, &soundLabel);
    lv_obj_align(soundButton, LV_ALIGN_BOTTOM_MID, 0, SOUND_OFFSET_Y);

    // ---- The "save" button ----
    lv_obj_t *saveLabel = nullptr;
    lv_obj_t *saveButton = createPillButton(screen, BUTTON_WIDTH, BUTTON_HEIGHT, onSaveClicked, &saveLabel);
    lv_obj_align(saveButton, LV_ALIGN_BOTTOM_MID, 0, SAVE_OFFSET_Y);
    setPillLook(saveButton, saveLabel, "save", EDIT_COLOR_ACCENT);

    lv_obj_add_event_cb(screen, onScreenLoadStart, LV_EVENT_SCREEN_LOAD_START, nullptr);

    return screen;
}
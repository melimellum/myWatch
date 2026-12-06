// alarm_ring_screen.cpp
//
// The screen shown when an alarm goes off: the word "alarm", the alarm time
// and a "stop" button.
//
// When the alarm starts:
//   - the screen is woken up and kept on (the screen saver cannot dim it);
//   - this screen is shown at once, without animation;
//   - if the alarm has sound on, the buzzer beeps BEEP_COUNT times.
// The alarm ends when the user taps "stop", or by itself after
// AUTO_DISMISS_MS. Then the clock screen is shown again.

#include "alarm_ring_screen.h"

#include <stdio.h>
#include "alarm_store.h"
#include "buzzer.h"
#include "navigation.h"         // navigateTo() and ScreenId
#include "screen_saver.h"       // keep the screen on while ringing
#include "time_digits.h"        // createDigitRow() / setDigitRowText()
#include "time_edit_common.h"   // shared colors and createPillButton()

// Custom fonts generated with the LVGL font converter (C linkage, see above).
extern "C" {
    extern const lv_font_t science_gothic_48;   // big font: the alarm time
    extern const lv_font_t science_gothic_18;   // small font: the caption
}

// Everything in an anonymous namespace is private to this file.
namespace
{
    constexpr int      BEEP_COUNT      = 3;       // how many beeps when sound is on
    constexpr uint32_t AUTO_DISMISS_MS = 60000;   // the alarm ends by itself after this time
    constexpr int      BUTTON_WIDTH    = 140;
    constexpr int      BUTTON_HEIGHT   = 44;
    constexpr int      BUTTON_OFFSET_Y = -34;     // distance of the button from the bottom edge

    bool        ringing = false;       // true while an alarm is going off
    int         ringIndex = 0;         // which alarm is ringing
    lv_obj_t   *timeRow = nullptr;     // digit row with the alarm time
    lv_timer_t *autoTimer = nullptr;   // one-shot timer that ends the alarm by itself

    // Shows the time of the ringing alarm.
    void showAlarmTime()
    {
        if (timeRow == nullptr)
        {
            return;
        }

        Alarm alarm = alarmGet(ringIndex);

        char buffer[16];
        snprintf(buffer, sizeof(buffer), "%02d:%02d", alarm.hour, alarm.minute);
        setDigitRowText(timeRow, buffer);
    }

    // Ends the alarm: stops the sound, lets the screen dim again and returns
    // to the clock.
    void dismiss()
    {
        if (!ringing)
        {
            return;
        }

        ringing = false;

        buzzerStop();

        if (autoTimer != nullptr)
        {
            lv_timer_delete(autoTimer);
            autoTimer = nullptr;
        }

        screenSaverKeepAwake(KeepAwakeSource::Alarm, false);
        navigateTo(ScreenId::Clock, LV_DIR_RIGHT);
    }

    // Called by the one-shot timer when AUTO_DISMISS_MS has passed.
    void onAutoDismiss(lv_timer_t *)
    {
        // LVGL deletes a one-shot timer by itself after this call, so we must
        // not delete it again in dismiss().
        autoTimer = nullptr;
        dismiss();
    }

    // Called when the "stop" button is tapped. It runs inside the LVGL task,
    // which already holds the display lock.
    void onStopClicked(lv_event_t *)
    {
        dismiss();
    }

    // Called by LVGL when this screen starts to appear.
    void onScreenLoadStart(lv_event_t *)
    {
        showAlarmTime();
    }
}

lv_obj_t *createAlarmRingScreen()
{
    // Passing nullptr as the parent creates a brand new, separate screen.
    lv_obj_t *screen = lv_obj_create(nullptr);

    lv_obj_set_style_bg_color(screen, lv_color_hex(EDIT_COLOR_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    // The caption "alarm" above the time.
    lv_obj_t *caption = lv_label_create(screen);
    lv_label_set_text(caption, "alarm");
    lv_obj_set_style_text_color(caption, lv_color_hex(EDIT_COLOR_ACCENT), 0);
    lv_obj_set_style_text_font(caption, &science_gothic_18, 0);
    lv_obj_align(caption, LV_ALIGN_CENTER, 0, -70);

    // The alarm time in big digits (fixed-width cells, see time_digits.cpp).
    timeRow = createDigitRow(screen, &science_gothic_48, EDIT_COLOR_TEXT, "00:00");
    lv_obj_align(timeRow, LV_ALIGN_CENTER, 0, -20);

    // The "stop" button.
    lv_obj_t *label = nullptr;
    lv_obj_t *button = createPillButton(screen, BUTTON_WIDTH, BUTTON_HEIGHT, onStopClicked, &label);
    lv_obj_align(button, LV_ALIGN_BOTTOM_MID, 0, BUTTON_OFFSET_Y);
    setPillLook(button, label, "stop", EDIT_COLOR_ERROR);

    lv_obj_add_event_cb(screen, onScreenLoadStart, LV_EVENT_SCREEN_LOAD_START, nullptr);

    return screen;
}

void alarmRingTrigger(int alarmIndex)
{
    if (ringing)
    {
        return;   // an alarm is already going off
    }

    ringing   = true;
    ringIndex = alarmIndex;

    // Light up the screen and do not let it dim while the alarm is going off.
    screenSaverWake();
    screenSaverKeepAwake(KeepAwakeSource::Alarm, true);

    // Show the ring screen at once (no animation, the user may be looking away).
    navigateTo(ScreenId::AlarmRing, LV_DIR_NONE);
    showAlarmTime();

    if (alarmGet(alarmIndex).sound)
    {
        buzzerBeep(BEEP_COUNT);
    }

    // Safety: end the alarm by itself if nobody taps "stop".
    autoTimer = lv_timer_create(onAutoDismiss, AUTO_DISMISS_MS, nullptr);
    lv_timer_set_repeat_count(autoTimer, 1);   // run once, then delete itself
}
// screen_saver.cpp
//
// Automatic screen dimming to save battery.
//
// States:
//   Awake  - normal brightness (the one chosen in the brightness screen)
//   Dimmed - low brightness, after DIM_AFTER_MS without touch
//   Off    - backlight off, after OFF_AFTER_MS without touch
//
// How it works:
//   - An LVGL timer checks every CHECK_PERIOD_MS how long the display has been
//     inactive (LVGL measures the time since the last touch itself).
//   - While the screen is dimmed or off, an invisible full-screen "shield"
//     covers everything. The first touch hits the shield, wakes the screen,
//     and is NOT passed to the buttons below. This prevents accidental taps
//     on a dark screen.
//   - Screens that must stay on (flashlight, running stopwatch or timer) call
//     screenSaverKeepAwake().
//
// Everything here runs inside the LVGL task (timer and event callbacks), which
// already holds the display lock.

#include "screen_saver.h"

#include "bsp/esp32_s3_touch_lcd_1_69.h"   // bsp_display_brightness_set()
#include "brightness_screen.h"             // getBrightness(): the brightness chosen by the user

// Everything in an anonymous namespace is private to this file.
namespace
{
    // ---- Settings ----
    constexpr uint32_t DIM_AFTER_MS     = 10000;   // time without touch before dimming
    constexpr uint32_t OFF_AFTER_MS     = 20000;   // time without touch before switching off
    constexpr int      DIM_PERCENT      = 10;      // brightness while dimmed (percent)
    constexpr uint32_t CHECK_PERIOD_MS  = 500;     // how often the inactivity is checked

    enum class State { Awake, Dimmed, Off };

    State state = State::Awake;

    // One bit per KeepAwakeSource. While any bit is set, the screen stays on.
    uint32_t keepAwakeMask = 0;

    // The invisible full-screen object that catches the waking touch.
    lv_obj_t *shield = nullptr;

    // Set when a touch woke the screen. The shield stays until the finger is
    // lifted, so the rest of that touch does not reach the buttons below.
    bool hideShieldOnRelease = false;

    // Shows or hides the shield.
    void setShieldVisible(bool visible)
    {
        if (visible)
        {
            lv_obj_remove_flag(shield, LV_OBJ_FLAG_HIDDEN);
        }
        else
        {
            lv_obj_add_flag(shield, LV_OBJ_FLAG_HIDDEN);
        }
    }

    // Goes to the dimmed state.
    void enterDim()
    {
        state = State::Dimmed;

        // Never make the screen brighter than the user's own setting.
        int userBrightness = getBrightness();
        bsp_display_brightness_set(userBrightness < DIM_PERCENT ? userBrightness : DIM_PERCENT);

        setShieldVisible(true);
    }

    // Goes to the off state (backlight off).
    void enterOff()
    {
        state = State::Off;
        bsp_display_brightness_set(0);
    }

    // Returns to normal brightness.
    //   fromTouch - true if the user's touch woke the screen: the shield stays
    //               until the finger is lifted. Otherwise it is hidden at once.
    void wake(bool fromTouch)
    {
        if (state == State::Awake)
        {
            return;   // already awake
        }

        state = State::Awake;
        bsp_display_brightness_set(getBrightness());

        if (fromTouch)
        {
            hideShieldOnRelease = true;
        }
        else
        {
            setShieldVisible(false);
        }
    }

    // Receives the touch events that hit the shield.
    void onShieldEvent(lv_event_t *e)
    {
        switch (lv_event_get_code(e))
        {
        case LV_EVENT_PRESSED:
            wake(true);   // the finger touched the dark screen
            break;

        case LV_EVENT_RELEASED:
        case LV_EVENT_PRESS_LOST:
            // The finger was lifted: now the shield can go away.
            if (hideShieldOnRelease)
            {
                hideShieldOnRelease = false;
                setShieldVisible(false);
            }
            break;

        default:
            break;
        }
    }

    // Called by an LVGL timer every CHECK_PERIOD_MS.
    void onCheck(lv_timer_t *)
    {
        // Someone asked to keep the screen on: make sure it is on.
        if (keepAwakeMask != 0)
        {
            wake(false);
            return;
        }

        // Time since the last touch, in milliseconds (nullptr = default display).
        uint32_t idle = lv_display_get_inactive_time(nullptr);

        switch (state)
        {
        case State::Awake:
            if (idle >= DIM_AFTER_MS)
            {
                enterDim();
            }
            break;

        case State::Dimmed:
            if (idle < DIM_AFTER_MS)
            {
                wake(false);       // activity from something other than the shield
            }
            else if (idle >= OFF_AFTER_MS)
            {
                enterOff();
            }
            break;

        case State::Off:
            if (idle < DIM_AFTER_MS)
            {
                wake(false);
            }
            break;
        }
    }
}

void screenSaverInit()
{
    // The "top layer" is drawn above every screen and gets touches first.
    shield = lv_obj_create(lv_layer_top());

    lv_obj_remove_style_all(shield);                          // fully invisible
    lv_obj_set_size(shield, LV_PCT(100), LV_PCT(100));        // covers the whole screen
    lv_obj_add_flag(shield, LV_OBJ_FLAG_CLICKABLE);           // so it catches touches
    lv_obj_remove_flag(shield, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(shield, onShieldEvent, LV_EVENT_ALL, nullptr);

    setShieldVisible(false);   // hidden while the screen is awake

    lv_timer_create(onCheck, CHECK_PERIOD_MS, nullptr);
}

void screenSaverKeepAwake(KeepAwakeSource source, bool keep)
{
    uint32_t bit = 1u << static_cast<uint32_t>(source);

    if (keep)
    {
        keepAwakeMask |= bit;
        wake(false);   // if the screen was dimmed, bring it back at once
    }
    else
    {
        keepAwakeMask &= ~bit;
    }
}

void screenSaverWake()
{
    wake(false);
    lv_display_trigger_activity(nullptr);   // restart the inactivity countdown
}
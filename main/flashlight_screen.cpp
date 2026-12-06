// flashlight_screen.cpp
//
// The "Flashlight" screen: a plain white screen at maximum brightness, used
// as a light source.
//
// The brightness is changed automatically:
//   - when the screen starts to appear, the current brightness is saved and
//     the display is set to 100%;
//   - when the screen starts to disappear, the saved brightness is restored.
//
// To leave the screen, swipe right (handled by the navigation module).

#include "flashlight_screen.h"

#include "brightness_screen.h"   // applyBrightness() and getBrightness()
#include "screen_saver.h"

// Everything in an anonymous namespace is private to this file.
namespace
{
    constexpr uint32_t COLOR_WHITE            = 0xFFFFFF;
    constexpr int      FLASHLIGHT_BRIGHTNESS  = 100;   // percent

    // The brightness that was set before the flashlight was turned on.
    int savedBrightness = 0;

    // true while the flashlight brightness is applied. It protects against
    // saving the flashlight's own 100% as the "previous" value if the event
    // arrives twice.
    bool active = false;

    // Called by LVGL when this screen starts to appear (the slide animation
    // is only starting, so the light turns on right away).
    // It runs inside the LVGL task, which already holds the display lock.
    void onLoadStart(lv_event_t *)
    {
        if (active)
        {
            return;
        }

        savedBrightness = getBrightness();
        applyBrightness(FLASHLIGHT_BRIGHTNESS);
        active = true;

        screenSaverKeepAwake(KeepAwakeSource::Flashlight, true);    // do not dim the flashlight
    }

    void onUnloadStart(lv_event_t *)
    {
        if (!active)
        {
            return;
        }

        applyBrightness(savedBrightness);
        active = false;

        screenSaverKeepAwake(KeepAwakeSource::Flashlight, false);   // normal dimming again
    }
}

// Builds the flashlight screen and returns it.
// The screen is created but not shown: the navigation module decides when to
// load it. Call this only while holding the display lock (or from an LVGL
// callback).
lv_obj_t *createFlashlightScreen()
{
    // Passing nullptr as the parent creates a brand new, separate screen
    // (instead of drawing on the currently active one).
    lv_obj_t *screen = lv_obj_create(nullptr);

    // Pure white background that fully covers the screen.
    lv_obj_set_style_bg_color(screen, lv_color_hex(COLOR_WHITE), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    // Tell LVGL to call our functions when this screen starts to appear and
    // to disappear.
    lv_obj_add_event_cb(screen, onLoadStart,   LV_EVENT_SCREEN_LOAD_START,   nullptr);
    lv_obj_add_event_cb(screen, onUnloadStart, LV_EVENT_SCREEN_UNLOAD_START, nullptr);

    return screen;
}
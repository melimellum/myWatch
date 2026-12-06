// apps_screen.cpp
//
// The "Apps" screen: a launcher that holds one icon per watch app.
// Tapping an icon asks the navigation module to open that app's screen.
//
// This file does not know about the other screens' internals. It only asks
// navigation to go to a ScreenId, so screens stay independent of each other.

#include "apps_screen.h"

#include "navigation.h"   // needed for navigateTo() and ScreenId

// Everything in an anonymous namespace is private to this file.
namespace
{
    // ---- Colors (format 0xRRGGBB) ----
    constexpr uint32_t COLOR_BACKGROUND = 0x000000;   // black
    constexpr uint32_t COLOR_TEXT       = 0x969696;   // light grey, used for the icon drawings
    constexpr uint32_t COLOR_ACCENT     = 0x00897B;   // teal, used for the icon borders

    // ---- Layout (in pixels) ----
    constexpr int ICON_SIZE   = 48;   // width and height of one icon button
    constexpr int ICON_MARGIN = 20;   // distance from the screen corner; kept large
                                      // because the display has rounded corners
    constexpr int ICON_GAP    = 16;   // space between neighbouring icons
    constexpr int ICONS_PER_ROW = 3;   // after this many icons the next row startss

    // Called by LVGL when an icon is tapped. They run inside the LVGL task,
    // which already holds the display lock, so we must not take the lock here.
    // LV_DIR_LEFT means the new screen slides in from the right,
    // like after a swipe to the left.
    void onStopwatchClicked(lv_event_t *)
    {
        navigateTo(ScreenId::Stopwatch, LV_DIR_LEFT);
    }

    void onTimerClicked(lv_event_t *)
    {
        navigateTo(ScreenId::Timer, LV_DIR_LEFT);
    }

    void onFlashlightClicked(lv_event_t *)
    {
        navigateTo(ScreenId::Flashlight, LV_DIR_LEFT);
    }

    void onAlarmsClicked(lv_event_t *)
    {
        navigateTo(ScreenId::Alarms, LV_DIR_LEFT);
    }

    void onGame2048Clicked(lv_event_t *)
    {
        navigateTo(ScreenId::Game2048, LV_DIR_LEFT);
    }

    // Adds a small rounded bar to an icon. Used to draw simple "hands".
    //   x, y - offset of the bar from the center of the icon
    void addBar(lv_obj_t *icon, int width, int height, int x, int y)
    {
        lv_obj_t *bar = lv_obj_create(icon);
        lv_obj_set_size(bar, width, height);
        lv_obj_align(bar, LV_ALIGN_CENTER, x, y);
        lv_obj_set_style_radius(bar, 2, 0);                          // slightly rounded ends
        lv_obj_set_style_bg_color(bar, lv_color_hex(COLOR_TEXT), 0);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);               // fully opaque fill
        lv_obj_set_style_border_width(bar, 0, 0);                    // no border

        // Objects are clickable by default. Turn it off for the bar, so a tap
        // on it is passed to the button below and the button gets the event.
        lv_obj_remove_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    }

    // Creates an empty round icon button in the given slot.
    //   slot    - position in the row: 0 = first (left), 1 = second, ...
    //   onClick - function to call when the icon is tapped
    // Creates an empty round icon button in the given slot.
    //   slot    - position in the grid: 0 = first, counted left to right, then
    //             the next row
    //   onClick - function to call when the icon is tapped
    lv_obj_t *createIconButton(lv_obj_t *parent, int slot, lv_event_cb_t onClick)
    {
        // A button is a clickable object that sends events (like "clicked").
        lv_obj_t *button = lv_button_create(parent);

        lv_obj_set_size(button, ICON_SIZE, ICON_SIZE);

        // Place the button at the top-left, shifted right for every icon before
        // it in the row, and down for every full row before it.
        int column = slot % ICONS_PER_ROW;
        int row    = slot / ICONS_PER_ROW;

        lv_obj_align(button, LV_ALIGN_TOP_LEFT,
                     ICON_MARGIN + column * (ICON_SIZE + ICON_GAP),
                     ICON_MARGIN + row * (ICON_SIZE + ICON_GAP));

        // Style: a circle with a teal border and no fill.
        lv_obj_set_style_radius(button, LV_RADIUS_CIRCLE, 0);          // fully round
        lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);             // transparent background
        lv_obj_set_style_border_width(button, 2, 0);                   // 2 px border
        lv_obj_set_style_border_color(button, lv_color_hex(COLOR_ACCENT), 0);
        lv_obj_set_style_shadow_width(button, 0, 0);                   // remove the default shadow

        // Pressed look: do not grow the button (the default theme does), show
        // a faint teal fill instead.
        lv_obj_set_style_transform_width(button, 0, LV_STATE_PRESSED);
        lv_obj_set_style_transform_height(button, 0, LV_STATE_PRESSED);
        lv_obj_set_style_bg_color(button, lv_color_hex(COLOR_ACCENT), LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(button, LV_OPA_20, LV_STATE_PRESSED);  // 20% opaque

        lv_obj_add_event_cb(button, onClick, LV_EVENT_CLICKED, nullptr);

        return button;
    }

    // Stopwatch icon: a circle with one vertical "hand" (placeholder drawing).
    void createStopwatchIcon(lv_obj_t *parent, int slot)
    {
        lv_obj_t *icon = createIconButton(parent, slot, onStopwatchClicked);

        addBar(icon, 3, 14, 0, -5);    // vertical hand pointing up
    }

    // Timer icon: a circle with two "hands" forming an L shape (placeholder drawing).
    void createTimerIcon(lv_obj_t *parent, int slot)
    {
        lv_obj_t *icon = createIconButton(parent, slot, onTimerClicked);

        addBar(icon, 3, 12, 0, -3);    // vertical hand pointing up
        addBar(icon, 10, 3, 4, 3);     // horizontal hand pointing right
    }

    // Alarm icon: a circle with a small bell inside: a dome, a wide rim and a
    // clapper (placeholder drawing).
    void createAlarmIcon(lv_obj_t *parent, int slot)
    {
        lv_obj_t *icon = createIconButton(parent, slot, onAlarmsClicked);

        addBar(icon, 12, 12, 0, -5);   // the dome of the bell
        addBar(icon, 20, 3, 0, 4);     // the wide rim
        addBar(icon, 4, 3, 0, 9);      // the clapper
    }

    // Flashlight icon: a circle with a small flashlight inside: a wide head
    // on top and a narrower body below (placeholder drawing).
    void createFlashlightIcon(lv_obj_t *parent, int slot)
    {
        lv_obj_t *icon = createIconButton(parent, slot, onFlashlightClicked);

        addBar(icon, 16, 6, 0, -8);    // the wide head of the flashlight
        addBar(icon, 8, 14, 0, 3);     // the narrower body
    }

    // 2048 icon: a circle with four small squares inside, like the tiles of
    // the game (placeholder drawing).
    void createGame2048Icon(lv_obj_t *parent, int slot)
    {
        lv_obj_t *icon = createIconButton(parent, slot, onGame2048Clicked);

        addBar(icon, 8, 8, -6, -6);   // top-left tile
        addBar(icon, 8, 8,  6, -6);   // top-right tile
        addBar(icon, 8, 8, -6,  6);   // bottom-left tile
        addBar(icon, 8, 8,  6,  6);   // bottom-right tile
    }
}

// Builds the Apps screen and returns it.
// The screen is created but not shown: the navigation module decides when to
// load it. Call this only while holding the display lock (or from an LVGL
// callback).
lv_obj_t *createAppsScreen()
{
    // Passing nullptr as the parent creates a brand new, separate screen.
    lv_obj_t *screen = lv_obj_create(nullptr);

    lv_obj_set_style_bg_color(screen, lv_color_hex(COLOR_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    // Add the app icons, left to right. More icons (alarm, ...) go here later.
    createStopwatchIcon(screen, 0);
    createTimerIcon(screen, 1);
    createFlashlightIcon(screen, 2);
    createAlarmIcon(screen, 3);
    createGame2048Icon(screen, 4);

    return screen;
}
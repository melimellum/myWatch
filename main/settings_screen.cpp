// settings_screen.cpp
//
// The "Settings" screen: a vertical list of full-width buttons.
// Each button opens one settings screen. Empty buttons are placeholders for
// future settings.
//
// The bottom of the screen is kept free for page dots, in case the list grows
// to several pages. The dots are hidden while there is only one page.
//
// This file does not know about the other screens' internals. It only asks
// the navigation module to go to a ScreenId, so screens stay independent of
// each other.

#include "settings_screen.h"

#include "navigation.h"   // needed for navigateTo() and ScreenId

// Custom font generated with the LVGL font converter. It is compiled as C
// code, so it must be declared with C linkage (extern "C") to be found by
// the linker from this C++ file.
extern "C" {
    extern const lv_font_t science_gothic_18;   // small font: button captions
}

// Everything in an anonymous namespace is private to this file:
// other files cannot see or accidentally use these names.
namespace
{
    // ---- Colors (format 0xRRGGBB) ----
    constexpr uint32_t COLOR_BACKGROUND = 0x000000;   // black
    constexpr uint32_t COLOR_TEXT       = 0x969696;   // light grey: captions
    constexpr uint32_t COLOR_ACCENT     = 0x00897B;   // teal: borders of real buttons, active page dot
    constexpr uint32_t COLOR_DIM        = 0x303030;   // dark grey: empty buttons, inactive page dots

    // ---- Button layout (in pixels) ----
    constexpr int BUTTON_WIDTH   = 210;   // almost the full screen width (the screen is 240 px wide)
    constexpr int BUTTON_HEIGHT  = 56;
    constexpr int BUTTON_GAP     = 12;    // vertical space between buttons
    constexpr int BUTTON_RADIUS  = 20;    // corner roundness
    constexpr int FIRST_BUTTON_Y = 28;    // distance from the top edge to the first button
                                          // (kept large because the display has rounded corners)
    // Three buttons take 3 * 56 + 2 * 12 = 192 px, from y = 28 to y = 220.
    // The remaining space below (about 60 px) is reserved for the page dots.

    // ---- Page dots (in pixels) ----
    constexpr int DOT_SIZE          = 8;
    constexpr int DOT_GAP           = 10;    // space between neighbouring dots
    constexpr int DOTS_BOTTOM_OFFSET = -18;  // distance from the bottom edge (negative = up)

    // Number of settings pages, and the page shown by this screen (0 = first).
    // While PAGE_COUNT is 1, no dots are drawn.
    constexpr int PAGE_COUNT   = 1;
    constexpr int CURRENT_PAGE = 0;

    // Called by LVGL when the brightness button is tapped.
    // It runs inside the LVGL task, which already holds the display lock,
    // so we must not take the lock here.
    // LV_DIR_LEFT means the new screen slides in from the right,
    // like after a swipe to the left.
    void onBrightnessClicked(lv_event_t *)
    {
        navigateTo(ScreenId::Brightness, LV_DIR_LEFT);
    }

    void onSetTimeClicked(lv_event_t *)
    {
        navigateTo(ScreenId::SetTime, LV_DIR_LEFT);
    }

    // One entry of the settings list.
    struct MenuItem
    {
        const char   *text;    // caption; nullptr = empty placeholder button
        lv_event_cb_t onClick; // called when the button is tapped; nullptr = does nothing
    };

    // The list, from top to bottom. To add a setting, fill in one of the empty
    // entries (and write its onClick function above).
    const MenuItem MENU_ITEMS[] = {
        { "brightness", onBrightnessClicked },
        { "set time",   onSetTimeClicked },
        { nullptr,      nullptr },
    };

    // Creates one full-width button in the given row of the list.
    //   parent - the object the button is placed in (the Settings screen)
    //   row    - position in the list: 0 = top
    //   item   - caption and tap handler (an empty item gives a dim placeholder)
    void createMenuButton(lv_obj_t *parent, int row, const MenuItem &item)
    {
        bool isEmpty = (item.text == nullptr);

        // A button is a clickable object that sends events (like "clicked").
        lv_obj_t *button = lv_button_create(parent);

        lv_obj_set_size(button, BUTTON_WIDTH, BUTTON_HEIGHT);

        // Horizontally centered, and placed lower for every row before it.
        lv_obj_align(button, LV_ALIGN_TOP_MID, 0,
                     FIRST_BUTTON_Y + row * (BUTTON_HEIGHT + BUTTON_GAP));

        // Style: a rounded rectangle with a colored border and no fill.
        // Real buttons have a teal border, empty placeholders a dim one.
        uint32_t borderColor = isEmpty ? COLOR_DIM : COLOR_ACCENT;

        lv_obj_set_style_radius(button, BUTTON_RADIUS, 0);
        lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);             // transparent background
        lv_obj_set_style_border_width(button, 2, 0);                   // 2 px border
        lv_obj_set_style_border_color(button, lv_color_hex(borderColor), 0);
        lv_obj_set_style_shadow_width(button, 0, 0);                   // remove the default shadow

        if (isEmpty)
        {
            // Nothing else to do: no caption and no reaction to taps.
            return;
        }

        // Pressed look: do not grow the button (the default theme does), show
        // a faint teal fill instead.
        lv_obj_set_style_transform_width(button, 0, LV_STATE_PRESSED);
        lv_obj_set_style_transform_height(button, 0, LV_STATE_PRESSED);
        lv_obj_set_style_bg_color(button, lv_color_hex(COLOR_ACCENT), LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(button, LV_OPA_20, LV_STATE_PRESSED);  // 20% opaque

        // The caption, centered inside the button.
        lv_obj_t *label = lv_label_create(button);
        lv_label_set_text(label, item.text);
        lv_obj_set_style_text_color(label, lv_color_hex(COLOR_TEXT), 0);
        lv_obj_set_style_text_font(label, &science_gothic_18, 0);
        lv_obj_center(label);

        if (item.onClick != nullptr)
        {
            // The last argument is optional user data, which we do not need.
            lv_obj_add_event_cb(button, item.onClick, LV_EVENT_CLICKED, nullptr);
        }
    }

    // Draws a row of small dots at the bottom center, one per page.
    // The dot of the current page is teal, the others are dark grey.
    // Does nothing if there is only one page.
    void createPageDots(lv_obj_t *parent, int count, int current)
    {
        if (count <= 1)
        {
            return;
        }

        for (int i = 0; i < count; ++i)
        {
            lv_obj_t *dot = lv_obj_create(parent);

            lv_obj_set_size(dot, DOT_SIZE, DOT_SIZE);
            lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);                  // make the square round
            lv_obj_set_style_border_width(dot, 0, 0);                           // no border
            lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);                      // fully opaque fill
            lv_obj_set_style_bg_color(dot,
                lv_color_hex(i == current ? COLOR_ACCENT : COLOR_DIM), 0);

            // Spread the dots evenly around the horizontal center: for 3 dots
            // the offsets are -step, 0 and +step, for 2 dots -step/2 and +step/2.
            int step    = DOT_SIZE + DOT_GAP;
            int offsetX = (2 * i - (count - 1)) * step / 2;

            lv_obj_align(dot, LV_ALIGN_BOTTOM_MID, offsetX, DOTS_BOTTOM_OFFSET);
        }
    }
}

// Builds the Settings screen and returns it.
// The screen is created but not shown: the navigation module decides when to
// load it. Call this only while holding the display lock (or from an LVGL
// callback).
lv_obj_t *createSettingsScreen()
{
    // Passing nullptr as the parent creates a brand new, separate screen
    // (instead of drawing on the currently active one).
    lv_obj_t *screen = lv_obj_create(nullptr);

    // Black background that fully covers the screen.
    lv_obj_set_style_bg_color(screen, lv_color_hex(COLOR_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    // The list of buttons, one per entry of MENU_ITEMS.
    const int itemCount = static_cast<int>(sizeof(MENU_ITEMS) / sizeof(MENU_ITEMS[0]));

    for (int row = 0; row < itemCount; ++row)
    {
        createMenuButton(screen, row, MENU_ITEMS[row]);
    }

    // Page dots at the bottom (hidden while there is a single page).
    createPageDots(screen, PAGE_COUNT, CURRENT_PAGE);

    return screen;
}
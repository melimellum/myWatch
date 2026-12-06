// timer_screen.cpp
//
// The "Timer" screen: a countdown timer.
//
// The screen has two looks:
//   - Setup:     two rollers (minutes and seconds) to choose the duration.
//   - Countdown: big MM:SS digits showing the remaining time.
//
// States:
//   Idle     -> the user chooses the time (setup look)
//   Running  -> counting down
//   Paused   -> stopped, can be resumed
//   Finished -> the time ran out
//
// How the time is measured (same idea as the stopwatch):
//   We store the moment of the last start and read the system clock
//   (esp_timer) when we need the time, instead of counting timer ticks.
//     elapsed   = accumulatedUs + (now - startUs)     while running
//     remaining = durationUs - elapsed
//
// The timer keeps running when the user leaves this screen. The LVGL refresh
// timer is paused while the screen is hidden (to save power). If the time runs
// out in the background, the "finished" state is noticed when the screen is
// shown again.

#include "timer_screen.h"
#include "screen_saver.h"

#include <stdio.h>
#include "esp_timer.h"     // esp_timer_get_time(): microseconds since boot
#include "time_digits.h"   // createDigitRow() / setDigitRowText(): fixed-width digits

// Custom fonts generated with the LVGL font converter. They are compiled as
// C code, so they must be declared with C linkage (extern "C").
extern "C" {
    extern const lv_font_t science_gothic_48;   // big font: the countdown
    extern const lv_font_t science_gothic_18;   // small font: rollers, captions
}

namespace
{
    // ---- Colors (format 0xRRGGBB) ----
    constexpr uint32_t COLOR_BACKGROUND = 0x000000;   // black
    constexpr uint32_t COLOR_TEXT       = 0x969696;   // light grey
    constexpr uint32_t COLOR_DIM        = 0x505050;   // dark grey: roller values that are not selected
    constexpr uint32_t COLOR_ACCENT     = 0x00897B;   // teal: start / resume, selected roller value
    constexpr uint32_t COLOR_STOP       = 0xB23B3B;   // red: pause, "time is up"

    // ---- Settings and layout ----
    constexpr uint32_t UPDATE_MS        = 100;   // how often the display is refreshed while running
    constexpr int      BUTTON_WIDTH     = 100;   // button size in pixels
    constexpr int      BUTTON_HEIGHT    = 44;
    constexpr int      BUTTONS_OFFSET_Y = -34;   // distance of the buttons from the bottom edge
    constexpr int      TIME_OFFSET_Y    = -30;   // vertical offset of the time area from the screen center
    constexpr int      ROLLER_WIDTH     = 70;
    constexpr int      ROLLER_ROWS      = 3;     // how many values are visible in a roller at once
    constexpr int      DEFAULT_MINUTES  = 1;     // initial value of the minutes roller

    enum class State { Idle, Running, Paused, Finished };

    // ---- Timer state ----
    State   state         = State::Idle;
    int64_t durationUs    = 0;   // the chosen duration, in microseconds
    int64_t startUs       = 0;   // system time of the last start / resume
    int64_t accumulatedUs = 0;   // time elapsed before the last pause
    // true while this screen is visible
    bool screenVisible = false;

    // ---- Widgets ----
    // They stay nullptr until createTimerScreen() has been called.
    lv_obj_t   *setupRow       = nullptr;   // row with the two rollers and the colon
    lv_obj_t   *minutesRoller  = nullptr;
    lv_obj_t   *secondsRoller  = nullptr;
    lv_obj_t   *countdownRow   = nullptr;   // digit row showing the remaining "MM:SS"
    lv_obj_t   *statusLabel    = nullptr;   // "time is up", visible only when finished
    lv_obj_t   *mainButton     = nullptr;   // start / pause / resume / restart
    lv_obj_t   *mainLabel      = nullptr;   // the caption inside the main button
    lv_timer_t *updateTimer    = nullptr;   // LVGL timer that refreshes the display

    // The remaining whole seconds currently shown. -1 = nothing shown yet.
    // We only redraw when this value changes.
    int lastShownSeconds = -1;

    // Shows or hides an object.
    void setVisible(lv_obj_t *obj, bool visible)
    {
        if (visible)
        {
            lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
        }
        else
        {
            lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
        }
    }

    // Changes the text color of every cell in a digit row.
    void setDigitRowColor(lv_obj_t *row, uint32_t color)
    {
        uint32_t count = lv_obj_get_child_count(row);

        for (uint32_t i = 0; i < count; ++i)
        {
            lv_obj_set_style_text_color(lv_obj_get_child(row, i), lv_color_hex(color), 0);
        }
    }

    // The screen stays on only while the countdown is running AND the user is
    // looking at this screen. On other screens it dims as usual.
    void updateKeepAwake()
    {
        screenSaverKeepAwake(KeepAwakeSource::Timer, state == State::Running && screenVisible);
    }

    // Returns the remaining time in microseconds (never below 0).
    int64_t remainingUs()
    {
        int64_t elapsed = accumulatedUs;

        if (state == State::Running)
        {
            elapsed += esp_timer_get_time() - startUs;
        }

        int64_t remaining = durationUs - elapsed;
        return remaining > 0 ? remaining : 0;
    }

    // Reads the duration chosen with the two rollers, in microseconds.
    int64_t readSetupDurationUs()
    {
        // The selected index of a roller equals its value (0..59), because
        // the options are "00".."59".
        int minutes = static_cast<int>(lv_roller_get_selected(minutesRoller));
        int seconds = static_cast<int>(lv_roller_get_selected(secondsRoller));

        return static_cast<int64_t>(minutes * 60 + seconds) * 1000000;
    }

    // Makes the whole screen match the current state: which look is visible,
    // the caption and color of the main button, the color of the digits.
    void applyState()
    {
        bool isIdle     = (state == State::Idle);
        bool isFinished = (state == State::Finished);

        setVisible(setupRow, isIdle);
        setVisible(countdownRow, !isIdle);
        setVisible(statusLabel, isFinished);

        // Red digits when the time is up, normal color otherwise.
        setDigitRowColor(countdownRow, isFinished ? COLOR_STOP : COLOR_TEXT);

        // The main button changes its meaning with the state.
        const char *caption = "start";
        uint32_t    color   = COLOR_ACCENT;

        switch (state)
        {
        case State::Idle:     caption = "start";   color = COLOR_ACCENT; break;
        case State::Running:  caption = "pause";   color = COLOR_STOP;   break;
        case State::Paused:   caption = "resume";  color = COLOR_ACCENT; break;
        case State::Finished: caption = "restart"; color = COLOR_ACCENT; break;
        }

        lv_label_set_text(mainLabel, caption);
        lv_obj_set_style_border_color(mainButton, lv_color_hex(color), 0);
        lv_obj_set_style_text_color(mainLabel, lv_color_hex(color), 0);
    }

    // Updates the countdown digits, and detects when the time has run out.
    void refresh()
    {
        // Nothing to show in the setup look.
        if (state == State::Idle)
        {
            return;
        }

        // The time ran out: switch to the finished state.
        if (state == State::Running && remainingUs() <= 0)
        {
            state = State::Finished;
            accumulatedUs = durationUs;
            lv_timer_pause(updateTimer);
            applyState();
            updateKeepAwake();
        }

        // Round UP to whole seconds, so "00:01" stays on screen until the very
        // end and "00:00" appears exactly when the time is over.
        int totalSeconds = static_cast<int>((remainingUs() + 999999) / 1000000);

        if (totalSeconds != lastShownSeconds)
        {
            lastShownSeconds = totalSeconds;

            char buffer[16];
            snprintf(buffer, sizeof(buffer), "%02d:%02d", totalSeconds / 60, totalSeconds % 60);
            setDigitRowText(countdownRow, buffer);
        }
    }

    // ---- Event callbacks ----
    // All callbacks below run inside the LVGL task, which already holds the
    // display lock, so we must not take the lock here.

    // Called by the LVGL timer every UPDATE_MS while the timer is running
    // and the screen is visible.
    void onTimer(lv_timer_t *)
    {
        refresh();
    }

    // Called when the main button is tapped. What it does depends on the state.
    void onMainClicked(lv_event_t *)
    {
        switch (state)
        {
        case State::Idle:
            // Start a new countdown with the duration chosen on the rollers.
            durationUs = readSetupDurationUs();
            if (durationUs <= 0)
            {
                return;   // 00:00 chosen: there is nothing to count
            }
            accumulatedUs = 0;
            startUs = esp_timer_get_time();
            state = State::Running;
            lastShownSeconds = -1;
            lv_timer_resume(updateTimer);
            break;

        case State::Running:
            // Pause: save the time elapsed so far.
            accumulatedUs += esp_timer_get_time() - startUs;
            state = State::Paused;
            lv_timer_pause(updateTimer);
            break;

        case State::Paused:
            // Continue counting from where we stopped.
            startUs = esp_timer_get_time();
            state = State::Running;
            lv_timer_resume(updateTimer);
            break;

        case State::Finished:
            // Run the same duration again.
            accumulatedUs = 0;
            startUs = esp_timer_get_time();
            state = State::Running;
            lastShownSeconds = -1;
            lv_timer_resume(updateTimer);
            break;
        }

        applyState();
        updateKeepAwake();
        refresh();   // show the exact value immediately, without waiting for the timer
    }

    // Called when the reset button is tapped: go back to choosing the time.
    // The rollers keep the last chosen values.
    void onResetClicked(lv_event_t *)
    {
        state = State::Idle;
        accumulatedUs = 0;
        lastShownSeconds = -1;
        lv_timer_pause(updateTimer);

        applyState();
        updateKeepAwake();
    }

    // Called by LVGL when this screen becomes visible (after the slide
    // animation has finished).
    void onScreenLoaded(lv_event_t *)
    {
        screenVisible = true;

        // Show the real value. If the time ran out while the screen was hidden,
        // refresh() switches to the finished state here.
        refresh();

        if (state == State::Running)
        {
            lv_timer_resume(updateTimer);
        }

        updateKeepAwake();
    }

    void onScreenUnloaded(lv_event_t *)
    {
        screenVisible = false;
        lv_timer_pause(updateTimer);

        updateKeepAwake();
    }

    // ---- Widget helpers ----

    // Creates a text label with the given font, color and text.
    lv_obj_t *createLabel(lv_obj_t *parent, const lv_font_t *font,
                          uint32_t color, const char *text)
    {
        lv_obj_t *label = lv_label_create(parent);

        lv_label_set_text(label, text);
        lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
        lv_obj_set_style_text_font(label, font, 0);

        return label;
    }

    // Creates an invisible container that places its children in a horizontal row.
    //   parent    - the object the row will be placed in
    //   columnGap - horizontal space between the children, in pixels
    lv_obj_t *createRow(lv_obj_t *parent, int columnGap)
    {
        lv_obj_t *row = lv_obj_create(parent);

        // Make the container invisible: no background, no border, no padding.
        lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_all(row, 0, 0);
        lv_obj_set_style_pad_column(row, columnGap, 0);

        // Disable scrolling, so no scrollbars appear.
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);

        // Flex layout: children are placed one after another, left to right,
        // and centered in every direction.
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row,
            LV_FLEX_ALIGN_CENTER,
            LV_FLEX_ALIGN_CENTER,
            LV_FLEX_ALIGN_CENTER);

        return row;
    }

    // Creates a roller with the values "00".."59" (it wraps around endlessly).
    //   selected - the value that is selected at the start
    lv_obj_t *createRoller(lv_obj_t *parent, int selected)
    {
        // Build the option text "00\n01\n...\n59" (one value per line).
        char options[190];
        int  pos = 0;

        for (int i = 0; i < 60; ++i)
        {
            if (i < 59)
            {
                pos += snprintf(options + pos, sizeof(options) - pos, "%02d\n", i);
            }
            else
            {
                pos += snprintf(options + pos, sizeof(options) - pos, "%02d", i);
            }
        }

        lv_obj_t *roller = lv_roller_create(parent);

        // INFINITE mode: after 59 comes 00 again, so there are no hard ends.
        lv_roller_set_options(roller, options, LV_ROLLER_MODE_INFINITE);
        lv_roller_set_visible_row_count(roller, ROLLER_ROWS);
        lv_roller_set_selected(roller, selected, LV_ANIM_OFF);
        lv_obj_set_width(roller, ROLLER_WIDTH);

        // A roller has two parts, and each part has its own style:
        //   LV_PART_MAIN     - the whole widget, including the values that are not selected
        //   LV_PART_SELECTED - the highlighted value in the middle
        lv_obj_set_style_bg_opa(roller, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(roller, 0, 0);
        lv_obj_set_style_text_line_space(roller, 14, 0);   // extra space between the rows

        lv_obj_set_style_text_font(roller, &science_gothic_18, LV_PART_MAIN);
        lv_obj_set_style_text_color(roller, lv_color_hex(COLOR_DIM), LV_PART_MAIN);

        lv_obj_set_style_text_font(roller, &science_gothic_18, LV_PART_SELECTED);
        lv_obj_set_style_text_color(roller, lv_color_hex(COLOR_ACCENT), LV_PART_SELECTED);
        lv_obj_set_style_bg_opa(roller, LV_OPA_TRANSP, LV_PART_SELECTED);   // remove the default highlight fill

        return roller;
    }

    // Creates one round button with a colored border and a text caption.
    //   parent   - the object the button is placed in
    //   text     - the caption
    //   color    - color of the border and the caption (format 0xRRGGBB)
    //   onClick  - function to call when the button is tapped
    //   outLabel - optional (may be nullptr): receives the caption label, so the
    //              caller can change the text later
    lv_obj_t *createButton(lv_obj_t *parent, const char *text,
                           uint32_t color, lv_event_cb_t onClick,
                           lv_obj_t **outLabel)
    {
        lv_obj_t *button = lv_button_create(parent);

        lv_obj_set_size(button, BUTTON_WIDTH, BUTTON_HEIGHT);

        // Style: a pill shape with a colored border and no fill.
        lv_obj_set_style_radius(button, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(button, 2, 0);
        lv_obj_set_style_border_color(button, lv_color_hex(color), 0);
        lv_obj_set_style_shadow_width(button, 0, 0);

        // Pressed look: do not grow the button (the default theme does), show
        // a faint fill of the button's own color instead.
        lv_obj_set_style_transform_width(button, 0, LV_STATE_PRESSED);
        lv_obj_set_style_transform_height(button, 0, LV_STATE_PRESSED);
        lv_obj_set_style_bg_color(button, lv_color_hex(color), LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(button, LV_OPA_20, LV_STATE_PRESSED);

        lv_obj_t *label = lv_label_create(button);
        lv_label_set_text(label, text);
        lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
        lv_obj_set_style_text_font(label, &science_gothic_18, 0);
        lv_obj_center(label);

        lv_obj_add_event_cb(button, onClick, LV_EVENT_CLICKED, nullptr);

        if (outLabel != nullptr)
        {
            *outLabel = label;
        }

        return button;
    }
}

// Builds the timer screen and returns it.
// The screen is created but not shown: the navigation module decides when to
// load it. Call this only while holding the display lock (or from an LVGL
// callback).
lv_obj_t *createTimerScreen()
{
    // Passing nullptr as the parent creates a brand new, separate screen.
    lv_obj_t *screen = lv_obj_create(nullptr);

    lv_obj_set_style_bg_color(screen, lv_color_hex(COLOR_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    // ---- Setup look: [minutes roller] : [seconds roller] ----
    setupRow = createRow(screen, 8);
    lv_obj_set_size(setupRow, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_align(setupRow, LV_ALIGN_CENTER, 0, TIME_OFFSET_Y);

    minutesRoller = createRoller(setupRow, DEFAULT_MINUTES);
    createLabel(setupRow, &science_gothic_18, COLOR_TEXT, ":");
    secondsRoller = createRoller(setupRow, 0);

    // ---- Countdown look: big MM:SS ----
    // Each digit sits in its own fixed-width cell (see time_digits.cpp), so
    // the text does not jump sideways when the digits change.
    countdownRow = createDigitRow(screen, &science_gothic_48, COLOR_TEXT, "00:00");
    lv_obj_align(countdownRow, LV_ALIGN_CENTER, 0, TIME_OFFSET_Y);

    // ---- Status text, visible only when the time is up ----
    statusLabel = createLabel(screen, &science_gothic_18, COLOR_STOP, "time is up");
    lv_obj_align(statusLabel, LV_ALIGN_CENTER, 0, 30);

    // ---- Button row: main button and reset ----
    lv_obj_t *buttonRow = createRow(screen, 12);
    // Exactly the size of two buttons plus the 12 px gap between them.
    lv_obj_set_size(buttonRow, 2 * BUTTON_WIDTH + 12, BUTTON_HEIGHT);
    lv_obj_align(buttonRow, LV_ALIGN_BOTTOM_MID, 0, BUTTONS_OFFSET_Y);

    mainButton = createButton(buttonRow, "start", COLOR_ACCENT, onMainClicked, &mainLabel);
    createButton(buttonRow, "reset", COLOR_TEXT, onResetClicked, nullptr);

    // ---- Refresh timer ----
    // Created paused: it only needs to run while the countdown is running
    // and this screen is visible.
    updateTimer = lv_timer_create(onTimer, UPDATE_MS, nullptr);
    lv_timer_pause(updateTimer);

    // Tell LVGL to call our functions when this screen appears and disappears.
    lv_obj_add_event_cb(screen, onScreenLoaded,   LV_EVENT_SCREEN_LOADED,   nullptr);
    lv_obj_add_event_cb(screen, onScreenUnloaded, LV_EVENT_SCREEN_UNLOADED, nullptr);

    // Start in the setup look.
    state = State::Idle;
    lastShownSeconds = -1;
    applyState();

    return screen;
}
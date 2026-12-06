// game2048_screen.cpp
//
// The 2048 game screen: draws the 4 x 4 board. It asks game2048.cpp what
// number is in every cell and shows it. It does not know the rules.

#include "game2048_screen.h"
#include "navigation.h"         // navigateTo() and ScreenId
#include "time_edit_common.h"   // createPillButton() and shared colors

#include <stdio.h>
#include "game2048.h"

// Custom font generated with the LVGL font converter. It is compiled as C
// code, so it must be declared with C linkage (extern "C").
extern "C" {
    extern const lv_font_t science_gothic_18;
}

// Everything in an anonymous namespace is private to this file.
namespace
{
    constexpr uint32_t COLOR_BACKGROUND = 0x000000;   // black
    constexpr uint32_t COLOR_TEXT       = 0xEEEEEE;   // almost white: the numbers on the tiles
    constexpr uint32_t COLOR_TITLE      = 0x969696;

    // ---- Layout (in pixels) ----
    constexpr int CELL_SIZE = 38;   // width and height of one cell
    constexpr int CELL_GAP  = 6;    // space between cells
    constexpr int BOARD_PX  = BOARD_SIZE * CELL_SIZE + (BOARD_SIZE - 1) * CELL_GAP;   // 4*48 + 3*8 = 216
    constexpr int BOARD_TOP = 72;   // distance from the top edge of the screen to the board

    // Tile colors. The index is how many times the number was doubled:
    // 0 (empty), 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048.
    constexpr int TILE_COLOR_COUNT = 12;
    const uint32_t TILE_COLORS[TILE_COLOR_COUNT] = {
        0x1E1E1E,   // empty
        0x2A3B3A,   // 2
        0x2F5753,   // 4
        0x00695C,   // 8
        0x00897B,   // 16
        0x26A69A,   // 32
        0x4DB6AC,   // 64
        0xB2A04A,   // 128
        0xC9A227,   // 256
        0xE0B100,   // 512
        0xE67E22,   // 1024
        0xD9534F    // 2048
    };

    // The widgets of every cell. They stay nullptr until createGame2048Screen()
    // has been called.
    lv_obj_t *cells[BOARD_SIZE][BOARD_SIZE]  = {};   // the colored squares
    lv_obj_t *labels[BOARD_SIZE][BOARD_SIZE] = {};   // the numbers inside them

    // Returns the color for a tile value.
    uint32_t colorForValue(int value)
    {
        // Count how many times we can halve the value until it becomes 1:
        // 2 -> 1 time, 4 -> 2 times, 8 -> 3 times, and so on. 0 stays 0.
        int index = 0;
        while (value > 1)
        {
            value /= 2;
            ++index;
        }

        if (index >= TILE_COLOR_COUNT)
        {
            index = TILE_COLOR_COUNT - 1;   // bigger than 2048: use the last color
        }

        return TILE_COLORS[index];
    }

    // Reads the board and shows it on the screen.
    void drawBoard()
    {
        for (int row = 0; row < BOARD_SIZE; ++row)
        {
            for (int column = 0; column < BOARD_SIZE; ++column)
            {
                int value = game2048GetCell(row, column);

                lv_obj_set_style_bg_color(cells[row][column],
                                          lv_color_hex(colorForValue(value)), 0);

                if (value == 0)
                {
                    lv_label_set_text(labels[row][column], "");   // empty cell: no number
                }
                else
                {
                    char buffer[16];
                    snprintf(buffer, sizeof(buffer), "%d", value);
                    lv_label_set_text(labels[row][column], buffer);
                }
            }
        }
    }

        // Called by LVGL when the user swipes on the screen. It runs inside the
    // LVGL task, which already holds the display lock.
    void onGesture(lv_event_t *e)
    {
        // The event knows which input device (the touch screen) made the swipe,
        // and the input device knows the direction of the swipe.
        lv_indev_t *indev = lv_event_get_indev(e);
        if (indev == nullptr)
        {
            return;
        }

        bool moved = false;

        switch (lv_indev_get_gesture_dir(indev))
        {
        case LV_DIR_LEFT:   moved = game2048Move(MoveDirection::Left);  break;
        case LV_DIR_RIGHT:  moved = game2048Move(MoveDirection::Right); break;
        case LV_DIR_TOP:    moved = game2048Move(MoveDirection::Up);    break;
        case LV_DIR_BOTTOM: moved = game2048Move(MoveDirection::Down);  break;
        default: break;
        }

        // Redraw only if the board really changed.
        if (moved)
        {
            drawBoard();
        }
    }

    // Called when the "<" button is tapped: leave the game.
    void onBackClicked(lv_event_t *)
    {
        navigateTo(ScreenId::Apps, LV_DIR_RIGHT);
    }

    // Called by LVGL when this screen starts to appear: start a new game and
    // draw it. It runs inside the LVGL task, which already holds the display lock.
    void onScreenLoadStart(lv_event_t *)
    {
        game2048Reset();
        drawBoard();
    }
}

// Builds the screen and returns it.
// The screen is created but not shown: the navigation module decides when to
// load it. Call this only while holding the display lock (or from an LVGL
// callback).
lv_obj_t *createGame2048Screen()
{
    // Passing nullptr as the parent creates a brand new, separate screen.
    lv_obj_t *screen = lv_obj_create(nullptr);

    lv_obj_set_style_bg_color(screen, lv_color_hex(COLOR_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    // The title "2048" at the top of the screen, in white.
    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "2048");
    lv_obj_set_style_text_color(title, lv_color_hex(COLOR_TITLE), 0);
    lv_obj_set_style_text_font(title, &science_gothic_18, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 8);   // top center, 8 px from the top edge

    // The "<" button in the top-left corner: leaves the game.
    lv_obj_t *backLabel = nullptr;
    lv_obj_t *backButton = createPillButton(screen, 44, 34, onBackClicked, &backLabel);
    lv_obj_align(backButton, LV_ALIGN_TOP_LEFT, 14, 14);
    setPillLook(backButton, backLabel, "x", EDIT_COLOR_ACCENT);

    // The board: an invisible square that holds all 16 cells.
    lv_obj_t *board = lv_obj_create(screen);
    lv_obj_set_size(board, BOARD_PX, BOARD_PX);
    lv_obj_align(board, LV_ALIGN_TOP_MID, 0, BOARD_TOP);
    lv_obj_set_style_bg_opa(board, LV_OPA_TRANSP, 0);    // no background
    lv_obj_set_style_border_width(board, 0, 0);          // no border
    lv_obj_set_style_pad_all(board, 0, 0);               // no inner space
    lv_obj_remove_flag(board, LV_OBJ_FLAG_SCROLLABLE);   // no scrollbars

    // Create the 16 cells: for every row, for every column.
    for (int row = 0; row < BOARD_SIZE; ++row)
    {
        for (int column = 0; column < BOARD_SIZE; ++column)
        {
            lv_obj_t *cell = lv_obj_create(board);

            lv_obj_set_size(cell, CELL_SIZE, CELL_SIZE);

            // The position inside the board (from its top-left corner):
            // every next column moves the cell right by one cell plus a gap,
            // every next row moves it down by the same amount.
            lv_obj_set_pos(cell,
                           column * (CELL_SIZE + CELL_GAP),
                           row    * (CELL_SIZE + CELL_GAP));

            lv_obj_set_style_radius(cell, 6, 0);              // slightly rounded corners
            lv_obj_set_style_border_width(cell, 0, 0);        // no border
            lv_obj_set_style_pad_all(cell, 0, 0);             // no inner space
            lv_obj_set_style_bg_opa(cell, LV_OPA_COVER, 0);   // fully opaque fill
            lv_obj_remove_flag(cell, LV_OBJ_FLAG_SCROLLABLE);

            // The number inside the cell, in the middle.
            lv_obj_t *label = lv_label_create(cell);
            lv_label_set_text(label, "");
            lv_obj_set_style_text_color(label, lv_color_hex(COLOR_TEXT), 0);
            lv_obj_set_style_text_font(label, &science_gothic_18, 0);
            lv_obj_center(label);

            // Remember the widgets, so drawBoard() can change them later.
            cells[row][column]  = cell;
            labels[row][column] = label;
        }
    }

    // Start a new game every time the screen starts to appear.
    lv_obj_add_event_cb(screen, onScreenLoadStart, LV_EVENT_SCREEN_LOAD_START, nullptr);
    // React to swipes on the screen.
    lv_obj_add_event_cb(screen, onGesture, LV_EVENT_GESTURE, nullptr);

    return screen;
}
// logic for 2048 game

#include "game2048.h"

#include "esp_random.h"

namespace
{
    // set up a board
    int board[BOARD_SIZE][BOARD_SIZE];

    // the score of the current game
    int score = 0;

    // put a given value at a random empty cell
    void fillOutCell(int value)
    {
        // does board has empty cells at all?
        // count how many empty cells the board has
        int emptyCount = 0;

        for (int row = 0; row < BOARD_SIZE; ++row)
        {
            for (int column = 0; column < BOARD_SIZE; ++column)
            {
                if (board[row][column] == 0)
                {
                    ++emptyCount;
                }
            }
        }

        // if there is no empty cells we cannot add new number at the board
        if (emptyCount == 0)
        {
            return;
        }

        // now we need randomly pick one of empty cells
        // ex. emptyCount = 3, we choose 0,1 or 2 and fill that cell with value
        int cell = static_cast<int>(esp_random() % emptyCount); //static_cast<int> converts the result to int type

        // again loop throug the board, count empty cells and fill out the one that count == cell
        // ex. if cell = 1, we would fill out the second empty
        for (int row = 0; row < BOARD_SIZE; ++row)
        {
            for (int column = 0; column < BOARD_SIZE; ++column)
            {
                if (board[row][column] == 0)
                {
                    if (cell == 0)
                    {
                        board[row][column] = value;
                        return;
                    }
                    --cell;
                }
            }
        }
    }

    // when we swipe in any direction we can illustrate it as 4 separate lines and its numbers move left
    // so we should move all numbers to left and merge equal neighbors and calculate the score
    bool slideLine(int line[BOARD_SIZE], int *scoreGained)
    {
        int result[BOARD_SIZE] = {0, 0, 0, 0}; // would be the final line, temporary 
        int indexResult = 0; // how many not 0 numbers in result; if we wanna merge we do indexResult - 1 (to previous)
        bool wasMerged = false; // if previous number when we check in result was merged
        int gained = 0; // first do all calculation and then change the score variable

        // line = [2, 0, 2, 4]
        // we should go from left - add not empty numbers to result - 
        // - if the new number == the previous number in result AND the previous one was not merged than we merge new one to previous -
        // - the score increases to number * 2 so basicaly the merged number
        for (int i = 0; i < BOARD_SIZE; ++i)
        {
            int value = line[i];

            if (value == 0)
            { 
                continue; // skip empty cell
            }

            // again: merge if we have at least one number in result already
            // if that number and a value is equal
            // if that number wasMerged == false
            // -> index for result
            // line[0] = 2; result[0] = 2; indexResult += 1; indexResult = 1;
            // line[1] = 0; skip
            // line[2] = 2; result[0] = 2 + 2 -> result[indexResult - 1]
            // line[3] = 4; result[1] = 4; using indexResult = 1
            if (indexResult > 0 &&  result[indexResult - 1] == value && wasMerged == false)
            {
                result[indexResult - 1] = value * 2;
                wasMerged = true;
                gained += value * 2;
            }
            else
            {
                result[indexResult] = value;
                ++indexResult;
                wasMerged = false;
            }
        }

        // copy result to initial line and check if we have changes in line
        bool lineChanged = false;

        for (int i = 0; i < BOARD_SIZE; ++i)
        {
            if (line[i] != result[i])
            {
                lineChanged = true;
            }
            line[i] = result[i];
        }

        *scoreGained = gained;
        return lineChanged;
    }

    // as slideLine() always move line to the left
    // we should rotate line:
    // if swipe left (<-) - read line from left to right
    // if swipe right - read line from right to left
    // if swipe up - read line from up to down
    // if swipe down - read line from down to up

    // (0, 0) (0, 1) (0, 2) (0, 3)
    // (1, 0) (1, 1) (1, 2) (1, 3)
    // (2, 0) (2, 1) (2, 2) (2, 3)
    // (3, 0) (3, 1) (3, 2) (3, 3)
    // left: row, column
    // right: row, BOARD_SIZE - 1 - column
    // up: column, row
    // down: BOARD_SIZE - 1 - column, row

    int returnRow(MoveDirection direction, int row, int column)
    {
        switch (direction)
        {
        case MoveDirection::Left: return row;
        case MoveDirection::Right: return row;
        case MoveDirection::Up: return column;
        case MoveDirection::Down: return BOARD_SIZE - 1 - column;
        }

        return 0;
    }

    int returnColumn(MoveDirection direction, int row, int column)
    {
        switch (direction)
        {
        case MoveDirection::Left: return column;
        case MoveDirection::Right: return BOARD_SIZE - 1 - column;
        case MoveDirection::Up: return row;
        case MoveDirection::Down: return row;
        }

        return 0;
    }
}

// clear the board and put two 2 at random cells on it
void game2048Reset()
{
    // clear every cell
    for (int row = 0; row < BOARD_SIZE; ++row)
    {
        for (int column = 0; column < BOARD_SIZE; ++column)
        {
            board[row][column] = 0;
        }
    }

    score = 0;

    // the game starts with two 2s at the board somewhere
    fillOutCell(2);
    fillOutCell(2);
}

// return the number in a cell
int game2048GetCell(int row, int column)
{
    // safety check
    if (row < 0 || row >= BOARD_SIZE || column < 0 || column >= BOARD_SIZE)
    {
        return 0;
    }

    return board[row][column];
}

// get score
int game2048GetScore()
{
    return score;
}

bool game2048Move(MoveDirection direction)
{
    bool boardChanged = false;

    // we have 4 separate lines ...
    for (int row = 0; row < BOARD_SIZE; ++row)
    {
        // create a line and pick 4 numbers from a board for that line
        int line[BOARD_SIZE];

        // ... with four numbers ...
        for (int column = 0; column < BOARD_SIZE; ++column)
        {
            // ... thay we pick up from the board dependending on direction
            line[column] = board[returnRow(direction, row, column)][returnColumn(direction, row, column)];
        }

        // slide and merge
        int gained = 0;

        if (slideLine(line, &gained))
        {
            boardChanged = true;
        }

        score += gained;

        // return result to board
        for (int column = 0; column < BOARD_SIZE; ++column)
        {
            board[returnRow(direction, row, column)][returnColumn(direction, row, column)] = line[column];
        }
    }

    // if we changed board we add new number
    // 4 or 2
    if (boardChanged)
    {
        fillOutCell(esp_random() % 10 == 0 ? 4 : 2);
    }

    return boardChanged;
}
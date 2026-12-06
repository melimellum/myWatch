#pragma once

// set up board size
constexpr int BOARD_SIZE = 4;

// move directions
enum class MoveDirection
{
    Left,
    Right,
    Up,
    Down
};

// clear the board and put two 2 at random cells on it
void game2048Reset();

// return the number in a cell
int game2048GetCell(int row, int column);

// get score
int game2048GetScore();

// returns true if the board
bool game2048Move(MoveDirection direction);
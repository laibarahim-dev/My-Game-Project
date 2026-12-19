// ============================================================
//  game.cpp  -  RUSH HOUR (1 player taxi game)
//
//  BUILD & RUN:   make   ->   ./game
//
//  Game states (gState):
//    0 = MAIN MENU            (1 = play, 2 = leaderboard, Esc = exit)
//    1 = LEADERBOARD
//    2 = CHOOSE TAXI COLOR    (1 yellow, 2 red, 3 random)
//    3 = ENTER NAME
//    4 = PLAYING
//    5 = GAME OVER
// ============================================================

#include "util.h"
#include <iostream>
#include <fstream>
#include <string>
#include <cmath>
using namespace std;

// ---------------- constants ----------------
const int N   = 20;      // board is N x N cells
const int CS  = 40;      // cell size in pixels
const int BX  = 20;      // board left edge (pixels)
const int BY  = 20;      // board bottom edge (pixels)

const int MAXCARS = 4;
const int MAXOBS  = 8;
const int MAXPASS = 5;
const int MINPASS = 3;

const int MENU = 0, BOARD = 1, COLORSEL = 2, NAMEIN = 3, PLAYING = 4, GAMEOVER = 5;

// ---------------- board map ('#' = building, '.' = road) ----------------
const char* layout[N] = {
    "....................",
    ".###.####.#####.###.",
    ".###.####.#####.###.",
    "....................",
    ".##.#####.##.####.#.",
    ".##.#####.##.####.#.",
    ".##.......##......#.",
    ".##.#####.##.####.#.",
    "....#####....####...",
    ".####...#.##.....##.",
    ".####.#.#.##.###.##.",
    "......#.............",
    ".##.###.####.#.###..",
    ".##.###.####.#.###..",
    ".##.....####.#......",
    ".##.###.####.#.###..",
    "....###......#.###..",
    ".##.....####....###.",
    ".##.###.####.##.....",
    "...................."
};
bool building[N][N];     // true if cell is a building

// ---------------- game data ----------------
int  gState = MENU;

// taxi (row 0 = top of board, col 0 = left)
int  taxiR = 0, taxiC = 0;
int  taxiColor = YELLOW;
string playerName = "";

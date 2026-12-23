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
int  money = 0;
int  lives = 3;
int  timeLeft = 120;           // seconds
int  tickCount = 0;

// carrying a passenger?
bool carrying = false;
int  destR = 0, destC = 0;     // destination of the passenger being carried
int  pickR = 0, pickC = 0;     // where passenger was picked (for fare)

// other cars
int  carR[MAXCARS], carC[MAXCARS];
int  carCol[MAXCARS];

// obstacles (trees)
int  obsR[MAXOBS], obsC[MAXOBS];
int  numObs = 0;

// passengers waiting
int  pasR[MAXPASS], pasC[MAXPASS];
bool pasAlive[MAXPASS];

// leaderboard (size 5, sorted high -> low)
string hsName[5];
int    hsScore[5];
int    hsCount = 0;

string message = "";           // short message shown on the side panel
int    msgTimer = 0;

// ============================================================
//  Helper functions
// ============================================================
void SetCanvasSize(int width, int height) {
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, width, 0, height, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

// cell -> pixel (bottom-left corner of the cell)
int cellX(int c) { return BX + c * CS; }
int cellY(int r) { return BY + (N - 1 - r) * CS; }

bool inBoard(int r, int c) { return r >= 0 && r < N && c >= 0 && c < N; }

void showMsg(string m) { message = m; msgTimer = 20; }
// ---------------- leaderboard file handling ----------------
void loadScores() {
    hsCount = 0;
    ifstream fin("highscores.txt");
    if (!fin) return;                         // first time: file doesn't exist -> empty
    string nm; int sc;
    while (hsCount < 5 && fin >> nm >> sc) {
        hsName[hsCount] = nm;
        hsScore[hsCount] = sc;
        hsCount++;
    }
    fin.close();
}

void saveScores() {
    ofstream fout("highscores.txt");
    for (int i = 0; i < hsCount; i++)
        fout << hsName[i] << " " << hsScore[i] << endl;
    fout.close();
}

// insert current score; lowest is dropped if the list is full
void updateScores() {
    int pos = hsCount;
    for (int i = 0; i < hsCount; i++)
        if (money > hsScore[i]) { pos = i; break; }
    if (pos >= 5) return;                     // not good enough
    int last = (hsCount < 5) ? hsCount : 4;
    for (int i = last; i > pos; i--) {
        hsName[i] = hsName[i - 1];
        hsScore[i] = hsScore[i - 1];
    }
    hsName[pos] = playerName;
    hsScore[pos] = money;
    if (hsCount < 5) hsCount++;
    saveScores();
}

// ---------------- occupancy checks ----------------
bool obstacleAt(int r, int c) {
    for (int i = 0; i < numObs; i++) if (obsR[i] == r && obsC[i] == c) return true;
    return false;
}
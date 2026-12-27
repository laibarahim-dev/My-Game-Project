//Roll No:260201096
//Name:Laiba Rahim
//Course:Programming Fundamentals(CS07-A)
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
}int carAt(int r, int c) {
    for (int i = 0; i < MAXCARS; i++) if (carR[i] == r && carC[i] == c) return i;
    return -1;
}
int passengerAt(int r, int c) {
    for (int i = 0; i < MAXPASS; i++) if (pasAlive[i] && pasR[i] == r && pasC[i] == c) return i;
    return -1;
}
bool cellFree(int r, int c) {   // free for placing something new
    if (!inBoard(r, c) || building[r][c]) return false;
    if (r == taxiR && c == taxiC) return false;
    if (obstacleAt(r, c) || carAt(r, c) >= 0 || passengerAt(r, c) >= 0) return false;
    if (carrying && r == destR && c == destC) return false;
    return true;
}

// do all free road cells stay connected? (used so obstacles never seal off the map)
bool roadsConnected() {
    bool seen[N][N];
    for (int i = 0; i < N; i++) for (int j = 0; j < N; j++) seen[i][j] = false;
    int qr[N * N], qc[N * N], head = 0, tail = 0, total = 0;
    for (int i = 0; i < N; i++) for (int j = 0; j < N; j++)
        if (!building[i][j] && !obstacleAt(i, j)) total++;
    if (building[0][0] || obstacleAt(0, 0)) return false;
    qr[tail] = 0; qc[tail] = 0; tail++; seen[0][0] = true;
    int dr[4] = {1, -1, 0, 0}, dc[4] = {0, 0, 1, -1}, cnt = 0;
    while (head < tail) {
        int r = qr[head], c = qc[head]; head++; cnt++;
        for (int d = 0; d < 4; d++) {
            int a = r + dr[d], b = c + dc[d];
            if (inBoard(a, b) && !seen[a][b] && !building[a][b] && !obstacleAt(a, b)) {
                seen[a][b] = true; qr[tail] = a; qc[tail] = b; tail++;
            }
        }
    }
    return cnt == total;
}

// random free road cell (not too close to the taxi start)
void randomFreeCell(int &r, int &c) {
    do {
        r = GetRandInRange(0, N);
        c = GetRandInRange(0, N);
    } while (!cellFree(r, c) || (r < 3 && c < 3));
}

void spawnPassenger() {
    for (int i = 0; i < MAXPASS; i++) {
        if (!pasAlive[i]) {
            randomFreeCell(pasR[i], pasC[i]);
            pasAlive[i] = true;
            return;
        }
    }
}
int countPassengers() {
    int n = 0;
    for (int i = 0; i < MAXPASS; i++) if (pasAlive[i]) n++;
    return n;
}

// ============================================================
//  Start a new game
// ============================================================
void startGame() {
    for (int r = 0; r < N; r++)
        for (int c = 0; c < N; c++)
            building[r][c] = (layout[r][c] == '#');

    taxiR = 0; taxiC = 0;
    money = 0; lives = 3; timeLeft = 120; tickCount = 0;
    carrying = false; message = ""; msgTimer = 0;
    numObs = 0;

    for (int i = 0; i < MAXCARS; i++) { carR[i] = -1; carC[i] = -1; }
    for (int i = 0; i < MAXPASS; i++) pasAlive[i] = false;
// obstacles: only keep a tree if the roads stay connected
    int tries = 0;
    while (numObs < 6 && tries < 500) {
        tries++;
        int r, c;
        randomFreeCell(r, c);
        obsR[numObs] = r; obsC[numObs] = c; numObs++;
        if (!roadsConnected()) numObs--;       // undo
    }
    // other cars (green / blue / ...)
    int cc[MAXCARS] = {GREEN, BLUE, DARK_ORCHID, ORANGE};
        for (int i = 0; i < MAXCARS; i++) {
        int r, c;
        randomFreeCell(r, c);
        carR[i] = r; carC[i] = c;
        carCol[i] = cc[i];
    }
    // 3 to 5 passengers
    int want = GetRandInRange(MINPASS, MAXPASS + 1);
    for (int i = 0; i < want; i++) spawnPassenger();

    gState = PLAYING;
}

void endGame() {
    updateScores();
    gState = GAMEOVER;
}
// ============================================================
//  Gameplay logic
// ============================================================
void moveTaxi(int dr, int dc) {
    int nr = taxiR + dr, nc = taxiC + dc;
    if (!inBoard(nr, nc) || building[nr][nc]) return;      // wall / building
    if (obstacleAt(nr, nc)) { showMsg("Tree in the way!"); return; }

    if (carAt(nr, nc) >= 0) {                              // crashed into a car
        lives--;
        money -= 5; if (money < 0) money = 0;
        showMsg("Crash! -5$  -1 life");
        if (lives <= 0) endGame();
        return;
    }

    taxiR = nr; taxiC = nc;

    // pick up a passenger
    int p = passengerAt(taxiR, taxiC);
    if (p >= 0 && !carrying) {
        pasAlive[p] = false;
        pickR = taxiR; pickC = taxiC;
        int dr2, dc2;
        do { randomFreeCell(dr2, dc2); } while (dr2 == pickR && dc2 == pickC);
        destR = dr2; destC = dc2;
        carrying = true;
        showMsg("Passenger picked up!");
        if (countPassengers() < MINPASS) spawnPassenger();
    }
    // drop off
    else if (carrying && taxiR == destR && taxiC == destC) {
        int dist = ABS(destR - pickR) + ABS(destC - pickC);
        int fare = 10 + dist * 2;
        money += fare;
        carrying = false;
        showMsg("Dropped off! +" + Num2Str(fare) + "$");
        while (countPassengers() < MINPASS) spawnPassenger();
        if (GetRandInRange(0, 2) == 0 && countPassengers() < MAXPASS) spawnPassenger();
    }
}
// other cars wander randomly along the roads
void moveOtherCars() {
    int dr[4] = {1, -1, 0, 0}, dc[4] = {0, 0, 1, -1};
    for (int i = 0; i < MAXCARS; i++) {
        for (int t = 0; t < 4; t++) {
            int d = GetRandInRange(0, 4);
            int nr = carR[i] + dr[d], nc = carC[i] + dc[d];
            if (!inBoard(nr, nc) || building[nr][nc]) continue;
            if (obstacleAt(nr, nc) || carAt(nr, nc) >= 0 || passengerAt(nr, nc) >= 0) continue;
            if (nr == taxiR && nc == taxiC) {              // car hit the taxi
                lives--;
                money -= 5; if (money < 0) money = 0;
                showMsg("Hit by a car! -5$  -1 life");
                if (lives <= 0) { endGame(); return; }
                continue;
            }
            carR[i] = nr; carC[i] = nc;
            break;
        }
    }
}

// ============================================================
//  Drawing
// ============================================================
void drawTaxi(int r, int c) {
    int x = cellX(c), y = cellY(r);
    DrawRoundRect(x + 6, y + 3, CS - 12, CS - 6, colors[taxiColor], 6);
    DrawRectangle(x + 10, y + 12, CS - 20, 8, colors[BLACK]);          // windshield
    DrawRectangle(x + 8, y + 5, 4, 4, colors[BLACK]);                  // wheels
    DrawRectangle(x + CS - 12, y + 5, 4, 4, colors[BLACK]);
}
void drawOtherCar(int r, int c, int col) {
    int x = cellX(c), y = cellY(r);
    DrawRoundRect(x + 6, y + 3, CS - 12, CS - 6, colors[col], 6);
    DrawRectangle(x + 10, y + 22, CS - 20, 7, colors[LIGHT_CYAN]);
    DrawRectangle(x + 8, y + 5, 4, 4, colors[BLACK]);
    DrawRectangle(x + CS - 12, y + 5, 4, 4, colors[BLACK]);
}
void drawTree(int r, int c) {
    int x = cellX(c), y = cellY(r);
    DrawRectangle(x + 17, y + 3, 6, 15, colors[SADDLE_BROWN]);
    DrawCircle(x + 20, y + 24, 12, colors[FOREST_GREEN]);
}
void drawPassenger(int r, int c) {
    int x = cellX(c), y = cellY(r);
    DrawCircle(x + 20, y + 32, 4, colors[BLACK]);                      // head
    DrawLine(x + 20, y + 28, x + 20, y + 14, 3, colors[BLACK]);        // body
    DrawLine(x + 12, y + 22, x + 28, y + 22, 3, colors[BLACK]);        // arms
    DrawLine(x + 20, y + 14, x + 13, y + 5, 3, colors[BLACK]);         // legs
    DrawLine(x + 20, y + 14, x + 27, y + 5, 3, colors[BLACK]);
}
void drawDestination(int r, int c) {
    int x = cellX(c), y = cellY(r);
    DrawRectangle(x + 4, y + 4, CS - 8, CS - 8, colors[LIGHT_GREEN]);
    DrawString(x + 12, y + 13, "D", colors[DARK_GREEN]);
}

void drawBoard() {
    for (int r = 0; r < N; r++) {
        for (int c = 0; c < N; c++) {
            int x = cellX(c), y = cellY(r);
            if (building[r][c]) {
                DrawRectangle(x, y, CS, CS, colors[BLACK]);
                DrawRectangle(x + 8, y + 8, 6, 6, colors[DIM_GRAY]);     // little windows
                DrawRectangle(x + 24, y + 24, 6, 6, colors[DIM_GRAY]);
            } else {
                DrawRectangle(x, y, CS, CS, colors[WHITE]);
            }
        }
    }
    // grid lines
    for (int i = 0; i <= N; i++) {
        DrawLine(BX + i * CS, BY, BX + i * CS, BY + N * CS, 1, colors[GRAY]);
        DrawLine(BX, BY + i * CS, BX + N * CS, BY + i * CS, 1, colors[GRAY]);
    }
}

void drawPanel() {
    int px = BX + N * CS + 20;
    DrawString(px, 790, "RUSH HOUR", colors[GOLD]);
    DrawString(px, 750, "Player: " + playerName, colors[WHITE]);
    DrawString(px, 715, "Money : $" + Num2Str(money), colors[LIME_GREEN]);
    DrawString(px, 680, "Lives : " + Num2Str(lives), colors[TOMATO]);
    DrawString(px, 645, "Time  : " + Num2Str(timeLeft) + "s", colors[SKY_BLUE]);
    DrawString(px, 600, carrying ? "Carrying passenger" : "Pick up a passenger", colors[YELLOW]);
    if (carrying) DrawString(px, 575, "Go to the green D", colors[LIGHT_GREEN]);
    if (msgTimer > 0) DrawString(px, 520, message, colors[ORANGE]);
    DrawString(px, 100, "Arrow keys: drive", colors[LIGHT_GRAY]);
    DrawString(px, 75,  "Esc: back to menu", colors[LIGHT_GRAY]);
}

void drawPlaying() {
    drawBoard();
    if (carrying) drawDestination(destR, destC);
    for (int i = 0; i < numObs; i++) drawTree(obsR[i], obsC[i]);
    for (int i = 0; i < MAXPASS; i++) if (pasAlive[i]) drawPassenger(pasR[i], pasC[i]);
    for (int i = 0; i < MAXCARS; i++) drawOtherCar(carR[i], carC[i], carCol[i]);
    drawTaxi(taxiR, taxiC);
    drawPanel();
}

void drawMenu() {
    DrawString(430, 650, "RUSH HOUR", colors[GOLD]);
    DrawRoundRect(480, 570, 60, 40, colors[YELLOW], 8);
    DrawString(380, 480, "1.  Play Game", colors[WHITE]);
    DrawString(380, 440, "2.  View Leader-board", colors[WHITE]);
    DrawString(380, 400, "Esc.  Exit", colors[WHITE]);
}

void drawBoardScreen() {
    DrawString(400, 700, "LEADER-BOARD (Top 5)", colors[GOLD]);
    if (hsCount == 0) DrawString(430, 600, "No scores yet", colors[WHITE]);
    for (int i = 0; i < hsCount; i++)
        DrawString(380, 620 - i * 40, Num2Str(i + 1) + ".  " + hsName[i] + "   -   $" + Num2Str(hsScore[i]), colors[WHITE]);
    DrawString(380, 300, "Press any key to go back", colors[LIGHT_GRAY]);
}
void drawColorSelect() {
    DrawString(380, 650, "Choose your taxi color", colors[GOLD]);
    DrawString(380, 560, "1.  Yellow taxi", colors[YELLOW]);
    DrawString(380, 520, "2.  Red taxi", colors[RED]);
    DrawString(380, 480, "3.  Random", colors[WHITE]);
}

void drawNameEntry() {
    DrawString(380, 600, "Enter your name and press Enter:", colors[GOLD]);
    DrawString(380, 540, playerName + "_", colors[WHITE]);
}

void drawGameOver() {
    DrawString(430, 650, "GAME OVER", colors[RED]);
    DrawString(400, 580, playerName + ", you earned $" + Num2Str(money), colors[WHITE]);
    DrawString(380, 500, "Press Enter to go to the menu", colors[LIGHT_GRAY]);
}

void GameDisplay() {
    glClearColor(0.05, 0.05, 0.1, 1.0);
    glClear(GL_COLOR_BUFFER_BIT);

    if      (gState == MENU)     drawMenu();
    else if (gState == BOARD)    drawBoardScreen();
    else if (gState == COLORSEL) drawColorSelect();
    else if (gState == NAMEIN)   drawNameEntry();
    else if (gState == PLAYING)  drawPlaying();
    else if (gState == GAMEOVER) drawGameOver();

    glutSwapBuffers();
}

// ============================================================
//  Input
// ============================================================
void NonPrintableKeys(int key, int x, int y) {
    if (gState == PLAYING) {
        if      (key == GLUT_KEY_LEFT)  moveTaxi(0, -1);
        else if (key == GLUT_KEY_RIGHT) moveTaxi(0, 1);
        else if (key == GLUT_KEY_UP)    moveTaxi(-1, 0);
        else if (key == GLUT_KEY_DOWN)  moveTaxi(1, 0);
    }
    glutPostRedisplay();
}
void PrintableKeys(unsigned char key, int x, int y) {
    if (gState == MENU) {
        if (key == '1') gState = COLORSEL;
        else if (key == '2') { loadScores(); gState = BOARD; }
        else if (key == 27) exit(0);
    }
    else if (gState == BOARD) {
        gState = MENU;
    }
    else if (gState == COLORSEL) {
        if (key == '1') { taxiColor = YELLOW; playerName = ""; gState = NAMEIN; }
        else if (key == '2') { taxiColor = RED; playerName = ""; gState = NAMEIN; }
        else if (key == '3') {
            taxiColor = (GetRandInRange(0, 2) == 0) ? YELLOW : RED;
            playerName = ""; gState = NAMEIN;
        }
        else if (key == 27) gState = MENU;
    }
    else if (gState == NAMEIN) {
        if (key == 13 && playerName.length() > 0) { loadScores(); startGame(); }
        else if (key == 8 && playerName.length() > 0) playerName.erase(playerName.length() - 1);
        else if (key == 27) gState = MENU;
        else if (key > 32 && key < 127 && playerName.length() < 12) playerName += (char)key;
        // (spaces are skipped because the file stores "name score" pairs)
    }
    else if (gState == PLAYING) {
        if (key == 27) endGame();       // quit early: score is still saved
    }
    else if (gState == GAMEOVER) {
        if (key == 13 || key == 27) gState = MENU;
    }
    glutPostRedisplay();
}
void Timer(int unused) {
    if (gState == PLAYING) {
        tickCount++;
        if (tickCount % 4 == 0)  moveOtherCars();      // cars move every 0.4 s
        if (gState == PLAYING && tickCount % 10 == 0) {   // 1 second passed
            timeLeft--;
            if (timeLeft <= 0) endGame();
        }
                if (msgTimer > 0) msgTimer--;
    }
    glutTimerFunc(100, Timer, 0);
    glutPostRedisplay();
}

void MouseMoved(int x, int y) { glutPostRedisplay(); }
void MousePressedAndMoved(int x, int y) { glutPostRedisplay(); }
void MouseClicked(int button, int state, int x, int y) { glutPostRedisplay(); }

int main(int argc, char* argv[]) {
    int windowWidth  = 1020;
    int windowHeight = 840;

    InitRandomizer();
    loadScores();

    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowPosition(50, 50);
    glutInitWindowSize(windowWidth, windowHeight);
    glutCreateWindow("Rush Hour - Department of Computing");
    SetCanvasSize(windowWidth, windowHeight);

    glutDisplayFunc(GameDisplay);
    glutSpecialFunc(NonPrintableKeys);
    glutKeyboardFunc(PrintableKeys);
    glutMouseFunc(MouseClicked);
    glutPassiveMotionFunc(MouseMoved);
    glutMotionFunc(MousePressedAndMoved);
    glutTimerFunc(100, Timer, 0);

    glutMainLoop();
    return 0;
}
/*
 * CHOMPER - a maze-chase game for the Windows console (DOS-style window)
 *
 * Compile (MinGW / gcc):   gcc chomp.c -o chomp.exe
 * Compile (Visual Studio): cl chomp.c
 * Then run:                chomp.exe
 *
 * Controls: Arrow keys or W/A/S/D to move, P = pause, Q = quit
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <conio.h>
#include <windows.h>

#define W 21
#define H 15
#define COLS 40
#define ROWS 20
#define OX 9
#define OY 2

static const char *LEVEL[H] = {
    "#####################",
    "#o........#........o#",
    "#.###.###.#.###.###.#",
    "#...................#",
    "#.###.#.#####.#.###.#",
    "#.....#...#...#.....#",
    "#####.###.#.###.#####",
    "#........   ........#",
    "#####.###.#.###.#####",
    "#.....#...#...#.....#",
    "#.###.###.#.###.###.#",
    "#o.................o#",
    "#.###.#.#####.#.###.#",
    "#.....#.......#.....#",
    "#####################"
};

static const int DX[4] = {0, 0, -1, 1};
static const int DY[4] = {-1, 1, 0, 0};

typedef struct { int x, y, d, hx, hy; } Ghost;

static char g[H][W + 1];
static CHAR_INFO scr[COLS * ROWS];
static HANDLE hout;

static Ghost gh[4];
static int px, py, dx, dy, ndx, ndy;
static int score, lives, level, dots, power, tick;

/* ---------- screen helpers ---------- */
static void clr(void) {
    int i;
    for (i = 0; i < COLS * ROWS; i++) {
        scr[i].Char.AsciiChar = ' ';
        scr[i].Attributes = 7;
    }
}

static void put(int x, int y, char c, WORD a) {
    if (x < 0 || y < 0 || x >= COLS || y >= ROWS) return;
    scr[y * COLS + x].Char.AsciiChar = c;
    scr[y * COLS + x].Attributes = a;
}

static void text(int x, int y, const char *s, WORD a) {
    while (*s) put(x++, y, *s++, a);
}

static void flip(void) {
    COORD sz = {COLS, ROWS}, org = {0, 0};
    SMALL_RECT r = {0, 0, COLS - 1, ROWS - 1};
    WriteConsoleOutputA(hout, scr, sz, org, &r);
}

static void waitkey(void) {
    while (_kbhit()) _getch();
    _getch();
}

/* ---------- game logic ---------- */
static int walk(int x, int y) {
    return x >= 0 && y >= 0 && x < W && y < H && g[y][x] != '#';
}

static void resetPositions(void) {
    int i;
    px = 10; py = 11; dx = dy = 0; ndx = ndy = 0;
    for (i = 0; i < 4; i++) {
        gh[i].hx = 8 + i; gh[i].hy = 7;
        if (i == 3) gh[i].hx = 12;
        gh[i].x = gh[i].hx; gh[i].y = gh[i].hy;
        gh[i].d = 2;
    }
    gh[0].hx = gh[0].x = 9;
    gh[1].hx = gh[1].x = 10;
    gh[2].hx = gh[2].x = 11;
    gh[3].hx = gh[3].x = 12;
    power = 0;
}

static void loadLevel(void) {
    int x, y;
    dots = 0;
    for (y = 0; y < H; y++) {
        strcpy(g[y], LEVEL[y]);
        for (x = 0; x < W; x++)
            if (g[y][x] == '.' || g[y][x] == 'o') dots++;
    }
    resetPositions();
}

static void moveGhost(Ghost *s, int idx) {
    static const int chase[4] = {85, 65, 45, 25};
    int opts[4], n = 0, d, rev = s->d ^ 1, pick, best, bd, dist;

    for (d = 0; d < 4; d++) {
        if (d == rev) continue;
        if (walk(s->x + DX[d], s->y + DY[d])) opts[n++] = d;
    }
    if (n == 0) {
        if (walk(s->x + DX[rev], s->y + DY[rev])) opts[n++] = rev;
        else return;
    }
    pick = opts[rand() % n];
    if (power > 0 || rand() % 100 < chase[idx]) {
        best = -1;
        bd = (power > 0) ? -1 : 9999;
        for (d = 0; d < n; d++) {
            int nx = s->x + DX[opts[d]], ny = s->y + DY[opts[d]];
            dist = abs(nx - px) + abs(ny - py);
            if (power > 0 ? dist > bd : dist < bd) { bd = dist; best = opts[d]; }
        }
        if (best >= 0) pick = best;
    }
    s->d = pick;
    s->x += DX[pick];
    s->y += DY[pick];
}

/* returns 1 if the player lost a life */
static int collide(void) {
    int i;
    for (i = 0; i < 4; i++) {
        if (gh[i].x == px && gh[i].y == py) {
            if (power > 0) {
                score += 200;
                gh[i].x = gh[i].hx; gh[i].y = gh[i].hy;
            } else {
                return 1;
            }
        }
    }
    return 0;
}

static void draw(int paused) {
    int x, y, i;
    char buf[64];
    WORD gcol[4] = {12, 13, 11, 10};

    clr();
    sprintf(buf, "SCORE %05d   LIVES %d   LEVEL %d", score, lives, level);
    text(3, 0, buf, 15);

    for (y = 0; y < H; y++)
        for (x = 0; x < W; x++) {
            char c = g[y][x];
            if (c == '#') put(OX + x, OY + y, (char)219, 9);
            else if (c == '.') put(OX + x, OY + y, '.', 8 | 7);
            else if (c == 'o') put(OX + x, OY + y, '*', 14);
        }

    for (i = 0; i < 4; i++) {
        WORD a = gcol[i];
        if (power > 0) a = (power < 12 && (tick & 1)) ? 15 : 9;
        put(OX + gh[i].x, OY + gh[i].y, power > 0 ? 'w' : 'M', a);
    }
    put(OX + px, OY + py, (tick & 1) ? 'C' : 'O', 14);

    text(3, OY + H + 1, "Arrows/WASD move   P pause   Q quit", 8 | 7);
    if (paused) text(14, OY + H / 2, " PAUSED ", 0x4F);
    flip();
}

static void title(void) {
    clr();
    text(14, 4, "C H O M P E R", 14);
    text(8, 7, "Eat every dot and avoid the M monsters!", 7);
    text(8, 9, "* = power pellet: scare the monsters", 7);
    text(8, 10, "    then chomp them for bonus points", 7);
    text(8, 13, "Arrows / WASD = move   P = pause", 7);
    text(12, 16, "Press any key to start", 15);
    flip();
    waitkey();
}

int main(void) {
    CONSOLE_CURSOR_INFO ci;
    int running = 1, paused = 0, lost, delay;

    srand((unsigned)time(NULL));
    hout = GetStdHandle(STD_OUTPUT_HANDLE);
    ci.dwSize = 1; ci.bVisible = FALSE;
    SetConsoleCursorInfo(hout, &ci);
    SetConsoleTitleA("CHOMPER");
    system("cls");

    title();
    score = 0; lives = 3; level = 1; tick = 0;
    loadLevel();

    while (running) {
        delay = 120 - level * 8;
        if (delay < 60) delay = 60;

        while (_kbhit()) {
            int k = _getch();
            if (k == 0 || k == 224) {
                k = _getch();
                if (k == 72) { ndx = 0; ndy = -1; }
                else if (k == 80) { ndx = 0; ndy = 1; }
                else if (k == 75) { ndx = -1; ndy = 0; }
                else if (k == 77) { ndx = 1; ndy = 0; }
            } else {
                switch (k) {
                    case 'w': case 'W': ndx = 0; ndy = -1; break;
                    case 's': case 'S': ndx = 0; ndy = 1; break;
                    case 'a': case 'A': ndx = -1; ndy = 0; break;
                    case 'd': case 'D': ndx = 1; ndy = 0; break;
                    case 'p': case 'P': paused = !paused; break;
                    case 'q': case 'Q': running = 0; break;
                }
            }
        }

        if (paused) { draw(1); Sleep(100); continue; }

        tick++;

        /* player */
        if (walk(px + ndx, py + ndy)) { dx = ndx; dy = ndy; }
        if (walk(px + dx, py + dy)) { px += dx; py += dy; }
        if (g[py][px] == '.') { g[py][px] = ' '; score += 10; dots--; }
        else if (g[py][px] == 'o') { g[py][px] = ' '; score += 50; dots--; power = 40; }

        lost = collide();

        /* monsters (slightly slower than player) */
        if (!lost && tick % 3 != 0) {
            int i;
            for (i = 0; i < 4; i++) moveGhost(&gh[i], i);
            lost = collide();
        }
        if (power > 0) power--;

        if (lost) {
            lives--;
            draw(0);
            Sleep(900);
            if (lives <= 0) {
                clr();
                text(14, 7, "GAME  OVER", 12);
                {
                    char b[40];
                    sprintf(b, "Final score: %d", score);
                    text(13, 9, b, 15);
                }
                text(9, 12, "Press any key to exit", 7);
                flip();
                Sleep(500);
                waitkey();
                break;
            }
            resetPositions();
        } else if (dots <= 0) {
            level++;
            draw(0);
            Sleep(700);
            loadLevel();
        }

        draw(0);
        Sleep(delay);
    }

    ci.bVisible = TRUE;
    SetConsoleCursorInfo(hout, &ci);
    system("cls");
    return 0;
}

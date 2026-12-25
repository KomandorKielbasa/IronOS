// Tetris: upright 32 x 128 screen, board 10 x 20, cell 3 pixels.
#include "configuration.h"
#ifdef ADDON_TETRIS
#include "addons.hpp"
#include <string.h>

#define FRAME 40 // ms
#define TX    1
#define TY    66

static const uint16_t pieces[7][4] = {
    // 4x4, highest bit = top left
    {0x0F00, 0x2222, 0x00F0, 0x4444}, // I
    {0x8E00, 0x6440, 0x0E20, 0x44C0}, // J
    {0x2E00, 0x4460, 0x0E80, 0xC440}, // L
    {0x6600, 0x6600, 0x6600, 0x6600}, // O
    {0x6C00, 0x4620, 0x06C0, 0x8C40}, // S
    {0x4E00, 0x4640, 0x0E40, 0x4C40}, // T
    {0xC600, 0x2640, 0x0C60, 0x4C80}, // Z
};
static uint16_t well[20]; // bit = column

static bool collides(int f, int o, int x, int y) {
  for (int i = 0; i < 16; i++) {
    if (pieces[f][o] >> (15 - i) & 1) {
      const int a = x + i % 4, b = y + i / 4;
      if (a < 0 || a > 9 || b > 19 || (b >= 0 && well[b] >> a & 1)) {
        return true;
      }
    }
  }
  return false;
}
static void drawCell(int a, int b) { rect(TX + a * 3, TY + b * 3, 2, 2); }
static void drawPiece(int f, int o, int px, int py, bool ghost) {
  for (int i = 0; i < 16; i++) {
    if (pieces[f][o] >> (15 - i) & 1) {
      const int a = px + i % 4 * 3, b = py + i / 4 * 3;
      if (ghost) {
        pix(a, b + 1);
      } else {
        rect(a, b, 2, 2);
      }
    }
  }
}

void tetris() {
  static int               record;
  static uint8_t           page = 1;
  static const char *const l[]  = {"TETR", "IS",    "",    TR("klik", "tap"),    "+ >",           "- <", "", TR("trzy", "hold"), TR("maj", ""), TR("+ obr", "+ rot"), TR("- dół", "- dn"),
                                   "",     "START", "= +", TR("obrót", "flip:"), TR("ekr -", "-")};
  while (startUpright(l, page)) {
    memset(well, 0, sizeof(well));
    uint8_t  bag   = 0;
    int      score = 0, lines = 0;
    uint32_t fall      = now();
    auto     nextPiece = [&]() { // each piece once in seven
      if (bag == 0x7F) {
        bag = 0;
      }
      int f;
      do {
        f = randomBelow(7);
      } while (bag >> f & 1);
      bag |= 1 << f;
      return f;
    };
    int  nextOne = nextPiece(), f = nextPiece(), o = 0, x = 3, y = 0;
    bool playing = true;
    music(korobeiniki, korobeinikiCount, 88, 170);
    release();
    while (playing) {
      const int      level      = lines / 10;
      const uint32_t every      = level > 9 ? 100 : 700 - level * 65;
      bool           placePiece = false;
      if (k.click == PLUS && !collides(f, o, x + 1, y)) {
        x++;
      }
      if (k.click == MINUS && !collides(f, o, x - 1, y)) {
        x--;
      }
      static uint8_t turns;
      if (k.hold == PLUS && k.first) {
        turns = 0;
      }
      if (k.click == BOTH || (k.hold == PLUS && turns++ % 4 == 0)) { // rotation, pushed away from the wall if needed
        static const int8_t kick[] = {0, 1, -1, 2, -2};
        const int           n      = (o + 1) % 4;
        for (int d : kick) {
          if (!collides(f, n, x + d, y)) {
            o = n;
            x += d;
            beep(3000, 10);
            break;
          }
        }
      }
      if (k.hold == MINUS && k.first) {
        while (!collides(f, o, x, y + 1)) {
          y++;
          score += 2;
        }
        placePiece = true;
      } else if (now() - fall >= every) {
        fall = now();
        if (collides(f, o, x, y + 1)) {
          placePiece = true;
        } else {
          y++;
        }
      }
      if (placePiece) {
        for (int i = 0; i < 16; i++) {
          if (pieces[f][o] >> (15 - i) & 1 && y + i / 4 >= 0) {
            well[y + i / 4] |= 1 << (x + i % 4);
          }
        }
        int full = 0;
        for (int w = 0; w < 20; w++) {
          if (well[w] == 0x3FF) {
            full++;
            memmove(well + 1, well, w * sizeof(*well));
            well[0] = 0;
          }
        }
        static const uint16_t perLines[] = {0, 100, 300, 500, 800};
        score += perLines[full] * (level + 1);
        lines += full;
        beep(full ? 4000 : 1800, full ? 100 + 60 * full : 15);
        f       = nextOne;
        nextOne = nextPiece();
        o       = 0;
        x       = 3;
        y       = 0;
        fall    = now();
        playing = !collides(f, o, x, y);
      }
      clear();
      drawText(1, 0, TR("Punk", "Pts"));
      number(1, 9, score);
      drawText(1, 20, TR("Lin.", "Line"));
      number(1, 29, lines);
      drawPiece(nextOne, 0, 10, 46, false);
      rect(0, TY - 2, 1, 62);
      rect(31, TY - 2, 1, 62);
      rect(0, 127, 32, 1);
      for (int w = 0; w < 20; w++) {
        for (int a = 0; a < 10; a++) {
          if (well[w] >> a & 1) {
            drawCell(a, w);
          }
        }
      }
      int cy = y;
      while (!collides(f, o, x, cy + 1)) {
        cy++;
      }
      drawPiece(f, o, TX + x * 3, TY + cy * 3, true);
      drawPiece(f, o, TX + x * 3, TY + y * 3, false);
      frame(FRAME);
      if (k.done || idleTime() > 120000) {
        return;
      }
    }
    music(nullptr, 0, 0, 0);
    beep(1200, 400);
    frame(800);
    if (!gameOver(TR("KONIEC GRY", "GAME OVER"), score, record)) {
      return;
    }
  }
}
#endif

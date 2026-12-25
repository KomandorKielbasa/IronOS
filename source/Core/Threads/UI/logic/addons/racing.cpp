// Block racing as in Brick Game: upright, 3 lanes, cell 3 pixels, 30 rows.
#include "configuration.h"
#ifdef ADDON_RACING
#include "addons.hpp"
#include <string.h>

#define ROWS 30
#define TY   37 // top edge of the track

static void car(int lane, int row) { // 3 x 4 cells
  static const uint8_t shape[4] = {2, 7, 2, 5};
  for (int r = 0; r < 4; r++) {
    for (int i = 0; i < 3; i++) {
      if (shape[r] >> i & 1 && row + r >= 0 && row + r < ROWS) {
        rect(3 + (lane * 3 + i) * 3, TY + (row + r) * 3, 2, 2);
      }
    }
  }
}

void racing() {
  static int               record;
  static uint8_t           page = 1;
  static const char *const l[]  = {TR("WYŚC", "RACI"),   TR("IGI", "NG"), "", "+ >", "- <", "", TR("omi", "pass"), TR("jaj", "the"), TR("auta", "cars"), "", "", "", "START", "= +",
                                   TR("obrót", "flip:"), TR("ekr -", "-")};
  struct Car {
    int8_t lane, row;
  };
  while (startUpright(l, page)) {
    Car      a[6];
    int      score = 0, lives = 3, passed = 0, mine = 1, phase = 0, spacing = 0;
    uint32_t moved = now();
    memset(a, -1, sizeof(a)); // lane -1 = free
    music(gallop, gallopCount, 93, 95);
    release();
    while (lives) {
      const int      level = passed / 12 > 9 ? 9 : passed / 12;
      const uint32_t every = 95 - level * 7;
      if (k.pressed == MINUS && mine > 0) {
        mine--;
      }
      if (k.pressed == PLUS && mine < 2) {
        mine++;
      }
      bool crash = false;
      while (now() - moved >= every) {
        moved += every;
        phase = (phase + 1) % 4;
        for (Car &x : a) {
          if (x.lane >= 0 && ++x.row >= ROWS) {
            x.lane = -1;
            score += 10 + level * 5;
            if (++passed % 12 == 0) {
              beep(4000, 200);
            } else {
              beep(2600, 10);
            }
          }
        }
        if (--spacing <= 0) { // there is always a free lane and room to change
          spacing            = 13 - level / 3 + randomBelow(4);
          const int freeLane = randomBelow(3), count = randomBelow(10) < 2u + level / 2 ? 2 : 1;
          int       given = 0;
          for (int p = 0; p < 3 && given < count; p++) {
            const int lane = (freeLane + 1 + p) % 3;
            if (lane == freeLane) {
              continue;
            }
            for (Car &x : a) {
              if (x.lane < 0) {
                x.lane = lane;
                x.row  = -4;
                given++;
                break;
              }
            }
          }
        }
      }
      for (const Car &x : a) {
        crash = crash || (x.lane == mine && x.row + 3 >= ROWS - 4);
      }
      for (int b = 0; b < (crash ? 8 : 1); b++) {
        clear();
        number(1, 0, score);
        drawText(1, 11, "P");
        number(9, 11, level + 1);
        for (int i = 1; i < lives; i++) {
          rect(1 + i * 5, 23, 3, 4);
        }
        for (int r = 0; r < ROWS; r++) { // dashed roadside
          if ((r + 4 - phase) % 4 < 3) {
            rect(0, TY + r * 3, 1, 2);
            rect(31, TY + r * 3, 1, 2);
          }
        }
        for (const Car &x : a) {
          if (x.lane >= 0) {
            car(x.lane, x.row);
          }
        }
        if (!(b & 1)) {
          car(mine, ROWS - 4);
        }
        if (crash) {
          beep(b & 1 ? 1200 : 1700, 90);
          frame(100);
        } else {
          frame(33);
        }
      }
      if (crash) {
        lives--;
        memset(a, -1, sizeof(a));
        spacing = 5;
        moved   = now();
      }
      if (k.done || idleTime() > 60000) {
        return;
      }
    }
    music(nullptr, 0, 0, 0);
    if (!gameOver(TR("KONIEC WYŚCIGU", "RACE OVER"), score, record)) {
      return;
    }
  }
}
#endif

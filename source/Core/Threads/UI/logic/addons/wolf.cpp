// Wolf and eggs: four chutes, bit 0 = right side, bit 1 = bottom.
#include "configuration.h"
#ifdef ADDON_WOLF
#include "addons.hpp"

// Four chutes: bit 0 = right side, bit 1 = bottom. An egg rolls in five steps.
// clang-format off
static const uint32_t WOLF[] = {  // 18 x 24, facing left
  0b000010000100000000,
  0b000011001100000000,
  0b000011111110000000,
  0b000111111111000000,
  0b001101111111000000,
  0b011111111111000000,
  0b111111111111000000,
  0b110000111110000000,
  0b011111111100000000,
  0b000000111100000000,
  0b000001111111000000,
  0b000011111111100000,
  0b000011111111100000,
  0b000011111111100000,
  0b000011111111100001,
  0b000001111111000011,
  0b000001000001000110,
  0b000001111111111100,
  0b000001111111111000,
  0b000001110111000000,
  0b000001110111000000,
  0b000001100011000000,
  0b000011100111000000,
  0b000111101111000000,
};
static const uint32_t HEN[] = { 0b0110000, 0b1111001, 0b0111111, 0b0111110, 0b0010100 };   // 7 x 5
static const uint32_t BASKET[] = { 0b1000000001, 0b1111111111, 0b0101010110, 0b0110101010, 0b0011111100 };   // 10 x 5
// clang-format on

static void egg(int chute, int step) {
  static const int8_t ox[] = {9, 16, 23, 30, 37};
  const int           x = chute & 1 ? 127 - 3 - ox[step] : ox[step], y = (chute & 2 ? 15 : 1) + step + (step > 1);
  if (step & 1) { // rolling: lying and standing by turns
    rect(x, y + 1, 4, 2);
    rect(x + 1, y, 2, 4);
  } else {
    rect(x, y + 1, 4, 3);
  }
}

void wolf() {
  static int record;
  if (!gameInfo(TR("WILK I JAJKA", "WOLF AND EGGS"), TR("- : lewo / prawo", "- : left / right"), TR("+ : góra / dół", "+ : up / down"), TR("klik = start", "click = start"))) {
    return;
  }
  for (;;) {
    int      score = 0, broken = 0, place = 0, lastOne = -1;
    int8_t   j[4] = {-1, -1, -1, -1};
    uint32_t tick = now();
    int      drop = 0, page = 0, gap = 2;
    music(kitten, kittenCount, 91, 230);
    release();
    while (broken < 3) {
      if (k.pressed & MINUS) {
        place ^= 1;
      }
      if (k.pressed & PLUS) {
        place ^= 2;
      }
      const uint32_t every = score > 150 ? 230 : 620 - score * 13 / 5;
      if (now() - tick >= every) {
        tick = now();
        if (drop) {
          drop--;
        }
        for (int r = 0; r < 4; r++) {
          if (j[r] < 0) {
            continue;
          }
          if (++j[r] == 5) {
            j[r] = -1;
            if (r == place) {
              score++;
              beep(3600, 40);
              if (score == 50 || score == 100 || score == 200) { // the reward of the original: the broken eggs disappear
                broken = 0;
                beep(4000, 300);
              }
            } else {
              broken++;
              drop = 3;
              page = r & 1;
              beep(1200, 300);
            }
          } else {
            beep(2200 + r * 250, 8);
          }
        }
        // one new egg at a time, so two eggs never fall at the same moment
        int count = 0;
        for (int8_t x : j) {
          count += x >= 0;
        }
        const int most = score < 5 ? 1 : score < 25 ? 2 : score < 80 ? 3 : 4;
        if (--gap <= 0 && count < most) {
          const int r = randomBelow(4);
          if (j[r] < 0 && (r != lastOne || randomBelow(3) == 0)) {
            j[r]    = 0;
            lastOne = r;
            gap     = score < 80 ? 2 : 1;
          }
        }
      }
      clear();
      for (int s = 0; s < 2; s++) {
        for (int d = 0; d < 2; d++) {
          for (int i = 0; i < 34; i++) { // chute
            const int x = 8 + i, y = 5 + d * 14 + i / 6;
            pix(s ? 127 - x : x, y);
          }
          sprite(s ? 120 : 0, d * 14, HEN, 7, 5, !s);
          rect(s ? 120 : 0, 5 + d * 14, 8, 1);
        }
      }
      for (int r = 0; r < 4; r++) {
        if (j[r] >= 0) {
          egg(r, j[r]);
        }
      }
      const bool right = place & 1;
      sprite(right ? 57 : 53, 8, WOLF, 18, 24, right);
      const int armX = right ? 74 : 44, armY = place & 2 ? 25 : 11;
      sprite(armX, armY, BASKET, 10, 5);
      for (int i = 0; i < 6; i++) { // arm with the basket
        const int x = 53 + i, y = (place & 2 ? 27 : 13) + (place & 2 ? -i : i) * 5 / 6;
        pix(right ? 127 - x : x, y);
        pix(right ? 127 - x : x, y + 1);
      }
      number(64 - (score > 99 ? 9 : score > 9 ? 6 : 3), 0, score);
      for (int i = 0; i < broken; i++) { // broken eggs
        rect(right ? 43 + i * 4 : 76 + i * 4, 0, 3, 3);
        pix(right ? 44 + i * 4 : 77 + i * 4, 1, false);
      }
      if (drop) {
        const int x = page ? 80 : 38;
        rect(x, 30, 9, 2);
        rect(x + 3, 28, 3, 2);
      }
      frame(33);
      if (k.done || idleTime() > 60000) {
        return;
      }
    }
    music(nullptr, 0, 0, 0);
    frame(500);
    if (!gameOver(TR("KONIEC GRY", "GAME OVER"), score, record)) {
      return;
    }
  }
}
#endif

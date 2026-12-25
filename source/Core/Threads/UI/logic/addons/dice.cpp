// Dice.
#include "configuration.h"
#ifdef ADDON_DICE
#include "addons.hpp"

static void face(int x, int y, int v) {
  static const uint8_t pos[7]  = {0x00, 0x01, 0x02, 0x20, 0x11, 0x21, 0x22}; // column<<4 | row
  static const uint8_t pips[7] = {0, 0x10, 0x41, 0x51, 0x4D, 0x5D, 0x6F};    // which pips
  box(x, y, 28, 28);
  for (int i = 0; i < 7; i++) {
    if (pips[v] >> i & 1) {
      const int a = x + 5 + (pos[i] >> 4) * 7, b = y + 5 + (pos[i] & 15) * 7;
      rect(a + 1, b, 2, 4);
      rect(a, b + 1, 4, 2);
    }
  }
}

void dice() {
  static int n = 6;
  int        v = 0, roll = 0;
  release();
  for (;;) {
    if (roll) {
      roll--;
      v = randomBelow(n) + 1;
      beep(2500 + randomBelow(1000), 10);
    }
    clear();
    if (n <= 6) {
      if (v) {
        face(2, 2, v);
        number(38, 2, v, 4);
      } else {
        box(2, 2, 28, 28);
      }
    } else if (v) {
      number(2, 2, v, 4);
    }
    number(drawText(80, 0, "1-"), 0, n);
    drawText(80, 8, TR("klik:", "click:"));
    drawText(80, 16, TR("rzut", "roll"));
    drawText(80, 24, "+/- N");
    frame(roll ? 80 : 40);
    if (k.done || k.click == BOTH || idleTime() > 120000) {
      return;
    }
    if (k.click) {
      roll = 10;
    }
    if (k.hold) {
      v = roll = 0;
      n += k.hold == PLUS ? 1 : -1;
      n = n > 100 ? 2 : n < 2 ? 100 : n;
    }
  }
}
#endif

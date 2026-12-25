// Arkanoid lying on its side: paddle on the left, bricks on the right.
#include "configuration.h"
#ifdef ADDON_ARKANOID
#include "addons.hpp"
#include <stdlib.h>
#include <string.h>

#define FRAME 40 // ms
#define COLS  8
#define COLX  70 // first column of bricks
#define COLW  7  // column width; a row is 4 pixels high

static const uint8_t boards[][COLS] = {
    // byte = column from the left, bit = row from the top
    {0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00},
    {0x18, 0x3C, 0x7E, 0xFF, 0xFF, 0x7E, 0x3C, 0x18},
    {0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55},
    {0xFF, 0x81, 0xBD, 0xA5, 0xA5, 0xBD, 0x81, 0xFF},
    {0xDB, 0xDB, 0x00, 0xFF, 0xFF, 0x00, 0xDB, 0xDB},
    {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF},
};

void arkanoid() {
  static int record;
  if (!gameInfo("ARKANOID", TR("trzymaj + w górę", "hold + : up"), TR("trzymaj - w dół", "hold - : down"), TR("klik = wybij piłkę", "click = serve ball"))) {
    return;
  }
  for (;;) {
    int     score = 0, lives = 3, level = 0;
    uint8_t btn[COLS];
    bool    fresh = true;
    int     mine = 11 << 8, x = 0, y = 0, vx = 0, vy = 0, H = 9, wideUntil = 0, bx = -1, by = 0;
    release();
    while (lives) {
      if (fresh) {
        memcpy(btn, boards[level % (sizeof(boards) / COLS)], COLS);
        fresh = false;
        vx    = 0;
        bx    = -1;
      }
      if (k.state == PLUS) {
        mine -= 640;
      }
      if (k.state == MINUS) {
        mine += 640;
      }
      if (wideUntil && !--wideUntil) {
        H = 9;
      }
      mine = (mine < 0) ? 0 : (mine > (32 - H) << 8) ? (32 - H) << 8 : mine;
      if (!vx) {
        x = 4 << 8;
        y = mine + (H << 7) - 256;
        if (k.click) {
          vx = 420 + level * 40;
          vy = (int)randomBelow(400) - 200;
        }
      } else {
        // two half steps, so that the ball does not jump over bricks
        for (int halfStep = 0; halfStep < 2 && vx; halfStep++) {
          x += vx / 2;
          y += vy / 2;
          if (y < 0) {
            y  = -y;
            vy = -vy;
          }
          if (y > 30 << 8) {
            y  = (60 << 8) - y;
            vy = -vy;
          }
          if (x > 126 << 8) {
            x  = 126 << 8;
            vx = -vx;
          }
          const int brickX = ((x >> 8) + (vx > 0)) - COLX, w = ((y >> 8) + (vy > 0)) / 4;
          if (brickX >= 0 && brickX < COLS * COLW && w < 8 && btn[brickX / COLW] >> w & 1) {
            btn[brickX / COLW] &= ~(1 << w);
            score += 10 + level * 5;
            beep(3000 + brickX / COLW * 150, 15);
            const int previous = ((x - vx / 2) >> 8) + (vx > 0) - COLX; // which side was hit
            if (previous >= 0 && previous / COLW == brickX / COLW) {
              vy = -vy;
            } else {
              vx = -vx;
            }
            if (bx < 0 && randomBelow(9) == 0) { // a bonus flies to the paddle
              bx = (x >> 8);
              by = w * 4;
            }
            bool allGone = true;
            for (int i = 0; i < COLS; i++) {
              allGone = allGone && !btn[i];
            }
            if (allGone) {
              level++;
              score += 100;
              fresh = true;
              beep(4000, 300);
              vx = 0;
            }
          } else if (vx < 0 && x <= 3 << 8 && x > 0) {
            const int d = y + 256 - mine;
            if (d >= -200 && d <= (H << 8) + 200) {
              vx = -vx + (abs(vx) < 900 ? 8 : 0);
              vy = (d - (H << 7)) * 90 / (H * 24);
              x  = 3 << 8;
              beep(2200, 15);
            }
          } else if (x < -(2 << 8)) {
            lives--;
            vx = 0;
            beep(1200, 250);
          }
        }
      }
      if (bx >= 0) {
        bx--;
        if (bx <= 2) {
          if (by + 3 >= mine >> 8 && by <= (mine >> 8) + H) {
            beep(3800, 80);
            if (randomBelow(3) == 0 && lives < 5) {
              lives++;
            } else {
              H         = 15;
              wideUntil = 20 * 1000 / FRAME;
            }
            score += 20;
          }
          bx = -1;
        }
      }
      clear();
      rect(1, mine >> 8, 2, H);
      if (lives) {
        rect(x >> 8, y >> 8, 2, 2);
      }
      for (int i = 0; i < COLS; i++) {
        for (int w = 0; w < 8; w++) {
          if (btn[i] >> w & 1) {
            rect(COLX + i * COLW, w * 4, COLW - 1, 3);
          }
        }
      }
      if (bx >= 0) {
        box(bx, by, 4, 4);
      }
      for (int i = 1; i < lives; i++) { // spare balls
        pix(127, i * 3);
        pix(127, i * 3 + 1);
      }
      frame(FRAME);
      if (k.done || idleTime() > 60000) {
        return;
      }
    }
    if (!gameOver(TR("KONIEC GRY", "GAME OVER"), score, record)) {
      return;
    }
  }
}
#endif

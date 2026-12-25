// Pong: vertical paddles, first to 7.
#include "configuration.h"
#ifdef ADDON_PONG
#include "addons.hpp"
#include <stdlib.h>

#define FRAME 40 // ms
void pong() {
  static int record; // the lead is not scored, the record is the longest rally
  if (!gameInfo("PONG", TR("trzymaj + w górę", "hold + : up"), TR("trzymaj - w dół", "hold - : down"), TR("do 7, klik = start", "to 7, click = start"))) {
    return;
  }
  for (;;) {
    constexpr int H    = 9;
    int           mine = 11 << 8, foe = 11 << 8, x = 64 << 8, y = 16 << 8, vx = 0, vy = 0, myScore = 0, foeScore = 0, rally = 0, longest = 0, pause = 25, serve = 1;
    release();
    while (myScore < 7 && foeScore < 7) {
      if (k.state == PLUS) {
        mine -= 600;
      }
      if (k.state == MINUS) {
        mine += 600;
      }
      mine = (mine < 0) ? 0 : (mine > (32 - H) << 8) ? (32 - H) << 8 : mine;
      // the opponent chases the ball only in its own half, and the faster the more it is losing
      const int target = (x > 50 << 8 && vx > 0 ? y : 16 << 8) - (H << 7) + 128, step = 190 + myScore * 28;
      foe += target - foe > step ? step : target - foe < -step ? -step : target - foe;
      foe = (foe < 0) ? 0 : (foe > (32 - H) << 8) ? (32 - H) << 8 : foe;

      if (pause) {
        if (!--pause) {
          vx = serve * 400;
          vy = (int)randomBelow(500) - 250;
        }
      } else {
        x += vx;
        y += vy;
        if (y < 0) {
          y  = -y;
          vy = -vy;
        }
        if (y > 30 << 8) {
          y  = (60 << 8) - y;
          vy = -vy;
        }
        const bool hitMine = vx < 0 && x <= 4 << 8 && x > 0, hitFoe = vx > 0 && x >= 122 << 8 && x < 127 << 8;
        if (hitMine || hitFoe) {
          const int d = y + 256 - (hitMine ? mine : foe); // where it was hit: 0..H
          if (d >= -128 && d <= (H << 8) + 128) {
            if (++rally > longest) {
              longest = rally;
            }
            int span = abs(vx) + 28;
            if (span > 1000) {
              span = 1000;
            }
            vx = hitMine ? span : -span;
            vy = (d - (H << 7)) * 2 / 5 + (int)randomBelow(80) - 40;
            x  = hitMine ? 4 << 8 : 122 << 8;
            beep(hitMine ? 2500 : 2000, 20);
          }
        }
        if (x < -(2 << 8) || x > 129 << 8) {
          serve = x < 0 ? 1 : -1;
          (x < 0 ? foeScore : myScore)++;
          beep(x < 0 ? 1200 : 3500, 150);
          x  = 64 << 8;
          y  = 16 << 8;
          vx = vy = rally = 0;
          pause           = 25;
        }
      }
      clear();
      for (int i = 1; i < 32; i += 4) {
        rect(63, i, 1, 2);
      }
      number(48, 0, myScore);
      number(74, 0, foeScore);
      rect(1, mine >> 8, 2, H);
      rect(125, foe >> 8, 2, H);
      rect(x >> 8, y >> 8, 2, 2);
      frame(FRAME);
      if (k.done || idleTime() > 60000) {
        return;
      }
    }
    if (!gameOver(myScore > foeScore ? TR("WYGRANA! (wymiana)", "YOU WIN! (rally)") : TR("PRZEGRANA (wymiana)", "YOU LOSE (rally)"), longest, record)) {
      return;
    }
  }
}
#endif

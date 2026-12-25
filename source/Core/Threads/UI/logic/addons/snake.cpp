// Snake: - turns left, + turns right (as the snake sees it). The edges wrap around.
#include "configuration.h"
#ifdef ADDON_SNAKE
#include "addons.hpp"
#include <string.h>

#define WIDTH  25
#define HEIGHT 7
#define CELLS  (WIDTH * HEIGHT)

void snake() {
  static int record;
  if (!gameInfo(TR("WĄŻ", "SNAKE"), TR("- : skręt w lewo", "- : turn left"), TR("+ : skręt w prawo", "+ : turn right"), TR("klik = start", "click = start"))) {
    return;
  }
  uint8_t *const body = scratch, *const occupied = scratch + 256; // body: ring buffer of cell numbers
  for (;;) {
    int      head = 3, len = 4, dir = 0, score = 0, eaten = 0, bonus = -1, duration = 0, turn = 0, turn2 = 0;
    uint32_t moved = now(), frames = 0;
    bool     done = false;
    memset(occupied, 0, CELLS);
    for (int i = 0; i < 4; i++) {
      body[i]           = 3 * WIDTH + 4 + i;
      occupied[body[i]] = 1;
    }
    auto freeCells = [&]() {
      int p;
      do {
        p = randomBelow(CELLS);
      } while (occupied[p] || p == bonus);
      return p;
    };
    int food = freeCells();
    music(kitten, kittenCount, 91, 260);
    release();
    while (!done) {
      if (k.pressed == MINUS || k.pressed == PLUS) { // also remembers a second quick turn for the next step
        const int s = k.pressed == PLUS ? 1 : 3;
        if (turn) {
          turn2 = s;
        } else {
          turn = s;
        }
      }
      const uint32_t every = eaten > 32 ? 90 : 250 - eaten * 5;
      if (now() - moved >= every) {
        moved = now();
        dir   = (dir + turn) & 3;
        turn  = turn2;
        turn2 = 0;
        int x = body[head] % WIDTH, y = body[head] / WIDTH;
        x           = (x + (dir == 0) + (dir == 2 ? WIDTH - 1 : 0)) % WIDTH;
        y           = (y + (dir == 1) + (dir == 3 ? HEIGHT - 1 : 0)) % HEIGHT;
        const int p = y * WIDTH + x;
        if (p != food) { // the tail moves away from the head, so its old cell may be entered
          occupied[body[(head - len + 1) & 255]] = 0;
        } else {
          len++;
        }
        if (occupied[p]) {
          done = true;
        } else {
          head        = (head + 1) & 255;
          body[head]  = p;
          occupied[p] = 1;
        }
        if (!done && p == food) {
          score += 1 + eaten / 8;
          beep(3400, 40);
          if (++eaten % 5 == 0) {
            bonus    = freeCells();
            duration = 40;
          }
          if (len >= CELLS - 2) {
            break;
          }
          food = freeCells();
        }
        if (p == bonus) {
          score += 5 + duration / 4;
          bonus = -1;
          beep(4000, 200);
        }
        if (bonus >= 0 && --duration <= 0) {
          bonus = -1;
        }
      }
      for (int b = 0; b < (done ? 6 : 1); b++) {
        clear();
        for (int i = 0; i < 32; i += 2) { // dashed frame: it can be crossed
          pix(0, i);
          pix(103, i);
        }
        for (int i = 0; i < 104; i += 2) {
          pix(i, 0);
          pix(i, 31);
        }
        if (!(b & 1)) {
          for (int i = 0; i < len; i++) {
            const int p = body[(head - i) & 255], x = 2 + p % WIDTH * 4, y = 2 + p / WIDTH * 4;
            rect(x, y, 3, 3);
            if (i + 1 < len) { // link to the next segment
              const int n = body[(head - i - 1) & 255], dx = n % WIDTH - p % WIDTH, dy = n / WIDTH - p / WIDTH;
              if (dx * dx + dy * dy == 1) {
                rect(x + (dx > 0 ? 3 : dx < 0 ? -1 : 0), y + (dy > 0 ? 3 : dy < 0 ? -1 : 0), dx ? 1 : 3, dy ? 1 : 3);
              }
            }
            if (!i) {
              pix(x + 1, y + 1, false); // eye
            }
          }
        }
        const int foodX = 2 + food % WIDTH * 4, foodY = 2 + food / WIDTH * 4;
        rect(foodX, foodY + 1, 3, 1);
        rect(foodX + 1, foodY, 1, 3);
        if (bonus >= 0 && (frames & 4 || duration > 12)) {
          box(2 + bonus % WIDTH * 4 - 1, 2 + bonus / WIDTH * 4 - 1, 5, 5);
        }
        rect(105, 0, 23, 32, false);
        drawText(107, 0, TR("PKT", "PTS"));
        number(107, 9, score);
        if (bonus >= 0) {
          rect(107, 28, duration / 2, 3);
        }
        if (done) {
          beep(b & 1 ? 1200 : 1600, 90);
          frame(110);
        } else {
          frame(33);
        }
        frames++;
      }
      if (k.done || idleTime() > 60000) {
        return;
      }
    }
    music(nullptr, 0, 0, 0);
    if (!gameOver(done ? TR("KONIEC GRY", "GAME OVER") : TR("WYGRANA!", "YOU WIN!"), score, record)) {
      return;
    }
  }
}
#endif

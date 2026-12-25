// Mini Doom: a raycast maze on a 128 x 32 screen. Own levels, monsters and tune.
// Integer maths: position 1 cell = 4096, angle 1024 = full turn, sine 4096 = 1.
#include "configuration.h"
#ifdef ADDON_DOOM
#include "addons.hpp"
#include <string.h>

#define ONE     4096
#define VIEW    104 // width of the 3D view, the panel is next to it
#define SCALE   38  // height of a wall one cell away
#define MAP     16
#define ENEMIES 14

// clang-format off
static const int16_t quarter[65] = { 0, 101, 201, 301, 401, 501, 601, 700, 799, 897, 995, 1092, 1189, 1285, 1380, 1474, 1567, 1660, 1751, 1842, 1931, 2019, 2106, 2191, 2276, 2359, 2440, 2520, 2598, 2675, 2751, 2824, 2896, 2967, 3035, 3102, 3166, 3229, 3290, 3349, 3406, 3461, 3513, 3564, 3612, 3659, 3703, 3745, 3784, 3822, 3857, 3889, 3920, 3948, 3973, 3996, 4017, 4036, 4052, 4065, 4076, 4085, 4091, 4095, 4096 };
// # wall, B bricks, D door (opens by itself), X exit, S start (facing east), E monster, F strong monster, M medkit, A ammo
static const char levels[3][MAP * MAP + 1] = {
  "################"
  "#S..#....E#...A#"
  "#...#.....#....#"
  "#...D.....D..E.#"
  "#...#..A..#....#"
  "#####.....##D###"
  "#..M#######....#"
  "#...B..E..B....#"
  "#...D.....B..E.#"
  "#...B.....D....#"
  "#BDBB..M..BBBBB#"
  "#...#.....#....#"
  "#.E.####D##.E..#"
  "#...D..E..D....X"
  "#A..#....A#..M.#"
  "################",
  "BBBBBBBBBBBBBBBB"
  "BS.....B...E..AB"
  "B.####.B.####..B"
  "B.#A.#.D.#..#..B"
  "B.#..#.B.#M.#E.B"
  "B.##D#.B.##D#..B"
  "B......B.......B"
  "BBBDBBBBBB.BBDBB"
  "B...E.#..E.#...B"
  "B..#..#....D.F.B"
  "B..#..D..A.#...B"
  "B..#..#....#.M.B"
  "B.....#.E..#...B"
  "BA.#.E######D###"
  "BM.#...D..F..E.X"
  "BBBBBBBBBBBBBBBB",
  "################"
  "#S.D...E...D..A#"
  "#..#..BB...#.E.#"
  "#A.#..BB.F.#...#"
  "####.......##D##"
  "#M.#..BB...#...#"
  "#..D..BB...#.F.#"
  "#E.#....E..D...#"
  "##D#####D###..M#"
  "#......#...#...#"
  "#.BB.E.#.A.##D##"
  "#.BB...D.M.#..F#"
  "#...F..#...#...#"
  "#.BB.A.#####.F.#"
  "#.BB......ED..MX"
  "################",
};
static const uint16_t MONSTER[2][16] = { {   // own drawing: a horned fellow, two walking phases
  0b0100000000000010, 0b0110000000000110, 0b0011011111101100, 0b0001111111111000, 0b0001100110011000, 0b0001110110111000,
  0b0000111111110000, 0b0000101010110000, 0b0011110101111100, 0b0111111111111110, 0b1101111111111011, 0b1100111111110011,
  0b0000111111110000, 0b0000111001110000, 0b0001110000111000, 0b0011110000111100 }, {
  0b0100000000000010, 0b0110000000000110, 0b0011011111101100, 0b0001111111111000, 0b0001100110011000, 0b0001110110111000,
  0b0000111111110000, 0b1100100000110011, 0b1111110101111111, 0b0011111111111100, 0b0001111111111000, 0b0000111111110000,
  0b0000111111110000, 0b0001110001110000, 0b0011100000111000, 0b0000000001111000 } };
static const uint16_t CORPSE[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0b0000010000100000, 0b0001111001110100, 0b0011111111111110, 0b1111101111011111, 0b0111111111111110 };
static const uint16_t MEDKIT[16] = { 0, 0, 0, 0, 0, 0, 0b0000011111100000, 0b0000010000100000, 0b0011111111111100, 0b0011111001111100,
  0b0011111001111100, 0b0011100000011100, 0b0011100000011100, 0b0011111001111100, 0b0011111001111100, 0b0011111111111100 };
static const uint16_t AMMO[16] = { 0, 0, 0, 0, 0, 0, 0, 0b0000100100100000, 0b0001101101101000, 0b0001101101101000, 0b0001101101101000,
  0b0011111111111100, 0b0011000000001100, 0b0011011111101100, 0b0011000000001100, 0b0011111111111100 };
static const uint32_t GUN[]  = { 0b00001111000, 0b00011111100, 0b00010110100, 0b00110110110, 0b00111111110, 0b01111111111, 0b01101111011, 0b11111111111 };
static const uint32_t FLASH[] = { 0b00100100100, 0b00010101000, 0b01101110110, 0b00111111100, 0b00011111000, 0b00011111000 };
static const uint32_t HEART[] = { 0b01010, 0b11111, 0b11111, 0b01110, 0b00100 };
static const uint32_t BULLET[] = { 0b00100, 0b01110, 0b01110, 0b01110, 0b01110 };
static const uint8_t  BAYER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
static const Note march[] = {
  {0,1},{0,1},{3,2},{0,1},{0,1},{5,2}, {0,1},{0,1},{6,2},{5,2},{3,2}, {0,1},{0,1},{3,2},{0,1},{0,1},{7,2}, {6,2},{3,2},{1,2},{127,2},
};
// clang-format on

struct Enemy {
  int32_t x, y;
  int8_t  hp;
  uint8_t strong, awake, hit; // hit: frames since the hit
  uint8_t attack;             // frames until the next attack
};
struct Thing {
  uint8_t x, y, what; // what: 0 = taken
};
struct World { // kept in the scratch buffer, so it needs no memory of its own
  char     map[MAP][MAP];
  uint16_t depth[VIEW]; // distance of the wall in each column, cell = 256
  Enemy    w[ENEMIES];
  Thing    r[12];
  int      enemyCount, things;
  int32_t  px, py;
  int      angle;
};
static_assert(sizeof(World) <= sizeof(scratch), "scratch too small");
static World &S = *(World *)scratch;

static int sine(int a) {
  a &= 1023;
  const int c = a & 255, i = (a & 256 ? 256 - c : c), d = i / 4;
  const int v = d == 64 ? ONE : quarter[d] + (quarter[d + 1] - quarter[d]) * (i & 3) / 4;
  return a & 512 ? -v : v;
}
static int cosine(int a) { return sine(a + 256); }

static char cell(int32_t x, int32_t y) { return S.map[(y >> 12) & 15][(x >> 12) & 15]; }
static bool wall(char c) { return c != '.'; }

static void loadLevel(int idx) {
  memset(&S, 0, sizeof(S));
  for (int y = 0; y < MAP; y++) {
    for (int x = 0; x < MAP; x++) {
      char          c  = levels[idx][y * MAP + x];
      const int32_t sx = x * ONE + ONE / 2, sy = y * ONE + ONE / 2;
      if (c == 'S') {
        S.px = sx;
        S.py = sy;
      } else if ((c == 'E' || c == 'F') && S.enemyCount < ENEMIES) {
        Enemy &w = S.w[S.enemyCount++];
        w.x      = sx;
        w.y      = sy;
        w.strong = c == 'F';
        w.hp     = w.strong ? 4 : 2;
        w.attack = 25;
      } else if ((c == 'M' || c == 'A') && S.things < 12) {
        S.r[S.things++] = {(uint8_t)x, (uint8_t)y, (uint8_t)c};
      }
      if (c != '#' && c != 'B' && c != 'D' && c != 'X') {
        c = '.';
      }
      S.map[y][x] = c;
    }
  }
}

static int32_t absolute(int32_t v) { return v < 0 ? -v : v; }

// Is there a clear line of sight from a to b
static bool visible(int32_t ax, int32_t ay, int32_t bx, int32_t by) {
  const int32_t dx = bx - ax, dy = by - ay, n = (absolute(dx) > absolute(dy) ? absolute(dx) : absolute(dy)) / 800 + 1;
  for (int32_t i = 1; i < n; i++) {
    if (wall(cell(ax + dx * i / n, ay + dy * i / n))) {
      return false;
    }
  }
  return true;
}

static void moveBy(int32_t &x, int32_t &y, int32_t dx, int32_t dy, int32_t r) { // each axis on its own: slides along walls
  const int32_t nx = x + dx + (dx > 0 ? r : -r), ny = y + dy + (dy > 0 ? r : -r);
  if (dx && !wall(cell(nx, y - r)) && !wall(cell(nx, y + r))) {
    x += dx;
  }
  if (dy && !wall(cell(x - r, ny)) && !wall(cell(x + r, ny))) {
    y += dy;
  }
}

static void walls() {
  const int dx = cosine(S.angle), dy = sine(S.angle);
  const int gx = -dy * 2 / 3, gy = dx * 2 / 3; // image plane: field of view about 67 degrees
  for (int col = 0; col < VIEW; col++) {
    const int c  = 2 * col - VIEW + 1;
    const int rx = dx + gx * c / VIEW, ry = dy + gy * c / VIEW;
    int       mx = S.px >> 12, my = S.py >> 12;
    // step along the ray between grid lines, cell = 4096
    const int32_t stepX = rx ? ONE * ONE / absolute(rx) : 1 << 24, stepY = ry ? ONE * ONE / absolute(ry) : 1 << 24;
    const int     fx = S.px & 4095, fy = S.py & 4095;
    uint32_t      tx = (uint64_t)stepX * (rx < 0 ? fx : 4096 - fx) >> 12, ty = (uint64_t)stepY * (ry < 0 ? fy : 4096 - fy) >> 12;
    bool          side = false;
    uint32_t      t    = 0;
    char          m    = '#';
    for (int i = 0; i < 40; i++) {
      if (tx < ty) {
        t = tx;
        tx += stepX;
        mx += rx < 0 ? -1 : 1;
        side = false;
      } else {
        t = ty;
        ty += stepY;
        my += ry < 0 ? -1 : 1;
        side = true;
      }
      m = S.map[my & 15][mx & 15];
      if (wall(m)) {
        break;
      }
    }
    if (t < 200) {
      t = 200;
    }
    S.depth[col]             = t >> 4 > 65535 ? 65535 : t >> 4;
    const int     h          = SCALE * ONE / (int)t; // full wall height in pixels
    const int32_t tr         = side ? S.px + (int32_t)((int64_t)rx * t >> 12) : S.py + (int32_t)((int64_t)ry * t >> 12);
    const int     u          = (tr & 4095) >> 8; // 0..15 along the wall
    const int     g          = 16 - h / 2;
    int           brightness = (side ? 6 : 11) - (int)(t >> 12) * (side ? 1 : 2) / 2;
    if (brightness < 2) {
      brightness = 2;
    }
    for (int y = g < 0 ? 0 : g; y < g + h && y < 32; y++) {
      const int v = (y - g) * 16 / h;
      bool      p = BAYER[y & 3][col & 3] < brightness;
      if (h > 9) {
        if (m == 'B') { // joints between bricks
          const int course = v / 4;
          p                = p && !(v % 4 == 3 || (u + (course & 1 ? 4 : 0)) % 8 == 7);
        } else if (m == 'D') {
          p = u == 0 || u == 15 || v == 0 || u == 7 || (v == 8 && u > 8 && u < 12) || (p && u % 4 == 2);
        } else if (m == 'X') {
          p = (u / 2 + v / 2) & 1;
        }
      }
      if (y == g || y == g + h - 1) { // edge at the ceiling and the floor
        p = true;
      }
      if (p) {
        pix(col, y);
      }
    }
    for (int y = g + h + 2; y < 32; y++) { // floor: sparse dots
      if (!(y & 3) && !((col + (y & 4)) & 7)) {
        pix(col, y);
      }
    }
  }
}

// Draws a 16 x 16 object standing in the world; returns its width and centre column, 0 = not visible
static int inWorld(int32_t x, int32_t y, const uint16_t *picture, int &middle, bool negative = false) {
  const int32_t rx = x - S.px, ry = y - S.py;
  const int     dx = cosine(S.angle), dy = sine(S.angle);
  const int32_t gl = (rx * (dx / 4) + ry * (dy / 4)) >> 10, hh = (ry * (dx / 4) - rx * (dy / 4)) >> 10;
  if (gl < 1000) {
    return 0;
  }
  middle       = VIEW / 2 + hh * (VIEW * 3 / 4) / gl;
  const int  h = SCALE * ONE / gl, g = 16 - h / 2, l = middle - h / 2;
  const bool small     = h < 7;
  bool       isVisible = false;
  for (int col = l < 0 ? 0 : l; col < l + h && col < VIEW; col++) {
    if (S.depth[col] < gl >> 4) {
      continue;
    }
    isVisible   = true;
    const int u = (col - l) * 16 / h;
    for (int r = g < 0 ? 0 : g; r < g + h && r < 32; r++) {
      const int      v = (r - g) * 16 / h;
      const uint32_t w = (uint32_t)picture[v] << 1;
      if (w >> (16 - u) & 1) {
        pix(col, r, !negative);
      } else if (!small && ((w >> (17 - u) | w >> (15 - u)) & 1 || (v && picture[v - 1] >> (15 - u) & 1) || (v < 15 && picture[v + 1] >> (15 - u) & 1))) {
        pix(col, r, negative); // a black outline separates the monster from a bright wall
      }
    }
  }
  return isVisible ? h : 0;
}

static void panel(int health, int ammo, int level, int remaining) {
  rect(VIEW, 0, 1, 32);
  sprite(105, 1, HEART, 5, 5);
  number(health > 99 ? 110 : 114, 0, health);
  sprite(107, 10, BULLET, 5, 5);
  number(114, 9, ammo);
  drawText(107, 17, "P");
  number(114, 17, level + 1);
  sprite(107, 26, HEART + 1, 5, 1); // small monster horns
  sprite(107, 25, FLASH, 5, 1);
  rect(107, 27, 5, 3);
  pix(108, 28, false);
  pix(110, 28, false);
  number(114, 25, remaining);
}

static bool labels(const char *a, const char *b, const char *c) { // 0 = quit the game
  clear();
  textCentred(2, a);
  invert(0, 0, 128, 11);
  drawText(0, 14, b);
  drawText(0, 24, c);
  release();
  for (;;) {
    frame(30);
    if (k.click == MINUS || idleTime() > 120000) {
      return false;
    }
    if (k.click == PLUS) {
      return true;
    }
  }
}

void doom() {
  static int record;
  if (!gameInfo("MINI DOOM", TR("klik: strzał", "click: shoot"), TR("trzymaj - lub +:obrót", "hold - or +: turn"), TR("oba: idź  klik: pauza", "both:walk click:pause"))) {
    return;
  }
  bothNoExit = true;
  for (;;) {
    int  health = 100, ammo = 20, score = 0, level = 0;
    bool done = false;
    while (!done && level < 3) {
      loadLevel(level);
      music(march, sizeof(march) / sizeof(*march), 88, 130);
      uint32_t sinceChange = now(), prev = now();
      uint8_t  wasHeld = 0, frames = 0;
      int      shot = 0, hurt = 0, step = 0;
      bool     used = false, exitCell = false; // used: the long press has already done something, so the release is not a click
      release();
      while (!exitCell) {
        const uint32_t t  = now();
        const int      dt = t - prev > 120 ? 120 : t - prev;
        prev              = t;
        frames++;
        // ---- controls ----
        if (k.state != wasHeld) {
          if (!wasHeld) {
            used = false;
          }
          wasHeld     = k.state;
          sinceChange = t;
        }
        const uint32_t heldTime = t - sinceChange;
        if (k.state == BOTH && heldTime > 180) {
          used            = true;
          const int32_t d = dt * 11; // 2.7 cells per second
          moveBy(S.px, S.py, cosine(S.angle) * d / ONE, sine(S.angle) * d / ONE, 900);
          step += dt;
          const char m = cell(S.px + cosine(S.angle) / 2, S.py + sine(S.angle) / 2);
          if (m == 'D') {
            S.map[((S.py + sine(S.angle) / 2) >> 12) & 15][((S.px + cosine(S.angle) / 2) >> 12) & 15] = '.';
            beep(1500, 120);
          } else if (m == 'X') {
            exitCell = true;
          }
        } else if (k.state && k.state != BOTH && heldTime > 170) {
          used        = true;
          const int d = dt * (heldTime > 500 ? 13 : 5) / 32; // slowly at first, for aiming
          S.angle     = (S.angle + (k.state == PLUS ? d : -d)) & 1023;
        }
        if (k.click == BOTH && !used) {
          music(nullptr, 0, 0, 0);
          if (!labels(TR("PAUZA", "PAUSE"), TR("+ gra dalej", "+ continue"), TR("- koniec gry", "- quit"))) {
            return;
          }
          music(march, sizeof(march) / sizeof(*march), 88, 130);
          release();
          prev = sinceChange = now();
          wasHeld            = 0;
          continue;
        }
        bool fire = false;
        if ((k.click == PLUS || k.click == MINUS) && !used && !shot) {
          if (ammo) {
            ammo--;
            shot = 5;
            fire = true;
            beep(900, 70);
          } else {
            beep(3000, 15);
          }
        }
        // ---- items ----
        for (int i = 0; i < S.things; i++) {
          Thing &r = S.r[i];
          if (r.what && S.px >> 12 == r.x && S.py >> 12 == r.y && (r.what == 'A' ? ammo < 99 : health < 100)) {
            if (r.what == 'A') {
              ammo = ammo > 89 ? 99 : ammo + 10;
            } else {
              health = health > 75 ? 100 : health + 25;
            }
            r.what = 0;
            beep(3500, 80);
          }
        }
        // ---- monsters ----
        int remaining = 0;
        for (int i = 0; i < S.enemyCount; i++) {
          Enemy &w = S.w[i];
          if (w.hit) {
            w.hit--;
          }
          if (w.hp <= 0) {
            continue;
          }
          remaining++;
          const int32_t dx = S.px - w.x, dy = S.py - w.y, dist = absolute(dx) > absolute(dy) ? absolute(dx) + absolute(dy) / 2 : absolute(dy) + absolute(dx) / 2;
          const bool    seesNow = dist < 9 * ONE && visible(w.x, w.y, S.px, S.py);
          if (seesNow && !w.awake) {
            w.awake = 1;
            beep(1100, 60);
          }
          if (!w.awake || w.hit) {
            continue;
          }
          if (dist > ONE && dist < 12 * ONE) {
            const int32_t v = dt * (w.strong ? 4 : 3);
            moveBy(w.x, w.y, dx * v / dist, dy * v / dist, 1000);
          }
          if (w.attack) {
            w.attack--;
          } else if (seesNow && dist < 7 * ONE) {
            w.attack = 25 + randomBelow(25);
            if (randomBelow(8 * ONE) > (uint32_t)dist) { // misses more often from afar
              health -= (w.strong ? 7 : 4) + randomBelow(6);
              hurt = 3;
              beep(1000, 90);
            }
          }
        }
        // ---- picture ----
        clear();
        walls();
        for (int i = 0; i < S.things; i++) {
          int s;
          if (S.r[i].what) {
            inWorld(S.r[i].x * ONE + ONE / 2, S.r[i].y * ONE + ONE / 2, S.r[i].what == 'A' ? AMMO : MEDKIT, s);
          }
        }
        // monsters, the farthest first
        uint8_t order[ENEMIES];
        int32_t far[ENEMIES];
        for (int i = 0; i < S.enemyCount; i++) {
          const int32_t a = (S.w[i].x - S.px) / 64, b = (S.w[i].y - S.py) / 64, d = a * a + b * b;
          int           j = i;
          for (; j && far[j - 1] < d; j--) {
            far[j]   = far[j - 1];
            order[j] = order[j - 1];
          }
          far[j]   = d;
          order[j] = i;
        }
        int aimed = -1;
        for (int j = 0; j < S.enemyCount; j++) {
          Enemy    &w = S.w[order[j]];
          int       s = 0;
          const int h = inWorld(w.x, w.y, w.hp <= 0 ? CORPSE : MONSTER[w.awake && frames & 8 ? 1 : 0], s, w.hp > 0 && w.hit > 2);
          if (h && w.hp > 0 && absolute(s - VIEW / 2) <= h / 2 + 4) {
            aimed = order[j]; // the last one is the nearest
          }
        }
        if (fire && aimed >= 0) {
          Enemy &w = S.w[aimed];
          w.hit    = 5;
          w.awake  = 1;
          if (--w.hp <= 0) {
            score += w.strong ? 25 : 10;
            beep(700, 250);
          }
        }
        const int col = step >> 7 & 3, bx = 47 + (col == 1 ? 1 : col == 3 ? -1 : 0), by = 24 + (shot > 2 ? 2 : 0);
        if (shot) {
          if (shot > 3) {
            sprite(bx, 18, FLASH, 11, 6);
          }
          shot--;
        }
        rect(bx + 1, by, 9, 8, false);
        sprite(bx, by, GUN, 11, 8);
        if (!shot) { // crosshair
          invert(VIEW / 2, 14, 1, 1);
          invert(VIEW / 2 - 2, 16, 1, 1);
          invert(VIEW / 2 + 2, 16, 1, 1);
        }
        if (hurt) {
          hurt--;
          box(0, 0, VIEW, 32);
          box(1, 1, VIEW - 2, 30);
        }
        rect(VIEW + 1, 0, 23, 32, false);
        panel(health > 0 ? health : 0, ammo, level, remaining);
        frame(40);
        if (health <= 0) {
          beep(700, 700);
          for (int y = 0; y < 32; y += 2) {
            rect(0, y, 128, 1, false);
            frame(40);
          }
          done = exitCell = true;
        }
        if (idleTime() > 120000) {
          return;
        }
      }
      music(nullptr, 0, 0, 0);
      if (!done) {
        score += 50;
        level++;
        if (level < 3) {
          beep(3800, 300);
          if (!labels(level == 1 ? TR("POZIOM 1 ZALICZONY", "LEVEL 1 CLEARED") : TR("POZIOM 2 ZALICZONY", "LEVEL 2 CLEARED"), TR("+ następny poziom", "+ next level"), TR("- koniec gry", "- quit"))) {
            break;
          }
        }
      }
    }
    if (!gameOver(level == 3 ? TR("WYGRANA!", "YOU WIN!") : TR("KONIEC GRY", "GAME OVER"), score + (level == 3 ? health : 0), record)) {
      return;
    }
  }
}
#endif

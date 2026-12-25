#include "configuration.h"
#ifdef ADDONS
#include "BSP.h"
#include "Buttons.hpp"
#include "OLED.hpp"
#include "TipThermoModel.h"
#include "addons.hpp"
#include "cmsis_os.h"
#include "font_data.h"
#include "main.hpp"
#include "stm32f1xx_hal.h"
#include <string.h>

// ================= screen =================
uint8_t rotation = 0;

void clear() { OLED::clearScreen(); }

static uint8_t *byteAt(int &x, int &y) {
  if (rotation) {
    const int t = x;
    if (rotation == 1) {
      x = y;
      y = 31 - t;
    } else {
      x = 127 - y;
      y = t;
    }
  }
  if ((unsigned)x > 127 || (unsigned)y > 31) {
    return nullptr;
  }
  return OLED::stripAddress(y / 8) + x;
}

void pix(int x, int y, bool on) {
  uint8_t *p = byteAt(x, y);
  if (p) {
    const uint8_t m = 1 << (y & 7);
    *p              = on ? (*p | m) : (*p & ~m);
  }
}

void rect(int x, int y, int w, int h, bool on) {
  for (int i = 0; i < w; i++) {
    for (int j = 0; j < h; j++) {
      pix(x + i, y + j, on);
    }
  }
}

void box(int x, int y, int w, int h) {
  rect(x, y, w, 1);
  rect(x, y + h - 1, w, 1);
  rect(x, y, 1, h);
  rect(x + w - 1, y, 1, h);
}

void invert(int x, int y, int w, int h) {
  for (int i = 0; i < w; i++) {
    for (int j = 0; j < h; j++) {
      int      a = x + i, b = y + j;
      uint8_t *p = byteAt(a, b);
      if (p) {
        *p ^= 1 << (b & 7);
      }
    }
  }
}

static uint32_t utf8Char(const char *&s) {
  uint32_t c = (uint8_t)*s++;
  if (c >= 0xC0 && *s) {
    c = (c & 0x1F) << 6 | ((uint8_t)*s++ & 0x3F);
  }
  return c;
}

int textLength(const char *s) {
  int n = 0;
  while (*s) {
    utf8Char(s);
    n++;
  }
  return n;
}

int drawText(int x, int y, const char *s, int scale) {
  while (*s) {
    const uint32_t c = utf8Char(s);
    int            i = '?' - 32;
    if (c >= 32 && c < 127) {
      i = c - 32;
    } else {
      for (unsigned d = 0; d < sizeof(fontExtra) / sizeof(*fontExtra); d++) {
        if (fontExtra[d] == c) {
          i = 95 + d;
        }
      }
    }
    for (int col = 0; col < 6; col++) {
      for (int w = 0; w < 8; w++) {
        if (fontData[i][col] >> w & 1) {
          rect(x + col * scale, y + w * scale, scale, scale);
        }
      }
    }
    x += 6 * scale;
  }
  return x;
}

int  textRight(int x, int y, const char *s) { return drawText(x - 6 * textLength(s), y, s); }
void textCentred(int y, const char *s, int scale) { drawText(((rotation ? 32 : 128) - 6 * scale * textLength(s) + scale) / 2, y, s, scale); }

int number(int x, int y, int v, int scale) {
  char  b[12];
  char *p     = b + 11;
  bool  minus = v < 0;
  if (minus) {
    v = -v;
  }
  *p = 0;
  do {
    *--p = '0' + v % 10;
    v /= 10;
  } while (v);
  if (minus) {
    *--p = '-';
  }
  return drawText(x, y, p, scale);
}

void sprite(int x, int y, const uint32_t *rows, int w, int h, bool mirrored) {
  for (int j = 0; j < h; j++) {
    for (int i = 0; i < w; i++) {
      if (rows[j] >> (mirrored ? i : w - 1 - i) & 1) {
        pix(x + i, y + j);
      }
    }
  }
}

uint32_t crcAdd(uint32_t c, const uint8_t *p, uint32_t n) {
  while (n--) {
    c ^= *p++;
    for (int i = 0; i < 8; i++) {
      c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
    }
  }
  return c;
}

// The only place where the add-ons write to flash: just the pages of tunes, counters, tips and timetable
static void programFlash(uint32_t address, const uint8_t *d, uint32_t n) {
  for (uint32_t i = 0; i < n; i += 2) {
    resetWatchdog();
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, address + i, d[i] | (i + 1 < n ? d[i + 1] : 0xFF) << 8);
  }
  HAL_FLASH_Lock();
}

bool pageAppend(uint32_t address, const uint8_t *d, uint32_t n) {
  if (address % 2 || address < TUNES_ADDRESS || address + n > TIMETABLE_ADDRESS + TIMETABLE_SIZE) {
    return false;
  }
  __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_WRPERR | FLASH_FLAG_PGERR);
  HAL_FLASH_Unlock();
  programFlash(address, d, n);
  return !memcmp((const void *)address, d, n);
}

void pagesSave(uint32_t address, uint32_t pages, const uint8_t *d, uint32_t n) {
  if (address % 1024 || address < TUNES_ADDRESS || address + pages * 1024 > TIMETABLE_ADDRESS + TIMETABLE_SIZE || n > pages * 1024) {
    return;
  }
  __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_WRPERR | FLASH_FLAG_PGERR);
  HAL_FLASH_Unlock();
  for (uint32_t a = address; a < address + pages * 1024; a += 1024) {
    FLASH_EraseInitTypeDef e = {};
    uint32_t               damaged;
    e.TypeErase   = FLASH_TYPEERASE_PAGES;
    e.Banks       = FLASH_BANK_1;
    e.PageAddress = a;
    e.NbPages     = 1;
    resetWatchdog();
    HAL_FLASHEx_Erase(&e, &damaged);
  }
  programFlash(address, d, n);
}

void restart() {
  clear();
  textCentred(12, TR("Puść klawisze...", "Release buttons..."));
  frame(20);
  release(); // a button held during start-up would open the bootloader
  osDelay(200);
  timeBeforeRestart();
  reboot(); // clocks, pins and the charger all start from a clean state
}

// ================= buttons and time =================
Buttons k;
alignas(4) uint8_t scratch[2048];
bool            bothNoExit = false;
static uint32_t since, repeatAfter, frameStart, seed = 0x1234567;
static uint8_t  seen; // everything that was down during this press
static bool     longPress, ignorePress;

uint32_t now() { return xTaskGetTickCount(); }
uint32_t idleTime() { return now() - lastButtonTime; }

static void readButtons() {
  const uint32_t t = now();
  const uint8_t  s = (getButtonA() ? PLUS : 0) | (getButtonB() ? MINUS : 0);
  if (s) {
    lastButtonTime = t;
  }
  if (ignorePress) {
    k.state = 0;
    if (s) {
      since = t;
    } else if (t - since > 40) {
      ignorePress = false;
    }
    return;
  }
  if (s && !seen) {
    since     = t;
    longPress = false;
  }
  if (s & ~seen) {
    k.pressed |= s & ~seen;
    if (seen) {
      since     = t; // the second button joined in: start timing again
      longPress = false;
    }
    seen |= s;
  }
  static uint8_t prev;
  k.pressed |= s & ~prev; // also a repeated press of one button while the other one is held
  prev    = s;
  k.state = s;
  if (s) {
    if (seen == BOTH) {
      if (!bothNoExit && s == BOTH && t - since >= 600) {
        k.done = ignorePress = true;
        seen                 = 0;
        since                = t;
      } else if (t - since >= 350) {
        longPress = true;
      }
    } else if (t - since >= (longPress ? repeatAfter : 350)) {
      k.first     = !longPress;
      k.hold      = s;
      repeatAfter = 90;
      longPress   = true;
      since       = t;
    }
  } else if (seen) {
    if (t - since > 15) { // anything shorter is contact bounce
      if (!longPress) {
        k.click = seen;
      }
      seen = 0;
    }
  }
}

void frame(uint32_t ms) {
  k.click = k.hold = k.pressed = 0;
  k.done = k.first = false;
  OLED::refresh();
  do {
    resetWatchdog();
    readButtons();
    musicStep();
    osDelay(4);
  } while (now() - frameStart < ms);
  frameStart = now();
  seed ^= frameStart + k.state;
}

void release() {
  seen        = 0;
  ignorePress = true;
  since       = now();
  do {
    frame(10);
  } while (ignorePress);
}

uint32_t randomBelow(uint32_t n) {
  uint32_t x = seed ^ DWT->CYCCNT ^ (TIM2->CNT << 20);
  if (!x) {
    x = 1;
  }
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  seed = x;
  return (uint64_t)(x * 0x9E3779B1u) * n >> 32;
}

int listMenu(const char *const *item, int count, int &selection) {
  release();
  for (;;) {
    int up = selection - 1;
    if (up > count - 4) {
      up = count - 4;
    }
    if (up < 0) {
      up = 0;
    }
    clear();
    for (int i = 0; i < 4 && up + i < count; i++) {
      drawText(2, i * 8, item[up + i]);
    }
    invert(0, (selection - up) * 8, 122, 8);
    if (count > 4) { // scroll bar
      rect(126, 32 * up / count, 2, 32 * 4 / count + 1);
    }
    const int t = TipThermoModel::getTipInC();
    if (t >= 50 && t < 500) { // hot tip: show it in the add-ons as well
      const int x = 104 - (t > 99 ? 6 : 0);
      rect(x - 2, 23, 27, 9, false);
      drawText(number(x, 24, t), 24, "°C");
    }
    frame(40);
    if (k.done || k.click == BOTH || idleTime() > 120000) {
      return -1;
    }
    if (k.click == PLUS) {
      return selection;
    }
    static uint8_t every3;
    if (k.click == MINUS || (k.hold == MINUS && (k.first || ++every3 % 3 == 0))) {
      selection = (selection + 1) % count;
    }
  }
}

bool gameInfo(const char *title, const char *line1, const char *line2, const char *line3) {
  clear();
  textCentred(0, title);
  invert(0, 0, 128, 8);
  drawText(0, 8, line1);
  drawText(0, 16, line2);
  drawText(0, 24, line3);
  release();
  for (;;) {
    frame(30);
    if (k.done || k.click == BOTH || idleTime() > 120000) {
      return false;
    }
    if (k.click) {
      return true;
    }
  }
}

bool ask(const char *line1, const char *line2, const char *line3) {
  clear();
  drawText(0, 0, line1);
  invert(0, 0, 128, 8);
  drawText(0, 8, line2);
  drawText(0, 24, line3);
  release();
  do {
    frame(40);
  } while (!k.click && !k.done && idleTime() < 60000);
  return k.click == PLUS;
}

bool gameOver(const char *text, int score, int &record) {
  const bool isNew = score > record;
  if (isNew) {
    record = score;
  }
  rotation = 0;
  clear();
  textCentred(0, text);
  invert(0, 0, 128, 8);
  number(drawText(0, 8, TR("Punkty: ", "Score: ")), 8, score);
  if (isNew) {
    drawText(0, 16, TR("NOWY REKORD!", "NEW RECORD!"));
  } else {
    number(drawText(0, 16, TR("Rekord: ", "Record: ")), 16, record);
  }
  drawText(0, 24, TR("+ od nowa   - koniec", "+ again     - quit"));
  release();
  for (;;) {
    frame(30);
    if (k.done || k.click == BOTH || k.click == MINUS || idleTime() > 120000) {
      return false;
    }
    if (k.click == PLUS) {
      return true;
    }
  }
}

bool startUpright(const char *const *l, uint8_t &page) {
  release();
  for (;;) {
    rotation = page;
    clear();
    for (int i = 0; i < 16; i++) {
      drawText(1, i * 8, l[i]);
    }
    invert(0, 0, 32, 16);
    frame(30);
    if (k.done || k.click == BOTH || idleTime() > 120000) {
      return false;
    }
    if (k.click == MINUS) {
      page = 3 - page;
    }
    if (k.click == PLUS) {
      return true;
    }
  }
}

// ================= menu =================
static void aboutScreen() {
  clear();
  textCentred(8, TR("IronOS + dodatki", "IronOS + add-ons"));
#ifdef ADDON_RTC
  const uint32_t c = rtcRead();
  if (rtcFound()) { // a DS3231 is fitted
    int x = drawText(4, 24, c ? TR("Zegar DS3231 ", "DS3231 clock ") : TR("DS3231 bez godziny", "DS3231, not set"));
    if (c) {
      x = number(x, 24, c / 3600 % 24);
      number(drawText(x, 24, c / 60 % 60 > 9 ? ":" : ":0"), 24, c / 60 % 60);
    }
  } else
#endif
  {
    number(40, 24, ADDONS_DATE_NR);
  }
  release();
  do {
    frame(40);
  } while (!k.click && !k.done && idleTime() < 60000);
}

struct MenuItem {
  const char *name;
  void (*f)();
};

static void menu(const MenuItem *item, int count, int &selection) {
  const char *names[14];
  for (int i = 0; i < count; i++) {
    names[i] = item[i].name;
  }
  while (listMenu(names, count, selection) >= 0) {
    if (!item[selection].f) { // the only item without a screen: the music switch
      musicOn = !musicOn;
      return;
    }
    item[selection].f();
    music(nullptr, 0, 0, 0);
    soundOff();
    rotation       = 0;
    bothNoExit     = false;
    lastButtonTime = now();
  }
  selection = -1 - selection; // exit
}

#ifdef ADDONS_GAMES
static void games() {
  static int selection = 0;
  do {
    const MenuItem item[] = {
#ifdef ADDON_TETRIS
        {"Tetris", tetris},
#endif
#ifdef ADDON_RACING
        {TR("Wyścigi", "Racing"), racing},
#endif
#ifdef ADDON_WOLF
        {TR("Wilk i jajka", "Wolf and eggs"), wolf},
#endif
#ifdef ADDON_ARKANOID
        {"Arkanoid", arkanoid},
#endif
#ifdef ADDON_PONG
        {"Pong", pong},
#endif
#ifdef ADDON_SNAKE
        {TR("Wąż", "Snake"), snake},
#endif
#ifdef ADDON_DOOM
        {"Mini Doom", doom},
#endif
        {musicOn ? TR("Muzyka w grach: tak", "Music in games: yes") : TR("Muzyka w grach: nie", "Music in games: no"), nullptr},
    };
    menu(item, sizeof(item) / sizeof(*item), selection);
  } while (selection >= 0);
  selection = -1 - selection;
}
#endif

void addons() {
  static const MenuItem item[] = {
#ifdef ADDON_PROFILES
      {TR("Groty", "Tips"), tips},
#endif
#ifdef ADDON_CALIBRATION
      {TR("Kalibracja", "Calibration"), calibration},
#endif
#ifdef ADDON_COUNTERS
      {TR("Liczniki", "Counters"), counters},
#endif
#ifdef ADDONS_GAMES
      {TR("Gry", "Games"), games},
#endif
#ifdef ADDON_TIMETABLE
      {TR("Plan lekcji", "Timetable"), timetable},
#endif
#ifdef ADDON_CALCULATOR
      {TR("Kalkulator", "Calculator"), calculator},
#endif
#ifdef ADDON_DICE
      {TR("Kostka", "Dice"), dice},
#endif
#ifdef ADDON_CHEATSHEET
      {TR("Ściąga", "Cheat sheet"), cheatSheet},
#endif
#ifdef ADDON_ELEMENTS
      {TR("Układ okresowy", "Periodic table"), periodicTable},
#endif
#ifdef ADDON_TUNES
      {TR("Melodie", "Tunes"), tunesMenu},
#endif
#ifdef ADDON_MEMVIEW
      {TR("Pamięć", "Memory"), memoryViewer},
#endif
#ifdef ADDON_USB
      {"USB", usbMode},
#endif
      {TR("O programie", "About"), aboutScreen},
  };
  static int selection  = 0;
  currentTempTargetDegC = 0;
  heaterBlocked         = true;
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk; // cycle counter, for the random numbers
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
  rotation   = 0;
  frameStart = lastButtonTime = now();
  menu(item, sizeof(item) / sizeof(*item), selection);
  selection = -1 - selection;
  release();
  clear();
  graphClear(); // the add-ons have used the same buffer
  lastButtonTime = now();
  heaterBlocked  = false; // the target is still 0, only the soldering screen starts heating
}

void greeting() {
  clear();
  textCentred(12, TR("IronOS + dodatki", "IronOS + add-ons"));
  const uint32_t t = now();
  frameStart       = t;
  do {
    frame(20);
  } while (now() - t < 1200 && !k.state);
  clear();
}
#endif
